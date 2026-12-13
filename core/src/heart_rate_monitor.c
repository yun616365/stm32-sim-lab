#include "core/heart_rate_monitor.h"

#include <string.h>

void hr_monitor_init(hr_monitor_t *monitor)
{
    if (monitor == 0) {
        return;
    }
    memset(monitor, 0, sizeof(*monitor));
}

uint32_t hr_monitor_update(hr_monitor_t *monitor, float bpm, float quality)
{
    uint32_t flags = 0;

    if (monitor == 0) {
        return 0;
    }

    if (quality < HR_MONITOR_LOW_QUALITY) {
        flags |= HR_ALERT_POOR_SIGNAL;
    }

    /* No estimate yet: pause the rate counters, keep the quality flag. */
    if (bpm <= 0.0f) {
        return flags;
    }

    /* Ring buffer of the last 11 values (10 s of history plus current). */
    monitor->history[monitor->history_index] = bpm;
    monitor->history_index = (monitor->history_index + 1u) %
                             (HR_MONITOR_SUDDEN_WINDOW_S + 1u);
    if (monitor->history_count < HR_MONITOR_SUDDEN_WINDOW_S + 1u) {
        monitor->history_count++;
    }

    /* High-rate alert: 30 s above threshold, cleared after 3 normal seconds. */
    if (bpm > HR_MONITOR_HIGH_BPM) {
        monitor->high_seconds++;
        monitor->high_clear_seconds = 0;
        if (monitor->high_seconds >= HR_MONITOR_SUSTAIN_S) {
            monitor->high_active = true;
        }
    } else {
        monitor->high_clear_seconds++;
        if (monitor->high_clear_seconds >= HR_MONITOR_CLEAR_S) {
            monitor->high_seconds = 0;
            monitor->high_active = false;
            monitor->high_clear_seconds = 0;
        }
    }

    /* Low-rate alert: mirror of the high-rate logic. */
    if (bpm < HR_MONITOR_LOW_BPM) {
        monitor->low_seconds++;
        monitor->low_clear_seconds = 0;
        if (monitor->low_seconds >= HR_MONITOR_SUSTAIN_S) {
            monitor->low_active = true;
        }
    } else {
        monitor->low_clear_seconds++;
        if (monitor->low_clear_seconds >= HR_MONITOR_CLEAR_S) {
            monitor->low_seconds = 0;
            monitor->low_active = false;
            monitor->low_clear_seconds = 0;
        }
    }

    /* Sudden change: compare the current value with 10 updates ago. */
    if (monitor->history_count == HR_MONITOR_SUDDEN_WINDOW_S + 1u) {
        float oldest = monitor->history[monitor->history_index];
        float delta = bpm - oldest;
        if (delta < 0.0f) {
            delta = -delta;
        }
        if (delta > HR_MONITOR_SUDDEN_DELTA_BPM) {
            flags |= HR_ALERT_SUDDEN;
        }
    }

    if (monitor->high_active) {
        flags |= HR_ALERT_HIGH;
    }
    if (monitor->low_active) {
        flags |= HR_ALERT_LOW;
    }
    return flags;
}
