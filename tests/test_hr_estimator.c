#include "core/hr_estimator.h"
#include "test_framework.h"

#include <math.h>

#define TEST_PI 3.14159265358979323846f

static int run_sine(hr_estimator_t *est, float freq_hz, int seconds)
{
    int peaks = 0;
    int total = seconds * 100;

    for (int i = 0; i < total; i++) {
        float t = (float)i / 100.0f;
        float x = 1000.0f * sinf(2.0f * TEST_PI * freq_hz * t);
        if (hr_estimator_process(est, x)) {
            peaks++;
        }
    }
    return peaks;
}

void test_hr_estimator(void)
{
    hr_estimator_t est;
    hr_estimator_init(&est, 100.0f);

    int peaks = run_sine(&est, 1.2f, 10);
    TEST_ASSERT_NEAR(hr_estimator_bpm(&est), 72.0f, 1.5f);
    TEST_ASSERT(hr_estimator_quality(&est) > 0.8f);
    TEST_ASSERT(peaks >= 10);
    TEST_ASSERT(peaks <= 13);

    hr_estimator_reset(&est);
    run_sine(&est, 1.0f, 10);
    TEST_ASSERT_NEAR(hr_estimator_bpm(&est), 60.0f, 1.5f);
}
