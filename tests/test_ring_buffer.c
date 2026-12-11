#include "core/ring_buffer.h"
#include "test_framework.h"

void test_ring_buffer(void)
{
    float storage[4];
    rb_t rb;
    rb_init(&rb, storage, 4);

    TEST_ASSERT(rb_count(&rb) == 0);
    TEST_ASSERT(rb_capacity(&rb) == 4);

    for (int i = 0; i < 4; i++) {
        TEST_ASSERT(rb_push(&rb, (float)i));
    }
    TEST_ASSERT(rb_count(&rb) == 4);
    TEST_ASSERT_NEAR(rb_at(&rb, 0), 0.0f, 0.0001f);
    TEST_ASSERT_NEAR(rb_at(&rb, 3), 3.0f, 0.0001f);

    /* Full buffer: the oldest element is replaced. */
    TEST_ASSERT(rb_push(&rb, 4.0f));
    TEST_ASSERT(rb_count(&rb) == 4);
    TEST_ASSERT_NEAR(rb_at(&rb, 0), 1.0f, 0.0001f);
    TEST_ASSERT_NEAR(rb_at(&rb, 3), 4.0f, 0.0001f);

    float value = 0.0f;
    TEST_ASSERT(rb_pop(&rb, &value));
    TEST_ASSERT_NEAR(value, 1.0f, 0.0001f);
    TEST_ASSERT(rb_count(&rb) == 3);

    rb_clear(&rb);
    TEST_ASSERT(rb_count(&rb) == 0);
    TEST_ASSERT(!rb_pop(&rb, &value));
}
