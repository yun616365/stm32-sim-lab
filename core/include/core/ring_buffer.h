#ifndef CORE_RING_BUFFER_H
#define CORE_RING_BUFFER_H

#include <stdbool.h>
#include <stddef.h>

/*
 * Fixed-capacity float ring buffer. No dynamic allocation: the caller
 * supplies the backing storage, so it can live in .bss on an MCU.
 *
 * When full, pushing overwrites the oldest element.
 */
typedef struct {
    float *storage;
    size_t capacity;
    size_t head; /* index of the oldest element */
    size_t tail; /* index of the next write */
    size_t count;
} rb_t;

void rb_init(rb_t *rb, float *storage, size_t capacity);
void rb_clear(rb_t *rb);
bool rb_push(rb_t *rb, float value);
bool rb_pop(rb_t *rb, float *value);
size_t rb_count(const rb_t *rb);
size_t rb_capacity(const rb_t *rb);
float rb_at(const rb_t *rb, size_t index); /* 0 = oldest */

#endif /* CORE_RING_BUFFER_H */
