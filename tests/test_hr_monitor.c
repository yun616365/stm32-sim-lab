#include "core/heart_rate_monitor.h"
#include "test_framework.h"

/*
 * Feed the same bpm for `seconds` consecutive seconds.
 * Returns the alert flags produced by the last update.
 */
static uint32_t feed(hr_monitor_t *monitor, float bpm, float quality,
                     int seconds)
{
    uint32_t flags = 0;

    for (int i = 0; i < seconds; i++) {
        flags = hr_monitor_update(monitor, bpm, quality);
    }
    return flags;
}

void test_hr_monitor(void)
{
    hr_monitor_t monitor;

    /* Example: 29 s of high bpm must not alert; the 30th second must. */
    hr_monitor_init(&monitor);
    uint32_t flags = feed(&monitor, 105.0f, 1.0f, 29);
    TEST_ASSERT((flags & HR_ALERT_HIGH) == 0u);

    flags = hr_monitor_update(&monitor, 105.0f, 1.0f);
    TEST_ASSERT((flags & HR_ALERT_HIGH) != 0u);

    /* Two normal seconds do not clear the high alert. */
    flags = feed(&monitor, 98.0f, 1.0f, 2);
    TEST_ASSERT((flags & HR_ALERT_HIGH) != 0u);

    /* A third normal second clears it. */
    flags = hr_monitor_update(&monitor, 98.0f, 1.0f);
    TEST_ASSERT((flags & HR_ALERT_HIGH) == 0u);

    /* Low heart rate also needs 30 s. */
    hr_monitor_init(&monitor);
    flags = feed(&monitor, 45.0f, 1.0f, 29);
    TEST_ASSERT((flags & HR_ALERT_LOW) == 0u);

    flags = hr_monitor_update(&monitor, 45.0f, 1.0f);
    TEST_ASSERT((flags & HR_ALERT_LOW) != 0u);

    /* Sudden change: 70 bpm for 10 s, then 95 bpm. */
    hr_monitor_init(&monitor);
    feed(&monitor, 70.0f, 1.0f, 10);
    flags = hr_monitor_update(&monitor, 95.0f, 1.0f);
    TEST_ASSERT((flags & HR_ALERT_SUDDEN) != 0u);

    /* Quality below 0.5 sets the poor-signal alert immediately. */
    hr_monitor_init(&monitor);
    flags = hr_monitor_update(&monitor, 70.0f, 0.4f);
    TEST_ASSERT((flags & HR_ALERT_POOR_SIGNAL) != 0u);

    /* bpm <= 0 must not trigger the low alert. */
    hr_monitor_init(&monitor);
    flags = feed(&monitor, 0.0f, 1.0f, 40);
    TEST_ASSERT(flags == 0u);
}
