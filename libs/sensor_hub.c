#include "sensor_hub.h"

#include <limits.h>

static inline uint16_t clamp_to_u16(int32_t val) {
    if (val < 0) {
        return 0U;
    }
    if (val > (int32_t)UINT16_MAX) {
        return UINT16_MAX;
    }
    return (uint16_t)val;
}

static inline int16_t clamp_to_i16(int32_t val) {
    if (val < (int32_t)INT16_MIN) {
        return INT16_MIN;
    }
    if (val > (int32_t)INT16_MAX) {
        return INT16_MAX;
    }
    return (int16_t)val;
}

bool sensor_hub_init(sensor_hub_t *hub,
                     filter_t     *filters,
                     size_t        channel_count,
                     bool          init_clear) {
    if ((hub == NULL) || (filters == NULL) || (channel_count == 0U)) {
        return false;
    }

    hub->filters = filters;
    hub->channel_count = channel_count;

    if (init_clear) {
        for (size_t i = 0U; i < channel_count; i++) {
            hub->filters[i].update = NULL;
            hub->filters[i].reset = NULL;
            hub->filters[i].ctx = NULL;
        }
    }

    return true;
}

bool sensor_hub_set_filter(sensor_hub_t *hub, size_t channel, const filter_t *filter) {
    if ((hub == NULL) || (hub->filters == NULL) || (channel >= hub->channel_count)) {
        return false;
    }

    if (filter == NULL) {
        hub->filters[channel].update = NULL;
        hub->filters[channel].reset = NULL;
        hub->filters[channel].ctx = NULL;
    } else {
        hub->filters[channel] = *filter;
    }

    return true;
}

bool sensor_hub_clear_filter(sensor_hub_t *hub, size_t channel) {
    return sensor_hub_set_filter(hub, channel, NULL);
}

void sensor_hub_reset_channel(sensor_hub_t *hub, size_t channel) {
    if ((hub == NULL) || (hub->filters == NULL) || (channel >= hub->channel_count)) {
        return;
    }

    filter_reset(&hub->filters[channel]);
}

void sensor_hub_reset_all(sensor_hub_t *hub) {
    if ((hub == NULL) || (hub->filters == NULL)) {
        return;
    }

    for (size_t i = 0U; i < hub->channel_count; i++) {
        filter_reset(&hub->filters[i]);
    }
}

int32_t sensor_hub_process_channel(const sensor_hub_t *hub, size_t channel, int32_t raw) {
    if ((hub == NULL) || (hub->filters == NULL) || (channel >= hub->channel_count)) {
        return raw;
    }

    return filter_apply(&hub->filters[channel], raw);
}

bool sensor_hub_process_u16(const sensor_hub_t *hub,
                            const uint16_t     *raw,
                            uint16_t           *filtered) {
    if ((hub == NULL) || (hub->filters == NULL) || (raw == NULL) || (filtered == NULL)) {
        return false;
    }

    for (size_t i = 0U; i < hub->channel_count; i++) {
        int32_t out = filter_apply(&hub->filters[i], (int32_t)raw[i]);
        filtered[i] = clamp_to_u16(out);
    }

    return true;
}

bool sensor_hub_process_i16(const sensor_hub_t *hub,
                            const int16_t      *raw,
                            int16_t            *filtered) {
    if ((hub == NULL) || (hub->filters == NULL) || (raw == NULL) || (filtered == NULL)) {
        return false;
    }

    for (size_t i = 0U; i < hub->channel_count; i++) {
        int32_t out = filter_apply(&hub->filters[i], (int32_t)raw[i]);
        filtered[i] = clamp_to_i16(out);
    }

    return true;
}

bool sensor_hub_process_i32(const sensor_hub_t *hub,
                            const int32_t      *raw,
                            int32_t            *filtered) {
    if ((hub == NULL) || (hub->filters == NULL) || (raw == NULL) || (filtered == NULL)) {
        return false;
    }

    for (size_t i = 0U; i < hub->channel_count; i++) {
        filtered[i] = filter_apply(&hub->filters[i], raw[i]);
    }

    return true;
}
