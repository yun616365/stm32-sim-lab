#include "synthetic_ppg.h"

#include <math.h>
#include <string.h>

#define SYNTH_PI 3.14159265358979323846f

static uint32_t xorshift32(uint32_t *state)
{
    uint32_t x = *state;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    *state = x;
    return x;
}

static float uniform_noise(uint32_t *state, float amplitude)
{
    float u = (float)(xorshift32(state) & 0xFFFFu) / 65535.0f;
    return (u - 0.5f) * 2.0f * amplitude;
}

void synthetic_ppg_init(synthetic_ppg_t *gen, float fs_hz, float base_bpm)
{
    if (gen == 0) {
        return;
    }

    memset(gen, 0, sizeof(*gen));
    gen->fs_hz = (fs_hz > 0.0f) ? fs_hz : 100.0f;
    gen->base_bpm = (base_bpm > 0.0f) ? base_bpm : 72.0f;
    gen->rng_state = 0x12345678u;
}

void synthetic_ppg_set_motion(synthetic_ppg_t *gen, float start_s,
                              float duration_s, float amplitude)
{
    if (gen == 0) {
        return;
    }
    gen->motion_start_s = start_s;
    gen->motion_duration_s = duration_s;
    gen->motion_amplitude = amplitude;
}

void synthetic_ppg_next(synthetic_ppg_t *gen, uint32_t *red, uint32_t *ir)
{
    if (gen == 0) {
        return;
    }

    float hr_bpm = gen->base_bpm + 1.5f * sinf(2.0f * SYNTH_PI * 0.05f *
                                               gen->t_s);
    gen->phase += 2.0f * SYNTH_PI * hr_bpm / 60.0f / gen->fs_hz;
    if (gen->phase > 2.0f * SYNTH_PI) {
        gen->phase -= 2.0f * SYNTH_PI;
    }

    /* A smooth pulsatile shape with a sharper systolic peak. */
    float pulse = 0.5f - 0.5f * cosf(gen->phase);
    pulse *= pulse;

    /* Respiration sits below the 0.5 Hz high-pass and is mostly removed. */
    float respiration = 40.0f * sinf(2.0f * SYNTH_PI * 0.25f * gen->t_s);

    float motion = 0.0f;
    if (gen->motion_amplitude > 0.0f &&
        gen->t_s >= gen->motion_start_s &&
        gen->t_s < (gen->motion_start_s + gen->motion_duration_s)) {
        motion = gen->motion_amplitude *
                 sinf(2.0f * SYNTH_PI * 1.7f * gen->t_s);
    }

    float ir_value = 100000.0f + 2500.0f * pulse + respiration + motion +
                     uniform_noise(&gen->rng_state, 30.0f);
    float red_value = 80000.0f + 1800.0f * pulse + 0.8f * respiration +
                      0.8f * motion +
                      uniform_noise(&gen->rng_state, 25.0f);

    gen->t_s += 1.0f / gen->fs_hz;

    if (ir != 0) {
        *ir = (uint32_t)fmaxf(0.0f, fminf(262143.0f, ir_value));
    }
    if (red != 0) {
        *red = (uint32_t)fmaxf(0.0f, fminf(262143.0f, red_value));
    }
}
