#ifndef CORE_HR_ESTIMATOR_H
#define CORE_HR_ESTIMATOR_H

#include <stdbool.h>
#include <stdint.h>

#include "core/ring_buffer.h"

#define HR_RR_WINDOW 5

/*
 * Adaptive peak detector + median RR estimator.
 *
 * A local maximum is accepted when it clears an adaptive threshold derived
 * from the running signal level and noise floor, and when it respects a
 * 300 ms refractory period. Heart rate is 60 / median(RR), which is more
 * robust than a mean when a motion artefact slips through.
 */
typedef struct {
    float fs_hz;
    uint32_t sample_index;
    uint32_t last_peak_index;
    float x_prev2;
    float x_prev1;
    float signal_level;
    float noise_level;
    bool have_peak;
    float rr_storage[HR_RR_WINDOW];
    rb_t rr;
    float bpm;
    float quality;
} hr_estimator_t;

void hr_estimator_init(hr_estimator_t *est, float fs_hz);
void hr_estimator_reset(hr_estimator_t *est);
bool hr_estimator_process(hr_estimator_t *est, float filtered);
float hr_estimator_bpm(const hr_estimator_t *est);
float hr_estimator_quality(const hr_estimator_t *est);

#endif /* CORE_HR_ESTIMATOR_H */
