#include "core/ring_buffer.h"

void rb_init(rb_t *rb, float *storage, size_t capacity)
{
    if (rb == 0) {
        return;
    }
    rb->storage = storage;
    rb->capacity = (storage != 0) ? capacity : 0;
    rb->head = 0;
    rb->tail = 0;
    rb->count = 0;
}

void rb_clear(rb_t *rb)
{
    if (rb == 0) {
        return;
    }
    rb->head = 0;
    rb->tail = 0;
    rb->count = 0;
}

bool rb_push(rb_t *rb, float value)
{
    if (rb == 0 || rb->storage == 0 || rb->capacity == 0) {
        return false;
    }

    if (rb->count == rb->capacity) {
        /* Drop the oldest sample. */
        rb->head = (rb->head + 1) % rb->capacity;
        rb->count--;
    }

    rb->storage[rb->tail] = value;
    rb->tail = (rb->tail + 1) % rb->capacity;
    rb->count++;
    return true;
}

bool rb_pop(rb_t *rb, float *value)
{
    if (rb == 0 || rb->count == 0) {
        return false;
    }

    if (value != 0) {
        *value = rb->storage[rb->head];
    }
    rb->head = (rb->head + 1) % rb->capacity;
    rb->count--;
    return true;
}

size_t rb_count(const rb_t *rb)
{
    return (rb != 0) ? rb->count : 0;
}

size_t rb_capacity(const rb_t *rb)
{
    return (rb != 0) ? rb->capacity : 0;
}

float rb_at(const rb_t *rb, size_t index)
{
    if (rb == 0 || index >= rb->count || rb->capacity == 0) {
        return 0.0f;
    }
    return rb->storage[(rb->head + index) % rb->capacity];
}
