#!/usr/bin/env python3
"""Compare replay heart-rate estimates against an ECG-derived reference.

The raw dataset file (Raw_data/NNN_X.csv) contains a 1-lead ECG in the first
column and dual-wavelength PPG in columns 2 and 3. The ECG is used only to
build the reference heart rate; it never feeds the PPG pipeline.

Quality control: some recordings have a low-amplitude or noisy ECG that makes
R-peak detection unreliable. For those, the ECG heart rate disagrees with an
independent spectral estimate from the PPG by more than --max-disagreement
bpm. Such recordings are reported as excluded instead of producing a bogus
MAE; the PPG is never used as the reference itself.

Usage:
    python tools/eval_replay.py <raw.csv> <replay.csv>
                                [--fs 250] [--window 10] [--skip 20]
                                [--max-disagreement 10]
"""

import argparse
import csv
import sys

import numpy as np
from wfdb.processing import xqrs_detect


def load_column(path, col):
    values = []
    with open(path, newline="") as f:
        reader = csv.reader(f)
        next(reader, None)
        for row in reader:
            if len(row) <= col or not row[col]:
                continue
            values.append(float(row[col]))
    return np.asarray(values)


def ppg_spectral_bpm(ppg, fs):
    """Dominant frequency of the PPG in 0.7-3.5 Hz, used for ECG QC only."""
    x = ppg - np.convolve(ppg, np.ones(int(fs)) / int(fs), mode="same")
    n = len(x)
    spec = np.abs(np.fft.rfft(x * np.hanning(n)))
    freqs = np.fft.rfftfreq(n, 1.0 / fs)
    band = (freqs >= 0.7) & (freqs <= 3.5)
    return float(freqs[band][np.argmax(spec[band])]) * 60.0


def reference_bpm(peaks, fs, start_s, end_s):
    lo = np.searchsorted(peaks, start_s * fs)
    hi = np.searchsorted(peaks, end_s * fs)
    window = peaks[lo:hi]
    if len(window) < 3:
        return None
    rr = np.diff(window) / fs
    rr = rr[(rr > 0.3) & (rr < 1.7)]
    if len(rr) < 2:
        return None
    return 60.0 / float(np.median(rr))


def load_estimates(path):
    times = []
    bpms = []
    with open(path, newline="") as f:
        reader = csv.reader(f)
        next(reader, None)
        for row in reader:
            if len(row) < 2 or not row[0]:
                continue
            t_ms = float(row[0])
            bpm = float(row[1])
            if bpm <= 0.0:
                continue
            times.append(t_ms / 1000.0)
            bpms.append(bpm)
    return np.asarray(times), np.asarray(bpms)


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("raw", help="Raw_data/NNN_X.csv (ECG + PPG)")
    parser.add_argument("replay", help="CSV printed by ./build/sim --replay")
    parser.add_argument("--fs", type=float, default=250.0)
    parser.add_argument("--window", type=float, default=10.0,
                        help="evaluation window in seconds (default: 10)")
    parser.add_argument("--skip", type=float, default=20.0,
                        help="ignore the first N seconds of warm-up (default: 20)")
    parser.add_argument("--max-disagreement", type=float, default=10.0,
                        help="ECG/PPG QC threshold in bpm (default: 10)")
    args = parser.parse_args()

    ecg = load_column(args.raw, 0)
    ppg = load_column(args.raw, 2)
    peaks = np.asarray(xqrs_detect(sig=ecg, fs=args.fs, verbose=False))

    if len(peaks) < 3:
        print("QC failed: too few R peaks in ECG", file=sys.stderr)
        return 2

    rr = np.diff(peaks) / args.fs
    rr = rr[(rr > 0.3) & (rr < 1.7)]
    ecg_hr = 60.0 / float(np.median(rr))
    ppg_hr = ppg_spectral_bpm(ppg, args.fs)
    if abs(ecg_hr - ppg_hr) > args.max_disagreement:
        print(f"QC failed: ECG={ecg_hr:.1f} bpm, PPG spectral={ppg_hr:.1f} bpm, "
              f"disagreement>{args.max_disagreement:g}", file=sys.stderr)
        return 2

    times, bpms = load_estimates(args.replay)
    if len(times) == 0:
        print("replay file: no valid estimates", file=sys.stderr)
        return 1

    duration = len(ecg) / args.fs
    errors = []
    print(f"{'start_s':>8} {'ref_bpm':>8} {'est_bpm':>8} {'err':>7}")
    start = args.skip
    while start + args.window <= duration:
        end = start + args.window
        ref = reference_bpm(peaks, args.fs, start, end)
        mask = (times >= start) & (times < end)
        if ref is not None and mask.any():
            est = float(np.mean(bpms[mask]))
            err = est - ref
            errors.append(abs(err))
            print(f"{start:8.0f} {ref:8.1f} {est:8.1f} {err:+7.1f}")
        start = end

    if not errors:
        print("no comparable windows", file=sys.stderr)
        return 1

    errors = np.asarray(errors)
    print(f"\nwindows={len(errors)}  "
          f"MAE={errors.mean():.2f} bpm  "
          f"median={np.median(errors):.2f} bpm  "
          f"max={errors.max():.2f} bpm")
    return 0


if __name__ == "__main__":
    sys.exit(main())
