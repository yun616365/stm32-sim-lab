# 架构与设计说明

## 1. 目标

这个项目要回答一个问题：

> 能不能不接开发板，就在电脑上运行、测试并演示一套 STM32 传感器固件？

答案是把固件拆成三层：**可移植核心**、**硬件抽象接口**、**平台后端**。
核心只做业务与算法，后端负责和真实或虚拟硬件打交道。

非目标：

- 不追求完整的 MAX30102 寄存器兼容（只覆盖本项目用到的部分）；
- 不模拟电气时序和总线错误；
- 不做医疗级血氧标定。

## 2. 分层

```text
┌─────────────────────────────────────────────┐
│ platform/host/main_sim.c    仿真入口         │
├─────────────────────────────────────────────┤
│ core/  max30102 → ppg_pipeline               │
│        ring_buffer / ppg_filter / hr_estimator│
├─────────────────────────────────────────────┤
│ hal/hal.h   5 个函数指针                     │
├──────────────────────┬──────────────────────┤
│ platform/host        │ platform/stm32       │
│ 虚拟 MAX30102 + 合成  │ HAL_I2C / HAL_GPIO    │
└──────────────────────┴──────────────────────┘
```

依赖方向永远指向 `hal_t`，核心不知道后端是谁。

## 3. 数据流

1. `main_sim` 每 10 ms 推进一次虚拟时间；
2. 虚拟 MAX30102 按 100 Hz 生成红/红外 18 位采样，写入 32 级 FIFO；
3. `max30102_read_fifo()` 读指针寄存器，取出 6 字节字并解析；
4. `ppg_pipeline_process()` 做 DC 去除、0.5–4 Hz 带通、峰值检测；
5. 每 100 ms 输出一行 CSV：原始值、滤波值、心率、质量。

## 4. 关键设计决策

### 4.1 用函数指针做 HAL，而不是宏

`hal_t` 有 5 个成员：

```c
typedef struct hal_s {
    int (*i2c_read)(void *ctx, uint8_t dev_addr, uint8_t reg,
                    uint8_t *data, uint16_t len);
    int (*i2c_write)(void *ctx, uint8_t dev_addr, uint8_t reg,
                     const uint8_t *data, uint16_t len);
    void (*gpio_write)(void *ctx, uint8_t pin, bool level);
    uint32_t (*tick_ms)(void *ctx);
    void (*delay_ms)(void *ctx, uint32_t ms);
    void *ctx;
} hal_t;
```

优点：

- 测试时可以注入"永远返回固定值"的假后端；
- 上板时只替换初始化代码，核心源码不变；
- 没有全局单例，多个实例可以并存。

代价是多一层间接调用。对 100 Hz 的 PPG 来说，这点开销可以忽略。

### 4.2 寄存器级虚拟传感器

虚拟 MAX30102 不是"直接返回一个数组"，而是模拟真实驱动的交互方式：

- `0x04` 写指针、`0x05` 溢出标志、`0x06` 读指针；
- `0x07` 每次读 6 字节，返回一个 FIFO 字并推进读指针；
- FIFO 最多保留 31 个样本，留一个空位避免 `wr - rd` 回绕后与"空"混淆；
- 溢出时丢弃最旧样本并置位 `OVF`。

这样，`max30102.c` 里没有任何 `#ifdef SIMULATION`，同一份驱动在 PC 和板子上都能编译。

### 4.3 固定 100 Hz 与 10 ms 步进

MAX30102 配置为 100 Hz、4 样本平均。仿真器也以 10 ms 为最小步进：

- 时间推进是确定性的，测试可重复；
- 20 秒数据在电脑上不到一秒跑完；
- 上板时把 `main_sim` 的循环换成定时器回调即可。

### 4.4 滤波链

```
raw → 慢速 DC 跟踪（0.2 Hz）→ 2 阶高通 0.5 Hz → 2 阶低通 4 Hz → filtered
```

- DC 跟踪在第一个样本初始化，避免启动阶跃；
- 双二阶采用 RBJ Audio EQ Cookbook 公式，Q = 0.707；
- 0.5–4 Hz 覆盖 30–240 bpm，同时压掉呼吸基线和高频噪声；
- 系数在初始化时按采样率计算，换 50 Hz/200 Hz 只需改 `fs_hz`。

### 4.5 峰值检测与心率

- **局部极大值**：`x[n-1] > x[n-2]` 且 `x[n-1] >= x[n]`；
- **自适应阈值**：`noise + 0.3 × (signal - noise)`，并设 `0.3 × signal` 下限；
- **不应期**：300 ms，对应最高 200 bpm；
- **中值 RR**：最近 5 个 RR 取中值，抑制单个伪峰；
- **质量**：`1 - 5 × CV(RR)`，裁剪到 0–1；少于 3 个 RR 时为 0。

选择中值而不是均值，是因为运动伪影通常只污染一两个心搏；中值对孤立异常更稳。

### 4.6 无动态内存

`rb_t` 的存储由调用方提供：

```c
float storage[5];
rb_t rr;
rb_init(&rr, storage, 5);
```

整个核心没有 `malloc/free`，适合放在 MCU 的静态存储区，也方便做最坏情况内存分析。

## 5. 测试策略

| 层级 | 方法 |
|---|---|
| 基础容器 | 环形缓冲的回绕、覆盖、弹出 |
| 滤波器 | 直流输入收敛、通带 RMS、阻带衰减 |
| 心率器 | 已知频率正弦的 BPM 误差与峰值数 |
| 端到端 | 合成 PPG → pipeline → BPM |
| 驱动 | 虚拟 I2C 上的 ID、FIFO 数量、溢出标志 |

测试不依赖真实时间、随机种子固定，因此可以在 CI 中稳定重复。

## 6. 移植到 STM32

```c
static int stm32_i2c_read(void *ctx, uint8_t addr, uint8_t reg,
                          uint8_t *data, uint16_t len)
{
    (void)ctx;
    return (HAL_I2C_Mem_Read(&hi2c1, (uint16_t)(addr << 1), reg,
                             I2C_MEMADD_SIZE_8BIT, data, len,
                             100) == HAL_OK) ? 0 : -1;
}
```

其余步骤：

1. 实现 `i2c_write`、`gpio_write`、`tick_ms`、`delay_ms`；
2. 初始化 `hal_t` 和 `max30102_t`；
3. 在 10 ms 定时器中断或 RTOS 任务里读取 FIFO 并调用 `ppg_pipeline_process()`；
4. 只把 `core/src/*.c` 加入工程；
5. 用串口输出 CSV，和 PC 仿真结果对比。

`platform/stm32/hal_stm32_template.c` 是骨架，按实际 `hi2c` 和引脚修改。

## 7. 已知限制

- 虚拟传感器只实现本项目用到的寄存器；
- 没有模拟 I2C 时序、时钟拉伸和总线错误；
- 合成信号不含真实运动伪影的完整统计特性；
- 血氧尚未实现，Roadmap 中计划在真实数据回放后再做。

这些限制不影响"验证固件数据链路和算法"的目标，但面试时应主动说明。
