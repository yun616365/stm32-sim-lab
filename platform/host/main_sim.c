#include <stdbool.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "core/heart_rate_monitor.h"
#include "core/max30102.h"
#include "core/ppg_pipeline.h"
#include "hal_host.h"

#define SIM_DURATION_MS 20000u
#define SIM_STEP_MS 10u
#define SIM_DEFAULT_BPM 72.0f

/* 命令行参数的合法范围 */
#define SIM_BPM_MIN 30.0f
#define SIM_BPM_MAX 220.0f
#define SIM_DURATION_MIN_S 1u
#define SIM_DURATION_MAX_S 3600u
#define SIM_RATE_MIN 50.0f
#define SIM_RATE_MAX 1000.0f
#define SIM_REPLAY_DEFAULT_HZ 250.0f

/* 参数出错时打印用法。prog 就是 argv[0]，程序名。 */
static void print_usage(const char *prog)
{
    fprintf(stderr,
            "usage: %s [--bpm 30-220] [--duration 1-3600]\n"
            "       %s --replay FILE [--rate 50-1000]\n"
            "       %s --replay-hr FILE\n"
            "  --bpm        heart rate to synthesise (default %.0f)\n"
            "  --duration   simulated length in seconds (default %u)\n"
            "  --replay     replay a t_ms,ppg CSV instead of synthesising\n"
            "  --rate       replay sampling rate in Hz (default %.0f)\n"
            "  --replay-hr  replay a t_ms,bpm[,quality] CSV through the alert monitor\n",
            prog, prog, prog, (double)SIM_DEFAULT_BPM,
            (unsigned)(SIM_DURATION_MS / 1000u),
            (double)SIM_REPLAY_DEFAULT_HZ);
}

/* 把参数后面的字符串转成指定范围的浮点数。成功返回 0，失败返回 -1。 */
static int parse_float(const char *text, float min, float max, float *out)
{
    char *end = NULL;
    double value = strtod(text, &end);

    /* end 没停在字符串末尾，说明后面还有垃圾字符，例如 "90abc" */
    if (end == text || *end != '\0') {
        return -1;
    }
    if (value < (double)min || value > (double)max) {
        return -1;
    }
    *out = (float)value;
    return 0;
}

/* 把 --bpm 后面的字符串转成心率。成功返回 0，失败返回 -1。 */
static int parse_bpm(const char *text, float *out)
{
    return parse_float(text, SIM_BPM_MIN, SIM_BPM_MAX, out);
}

/* 把 --rate 后面的字符串转成采样率。成功返回 0，失败返回 -1。 */
static int parse_rate(const char *text, float *out)
{
    return parse_float(text, SIM_RATE_MIN, SIM_RATE_MAX, out);
}

/* 把 --duration 后面的字符串转成秒，再乘 1000 变成毫秒。 */
static int parse_duration_ms(const char *text, uint32_t *out_ms)
{
    char *end = NULL;
    long seconds = strtol(text, &end, 10);

    if (end == text || *end != '\0') {
        return -1;
    }
    if (seconds < (long)SIM_DURATION_MIN_S ||
        seconds > (long)SIM_DURATION_MAX_S) {
        return -1;
    }
    *out_ms = (uint32_t)seconds * 1000u;
    return 0;
}

/*
 * 比较这一秒和上一秒的报警快照，只在报警进入或恢复的那一秒打印。
 * prev_alerts 由调用方保存，函数负责写回当前快照。
 */
static void report_alert_changes(uint32_t alerts, uint32_t *prev_alerts)
{
    if (prev_alerts == NULL) {
        return;
    }

    /* 异或的结果：某一位为 1 表示这一秒该报警翻转了。 */
    uint32_t changed = alerts ^ *prev_alerts;

    if ((changed & HR_ALERT_HIGH) != 0u) {
        if ((alerts & HR_ALERT_HIGH) != 0u) {
            fprintf(stderr,
                    "alert: heart rate high, rest and measure again\n");
        } else {
            fprintf(stderr, "recovered: heart rate high\n");
        }
    }

    if ((changed & HR_ALERT_LOW) != 0u) {
        if ((alerts & HR_ALERT_LOW) != 0u) {
            fprintf(stderr, "alert: heart rate low, measure again\n");
        } else {
            fprintf(stderr, "recovered: heart rate low\n");
        }
    }

    if ((changed & HR_ALERT_SUDDEN) != 0u) {
        if ((alerts & HR_ALERT_SUDDEN) != 0u) {
            fprintf(stderr, "alert: heart rate changed abruptly\n");
        } else {
            fprintf(stderr, "recovered: heart rate changed abruptly\n");
        }
    }

    if ((changed & HR_ALERT_POOR_SIGNAL) != 0u) {
        if ((alerts & HR_ALERT_POOR_SIGNAL) != 0u) {
            fprintf(stderr, "alert: poor signal, adjust the sensor\n");
        } else {
            fprintf(stderr, "recovered: signal quality\n");
        }
    }

    *prev_alerts = alerts;
}

