#include "core/ppg_pipeline.h"
#include "synthetic_ppg.h"
#include "test_framework.h"

void test_ppg_pipeline(void)
{
    ppg_pipeline_t pipeline;
    ppg_pipeline_init(&pipeline, 100.0f);

    synthetic_ppg_t generator;
    synthetic_ppg_init(&generator, 100.0f, 72.0f);

    for (int i = 0; i < 2000; i++) {
        uint32_t red = 0;
        uint32_t ir = 0;
        synthetic_ppg_next(&generator, &red, &ir);
        (void)ppg_pipeline_process(&pipeline, (float)ir);
    }

    TEST_ASSERT_NEAR(ppg_pipeline_bpm(&pipeline), 72.0f, 3.0f);
    TEST_ASSERT(ppg_pipeline_quality(&pipeline) > 0.7f);
}
