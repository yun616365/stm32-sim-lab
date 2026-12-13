#!/usr/bin/env python3
"""Plot PPG heart-rate estimates against an ECG-derived reference.

The raw dataset file (Raw_data/NNN_X.csv) contains a 1-lead ECG in the first
column. The ECG is only used to build a reference heart rate; it never feeds
the PPG pipeline.

Usage:
    python tools/plot_hr_compare.py <raw.csv> <replay.csv>
                                    [--output docs/hr_compare.png]
                                    [--fs 250] [--smooth 5]
                                    [--skip 20] [--window 10]
"""

from __future__ import annotations

import argparse
import csv
import os

import matplotlib

matplotlib.use("Agg")
import matplotlib.pyplot as plt  # noqa: E402
import numpy as np  # noqa: E402

from eval_replay import load_column, reference_bpm  # noqa: E402
from reference_hr import hr_from_ecg  # noqa: E402


def load_replay(path: str) -> tuple[np.ndarray, np.ndarray, np.ndarray]:
    """Return (t_s, bpm, quality) arrays from a build/sim --replay CSV."""
    t_s = []
    bpm = []
    quality = []

    with open(path, newline="", encoding="utf-8") as handle:
        reader = csv.reader(handle)
        next(reader, None)  # 跳过表头
        for row in reader:
            if len(row) < 3 or not row[0]:
                continue
            t_s.append(float(row[0]) / 1000.0)
            bpm.append(float(row[1]))
            quality.append(float(row[2]))

    return np.asarray(t_s), np.asarray(bpm), np.asarray(quality)


def beat_hr(peaks: np.ndarray, fs: float, smooth: int) -> tuple[np.ndarray, np.ndarray]:
    """Return (t_s, bpm) beat-to-beat reference heart rate.

    t_s is the time of the second peak of each RR interval.
    smooth is an odd rolling-median window in beats (1 = no smoothing).
    """
    rr = np.diff(peaks) / fs
    valid = (rr > 0.3) & (rr < 1.7)
    t_s = peaks[1:][valid] / fs
    bpm = 60.0 / rr[valid]
    if smooth > 1:
        k = smooth // 2
        smoothed = np.empty_like(bpm)
        for i in range(len(bpm)):
            lo = max(0, i - k)
            hi = min(len(bpm), i + k + 1)
            smoothed[i] = np.median(bpm[lo:hi])
        bpm = smoothed

    return t_s, bpm


def poor_spans(t_s: np.ndarray, quality: np.ndarray,
               threshold: float = 0.5) -> list[tuple[float, float]]:
    """Return [(start, end), ...] contiguous spans where quality < threshold."""
    spans = []
    start = None

    for i in range(len(t_s)):
        if quality[i] < threshold:
            if start is None:
                start = float(t_s[i])
        else:
            if start is not None:
                spans.append((start, float(t_s[i])))
                start = None

    if start is not None:
        spans.append((start, float(t_s[-1])))

    return spans


def window_mae(t_est: np.ndarray, est: np.ndarray, peaks: np.ndarray,
               fs: float, skip: float, window: float) -> float:
    """MAE over non-overlapping windows, same rule as eval_replay.py."""
    if len(t_est) == 0:
        return float("nan")

    errors = []
    duration = float(t_est[-1])
    start = float(skip)

    while start + window <= duration:
        ref = reference_bpm(peaks, fs, start, start + window)
        mask = (t_est >= start) & (t_est < start + window)
        if ref is not None and mask.any():
            est_mean = float(np.mean(est[mask]))
            errors.append(abs(est_mean - ref))
        start += window

    if not errors:
        return float("nan")
    return float(np.mean(errors))


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("raw", help="Raw_data/NNN_X.csv (ECG + PPG)")
    parser.add_argument("replay", help="CSV printed by ./build/sim --replay")
    parser.add_argument("--output", default="docs/hr_compare.png",
                        help="output image path (default: docs/hr_compare.png)")
    parser.add_argument("--fs", type=float, default=250.0)
    parser.add_argument("--smooth", type=int, default=5,
                        help="rolling-median window in beats (default: 5)")
    parser.add_argument("--skip", type=float, default=20.0,
                        help="warm-up seconds excluded from the MAE (default: 20)")
    parser.add_argument("--window", type=float, default=10.0,
                        help="MAE window in seconds (default: 10)")
    parser.add_argument("--title", default=None,
                        help="plot title (default: derive from the raw file name)")
    args = parser.parse_args()

    ecg = load_column(args.raw, 0)
    _, peaks = hr_from_ecg(ecg, args.fs)
    t_ref, hr_ref = beat_hr(peaks, args.fs, args.smooth)
    t_est, bpm, quality = load_replay(args.replay)

    keep = bpm > 0.0
    t_plot = t_est[keep]
    bpm_plot = bpm[keep]

    fig, ax = plt.subplots(figsize=(11, 4.5), constrained_layout=True)
    ax.plot(t_plot, bpm_plot, color="#4C72B0", linewidth=1.5,
            label="PPG estimate (1 Hz)")
    ax.plot(t_ref, hr_ref, color="#C44E52", linewidth=1.1,
            label="ECG reference (beat-to-beat)")

    first_span = True
    for span_start, span_end in poor_spans(t_est, quality):
        ax.axvspan(span_start, span_end, color="#C44E52", alpha=0.12,
                   label="quality < 0.5" if first_span else "_nolegend_")
        first_span = False

    ax.axvline(args.skip, color="gray", linestyle="--", linewidth=1.0,
               label="warm-up skipped")

    mae = window_mae(t_plot, bpm_plot, peaks, args.fs, args.skip, args.window)
    if np.isnan(mae):
        mae_text = "MAE = n/a"
    else:
        mae_text = f"MAE = {mae:.2f} bpm ({args.window:g} s windows)"
    ax.text(0.98, 0.95, mae_text, transform=ax.transAxes,
            ha="right", va="top", fontsize=10,
            bbox=dict(boxstyle="round", facecolor="white", alpha=0.8))

    title = args.title
    if title is None:
        title = os.path.splitext(os.path.basename(args.raw))[0]
    ax.set_title(f"Estimated vs ECG reference heart rate - {title}")
    ax.set_xlabel("time (s)")
    ax.set_ylabel("heart rate (bpm)")
    ax.legend(loc="upper center", ncol=2)
    ax.grid(alpha=0.3)

    os.makedirs(os.path.dirname(os.path.abspath(args.output)), exist_ok=True)
    fig.savefig(args.output, dpi=150)
    print(f"wrote {args.output}")


if __name__ == "__main__":
    main()
