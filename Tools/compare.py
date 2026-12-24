#!/usr/bin/env python3
"""Compare two reverb recordings objectively: compare.py reference.wav candidate.wav [plot.png]
Use impulse or sine-sweep-derived responses, or the same dry performance through both units, from recordings you have the right to use.
Reports octave-band decay time and level, early decay time, echo density, clarity, stereo correlation. It measures; it does not judge equality."""
import sys, numpy as np
from scipy.io import wavfile
from scipy.signal import butter, sosfiltfilt, resample_poly
def load(p):
    fs, x = wavfile.read(p); x = x.astype(float) / (np.iinfo(x.dtype).max if x.dtype.kind == 'i' else 1); x = x[:, None].repeat(2, 1) if x.ndim == 1 else x[:, :2]
    if fs != 48000: x = resample_poly(x, 48000, fs)
    e = (x ** 2).sum(1); return x[max(0, int(np.argmax(e > e.max() * 1e-3)) - 48):]
def rt(x, a, b):
    c = np.cumsum((x[::-1] ** 2).sum(1))[::-1]; d = 10 * np.log10(c / c[0] + 1e-30); i, j = np.argmax(d < a), np.argmax(d < b); return (j - i) / 48000 * 60 / (a - b) if j > i else float('nan')
def metrics(x):
    m = {}
    for f in (125, 250, 500, 1000, 2000, 4000, 8000):
        y = sosfiltfilt(butter(4, [f / 2 ** .5, min(f * 2 ** .5, 23000)], 'band', fs=48000, output='sos'), x, axis=0); m[f'T30 {f} Hz (s)'] = rt(y, -5, -35); m[f'level {f} Hz (dB)'] = 10 * np.log10((y ** 2).mean() / (x ** 2).mean() + 1e-20)
    m['early decay time (s)'] = rt(x, -0.1, -10); n = 3840; m['clarity C80 (dB)'] = 10 * np.log10((x[:n] ** 2).sum() / max((x[n:] ** 2).sum(), 1e-20))
    for t in (50, 150, 400):
        s = x[int(t * 48) - 480:int(t * 48) + 480, 0]; m[f'echo density {t} ms'] = float(np.mean(np.abs(s) > s.std()) / .3173) if len(s) == 960 and s.std() > 0 else float('nan')
    m['L/R correlation'] = float(np.corrcoef(x[2400:].T)[0, 1]); return m
if __name__ == '__main__':
    if len(sys.argv) < 3: sys.exit(__doc__)
    a, b = load(sys.argv[1]), load(sys.argv[2]); A, B = metrics(a), metrics(b); print(f"{'':28}{'reference':>12}{'candidate':>12}{'difference':>12}")
    for k in A: print(f'{k:28}{A[k]:12.2f}{B[k]:12.2f}{B[k] - A[k]:12.2f}')
    if len(sys.argv) > 3:
        import matplotlib; matplotlib.use('Agg'); import matplotlib.pyplot as plt
        f, ax = plt.subplots(2, 1, figsize=(11, 8), sharex=True)
        for x, q, t in ((a, ax[0], 'Reference'), (b, ax[1], 'Candidate')): q.specgram(x[:, 0] + 1e-9, NFFT=1024, noverlap=768, Fs=48000, vmin=-140, vmax=-40); q.set_title(t); q.set_ylabel('Hz')
        ax[1].set_xlabel('seconds'); plt.tight_layout(); plt.savefig(sys.argv[3], dpi=110)
