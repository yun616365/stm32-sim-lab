#!/usr/bin/env python3
"""Compare the hand-written ECG detector against wfdb's XQRS.

Reads the same Mendeley recordings used by the replay benchmark, computes a
reference heart rate with tools/reference_hr.py and with wfdb XQRS, and reports
how many recordings agree within --tolerance bpm.

Usage:
    python tools/check_detector.py --dataset "path/to/dataset" --subjects 1-20
"""

import argparse
import os
import sys

import numpy as np
from wfdb.processing import xqrs_detect

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from eval_replay import load_column  # noqa: E402
from reference_hr import hr_from_ecg  # noqa: E402


def parse_range(text):
    if "-" in text:
        lo, hi = text.split("-", 1)
        return list(range(int(lo), int(hi) + 1))
    return [int(part) for part in text.split(",")]


def xqrs_hr(ecg, fs):
    peaks = np.asarray(xqrs_detect(sig=ecg, fs=fs, verbose=False))
    if len(peaks) < 3:
        return 0.0
    rr = np.diff(peaks) / fs
    rr = rr[(rr > 0.3) & (rr < 1.7)]
    if len(rr) < 2:
        return 0.0
    return 60.0 / float(np.median(rr))


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--dataset", required=True,
                        help="extracted dataset folder (contains Raw_data/)")
    parser.add_argument("--subjects", default="1-20")
    parser.add_argument("--state", type=int, default=1, choices=[1, 2, 3])
    parser.add_argument("--fs", type=float, default=250.0)
    parser.add_argument("--tolerance", type=float, default=5.0)
    args = parser.parse_args()

    passed = 0
    total = 0
    for n in parse_range(args.subjects):
        sid = f"{n:03d}_{args.state}"
        raw = os.path.join(args.dataset, "Raw_data", f"{sid}.csv")
        if not os.path.exists(raw):
            print(f"{sid}: missing")
            continue
        ecg = load_column(raw, 0)
        own_hr, _ = hr_from_ecg(ecg, args.fs)
        ref_hr = xqrs_hr(ecg, args.fs)
        total += 1

        if own_hr <= 0.0 or ref_hr <= 0.0:
            print(f"{sid}: own={own_hr:6.1f} xqrs={ref_hr:6.1f}  NO RESULT")
            continue

        diff = own_hr - ref_hr
        ok = abs(diff) <= args.tolerance
        passed += int(ok)
        print(f"{sid}: own={own_hr:6.1f} xqrs={ref_hr:6.1f} "
              f"diff={diff:+6.1f}  {'OK' if ok else 'FAIL'}")

    print()
    print(f"passed {passed}/{total} within {args.tolerance:g} bpm")
    return 0 if passed >= 18 else 1


if __name__ == "__main__":
    sys.exit(main())
