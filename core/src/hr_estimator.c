#include "core/hr_estimator.h"

#include <math.h>
#include <string.h>

static float median_rr(const rb_t *rb)
{
    float tmp[HR_RR_WINDOW];
    size_t n = rb_count(rb);

    if (n == 0) {
        return 0.0f;
    }
    if (n > HR_RR_WINDOW) {
        n = HR_RR_WINDOW;
    }

    for (size_t i = 0; i < n; i++) {
        tmp[i] = rb_at(rb, i);
    }

    /* Insertion sort: the window is at most five elements. */
    for (size_t i = 1; i < n; i++) {
        float value = tmp[i];
        size_t j = i;
        while (j > 0 && tmp[j - 1] > value) {
            tmp[j] = tmp[j - 1];
            j--;
        }
        tmp[j] = value;
    }

    if ((n & 1u) != 0u) {
        return tmp[n / 2];
    }
    return 0.5f * (tmp[n / 2 - 1] + tmp[n / 2]);
}

static void update_quality(hr_estimator_t *est)
{
    size_t n = rb_count(&est->rr);

    if (n < 3) {
        est->quality = 0.0f;
        return;
    }

    float sum = 0.0f;
    for (size_t i = 0; i < n; i++) {
        sum += rb_at(&est->rr, i);
    }
    float mean = sum / (float)n;

    float variance = 0.0f;
    for (size_t i = 0; i < n; i++) {
        float d = rb_at(&est->rr, i) - mean;
        variance += d * d;
    }
    variance /= (float)n;

    float cv = (mean > 0.0f) ? (sqrtf(variance) / mean) : 1.0f;
    float q = 1.0f - 5.0f * cv;

    if (q < 0.0f) {
        q = 0.0f;
    }
    if (q > 1.0f) {
        q = 1.0f;
    }
    est->quality = q;
}

void hr_estimator_init(hr_estimator_t *est, float fs_hz)
{
    if (est == 0) {
        return;
    }

    memset(est, 0, sizeof(*est));
    est->fs_hz = (fs_hz > 0.0f) ? fs_hz : 100.0f;
    rb_init(&est->rr, est->rr_storage, HR_RR_WINDOW);
}

void hr_estimator_reset(hr_estimator_t *est)
{
    if (est == 0) {
        return;
    }
    float fs = est->fs_hz;
    memset(est, 0, sizeof(*est));
    est->fs_hz = (fs > 0.0f) ? fs : 100.0f;
    rb_init(&est->rr, est->rr_storage, HR_RR_WINDOW);
}

bool hr_estimator_process(hr_estimator_t *est, float filtered)
{
    if (est == 0) {
        return false;
    }

    uint32_t index = est->sample_index;
    bool peak = false;

    /* Running mean of |x| as a noise floor. */
    est->noise_level += 0.005f * (fabsf(filtered) - est->noise_level);

    if (index >= 1u) {
        float candidate = est->x_prev1;
        bool local_max = (est->x_prev1 > est->x_prev2) &&
                         (est->x_prev1 >= filtered);

        float threshold = 0.0f;
        if (est->signal_level > 0.0f) {
            threshold = est->noise_level +
                        0.30f * (est->signal_level - est->noise_level);
            float floor = 0.30f * est->signal_level;
            if (threshold < floor) {
                threshold = floor;
            }
        }

        bool refractory_ok = !est->have_peak ||
            ((index - est->last_peak_index) >=
             (uint32_t)(0.30f * est->fs_hz));

        if (local_max && candidate > threshold && refractory_ok) {
            uint32_t peak_index = index - 1u;

            if (est->have_peak) {
                float rr = (float)(peak_index - est->last_peak_index) /
                           est->fs_hz;
                if (rr >= 0.30f && rr <= 2.0f) {
                    (void)rb_push(&est->rr, rr);
                    float median = median_rr(&est->rr);
                    if (median > 0.0f) {
                        est->bpm = 60.0f / median;
                    }
                    update_quality(est);
                }
            }

            est->last_peak_index = peak_index;
            est->have_peak = true;
            if (est->signal_level > 0.0f) {
                est->signal_level = 0.75f * est->signal_level +
                                    0.25f * candidate;
            } else {
                est->signal_level = candidate;
            }
            peak = true;
        }
    }

    est->x_prev2 = est->x_prev1;
    est->x_prev1 = filtered;
    est->sample_index++;
    return peak;
}

float hr_estimator_bpm(const hr_estimator_t *est)
{
    return (est != 0) ? est->bpm : 0.0f;
}

float hr_estimator_quality(const hr_estimator_t *est)
{
    return (est != 0) ? est->quality : 0.0f;
}
