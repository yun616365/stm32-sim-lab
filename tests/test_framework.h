#ifndef TEST_FRAMEWORK_H
#define TEST_FRAMEWORK_H

#include <math.h>
#include <stdio.h>

extern int g_test_failures;
extern int g_test_checks;

#define TEST_ASSERT(condition) do { \
    g_test_checks++; \
    if (!(condition)) { \
        g_test_failures++; \
        fprintf(stderr, "    FAIL %s:%d: %s\n", \
                __FILE__, __LINE__, #condition); \
    } \
} while (0)

#define TEST_ASSERT_NEAR(actual, expected, tolerance) do { \
    g_test_checks++; \
    double _actual = (double)(actual); \
    double _expected = (double)(expected); \
    if (fabs(_actual - _expected) > (double)(tolerance)) { \
        g_test_failures++; \
        fprintf(stderr, \
                "    FAIL %s:%d: expected %.3f +/- %.3f, got %.3f\n", \
                __FILE__, __LINE__, _expected, (double)(tolerance), \
                _actual); \
    } \
} while (0)

#define RUN_TEST(fn) do { \
    int _before = g_test_failures; \
    printf("[ RUN      ] %s\n", #fn); \
    fn(); \
    if (g_test_failures == _before) { \
        printf("[       OK ] %s\n", #fn); \
    } else { \
        printf("[  FAILED  ] %s\n", #fn); \
    } \
} while (0)

#endif /* TEST_FRAMEWORK_H */