/* 默认模式：用虚拟 MAX30102 生成合成波形。 */
static int run_synthetic(float bpm, uint32_t duration_ms)
{
    hal_host_ctx_t ctx;
    hal_host_init(&ctx, bpm);

    max30102_t sensor;
    if (max30102_init(&sensor, hal_host_get(&ctx),
                      VIRTUAL_MAX30102_ADDRESS) != 0) {
        fprintf(stderr, "MAX30102 init failed\n");
        return 1;
    }

    ppg_pipeline_t pipeline;
    ppg_pipeline_init(&pipeline, 100.0f);

    hr_monitor_t monitor;
    hr_monitor_init(&monitor);
    uint32_t prev_alerts = 0u;
    bool estimator_ready = false;

    printf("t_ms,raw_red,raw_ir,filtered,bpm,quality\n");

    unsigned rows = 0;
    for (uint32_t t = SIM_STEP_MS; t <= duration_ms; t += SIM_STEP_MS) {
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

        /*
         * 报警检查固定每秒一次，与监视器的约定一致。
         * 估计器预热期间 quality 恒为 0，那不是“信号差”，先不喂监视器。
         */
        if ((t % 1000u) == 0u) {
            float quality = ppg_pipeline_quality(&pipeline);

            if (quality > 0.0f) {
                estimator_ready = true;
            }
            if (estimator_ready) {
                uint32_t alerts = hr_monitor_update(&monitor,
                                                    ppg_pipeline_bpm(&pipeline),
                                                    quality);
                report_alert_changes(alerts, &prev_alerts);
            }
        }
    }

    fprintf(stderr,
            "simulated %u ms | %u rows | final bpm=%.1f | quality=%.2f\n",
            (unsigned)duration_ms, rows,
            (double)ppg_pipeline_bpm(&pipeline),
            (double)ppg_pipeline_quality(&pipeline));
    return 0;
}

/* 回放模式：逐行读 t_ms,ppg CSV，按给定采样率喂给同一条管线。 */
static int run_replay(const char *path, float fs_hz)
{
    FILE *file = fopen(path, "r");
    if (file == NULL) {
        fprintf(stderr, "cannot open replay file: %s\n", path);
        return 1;
    }

    ppg_pipeline_t pipeline;
    ppg_pipeline_init(&pipeline, fs_hz);

    hr_monitor_t monitor;
    hr_monitor_init(&monitor);
    uint32_t prev_alerts = 0u;
    uint32_t next_update_ms = 1000u;
    bool estimator_ready = false;

    /* 每 1 秒输出一行估计结果，文件不至于太长。 */
    uint32_t print_step = (uint32_t)(fs_hz + 0.5f);
    if (print_step == 0u) {
        print_step = 1u;
    }

    printf("t_ms,bpm,quality\n");

    char line[256];
    unsigned long samples = 0;
    double last_t_ms = 0.0;

    while (fgets(line, sizeof(line), file) != NULL) {
        double t_ms = 0.0;
        double ppg = 0.0;

        /* 表头或空行解析失败，直接跳过。 */
        if (sscanf(line, "%lf,%lf", &t_ms, &ppg) != 2) {
            continue;
        }

        ppg_result_t result = ppg_pipeline_process(&pipeline, (float)ppg);
        last_t_ms = t_ms;
        samples++;

        if (result.sample_index > 0u &&
            (result.sample_index % print_step) == 0u) {
            printf("%.0f,%.1f,%.2f\n",
                   t_ms,
                   (double)result.bpm,
                   (double)result.quality);
        }

        /* 每走过 1 秒回放时间，报警检查一次；预热期同样跳过。 */
        if ((uint32_t)t_ms >= next_update_ms) {
            float quality = ppg_pipeline_quality(&pipeline);

            if (quality > 0.0f) {
                estimator_ready = true;
            }
            if (estimator_ready) {
                uint32_t alerts = hr_monitor_update(&monitor,
                                                    ppg_pipeline_bpm(&pipeline),
                                                    quality);
                report_alert_changes(alerts, &prev_alerts);
            }
            next_update_ms += 1000u;
        }
    }

    fclose(file);

    if (samples == 0ul) {
        fprintf(stderr, "replay file has no samples: %s\n", path);
        return 1;
    }

    fprintf(stderr,
            "replayed %lu samples | %.1f s | final bpm=%.1f | quality=%.2f\n",
            samples, last_t_ms / 1000.0,
            (double)ppg_pipeline_bpm(&pipeline),
            (double)ppg_pipeline_quality(&pipeline));
    return 0;
}

