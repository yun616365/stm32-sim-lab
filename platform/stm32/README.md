# STM32 后端模板

`hal_stm32_template.c` 演示如何用 STM32 HAL 实现 `hal_t`。

## 接入步骤

1. 把 `core/` 和 `hal/` 复制进 STM32 工程；
2. 把 `hal_stm32_template.c` 加入工程，按实际 `hi2c`、GPIO 端口和引脚修改；
3. 在 `main.c` 中初始化：

```c
hal_t hal;
hal_stm32_init(&hal);

max30102_t sensor;
if (max30102_init(&sensor, &hal, 0x57) != 0) {
    Error_Handler();
}

ppg_pipeline_t pipeline;
ppg_pipeline_init(&pipeline, 100.0f);
```

4. 在 10 ms 定时器回调或 RTOS 任务中：

```c
max30102_sample_t samples[8];
size_t n = 0;
if (max30102_read_fifo(&sensor, samples, 8, &n) == 0) {
    for (size_t i = 0; i < n; i++) {
        ppg_result_t result = ppg_pipeline_process(&pipeline,
                                                   (float)samples[i].ir);
        /* 更新 OLED 或通过串口输出 result.bpm / result.quality */
    }
}
```

5. 只编译 `core/src/*.c` 和本文件，**不要**加入 `platform/host/`。

## 注意

- `hi2c1`、`GPIOC`、`GPIO_PIN_13` 需要替换成你的 CubeMX 配置。
- `HAL_I2C_Mem_Write` 的最后一个参数是超时毫秒数，按总线情况调整。
- 如果使用 FreeRTOS，把 `HAL_Delay` 换成 `osDelay`，并确保 I2C 访问是线程安全的。
