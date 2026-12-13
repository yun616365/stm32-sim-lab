# Changelog

## Unreleased

- 新增 `tools/reference_hr.py`（自研 ECG R 波检测）与 `tools/check_detector.py`（与 XQRS 交叉验证，19/20 一致）
- 新增 `--bpm`（30–220）和 `--duration`（1–3600 秒）命令行参数，非法或缺值时打印用法并返回 1
- 新增 `--replay FILE` 与 `--rate HZ`，可回放真实 PPG 波形
- 新增 `tools/prep_dataset.py`、`tools/eval_replay.py` 和 `tools/benchmark.py`，用同步 ECG 计算参考心率并评估 MAE
- 基准：20/20 条静息记录，327 个窗口平均 MAE 2.53 bpm

## v0.1.0 - 2026-12-11

首个可运行版本。

- 可移植 C 核心：环形缓冲、PPG 滤波、心率估计、MAX30102 驱动
- PC 后端：寄存器级虚拟 MAX30102、32 级 FIFO、合成 PPG 发生器
- 100 Hz 确定性仿真，20 秒生成 200 行 CSV
- 5 组单元测试，136 项断言
- Linux/Windows GitHub Actions CI
- CSV → PNG 绘图脚本
- STM32 HAL 移植模板
