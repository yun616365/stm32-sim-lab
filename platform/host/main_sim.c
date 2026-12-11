#include <stddef.h>
#include <stdio.h>

#include "core/max30102.h"
#include "core/ppg_pipeline.h"
#include "hal_host.h"

#define SIM_DURATION_MS 20000u
#define SIM_STEP_MS 10u

int main(void)
{
    hal_host_ctx_t ctx;
    hal_host_init(&ctx, 72.0f);

    max30102_t sensor;
    if (max30102_init(&sensor, hal_host_get(&ctx),
                      VIRTUAL_MAX30102_ADDRESS) != 0) {
        fprintf(stderr, "MAX30102 init failed\n");
        return 1;
    }

    ppg_pipeline_t pipeline;
    ppg_pipeline_init(&pipeline, 100.0f);

    printf("t_ms,raw_red,raw_ir,filtered,bpm,quality\n");

    unsigned rows = 0;
    for (uint32_t t = SIM_STEP_MS; t <= SIM_DURATION_MS; t += SIM_STEP_MS) {
        hal_host_advance(&ctx, SIM_STEP_MS);

        max30102_sample_t samples[8];
        size_t n = 0;
        if (max30102_read_fifo(&sensor, samples, 8, &n) != 0) {
            fprintf(stderr, "FIFO read failed at t=%u ms\n", (unsigned)t);
            return 1;
        }

        for (size_t i = 0; i < n; i++) {
            ppg_result_t result =
                ppg_pipeline_process(&pipeline, (float)samples[i].ir);

            /* One CSV row per 100 ms keeps the file readable. */
            if ((result.sample_index % 10u) == 9u) {
                printf("%u,%u,%u,%.2f,%.1f,%.2f\n",
                       (unsigned)t,
                       (unsigned)samples[i].red,
                       (unsigned)samples[i].ir,
                       (double)result.filtered,
                       (double)result.bpm,
                       (double)result.quality);
                rows++;
            }
        }
    }

    fprintf(stderr,
            "simulated %u ms | %u rows | final bpm=%.1f | quality=%.2f\n",
            (unsigned)SIM_DURATION_MS, rows,
            (double)ppg_pipeline_bpm(&pipeline),
            (double)ppg_pipeline_quality(&pipeline));
    return 0;
}
