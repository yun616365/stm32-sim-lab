#ifndef HOST_SYNTHETIC_PPG_H
#define HOST_SYNTHETIC_PPG_H

#include <stdint.h>

/*
 * Deterministic synthetic PPG generator used by the virtual MAX30102.
 * Output is 18-bit raw counts (0..262143), matching the real FIFO format.
 */
typedef struct {
    float fs_hz;
    float t_s;
    float phase;
    float base_bpm;
    float motion_start_s;
    float motion_duration_s;
    float motion_amplitude;
    uint32_t rng_state;
} synthetic_ppg_t;

void synthetic_ppg_init(synthetic_ppg_t *gen, float fs_hz, float base_bpm);
void synthetic_ppg_set_motion(synthetic_ppg_t *gen, float start_s,
                              float duration_s, float amplitude);
void synthetic_ppg_next(synthetic_ppg_t *gen, uint32_t *red, uint32_t *ir);

#endif /* HOST_SYNTHETIC_PPG_H */
