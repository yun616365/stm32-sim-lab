#include <stdio.h>

#include "test_framework.h"

int g_test_failures = 0;
int g_test_checks = 0;

void test_ring_buffer(void);
void test_ppg_filter(void);
void test_hr_estimator(void);
void test_ppg_pipeline(void);
void test_max30102(void);
void test_hr_monitor(void);

int main(void)
{
    RUN_TEST(test_ring_buffer);
    RUN_TEST(test_ppg_filter);
    RUN_TEST(test_hr_estimator);
    RUN_TEST(test_ppg_pipeline);
    RUN_TEST(test_max30102);
    RUN_TEST(test_hr_monitor);

    printf("\n%d checks, %d failure(s)\n", g_test_checks, g_test_failures);
    return (g_test_failures == 0) ? 0 : 1;
}
