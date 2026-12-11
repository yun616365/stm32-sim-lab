#ifndef CORE_PPG_FILTER_H
#define CORE_PPG_FILTER_H

#include <stdbool.h>

/*
 * PPG conditioning chain:
 *   1. slow DC tracker removes the large optical baseline
 *   2. 2nd-order high-pass at 0.5 Hz removes residual baseline wander
 *   3. 2nd-order low-pass at 4 Hz removes high-frequency noise
 *
 * The 0.5-4 Hz band covers normal heart rates (30-240 bpm).
 */
typedef struct {
    float b0, b1, b2, a1, a2;
    float x1, x2, y1, y2;
} biquad_t;

typedef struct {
    float fs_hz;
    float dc;
    float dc_alpha;
    bool dc_initialized;
    biquad_t hp;
    biquad_t lp;
    bool initialized;
} ppg_filter_t;

void ppg_filter_init(ppg_filter_t *filter, float fs_hz);
void ppg_filter_reset(ppg_filter_t *filter);
float ppg_filter_process(ppg_filter_t *filter, float raw);

#endif /* CORE_PPG_FILTER_H */
