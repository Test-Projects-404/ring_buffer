#ifndef SENSOR_HUB_H
#define SENSOR_HUB_H

#include "filters.h"
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief Модуль пакетной обработки каналов датчиков.
 *
 * Не использует динамическую память: массив дескрипторов filter_t
 * предоставляется пользователем. Для каналов без фильтрации соответствующий
 * элемент может иметь update == NULL (или очищен через sensor_hub_detach_filter).
 */
typedef struct {
    filter_t *filters;
    size_t    channel_count;
} sensor_hub_t;

/**
 * @brief Инициализация хаба датчиков.
 *
 * @param hub           Контекст хаба.
 * @param filters       Массив дескрипторов фильтров размером >= channel_count.
 *                      Если init_clear == true, массив предварительно обнуляется (все каналы без фильтра).
 * @param channel_count Количество каналов (> 0).
 * @param init_clear    true — обнулить все слоты фильтров при инициализации;
 *                      false — сохранить уже заполненные пользователем дескрипторы.
 * @return true при успешной инициализации.
 */
bool sensor_hub_init(sensor_hub_t *hub,
                     filter_t     *filters,
                     size_t        channel_count,
                     bool          init_clear);

/**
 * @brief Привязать фильтр к указанному каналу.
 *        Передача filter == NULL отключает фильтрацию на канале (pass-through).
 */
bool sensor_hub_set_filter(sensor_hub_t *hub, size_t channel, const filter_t *filter);

/**
 * @brief Отвязать фильтр от канала (включить pass-through).
 */
bool sensor_hub_clear_filter(sensor_hub_t *hub, size_t channel);

/**
 * @brief Сбросить внутреннее состояние фильтра одного канала.
 */
void sensor_hub_reset_channel(sensor_hub_t *hub, size_t channel);

/**
 * @brief Сбросить внутреннее состояние фильтров всех каналов.
 */
void sensor_hub_reset_all(sensor_hub_t *hub);

/**
 * @brief Обработать один канал и вернуть отфильтрованное значение.
 */
int32_t sensor_hub_process_channel(const sensor_hub_t *hub, size_t channel, int32_t raw);

/**
 * @brief Пакетная обработка массива каналов типа uint16_t (например, data_t.ch).
 *        Допускается in-place (raw == filtered).
 */
bool sensor_hub_process_u16(const sensor_hub_t *hub,
                            const uint16_t     *raw,
                            uint16_t           *filtered);

/**
 * @brief Пакетная обработка массива каналов типа int16_t (например, температуры < 0).
 *        Допускается in-place (raw == filtered).
 */
bool sensor_hub_process_i16(const sensor_hub_t *hub,
                            const int16_t      *raw,
                            int16_t            *filtered);

/**
 * @brief Пакетная обработка массива каналов типа int32_t.
 *        Допускается in-place (raw == filtered).
 */
bool sensor_hub_process_i32(const sensor_hub_t *hub,
                            const int32_t      *raw,
                            int32_t            *filtered);

#ifdef __cplusplus
}
#endif

#endif /* SENSOR_HUB_H */
