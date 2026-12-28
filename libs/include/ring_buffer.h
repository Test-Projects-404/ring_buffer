#ifndef RING_BUFFER_H
#define RING_BUFFER_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief Универсальный статический кольцевой буфер (без динамического выделения
 * памяти). Подходит для хранения элементов произвольного фиксированного размера
 *        (uint16_t, int16_t, int32_t, структур и т.д.).
 */
typedef struct {
  uint8_t *buffer;  /* Указатель на статический буфер памяти пользователя */
  size_t elem_size; /* Размер одного элемента в байтах */
  size_t capacity;  /* Максимальное количество элементов */
  size_t head;      /* Индекс записи следующего элемента */
  size_t tail;      /* Индекс чтения самого старого элемента */
  size_t count;     /* Текущее количество элементов в буфере */
} ring_buffer_t;

/**
 * @brief Инициализация кольцевого буфера.
 *
 * @param rb        Указатель на структуру кольцевого буфера.
 * @param storage   Указатель на предварительно выделенный массив размером >=
 * capacity * elem_size.
 * @param elem_size Размер одного элемента в байтах (> 0).
 * @param capacity  Вместимость буфера в элементах (> 0).
 * @return true при успешной инициализации, false при некорректных аргументах.
 */
bool rb_init(ring_buffer_t *rb, void *storage, size_t elem_size,
             size_t capacity);

/**
 * @brief Сброс буфера (очистка без обнуления памяти).
 */
void rb_reset(ring_buffer_t *rb);

/**
 * @brief Добавление элемента с перезаписью самого старого при заполнении.
 *
 * @param rb          Указатель на кольцевой буфер.
 * @param item        Указатель на добавляемый элемент.
 * @param overwritten Если не NULL и буфер был полон, сюда копируется
 * вытесненный элемент.
 * @return true, если произошла перезапись (вытеснение старого элемента);
 *         false, если элемент добавлен в свободное место (или ошибка
 * аргументов).
 */
bool rb_push_overwrite(ring_buffer_t *rb, const void *item, void *overwritten);

/**
 * @brief Извлечение самого старого элемента (FIFO).
 *
 * @param rb       Указатель на кольцевой буфер.
 * @param out_item Указатель, куда будет скопирован элемент (может быть NULL для
 * пропуска).
 * @return true, если элемент извлечён; false, если буфер пуст.
 */
bool rb_pop(ring_buffer_t *rb, void *out_item);

/**
 * @brief Чтение элемента по логическому индексу (0 — самый старый, count - 1 —
 * самый новый).
 */
bool rb_peek_at(const ring_buffer_t *rb, size_t index, void *out_item);

static inline size_t rb_count(const ring_buffer_t *rb) {
  return (rb != NULL) ? rb->count : 0U;
}

static inline size_t rb_capacity(const ring_buffer_t *rb) {
  return (rb != NULL) ? rb->capacity : 0U;
}

static inline bool rb_is_empty(const ring_buffer_t *rb) {
  return (rb == NULL) || (rb->count == 0U);
}

static inline bool rb_is_full(const ring_buffer_t *rb) {
  return (rb != NULL) && (rb->count == rb->capacity);
}

#ifdef __cplusplus
}
#endif

#endif /* RING_BUFFER_H */