#include "core/ppg_pipeline.h"

#include <string.h>

void ppg_pipeline_init(ppg_pipeline_t *pipeline, float fs_hz)
{
    if (pipeline == 0) {
        return;
    }

    memset(pipeline, 0, sizeof(*pipeline));
    pipeline->fs_hz = (fs_hz > 0.0f) ? fs_hz : 100.0f;
    ppg_filter_init(&pipeline->filter, pipeline->fs_hz);
    hr_estimator_init(&pipeline->estimator, pipeline->fs_hz);
}

void ppg_pipeline_reset(ppg_pipeline_t *pipeline)
{
    if (pipeline == 0) {
        return;
    }
    float fs = pipeline->fs_hz;
    ppg_pipeline_init(pipeline, fs);
}

ppg_result_t ppg_pipeline_process(ppg_pipeline_t *pipeline, float raw)
{
    ppg_result_t result;
    result.sample_index = 0;
    result.filtered = 0.0f;
    result.bpm = 0.0f;
    result.quality = 0.0f;
    result.hr_updated = false;

    if (pipeline == 0) {
        return result;
    }

    result.sample_index = pipeline->sample_index++;
    result.filtered = ppg_filter_process(&pipeline->filter, raw);
    result.hr_updated = hr_estimator_process(&pipeline->estimator,
                                             result.filtered);
    result.bpm = hr_estimator_bpm(&pipeline->estimator);
    result.quality = hr_estimator_quality(&pipeline->estimator);
    return result;
}

float ppg_pipeline_bpm(const ppg_pipeline_t *pipeline)
{
    return (pipeline != 0) ? hr_estimator_bpm(&pipeline->estimator) : 0.0f;
}

float ppg_pipeline_quality(const ppg_pipeline_t *pipeline)
{
    return (pipeline != 0) ? hr_estimator_quality(&pipeline->estimator) : 0.0f;
}
