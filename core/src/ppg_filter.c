#include "core/ppg_filter.h"

#include <math.h>
#include <string.h>

#define PPG_PI 3.14159265358979323846f

static void biquad_init(biquad_t *q, float b0, float b1, float b2,
                        float a0, float a1, float a2)
{
    q->b0 = b0 / a0;
    q->b1 = b1 / a0;
    q->b2 = b2 / a0;
    q->a1 = a1 / a0;
    q->a2 = a2 / a0;
    q->x1 = 0.0f;
    q->x2 = 0.0f;
    q->y1 = 0.0f;
    q->y2 = 0.0f;
}

static float biquad_process(biquad_t *q, float x)
{
    float y = q->b0 * x + q->b1 * q->x1 + q->b2 * q->x2
            - q->a1 * q->y1 - q->a2 * q->y2;

    q->x2 = q->x1;
    q->x1 = x;
    q->y2 = q->y1;
    q->y1 = y;
    return y;
}

void ppg_filter_init(ppg_filter_t *filter, float fs_hz)
{
    if (filter == 0) {
        return;
    }

    memset(filter, 0, sizeof(*filter));
    filter->fs_hz = (fs_hz > 0.0f) ? fs_hz : 100.0f;

    /* RBJ audio-EQ-cookbook biquads, Q = 1/sqrt(2) (Butterworth). */
    const float q = 0.70710678f;
    const float hp_hz = 0.5f;
    const float lp_hz = 4.0f;

    float w0 = 2.0f * PPG_PI * hp_hz / filter->fs_hz;
    float cosw = cosf(w0);
    float sinw = sinf(w0);
    float alpha = sinw / (2.0f * q);
    biquad_init(&filter->hp,
                (1.0f + cosw) / 2.0f,
                -(1.0f + cosw),
                (1.0f + cosw) / 2.0f,
                1.0f + alpha,
                -2.0f * cosw,
                1.0f - alpha);

    w0 = 2.0f * PPG_PI * lp_hz / filter->fs_hz;
    cosw = cosf(w0);
    sinw = sinf(w0);
    alpha = sinw / (2.0f * q);
    biquad_init(&filter->lp,
                (1.0f - cosw) / 2.0f,
                1.0f - cosw,
                (1.0f - cosw) / 2.0f,
                1.0f + alpha,
                -2.0f * cosw,
                1.0f - alpha);

    filter->dc_alpha = 1.0f - expf(-2.0f * PPG_PI * 0.2f / filter->fs_hz);
    filter->dc_initialized = false;
    filter->initialized = true;
}

void ppg_filter_reset(ppg_filter_t *filter)
{
    if (filter == 0) {
        return;
    }
    float fs = filter->fs_hz;
    ppg_filter_init(filter, fs);
}

float ppg_filter_process(ppg_filter_t *filter, float raw)
{
    if (filter == 0 || !filter->initialized) {
        return raw;
    }

    /* Initialise the baseline to the first sample to avoid a start-up step. */
    if (!filter->dc_initialized) {
        filter->dc = raw;
        filter->dc_initialized = true;
    }

    filter->dc += filter->dc_alpha * (raw - filter->dc);

    float x = raw - filter->dc;
    x = biquad_process(&filter->hp, x);
    x = biquad_process(&filter->lp, x);
    return x;
}
