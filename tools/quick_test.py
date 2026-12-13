#!/usr/bin/env python3
"""One-command health check for the simulator.

Runs two checks and prints a short PASS/FAIL report:

  1. synthetic 72 bpm signal -> the estimate should be close to 72
  2. real recording 001_1   -> MAE against the synchronous ECG reference

Usage:
    python tools/quick_test.py [--record 001_1] [--max-mae 5.0]
"""

from __future__ import annotations

import argparse
import os
import re
import subprocess
import sys
import tempfile

import numpy as np

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

from eval_replay import load_column  # noqa: E402
from reference_hr import hr_from_ecg  # noqa: E402
from plot_hr_compare import load_replay, window_mae  # noqa: E402

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
DATASET = os.path.join(
    ROOT, "data", "mendeley",
    "A dataset of simultaneous collected ECG and PPG signals")


def find_sim() -> str:
    for name in ("sim", "sim.exe"):
        path = os.path.join(ROOT, "build", name)
        if os.path.exists(path):
            return path
    raise SystemExit("build/sim not found; run ./build.sh first")


def list_records() -> int:
    """Print the recording ids available in the local dataset."""
    raw_dir = os.path.join(DATASET, "Raw_data")
    if not os.path.isdir(raw_dir):
        print(f"dataset folder not found: {raw_dir}")
        print("download the Mendeley dataset first (see README)")
        return 1

    ids = sorted(name[:-4] for name in os.listdir(raw_dir)
                 if name.endswith(".csv"))
    print(f"available records ({len(ids)}):")
    for i in range(0, len(ids), 8):
        print("  " + "  ".join(ids[i:i + 8]))
    print()
    print("example: python tools/quick_test.py --record 002_1")
    return 0


def run_sim(sim: str, args: list[str]):
    """Run the simulator and return (stdout text, stderr text)."""
    proc = subprocess.run([sim] + args, capture_output=True, text=True)
    if proc.returncode != 0:
        raise SystemExit(f"simulator failed:\n{proc.stderr}")
    return proc.stdout, proc.stderr


def parse_final_bpm(stderr: str) -> float:
    match = re.search(r"final bpm=([0-9.]+)", stderr)
    if match is None:
        raise SystemExit("could not find 'final bpm' in simulator output")
    return float(match.group(1))


def check_synthetic(sim: str, target: float, tolerance: float) -> bool:
    _, stderr = run_sim(sim, ["--bpm", f"{target:g}", "--duration", "30"])
    measured = parse_final_bpm(stderr)
    error = abs(measured - target)
    ok = error <= tolerance
    print(f"[1/2] synthetic {target:.0f} bpm -> {measured:.1f} bpm "
          f"(error {error:.1f})  {'PASS' if ok else 'FAIL'}")
    return ok


def check_real(sim: str, record: str, fs: float, skip: float,
               window: float, max_mae: float,
               plot_path: str | None = None) -> bool:
    raw = os.path.join(DATASET, "Raw_data", f"{record}.csv")
    if not os.path.exists(raw):
        print(f"[2/2] real {record}: dataset not found")
        print(f"      expected: {raw}")
        print("      download the Mendeley dataset first (see README)")
        return False

    with tempfile.TemporaryDirectory() as tmp:
        ppg = os.path.join(tmp, "ppg.csv")
        subprocess.run([sys.executable, os.path.join(ROOT, "tools", "prep_dataset.py"),
                        raw, ppg], check=True, capture_output=True)

        est = os.path.join(tmp, "est.csv")
        proc = subprocess.run([sim, "--replay", ppg, "--rate", f"{fs:g}"],
                              capture_output=True, text=True)
        if proc.returncode != 0:
            print(f"[2/2] real {record}: simulator failed")
            return False
        with open(est, "w", encoding="utf-8") as out:
            out.write(proc.stdout)

        t_est, bpm, _ = load_replay(est)
        keep = bpm > 0.0
        t_ok = t_est[keep]
        b_ok = bpm[keep]

        ecg = load_column(raw, 0)
        _, peaks = hr_from_ecg(ecg, fs)
        mae = window_mae(t_ok, b_ok, peaks, fs, skip, window)

        figure_note = None
        if plot_path is not None:
            out = os.path.join(ROOT, plot_path)
            os.makedirs(os.path.dirname(out), exist_ok=True)
            subprocess.run(
                [sys.executable,
                 os.path.join(ROOT, "tools", "plot_hr_compare.py"),
                 raw, est, "--output", out],
                check=True, capture_output=True)
            figure_note = plot_path

    alerts = sum(1 for line in proc.stderr.splitlines()
                 if line.startswith("alert:"))
    ok = bool(np.isfinite(mae) and mae <= max_mae)
    print(f"[2/2] real {record} -> MAE {mae:.2f} bpm "
          f"({window:g} s windows, skip {skip:g} s), "
          f"{alerts} alert(s)  {'PASS' if ok else 'FAIL'}")
    if figure_note is not None:
        print(f"      figure: {figure_note}")
    return ok


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--record", default="001_1",
                        help="Mendeley record id (default: 001_1)")
    parser.add_argument("--fs", type=float, default=250.0)
    parser.add_argument("--skip", type=float, default=20.0)
    parser.add_argument("--window", type=float, default=10.0)
    parser.add_argument("--tolerance", type=float, default=5.0,
                        help="synthetic check tolerance in bpm (default: 5)")
    parser.add_argument("--max-mae", type=float, default=5.0,
                        help="real-data MAE threshold in bpm (default: 5)")
    parser.add_argument("--list", action="store_true",
                        help="list available recording ids and exit")
    parser.add_argument("--plot", action="store_true",
                        help="save docs/hr_compare_<record>.png")
    args = parser.parse_args()

    if args.list:
        return list_records()

    sim = find_sim()
    print(f"simulator: {sim}")
    print(f"record:    {args.record}\n")

    plot_path = f"docs/hr_compare_{args.record}.png" if args.plot else None
    ok_synthetic = check_synthetic(sim, 72.0, args.tolerance)
    ok_real = check_real(sim, args.record, args.fs, args.skip,
                         args.window, args.max_mae, plot_path)

    print()
    if ok_synthetic and ok_real:
        print("RESULT: PASS")
        return 0
    print("RESULT: FAIL")
    return 1


if __name__ == "__main__":
    sys.exit(main())
