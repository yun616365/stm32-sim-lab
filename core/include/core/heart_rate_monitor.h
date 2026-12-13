#ifndef CORE_HEART_RATE_MONITOR_H
#define CORE_HEART_RATE_MONITOR_H

#include <stdbool.h>
#include <stdint.h>

/* Defaults. update() is called once per second. */
#define HR_MONITOR_HIGH_BPM          100.0f
#define HR_MONITOR_LOW_BPM            50.0f
#define HR_MONITOR_SUDDEN_DELTA_BPM   20.0f
#define HR_MONITOR_SUDDEN_WINDOW_S    10u
#define HR_MONITOR_LOW_QUALITY        0.5f
#define HR_MONITOR_SUSTAIN_S          30u
#define HR_MONITOR_CLEAR_S             3u

/* Bit flags returned by hr_monitor_update(). */
#define HR_ALERT_HIGH          (1u << 0)
#define HR_ALERT_LOW           (1u << 1)
#define HR_ALERT_SUDDEN        (1u << 2)
#define HR_ALERT_POOR_SIGNAL   (1u << 3)

typedef struct {
    /* Last 11 accepted bpm values: 10 s of history plus the current value. */
    float history[HR_MONITOR_SUDDEN_WINDOW_S + 1u];
    uint32_t history_index;
    uint32_t history_count;

    uint32_t high_seconds;        /* seconds above HR_MONITOR_HIGH_BPM */
    uint32_t high_clear_seconds;  /* consecutive normal seconds while alert */
    bool high_active;

    uint32_t low_seconds;         /* seconds below HR_MONITOR_LOW_BPM */
    uint32_t low_clear_seconds;
    bool low_active;
} hr_monitor_t;

/* Reset all counters and history. Safe to call on a zeroed struct. */
void hr_monitor_init(hr_monitor_t *monitor);

/*
 * Feed one sample per second.
 * bpm <= 0 means "no estimate yet" and is ignored except for quality.
 * Returns the currently active alert flags (possibly several at once).
 */
uint32_t hr_monitor_update(hr_monitor_t *monitor, float bpm, float quality);

#endif /* CORE_HEART_RATE_MONITOR_H */