/* 心率数值回放：CSV 每行 t_ms,bpm[,quality]，直接喂给报警状态机。 */
static int run_replay_hr(const char *path)
{
    FILE *file = fopen(path, "r");
    if (file == NULL) {
        fprintf(stderr, "cannot open heart-rate file: %s\n", path);
        return 1;
    }

    hr_monitor_t monitor;
    hr_monitor_init(&monitor);
    uint32_t prev_alerts = 0u;
    uint32_t next_update_ms = 1000u;

    char line[256];
    unsigned long samples = 0;
    double last_t_ms = 0.0;
    double last_bpm = 0.0;

    while (fgets(line, sizeof(line), file) != NULL) {
        double t_ms = 0.0;
        double bpm = 0.0;
        double quality = 1.0;

        /* 两列 t_ms,bpm；可选的第三列是 quality，缺省按 1.0 算。 */
        if (sscanf(line, "%lf,%lf,%lf", &t_ms, &bpm, &quality) < 2) {
            continue;
        }

        last_t_ms = t_ms;
        last_bpm = bpm;
        samples++;

        /* 每走过 1 秒数据时间，喂监视器一次。 */
        if ((uint32_t)t_ms >= next_update_ms) {
            uint32_t alerts = hr_monitor_update(&monitor, (float)bpm,
                                                (float)quality);
            report_alert_changes(alerts, &prev_alerts);
            next_update_ms += 1000u;
        }
    }

    fclose(file);

    if (samples == 0ul) {
        fprintf(stderr, "heart-rate file has no samples: %s\n", path);
        return 1;
    }

    fprintf(stderr,
            "replayed %lu heart-rate samples | %.1f s | final bpm=%.1f\n",
            samples, last_t_ms / 1000.0, last_bpm);
    return 0;
}

int main(int argc, char **argv)
{
    /* 先填默认值；命令行出现 --bpm / --duration 就覆盖掉 */
    float bpm = SIM_DEFAULT_BPM;
    uint32_t duration_ms = SIM_DURATION_MS;
    const char *replay_path = NULL;
    const char *hr_path = NULL;
    float replay_rate = SIM_REPLAY_DEFAULT_HZ;
    int rate_given = 0;

    /* 从 argv[1] 开始遍历，跳过 argv[0]（程序名） */
    for (int i = 1; i < argc; i++) {
        if (strcmp(argv[i], "--bpm") == 0) {
            /* i + 1 >= argc 表示 --bpm 后面没有值 */
            if (i + 1 >= argc || parse_bpm(argv[i + 1], &bpm) != 0) {
                fprintf(stderr, "invalid or missing value for %s\n",
                        argv[i]);
                print_usage(argv[0]);
                return 1;
            }
            i++; /* 值已经用掉，跳过它 */
        } else if (strcmp(argv[i], "--duration") == 0) {
            if (i + 1 >= argc ||
                parse_duration_ms(argv[i + 1], &duration_ms) != 0) {
                fprintf(stderr, "invalid or missing value for %s\n",
                        argv[i]);
                print_usage(argv[0]);
                return 1;
            }
            i++;
        } else if (strcmp(argv[i], "--replay") == 0) {
            if (i + 1 >= argc) {
                fprintf(stderr, "missing value for %s\n", argv[i]);
                print_usage(argv[0]);
                return 1;
            }
            replay_path = argv[i + 1];
            i++;
        } else if (strcmp(argv[i], "--replay-hr") == 0) {
            if (i + 1 >= argc) {
                fprintf(stderr, "missing value for %s\n", argv[i]);
                print_usage(argv[0]);
                return 1;
            }
            hr_path = argv[i + 1];
            i++;
        } else if (strcmp(argv[i], "--rate") == 0) {
            if (i + 1 >= argc || parse_rate(argv[i + 1], &replay_rate) != 0) {
                fprintf(stderr, "invalid or missing value for %s\n",
                        argv[i]);
                print_usage(argv[0]);
                return 1;
            }
            rate_given = 1;
            i++;
        } else {
            fprintf(stderr, "unknown option: %s\n", argv[i]);
            print_usage(argv[0]);
            return 1;
        }
    }

    if (replay_path != NULL && hr_path != NULL) {
        fprintf(stderr, "--replay and --replay-hr are mutually exclusive\n");
        print_usage(argv[0]);
        return 1;
    }

    if (replay_path == NULL && rate_given) {
        fprintf(stderr, "--rate requires --replay\n");
        print_usage(argv[0]);
        return 1;
    }

    if (replay_path != NULL) {
        return run_replay(replay_path, replay_rate);
    }
    if (hr_path != NULL) {
        return run_replay_hr(hr_path);
    }
    return run_synthetic(bpm, duration_ms);
}
