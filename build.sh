#!/usr/bin/env bash
set -euo pipefail

cd "$(dirname "$0")"

CC="${CC:-gcc}"
CFLAGS=(-std=c11 -Wall -Wextra -Wpedantic -O2 -g)
INCLUDES=(-Icore/include -Ihal/include -Iplatform/host)

CORE_SOURCES=(core/src/*.c)
HOST_SOURCES=(
    platform/host/synthetic_ppg.c
    platform/host/virtual_max30102.c
    platform/host/hal_host.c
)

mkdir -p build

echo "[1/3] building simulator"
"$CC" "${CFLAGS[@]}" "${INCLUDES[@]}" \
    "${CORE_SOURCES[@]}" "${HOST_SOURCES[@]}" platform/host/main_sim.c \
    -o build/sim -lm

echo "[2/3] building tests"
"$CC" "${CFLAGS[@]}" "${INCLUDES[@]}" \
    "${CORE_SOURCES[@]}" "${HOST_SOURCES[@]}" tests/*.c \
    -o build/core_tests -lm

echo "[3/3] running tests"
./build/core_tests
