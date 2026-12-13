#!/usr/bin/env bash
# 演示脚本：按顺序展示构建、测试、报警、回放和对比图。
# 用法：bash tools/demo.sh
set -euo pipefail

cd "$(dirname "$0")/.."

section() {
    echo
    echo "=============================================="
    echo "  $1"
    echo "=============================================="
    sleep 1
}

section "1/5  构建并运行 145 项单元测试"
./build.sh
sleep 2

section "2/5  合成 120 bpm：约 30 秒后触发偏高报警"
./build/sim --bpm 120 --duration 40 > /dev/null
sleep 2

section "3/5  合成 45 bpm：触发偏低报警"
./build/sim --bpm 45 --duration 40 > /dev/null
sleep 2

section "4/5  回放真实 PPG（001 号受试者，250 Hz）"
if [ -f data/mendeley/001_1_ppg.csv ]; then
    ./build/sim --replay data/mendeley/001_1_ppg.csv --rate 250 > /tmp/demo_est.csv
else
    echo "跳过：未找到 data/mendeley/001_1_ppg.csv"
fi
sleep 2

section "5/5  生成估计 vs ECG 参考心率对比图"
RAW="data/mendeley/A dataset of simultaneous collected ECG and PPG signals/Raw_data/001_1.csv"
if [ -f "$RAW" ] && [ -f /tmp/demo_est.csv ]; then
    python tools/plot_hr_compare.py "$RAW" /tmp/demo_est.csv --output docs/hr_compare.png
else
    echo "跳过：数据集或回放结果缺失"
fi

echo
echo "演示结束。对比图：docs/hr_compare.png"
sleep 2
