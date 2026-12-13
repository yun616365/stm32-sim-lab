# 心率仿真、回放与预警平台（STM32 Sim Lab）

**无需开发板，在电脑上仿真心跳、回放真实 PPG 数据，并对心率异常给出预警。**

![C11](https://img.shields.io/badge/C-11-blue.svg)
![tests](https://img.shields.io/badge/tests-145%20passed-brightgreen.svg)
![platform](https://img.shields.io/badge/platform-Windows%20%7C%20Linux%20%7C%20macOS-lightgrey.svg)
![license](https://img.shields.io/badge/license-MIT-green.svg)

> A hardware-free simulation and testing framework for STM32 firmware.
> The portable C core talks to a `hal_t` interface; a PC backend implements
> that interface with a register-level virtual MAX30102 and a synthetic PPG
> generator. The same firmware logic runs on a laptop, in CI, or on the board.

---

## 为什么做这个项目

**一句话：** 不用开发板，在电脑上模拟或回放心跳数据。PPG 就是智能手表用绿光/红光照射皮肤、
测血液随心跳变化的亮度来算心率的技术；ECG（心电图）在这里当参考答案，用来验证心率估计准不准。

嵌入式项目通常只能在开发板上验证
这个项目把"硬件相关"和"业务逻辑"分开：

- **`core/`** 只依赖 C11 标准库，包含 MAX30102 驱动、PPG 滤波、心率估计。
- **`hal/`** 定义 5 个函数指针：I2C 读写、GPIO、毫秒计时、延时。
- **`platform/host/`** 用虚拟 MAX30102（带 32 级 FIFO 和指针寄存器）在 PC 上跑完整数据链路。
- **`platform/stm32/`** 用 STM32 HAL 实现同一个接口，核心代码零修改即可上板。

没有硬件，也能复现"传感器采样 → FIFO 读取 → 滤波 → 峰值检测 → 心率输出"的全过程。

![demo](docs/demo.gif)

*20 秒仿真动画：原始 PPG、0.5–4 Hz 带通输出、心率与信号质量随时间收敛。
静态版本见 [docs/demo.png](docs/demo.png)。*

*终端演示（34 秒）：构建、145 项测试、偏高/偏低报警、真实数据回放与对比图生成，
见 [docs/demo_terminal.mp4](docs/demo_terminal.mp4)。*

## 架构

```mermaid
flowchart LR
    APP[main_sim] --> DRV[MAX30102 driver]
    DRV --> HAL[hal_t 接口]
    HAL --> HOST[host 后端]
    HOST --> VIRT[虚拟 MAX30102<br/>32 级 FIFO]
    VIRT --> GEN[合成 PPG 信号]
    DRV --> PIPE[PPG pipeline]
    PIPE --> FILT[DC 去除 + 0.5-4 Hz 带通]
    FILT --> HR[自适应峰值检测<br/>中值 RR + 质量评估]
    HAL -. 上板时替换 .-> STM[STM32 HAL 后端]
```

核心代码不包含任何厂商头文件。更换后端，就能在 PC 与 MCU 之间切换。

## 快速开始

### Windows（Git Bash + MSYS2/MinGW gcc）

```bash
./build.sh
./build/sim > data/demo_ppg.csv

python -m pip install -r tools/requirements.txt
python tools/plot_ppg.py data/demo_ppg.csv --output docs/demo.png
python tools/make_demo_gif.py data/demo_ppg.csv --output docs/demo.gif
```

### 桌面演示窗口（Windows，可选）

不想敲命令时，双击项目根目录的 **`demo_gui.bat`**：

- **① 一键自检**：跑合成 72 bpm + 真实 001_1，显示 PASS/FAIL；
- **② 报警演示**：播放 `examples/hr_demo.csv`，依次出现信号差、突变、偏高、偏低；
- **③ 真实 PPG 回放**：回放 001 号记录；
- **④ 导入心率 CSV**：选一个 `t_ms,bpm[,quality]` 文件，直接看报警；
- **⑤ 导入 PPG 波形**：选 `t_ms,ppg` 文件并填采样率，走完整的滤波和心率估计；
- 下拉框选任意记录 → **生成对比图并打开**。

窗口用 Python 自带的 Tkinter，不需要额外安装；命令行启动方式是 `python tools/demo_gui.py`。

### Linux / macOS / 任意带 CMake 的环境

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j
ctest --test-dir build --output-on-failure

./build/sim > data/demo_ppg.csv
python3 tools/plot_ppg.py data/demo_ppg.csv --output docs/demo.png
python3 tools/make_demo_gif.py data/demo_ppg.csv --output docs/demo.gif
```

仿真器把 CSV 写到标准输出，把摘要写到标准错误：

```text
simulated 20000 ms | 200 rows | final bpm=70.6 | quality=0.95
```

> 合成信号的心率在 72 bpm 附近缓慢波动，因此最终值会略有差异，这是预期行为。

## 命令行参数

```text
usage: ./build/sim [--bpm 30-220] [--duration 1-3600]
       ./build/sim --replay FILE [--rate 50-1000]
       ./build/sim --replay-hr FILE
  --bpm       heart rate to synthesise (default 72)
  --duration  simulated length in seconds (default 20)
```

```bash
# 90 bpm 跑 10 秒，CSV 写入 data/test.csv
./build/sim --bpm 90 --duration 10 > data/test.csv
```

- `--bpm`：合成心率，范围 30–220，默认 72；
- `--duration`：仿真时长（秒），范围 1–3600，默认 20；
- `--replay` / `--rate`：回放 PPG 波形，见[回放真实数据](#回放真实数据)；
- `--replay-hr`：直接回放心率数值 CSV，见[导入手表导出的心率数值](#导入手表导出的心率数值)；
- 缺值、非法值或超出范围时，打印用法并以退出码 1 结束。

## 心率报警

`core/heart_rate_monitor.c` 是一个每秒调用一次的状态机：输入当前 bpm 和 quality，
输出位图形式的报警标志。仿真和回放模式都会在运行时调用它，
**报警提示只写标准错误，CSV 内容一行不变**。

| 报警 | 触发条件 | 解除 |
|---|---|---|
| 偏高 | bpm > 100 持续 30 秒 | 连续 3 秒恢复正常 |
| 偏低 | bpm < 50 持续 30 秒 | 连续 3 秒恢复正常 |
| 突变 | 与 10 秒前相差超过 20 bpm | 下一秒差值回到范围内 |
| 信号差 | quality < 0.5（瞬时） | quality 回到 0.5 以上 |

`bpm <= 0` 表示估计器还没结果，不参与偏高/偏低计数；估计器预热期
（quality 恒为 0）也先不喂监视器，避免启动瞬间误报。

```bash
./build/sim --bpm 120 --duration 40   # 约 30 秒后：alert: heart rate high ...
./build/sim --bpm 45  --duration 40   # 约 37 秒后：alert: heart rate low ...
./build/sim --duration 20             # 无报警
```

回放 `001_1_ppg.csv` 时会看到 4 次 `alert: poor signal` / `recovered: signal quality`。
这不是误报：该记录在 4–10 秒、14–18 秒、168–172 秒的 quality 实测为
0.27–0.497，另有 178 秒的一次 0.4979 紧贴阈值。高/低/突变三类心率报警全程未触发。

### 导入手表导出的心率数值

如果手里只有心率数值（每秒一个 bpm），不需要 PPG 波形，可以直接喂给报警状态机：

```csv
t_ms,bpm
0,72
1000,74
2000,73
```

```bash
./build/sim --replay-hr watch_hr.csv
```

- 时间列是从 0 开始的毫秒数，最好每秒一行；
- 可选第三列 `quality`（0–1，默认 1.0），低于 0.5 会触发信号差提醒；
- 报警提示同样只写标准错误，例如 `alert: heart rate high, rest and measure again`。

这条路径适合演示“真实心率 + 预警”：手表 App 能导出 bpm 的地方，整理成两列 CSV 就能跑。

仓库里的 `examples/hr_demo.csv` 是一段 150 秒的演示数据，故意包含一次信号差、
两次突变、一次偏高和一次偏低，直接看完整报警流程：

```bash
./build/sim --replay-hr examples/hr_demo.csv
```

## 回放真实数据

`--replay` 用同一套 `core/` 管线处理真实 PPG 波形，不再依赖合成信号。

验证数据来自 Mendeley Data 的公开数据集：148 名健康受试者，250 Hz，手指接触式红光 + 红外双波长 PPG，同步 1 导联 ECG，许可证 **CC BY 4.0**。

> Li, S. "A dataset of simultaneous collected ECG and PPG signals."
> Mendeley Data, v1, 2026. DOI: [10.17632/pz2zzr8vhm.1](https://doi.org/10.17632/pz2zzr8vhm.1)

数据不进入仓库，下载解压到 `data/mendeley/` 后：

```bash
# 1. 把一条记录转成 t_ms,ppg 两列
python tools/prep_dataset.py "Raw_data/001_1.csv" data/001_1_ppg.csv

# 2. 回放，每秒输出一次估计心率
./build/sim --replay data/001_1_ppg.csv --rate 250 > data/001_1_est.csv

# 3. 用同一段记录的 ECG 计算参考心率，输出 MAE
python tools/eval_replay.py "Raw_data/001_1.csv" data/001_1_est.csv
```

参考心率由项目自研的 R 波检测器（`tools/reference_hr.py`）从同步 ECG 计算，与 PPG 完全独立：5–15 Hz 带通 → 微分平方 → 150 ms 滑动平均 → 百分位阈值 + 300 ms 不应期。它已与 `wfdb` 的 XQRS 交叉验证：20 条静息记录中 19 条一致（±5 bpm）；唯一不一致的 005 号经核对是 XQRS 受低振幅 ECG 影响，自研结果与 PPG 频谱一致。ECG 与 PPG 频谱相差超过 10 bpm 的记录仍会被自动排除。

### 基准结果

前 20 名受试者的静息记录，10 秒评估窗口，跳过前 20 秒收敛期：

| 项目 | 结果 |
|---|---|
| 参与评估 | 20 / 20 条 |
| 单条记录 MAE | 0.90–4.80 bpm |
| 平均 MAE | **2.53 bpm**（327 个窗口） |
| ECG 参考 | 自研检测器；与 XQRS 19/20 一致 |

复现整张表：

```bash
python tools/benchmark.py \
    --dataset "data/mendeley/A dataset of simultaneous collected ECG and PPG signals" \
    --subjects 1-20
```

`--state 2` / `--state 3` 可评估轻运动和中等运动后的记录。运动后误差明显变大，且个别记录的 ECG 参考质量不稳定，静息结果才是目前的主结论。

### 估计 vs 参考心率

![001 号受试者估计与参考心率对比](docs/hr_compare.png)

*001 号受试者静息记录：蓝色为 PPG 每秒估计（1 Hz），红色为 ECG 逐拍参考心率，
浅红阴影是 `quality < 0.5` 的时段，灰色虚线之后才计入 MAE（跳过前 20 秒预热）。
该记录 10 秒窗口 MAE = 2.05 bpm。*

复现这张图：

```bash
./build/sim --replay data/mendeley/001_1_ppg.csv --rate 250 > data/mendeley/001_1_est.csv
python tools/plot_hr_compare.py \
    "data/mendeley/A dataset of simultaneous collected ECG and PPG signals/Raw_data/001_1.csv" \
    data/mendeley/001_1_est.csv --output docs/hr_compare.png
```

数据集处理和 R 波检测依赖外部 Python 包：

```bash
python -m pip install -r tools/requirements.txt
```

## 测试

### 一条命令自检

改完代码想快速确认没坏，不用记一串命令：

```bash
python tools/quick_test.py                     # 合成 72 bpm + 真实 001_1，最后打印 PASS/FAIL
python tools/quick_test.py --list              # 看本地数据集有哪些记录可选（444 条）
python tools/quick_test.py --record 002_1      # 换一条记录
python tools/quick_test.py --record 002_1 --plot   # 顺带生成 docs/hr_compare_002_1.png
```

输出示例：

```text
[1/2] synthetic 72 bpm -> 73.2 bpm (error 1.2)  PASS
[2/2] real 001_1 -> MAE 2.05 bpm (10 s windows, skip 20 s), 4 alert(s)  PASS

RESULT: PASS
```

面试演示的完整步骤见 [docs/interview_demo.md](docs/interview_demo.md)。

```text
[ RUN      ] test_ring_buffer
[       OK ] test_ring_buffer
[ RUN      ] test_ppg_filter
[       OK ] test_ppg_filter
[ RUN      ] test_hr_estimator
[       OK ] test_hr_estimator
[ RUN      ] test_ppg_pipeline
[       OK ] test_ppg_pipeline
[ RUN      ] test_max30102
[       OK ] test_max30102
[ RUN      ] test_hr_monitor
[       OK ] test_hr_monitor

145 checks, 0 failure(s)
```

6 组测试覆盖：

| 测试 | 验证内容 |
|---|---|
| `test_ring_buffer` | 环形缓冲回绕、满覆盖、弹出、清空 |
| `test_ppg_filter` | 直流收敛、1.2 Hz 通带、20 Hz 阻带 |
| `test_hr_estimator` | 72/60 bpm 估计误差、峰值数量、信号质量 |
| `test_ppg_pipeline` | 合成 PPG 端到端心率估计 |
| `test_max30102` | 部件 ID、100 ms 读 10 个样本、FIFO 溢出标志 |
| `test_hr_monitor` | 30 秒持续、3 秒恢复、10 秒窗突变、瞬时低质量、bpm=0 不触发 |

也可以直接用 CMake 只跑测试：

```bash
ctest --test-dir build -C Release --output-on-failure
```

## 目录结构

```text
.
├─ core/                 # 可移植 C 核心（无厂商头文件）
│  ├─ include/core/
│  │  ├─ max30102.h
│  │  ├─ ppg_filter.h
│  │  ├─ hr_estimator.h
│  │  ├─ ppg_pipeline.h
│  │  ├─ heart_rate_monitor.h
│  │  └─ ring_buffer.h
│  └─ src/
├─ hal/include/hal/hal.h # 5 个函数指针的硬件抽象
├─ platform/
│  ├─ host/              # PC 后端：虚拟传感器 + 合成信号 + 仿真入口
│  └─ stm32/             # STM32 HAL 移植模板
├─ tests/                # 6 组单元测试，145 项断言
├─ tools/                # CSV → PNG/GIF，数据集转换、回放评估与对比图
├─ docs/architecture.md  # 设计说明与移植指南
└─ .github/workflows/    # Linux + Windows CI
```

## 设计要点

- **依赖注入**：驱动只持有 `const hal_t *`，测试和仿真可以注入任意后端。
- **寄存器级虚拟传感器**：虚拟 MAX30102 实现指针寄存器、6 字节 FIFO 字和溢出计数，驱动代码无需为仿真写分支。
- **固定 100 Hz 采样**：仿真以 10 ms 步进推进时间，10 秒仿真在毫秒内跑完。
- **可解释的信号链**：慢速 DC 跟踪 + RBJ 双二阶带通，参数集中在 `ppg_filter_init()`。
- **鲁棒的心率估计**：自适应阈值、300 ms 不应期、5 点中值 RR；用 RR 变异系数给出 0–1 的信号质量。
- **无动态内存**：所有缓冲由调用方提供，适合放进 MCU 的 `.bss`。

更完整的设计权衡见 [docs/architecture.md](docs/architecture.md)。

## 移植到 STM32

以 STM32U5 + HAL 为例：

1. 用 `HAL_I2C_Mem_Read/Write` 实现 `i2c_read/i2c_write`；
2. 用 `HAL_GPIO_WritePin` 实现 `gpio_write`；
3. 用 `HAL_GetTick` 和 `HAL_Delay` 实现 `tick_ms/delay_ms`；
4. 在 10 ms 定时器回调里调用 `ppg_pipeline_process()`；
5. 只编译 `core/src/*.c`，不要链接 `platform/host/`。

`platform/stm32/hal_stm32_template.c` 提供了可直接改的骨架。

## Roadmap

- [x] v0.1：虚拟 MAX30102、PPG 心率链路、136 项断言、CI
- [x] v0.2：回放真实 PPG 并与参考心率对比；心率报警状态机（偏高/偏低/突变/信号差）
- [ ] v0.3：OLED 页面状态机、按键消抖、温湿度/IMU 虚拟设备
- [ ] v0.4：ASan/UBSan、覆盖率门禁、FIFO 解析 fuzz
- [ ] v1.0：Release、演示视频、英文文档

## License

[MIT](LICENSE)
