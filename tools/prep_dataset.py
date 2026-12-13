#!/usr/bin/env python3
"""Convert a Mendeley ECG/PPG recording into the simulator's replay format.

Source dataset:
    "A dataset of simultaneous collected ECG and PPG signals"
    Li, Shiyong. Mendeley Data, v1, 2026.
    https://data.mendeley.com/datasets/pz2zzr8vhm/1
    License: CC BY 4.0

The raw files contain four columns:
    ECG_I, PPG_RED, PPG_IR, {'Hz': 250}
The fourth column is empty and only records the sampling rate.

Output format (one row per sample, values untouched):
    t_ms,ppg_ir

Usage:
    python tools/prep_dataset.py <raw.csv> <out.csv> [--column ir|red] [--fs 250]
"""

import argparse
import csv
import sys

COLUMNS = {"red": 1, "ir": 2}


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("raw", help="raw recording, e.g. Raw_data/001_1.csv")
    parser.add_argument("out", help="output CSV for the simulator")
    parser.add_argument("--column", choices=sorted(COLUMNS), default="ir",
                        help="which PPG channel to export (default: ir)")
    parser.add_argument("--fs", type=float, default=250.0,
                        help="sampling rate of the raw file (default: 250)")
    args = parser.parse_args()

    col = COLUMNS[args.column]
    samples = 0
    lo = None
    hi = None

    with open(args.raw, newline="") as src, open(args.out, "w", newline="") as dst:
        reader = csv.reader(src)
        next(reader, None)  # header
        writer = csv.writer(dst)
        writer.writerow(["t_ms", f"ppg_{args.column}"])
        for row in reader:
            if len(row) <= col or not row[col]:
                continue
            value = float(row[col])
            t_ms = round(samples * 1000.0 / args.fs)
            writer.writerow([t_ms, f"{value:.0f}"])
            lo = value if lo is None else min(lo, value)
            hi = value if hi is None else max(hi, value)
            samples += 1

    if samples == 0:
        print("no samples found", file=sys.stderr)
        return 1

    print(f"{args.out}: {samples} samples, "
          f"{samples / args.fs:.1f} s at {args.fs:g} Hz, "
          f"range {lo:.0f}..{hi:.0f}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
