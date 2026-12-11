#ifndef CORE_PPG_PIPELINE_H
#define CORE_PPG_PIPELINE_H

#include <stdbool.h>
#include <stdint.h>

#include "core/hr_estimator.h"
#include "core/ppg_filter.h"

typedef struct {
    ppg_filter_t filter;
    hr_estimator_t estimator;
    float fs_hz;
    uint32_t sample_index;
} ppg_pipeline_t;

typedef struct {
    uint32_t sample_index;
    float filtered;
    float bpm;
    float quality;
    bool hr_updated;
} ppg_result_t;

void ppg_pipeline_init(ppg_pipeline_t *pipeline, float fs_hz);
void ppg_pipeline_reset(ppg_pipeline_t *pipeline);
ppg_result_t ppg_pipeline_process(ppg_pipeline_t *pipeline, float raw);
float ppg_pipeline_bpm(const ppg_pipeline_t *pipeline);
float ppg_pipeline_quality(const ppg_pipeline_t *pipeline);

#endif /* CORE_PPG_PIPELINE_H */
