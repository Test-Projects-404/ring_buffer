#ifndef FILTERS_H
#define FILTERS_H

#include "ring_buffer.h"
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* ==========================================================================
 * Универсальный интерфейс фильтра (callback + контекст)
 * ========================================================================== */

typedef int32_t (*filter_update_fn_t)(void *ctx, int32_t sample);
typedef void    (*filter_reset_fn_t)(void *ctx);

typedef struct {
    filter_update_fn_t update;
    filter_reset_fn_t  reset;
    void              *ctx;
} filter_t;

/**
 * @brief Пропустить сэмпл через фильтр. Если filter == NULL или update == NULL,
 *        возвращает исходный сэмпл без изменений.
 */
static inline int32_t filter_apply(const filter_t *filter, int32_t sample) {
    if ((filter != NULL) && (filter->update != NULL)) {
        return filter->update(filter->ctx, sample);
    }
    return sample;
}

/**
 * @brief Сбросить внутреннее состояние фильтра.
 */
static inline void filter_reset(const filter_t *filter) {
    if ((filter != NULL) && (filter->reset != NULL)) {
        filter->reset(filter->ctx);
    }
}

/* ==========================================================================
 * Фильтр 1: Скользящее среднее (SMA) поверх кольцевого буфера
 *           - Обновление за O(1)
 *           - Постепенное усреднение по мере заполнения окна
 *           - Быстрый сдвиг при полном окне размером 2^k (оптимизация Cortex-M0)
 *           - Поддержка статических буферов uint16_t, int16_t, int32_t
 * ========================================================================== */

typedef enum {
    SMA_TYPE_U16 = 0,
    SMA_TYPE_I16,
    SMA_TYPE_I32
} sma_sample_type_t;

typedef struct {
    ring_buffer_t     rb;
    sma_sample_type_t type;
    int64_t           sum;
    uint8_t           pow2_shift; /* > 0, если capacity — степень двойки (2^pow2_shift) */
    bool              is_pow2;
} sma_filter_t;

/**
 * @brief Инициализация фильтра скользящего среднего.
 *
 * @param sma         Контекст фильтра.
 * @param storage     Статический массив элементов (uint16_t[], int16_t[] или int32_t[]).
 * @param window_size Размер окна в элементах (рекомендуется степень двойки: 4, 8, 16, 32...).
 * @param type        Тип элементов в массиве storage.
 * @return true при успешной инициализации.
 */
bool sma_filter_init(sma_filter_t *sma, void *storage, size_t window_size, sma_sample_type_t type);

int32_t sma_filter_update(void *ctx, int32_t sample);
void    sma_filter_reset(void *ctx);

/**
 * @brief Создать дескриптор filter_t, привязанный к экземпляру sma_filter_t.
 */
filter_t sma_filter_make(sma_filter_t *sma);

/* ==========================================================================
 * Фильтр 2: Адаптивный пороговый EMA-фильтр (для АЦП)
 *           - Сглаживает шум в пределах амплитуды <= threshold
 *           - При превышении threshold на confirm_count отсчётов подряд
 *             мгновенно сбрасывается на новое значение, не замыливая скачок
 *           - Не требует буфера, работает на целочисленных сдвигах (Cortex-M0)
 * ========================================================================== */

typedef struct {
    int32_t acc;           /* Масштабированный аккумулятор (val << shift) */
    int32_t last_output;   /* Последнее выходное значение */
    int32_t threshold;     /* Порог амплитуды скачка */
    uint8_t shift;         /* Степень сглаживания: 1->1/2, 2->1/4, 3->1/8, 4->1/16 */
    uint8_t confirm_count; /* Кол-во подряд выбросов для сброса (>= 1) */
    uint8_t outlier_cnt;   /* Текущий счётчик подряд идущих выбросов */
    bool    initialized;
} adaptive_ema_filter_t;

/**
 * @brief Инициализация адаптивного порогового EMA-фильтра.
 *
 * @param f             Контекст фильтра.
 * @param shift         Коэффициент сглаживания (1..12). Чем больше, тем сильнее сглаживание.
 * @param threshold     Порог отклонения (>= 0), выше которого срабатывает детектор скачка.
 * @param confirm_count Число подряд идущих отсчётов за порогом для сброса (1 — мгновенный сброс).
 * @return true при успешной инициализации.
 */
bool adaptive_ema_init(adaptive_ema_filter_t *f,
                       uint8_t                shift,
                       int32_t                threshold,
                       uint8_t                confirm_count);

int32_t adaptive_ema_update(void *ctx, int32_t sample);
void    adaptive_ema_reset(void *ctx);

/**
 * @brief Создать дескриптор filter_t, привязанный к экземпляру adaptive_ema_filter_t.
 */
filter_t adaptive_ema_make(adaptive_ema_filter_t *f);

#ifdef __cplusplus
}
#endif

#endif /* FILTERS_H */
