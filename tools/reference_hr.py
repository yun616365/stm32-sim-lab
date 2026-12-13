import numpy as np
from scipy.signal import butter, sosfiltfilt


def bandpass(x, fs, lo=5.0, hi=15.0):
    """Return x filtered to lo-hi Hz."""
    # TODO: 用 butter() 设计滤波器，再用 sosfiltfilt() 应用
    sos = butter(2, [lo,hi],btype="bandpass",fs=fs, output="sos")
    y = sosfiltfilt(sos, x)
    return y
def qrs_energy(y, fs, window=0.15):
    """Turn a band-passed ECG into a QRS energy envelope."""
    d = np.diff(y, prepend=y[0])
    sq = d * d
    w = int(window * fs)
    kernel = np.ones(w) / w
    energy = np.convolve(sq, kernel, mode="same")
    return energy

def detect_peaks(energy, fs, ratio=0.5, min_distance=0.3):
    """Return sample indices of QRS energy peaks."""
    threshold = ratio * np.percentile(energy,99)
    min_dist = int(min_distance * fs)
    peaks = []
    last = -min_dist
    for i in range(1, len(energy) - 1):
        if (energy[i] > threshold
                and energy[i] >= energy[i - 1]
                and energy[i] > energy[i + 1]
                and i - last >= min_dist):
            peaks.append(i)
            last = i
    return np.asarray(peaks)

def hr_from_ecg(ecg, fs):
    """Return (heart rate in bpm, peak indices)."""
    filtered = bandpass(ecg, fs)
    energy = qrs_energy(filtered, fs)
    peaks = detect_peaks(energy, fs)
    rr = np.diff(peaks) / fs
    rr = rr[(rr > 0.3) & (rr < 1.7)]
    if len(rr) < 2:
        return 0.0, peaks
    return 60.0 / float(np.median(rr)), peaks
if __name__ == "__main__":
    from eval_replay import load_column

    path = ("data/mendeley/A dataset of simultaneous collected ECG and PPG signals/"
            "Raw_data/001_1.csv")
    ecg = load_column(path, 0)
    filtered = bandpass(ecg, 250.0)
    energy = qrs_energy(filtered, 250.0)
    peaks = detect_peaks(energy, 250.0)
    print(f"peaks: {len(peaks)}")
    if len(peaks) > 2:
        rr = np.diff(peaks) / 250.0
        print(f"reference HR: {60.0 / np.median(rr):.1f} bpm")
    print(f"raw: {len(ecg)} samples, max {ecg.max():.0f}")
    print(f"filtered: {len(filtered)} samples, max {filtered.max():.2f}")
    import matplotlib
    matplotlib.use("Agg")
    import matplotlib.pyplot as plt

    t = np.arange(len(ecg)) / 250.0
    fig, ax = plt.subplots(2, 1, figsize=(11, 5), sharex=True)
    ax[0].plot(t[:2500], ecg[:2500], lw=0.8)
    ax[0].set_title("raw ECG")
    ax[1].plot(t[:2500], filtered[:2500], lw=0.8, color="tab:red")
    ax[1].set_title("5-15 Hz bandpass")
    ax[1].set_xlabel("time (s)")
    fig.tight_layout()
    fig.savefig("docs/ecg_bandpass.png", dpi=120)
    print("saved docs/ecg_bandpass.png")
    fig2, ax2 = plt.subplots(figsize=(11, 3))
    ax2.plot(t[:2500], energy[:2500], color="tab:green")
    ax2.set_title("QRS energy")
    fig2.tight_layout()
    fig2.savefig("docs/ecg_energy.png", dpi=120)
    print("saved docs/ecg_energy.png")
    