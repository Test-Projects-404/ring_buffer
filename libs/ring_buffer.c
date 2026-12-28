#include "ring_buffer.h"

#include <string.h>

bool rb_init(ring_buffer_t *rb, void *storage, size_t elem_size,
             size_t capacity) {
  if ((rb == NULL) || (storage == NULL) || (elem_size == 0U) ||
      (capacity == 0U)) {
    return false;
  }

  rb->buffer = (uint8_t *)storage;
  rb->elem_size = elem_size;
  rb->capacity = capacity;
  rb->head = 0U;
  rb->tail = 0U;
  rb->count = 0U;

  return true;
}

void rb_reset(ring_buffer_t *rb) {
  if (rb == NULL) {
    return;
  }

  rb->head = 0U;
  rb->tail = 0U;
  rb->count = 0U;
}

bool rb_push_overwrite(ring_buffer_t *rb, const void *item, void *overwritten) {
  if ((rb == NULL) || (rb->buffer == NULL) || (item == NULL) ||
      (rb->capacity == 0U)) {
    return false;
  }

  bool did_overwrite = false;

  if (rb->count == rb->capacity) {
    if (overwritten != NULL) {
      memcpy(overwritten, rb->buffer + (rb->tail * rb->elem_size),
             rb->elem_size);
    }
    rb->tail++;
    if (rb->tail >= rb->capacity) {
      rb->tail = 0U;
    }
    did_overwrite = true;
  } else {
    rb->count++;
  }

  memcpy(rb->buffer + (rb->head * rb->elem_size), item, rb->elem_size);
  rb->head++;
  if (rb->head >= rb->capacity) {
    rb->head = 0U;
  }

  return did_overwrite;
}

bool rb_pop(ring_buffer_t *rb, void *out_item) {
  if ((rb == NULL) || (rb->buffer == NULL) || (rb->count == 0U)) {
    return false;
  }

  if (out_item != NULL) {
    memcpy(out_item, rb->buffer + (rb->tail * rb->elem_size), rb->elem_size);
  }

  rb->tail++;
  if (rb->tail >= rb->capacity) {
    rb->tail = 0U;
  }
  rb->count--;

  return true;
}

bool rb_peek_at(const ring_buffer_t *rb, size_t index, void *out_item) {
  if ((rb == NULL) || (rb->buffer == NULL) || (out_item == NULL) ||
      (index >= rb->count)) {
    return false;
  }

  size_t phys_idx = rb->tail + index;
  if (phys_idx >= rb->capacity) {
    phys_idx -= rb->capacity;
  }

  memcpy(out_item, rb->buffer + (phys_idx * rb->elem_size), rb->elem_size);
  return true;
}
