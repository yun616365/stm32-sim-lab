# Changelog

## Unreleased

- 新增 `tools/reference_hr.py`（自研 ECG R 波检测）与 `tools/check_detector.py`（与 XQRS 交叉验证，19/20 一致）
- 新增 `--bpm`（30–220）和 `--duration`（1–3600 秒）命令行参数，非法或缺值时打印用法并返回 1
- 新增 `--replay FILE` 与 `--rate HZ`，可回放真实 PPG 波形
- 新增 `tools/prep_dataset.py`、`tools/eval_replay.py` 和 `tools/benchmark.py`，用同步 ECG 计算参考心率并评估 MAE
- 基准：20/20 条静息记录，327 个窗口平均 MAE 2.53 bpm
- 新增 `core/heart_rate_monitor.{h,c}`：心率报警状态机——偏高（>100 持续 30 秒）、偏低（<50 持续 30 秒）、突变（与 10 秒前相差 >20 bpm）、信号差（quality <0.5）；偏高/偏低连续 3 秒正常后解除
- 仿真与回放模式每秒检查一次报警，提示写入 stderr，CSV 输出保持不变；估计器预热期不喂监视器，避免启动误报
- 新增 `test_hr_monitor` 测试组，总断言 136 → 145
- 已知现象：回放 `001_1` 时 quality 有 4 段实测低于 0.5，`poor signal` 报警为真阳性（见 README“心率报警”）
- 新增 `tools/plot_hr_compare.py` 与 `docs/hr_compare.png`：估计 vs ECG 参考心率双曲线图，标出低质量区间、预热分界和 10 秒窗口 MAE（001 号记录 2.05 bpm）
- 新增 `tools/demo.sh` 与 `docs/demo_terminal.mp4`：34 秒终端演示（构建、测试、报警、回放、出图）
- README 开头补了一句通俗版介绍：用“智能手表测心跳”解释 PPG，ECG 注明是心电图
- 项目中文名改为“心率仿真、回放与预警平台”，README 标题同步更新（英文副名 STM32 Sim Lab 保留）
- 新增 `tools/quick_test.py`：一条命令跑合成和真实数据自检，打印 PASS/FAIL；`--list` 查看本地可用记录
- 新增 `--replay-hr`：直接回放 `t_ms,bpm[,quality]` CSV，通过心率报警状态机
- 新增 `examples/hr_demo.csv`（会触发信号差、突变、偏高、偏低）与 `docs/interview_demo.md`（5 分钟面试演示流程）
- `tools/quick_test.py --plot` 可为任意记录生成 `docs/hr_compare_<记录>.png`
- 新增 `tools/demo_gui.py` 与 `demo_gui.bat`：桌面演示窗口（一键自检、报警演示、真实回放、选记录出图）

## v0.1.0 - 2026-12-11

首个可运行版本。

- 可移植 C 核心：环形缓冲、PPG 滤波、心率估计、MAX30102 驱动
- PC 后端：寄存器级虚拟 MAX30102、32 级 FIFO、合成 PPG 发生器
- 100 Hz 确定性仿真，20 秒生成 200 行 CSV
- 5 组单元测试，136 项断言
- Linux/Windows GitHub Actions CI
- CSV → PNG 绘图脚本
- STM32 HAL 移植模板
