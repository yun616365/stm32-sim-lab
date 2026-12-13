#!/usr/bin/env python3
"""Run the replay benchmark over a range of dataset recordings.

For every recording the script converts the PPG column, runs the simulator in
replay mode, builds an ECG reference with wfdb's XQRS detector, and compares
the two window by window. Recordings whose ECG is too poor to serve as a
reference are reported as excluded (see eval_replay.py).

Usage:
    python tools/benchmark.py --dataset "path/to/A dataset of simultaneous
        collected ECG and PPG signals" --subjects 1-20 --state 1
"""

import argparse
import os
import subprocess
import sys
import tempfile

import numpy as np
from wfdb.processing import xqrs_detect

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from eval_replay import (  # noqa: E402
    load_column,
    load_estimates,
    ppg_spectral_bpm,
    reference_bpm,
)

TOOLS = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(TOOLS)


def parse_range(text):
    if "-" in text:
        lo, hi = text.split("-", 1)
        return list(range(int(lo), int(hi) + 1))
    return [int(part) for part in text.split(",")]


def find_sim():
    for name in ("sim", "sim.exe"):
        path = os.path.join(ROOT, "build", name)
        if os.path.exists(path):
            return path
    raise SystemExit("build/sim not found; run ./build.sh first")


def evaluate(raw, replay, args):
    ecg = load_column(raw, 0)
    ppg = load_column(raw, 2)
    peaks = np.asarray(xqrs_detect(sig=ecg, fs=args.fs, verbose=False))
    if len(peaks) < 3:
        return None, "too few R peaks"
    rr = np.diff(peaks) / args.fs
    rr = rr[(rr > 0.3) & (rr < 1.7)]
    ecg_hr = 60.0 / float(np.median(rr))
    ppg_hr = ppg_spectral_bpm(ppg, args.fs)
    if abs(ecg_hr - ppg_hr) > args.max_disagreement:
        return None, f"ECG {ecg_hr:.1f} vs PPG {ppg_hr:.1f}"

    times, bpms = load_estimates(replay)
    if len(times) == 0:
        return None, "no estimates"

    duration = len(ecg) / args.fs
    errors = []
    start = args.skip
    while start + args.window <= duration:
        ref = reference_bpm(peaks, args.fs, start, start + args.window)
        mask = (times >= start) & (times < start + args.window)
        if ref is not None and mask.any():
            errors.append(abs(float(np.mean(bpms[mask])) - ref))
        start += args.window
    if not errors:
        return None, "no comparable windows"
    return np.asarray(errors), None


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--dataset", required=True,
                        help="extracted dataset folder (contains Raw_data/)")
    parser.add_argument("--subjects", default="1-20",
                        help="subject IDs, e.g. 1-20 or 1,3,5 (default: 1-20)")
    parser.add_argument("--state", type=int, default=1, choices=[1, 2, 3],
                        help="1=rest, 2=after light exercise, 3=after moderate")
    parser.add_argument("--fs", type=float, default=250.0)
    parser.add_argument("--window", type=float, default=10.0)
    parser.add_argument("--skip", type=float, default=20.0)
    parser.add_argument("--max-disagreement", type=float, default=10.0)
    args = parser.parse_args()

    sim = find_sim()
    per_record = []
    all_errors = []
    excluded = []

    with tempfile.TemporaryDirectory() as tmp:
        for n in parse_range(args.subjects):
            sid = f"{n:03d}_{args.state}"
            raw = os.path.join(args.dataset, "Raw_data", f"{sid}.csv")
            if not os.path.exists(raw):
                print(f"{sid}: missing, skipped")
                continue

            ppg_csv = os.path.join(tmp, f"{sid}_ppg.csv")
            est_csv = os.path.join(tmp, f"{sid}_est.csv")
            subprocess.run([sys.executable, os.path.join(TOOLS, "prep_dataset.py"),
                            raw, ppg_csv],
                           check=True, capture_output=True)
            with open(est_csv, "w", newline="") as out:
                subprocess.run([sim, "--replay", ppg_csv,
                                "--rate", f"{args.fs:g}"],
                               check=True, stdout=out,
                               stderr=subprocess.DEVNULL)

            errors, reason = evaluate(raw, est_csv, args)
            if errors is None:
                excluded.append(sid)
                print(f"{sid}: EXCLUDED ({reason})")
                continue
            per_record.append(errors.mean())
            all_errors.extend(errors.tolist())
            print(f"{sid}: windows={len(errors)} MAE={errors.mean():.2f} bpm")

    print()
    print(f"evaluated={len(per_record)} excluded={len(excluded)}")
    if per_record:
        print(f"mean of per-record MAE = {np.mean(per_record):.2f} bpm")
        print(f"pooled MAE             = {np.mean(all_errors):.2f} bpm "
              f"(over {len(all_errors)} windows)")
    if excluded:
        print("excluded:", ", ".join(excluded))
    return 0 if per_record else 1


if __name__ == "__main__":
    sys.exit(main())
