#include "core/ppg_filter.h"
#include "test_framework.h"

#include <math.h>

#define TEST_PI 3.14159265358979323846f

static float run_sine(ppg_filter_t *filter, float freq_hz, int total_samples,
                      int measure_from)
{
    float sum_sq = 0.0f;
    int count = 0;

    for (int i = 0; i < total_samples; i++) {
        float t = (float)i / 100.0f;
        float x = 1000.0f * sinf(2.0f * TEST_PI * freq_hz * t);
        float y = ppg_filter_process(filter, x);
        if (i >= measure_from) {
            sum_sq += y * y;
            count++;
        }
    }

    return (count > 0) ? sqrtf(sum_sq / (float)count) : 0.0f;
}

void test_ppg_filter(void)
{
    ppg_filter_t filter;
    ppg_filter_init(&filter, 100.0f);

    /* A constant input must settle to zero after the DC tracker. */
    for (int i = 0; i < 600; i++) {
        float y = ppg_filter_process(&filter, 1000.0f);
        if (i > 500) {
            TEST_ASSERT(fabsf(y) < 0.5f);
        }
    }

    /* A 1.2 Hz (72 bpm) component must pass the 0.5-4 Hz band. */
    ppg_filter_reset(&filter);
    float rms = run_sine(&filter, 1.2f, 1000, 600);
    TEST_ASSERT(rms > 200.0f);
    TEST_ASSERT(rms < 1500.0f);

    /* A 20 Hz component must be strongly attenuated. */
    ppg_filter_reset(&filter);
    rms = run_sine(&filter, 20.0f, 1000, 600);
    TEST_ASSERT(rms < 100.0f);
}
