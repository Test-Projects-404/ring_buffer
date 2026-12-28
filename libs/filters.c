#include "filters.h"

#include <limits.h>

static inline int32_t div_pow2_i64(int64_t val, uint8_t shift) {
    if (val >= 0) {
        return (int32_t)((uint64_t)val >> shift);
    }
    return -(int32_t)((uint64_t)(-val) >> shift);
}

static inline int32_t div_pow2_i32(int32_t val, uint8_t shift) {
    if (val >= 0) {
        return (int32_t)((uint32_t)val >> shift);
    }
    return -(int32_t)((uint32_t)(-(int64_t)val) >> shift);
}

static inline int32_t clamp_i32(int32_t val, int32_t min_v, int32_t max_v) {
    if (val < min_v) {
        return min_v;
    }
    if (val > max_v) {
        return max_v;
    }
    return val;
}

/* ==========================================================================
 * SMA-фильтр поверх кольцевого буфера
 * ========================================================================== */

bool sma_filter_init(sma_filter_t *sma, void *storage, size_t window_size, sma_sample_type_t type) {
    if ((sma == NULL) || (storage == NULL) || (window_size == 0U)) {
        return false;
    }

    size_t elem_size = 0U;
    switch (type) {
        case SMA_TYPE_U16:
            elem_size = sizeof(uint16_t);
            break;
        case SMA_TYPE_I16:
            elem_size = sizeof(int16_t);
            break;
        case SMA_TYPE_I32:
            elem_size = sizeof(int32_t);
            break;
        default:
            return false;
    }

    if (!rb_init(&sma->rb, storage, elem_size, window_size)) {
        return false;
    }

    sma->type = type;
    sma->sum = 0;

    if ((window_size & (window_size - 1U)) == 0U) {
        uint8_t shift = 0U;
        size_t tmp = window_size;
        while (tmp > 1U) {
            tmp >>= 1U;
            shift++;
        }
        sma->pow2_shift = shift;
        sma->is_pow2 = true;
    } else {
        sma->pow2_shift = 0U;
        sma->is_pow2 = false;
    }

    return true;
}

int32_t sma_filter_update(void *ctx, int32_t sample) {
    if (ctx == NULL) {
        return sample;
    }

    sma_filter_t *sma = (sma_filter_t *)ctx;
    if ((sma->rb.buffer == NULL) || (sma->rb.capacity == 0U)) {
        return sample;
    }

    int32_t in_i32 = 0;
    int32_t old_i32 = 0;
    bool overwritten = false;

    switch (sma->type) {
        case SMA_TYPE_U16: {
            uint16_t in_val = (uint16_t)clamp_i32(sample, 0, (int32_t)UINT16_MAX);
            uint16_t old_val = 0U;
            overwritten = rb_push_overwrite(&sma->rb, &in_val, &old_val);
            in_i32 = (int32_t)in_val;
            old_i32 = (int32_t)old_val;
            break;
        }
        case SMA_TYPE_I16: {
            int16_t in_val = (int16_t)clamp_i32(sample, (int32_t)INT16_MIN, (int32_t)INT16_MAX);
            int16_t old_val = 0;
            overwritten = rb_push_overwrite(&sma->rb, &in_val, &old_val);
            in_i32 = (int32_t)in_val;
            old_i32 = (int32_t)old_val;
            break;
        }
        case SMA_TYPE_I32: {
            int32_t in_val = sample;
            int32_t old_val = 0;
            overwritten = rb_push_overwrite(&sma->rb, &in_val, &old_val);
            in_i32 = in_val;
            old_i32 = old_val;
            break;
        }
        default:
            return sample;
    }

    if (overwritten) {
        sma->sum -= (int64_t)old_i32;
    }
    sma->sum += (int64_t)in_i32;

    size_t count = rb_count(&sma->rb);
    if (count == 0U) {
        return sample;
    }

    if (sma->is_pow2 && (count == rb_capacity(&sma->rb))) {
        return div_pow2_i64(sma->sum, sma->pow2_shift);
    }

    return (int32_t)(sma->sum / (int64_t)count);
}

void sma_filter_reset(void *ctx) {
    if (ctx == NULL) {
        return;
    }

    sma_filter_t *sma = (sma_filter_t *)ctx;
    rb_reset(&sma->rb);
    sma->sum = 0;
}

filter_t sma_filter_make(sma_filter_t *sma) {
    filter_t f = {NULL, NULL, NULL};
    if (sma != NULL) {
        f.update = sma_filter_update;
        f.reset = sma_filter_reset;
        f.ctx = sma;
    }
    return f;
}

/* ==========================================================================
 * Адаптивный пороговый EMA-фильтр
 * ========================================================================== */

bool adaptive_ema_init(adaptive_ema_filter_t *f,
                       uint8_t                shift,
                       int32_t                threshold,
                       uint8_t                confirm_count) {
    if ((f == NULL) || (shift < 1U) || (shift > 12U) || (threshold < 0) || (confirm_count < 1U)) {
        return false;
    }

    f->acc = 0;
    f->last_output = 0;
    f->threshold = threshold;
    f->shift = shift;
    f->confirm_count = confirm_count;
    f->outlier_cnt = 0U;
    f->initialized = false;

    return true;
}

int32_t adaptive_ema_update(void *ctx, int32_t sample) {
    if (ctx == NULL) {
        return sample;
    }

    adaptive_ema_filter_t *f = (adaptive_ema_filter_t *)ctx;

    if (!f->initialized) {
        f->acc = (int32_t)((uint32_t)sample << f->shift);
        f->last_output = sample;
        f->outlier_cnt = 0U;
        f->initialized = true;
        return sample;
    }

    uint32_t abs_diff = (sample >= f->last_output)
                            ? ((uint32_t)sample - (uint32_t)f->last_output)
                            : ((uint32_t)f->last_output - (uint32_t)sample);

    if (abs_diff > (uint32_t)f->threshold) {
        f->outlier_cnt++;
        if (f->outlier_cnt >= f->confirm_count) {
            f->acc = (int32_t)((uint32_t)sample << f->shift);
            f->last_output = sample;
            f->outlier_cnt = 0U;
        }
        return f->last_output;
    }

    f->outlier_cnt = 0U;
    f->acc = f->acc - f->last_output + sample;
    f->last_output = div_pow2_i32(f->acc, f->shift);

    return f->last_output;
}

void adaptive_ema_reset(void *ctx) {
    if (ctx == NULL) {
        return;
    }

    adaptive_ema_filter_t *f = (adaptive_ema_filter_t *)ctx;
    f->acc = 0;
    f->last_output = 0;
    f->outlier_cnt = 0U;
    f->initialized = false;
}

filter_t adaptive_ema_make(adaptive_ema_filter_t *f) {
    filter_t out = {NULL, NULL, NULL};
    if (f != NULL) {
        out.update = adaptive_ema_update;
        out.reset = adaptive_ema_reset;
        out.ctx = f;
    }
    return out;
}
