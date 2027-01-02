#!/usr/bin/env python3
"""render_plunge.py OUT: the two sounds of the dive into a game, made from nothing but noise and sines."""
import subprocess, sys, wave
import numpy as np
R = 48000
rng = np.random.default_rng(7)
def t(n): return np.arange(int(n * R)) / R
def band(n, lo, hi):
    """Noise between two pitches, which may both move"""
    x = rng.standard_normal(int(n * R)); out = np.zeros_like(x); l = b = 0.0
    lo = np.broadcast_to(lo, x.shape); hi = np.broadcast_to(hi, x.shape)
    for i, v in enumerate(x):
        l += (v - l) * min(1.0, 2 * np.pi * hi[i] / R); b += (l - b) * min(1.0, 2 * np.pi * lo[i] / R); out[i] = l - b
    return out
def bubble(at, f, long, loud, to):
    """A drop of air: its note goes up as it rises"""
    x = t(long); y = np.sin(2 * np.pi * np.cumsum(f * (1 + 1.5 * (x / long) ** 1.4)) / R) * np.exp(-5.5 * x / long) * np.minimum(1, x * 900)
    i = int(at * R); n = min(len(y), len(to) - i); to[i:i + n] += y[:n] * loud
def save(x, name, out):
    x = x / np.abs(x).max() * 0.85
    w = np.stack([x, np.roll(x, 211)], 1); w[:211, 1] = 0
    with wave.open('/tmp/p.wav', 'wb') as f:
        f.setnchannels(2); f.setsampwidth(2); f.setframerate(R); f.writeframes((w * 32767).astype('<i2').tobytes())
    subprocess.check_call(['ffmpeg', '-y', '-loglevel', 'error', '-i', '/tmp/p.wav', '-c:a', 'libvorbis', '-q:a', '5', f'{out}/{name}.ogg'])
out = sys.argv[1]
x = t(2.3); a = np.zeros(len(x))
bubble(0.0, 620, 0.16, 0.5, a)                                   # the finger on the water
wave_ = np.exp(-((x - 0.62) / 0.26) ** 2)                        # the wave that closes
a += band(2.3, 250 + 300 * wave_, 900 + 5200 * wave_) * wave_ * 1.5
deep = np.clip((x - 0.55) / 0.35, 0, 1) * np.exp(-1.5 * np.clip(x - 0.9, 0, None))
a += band(2.3, 40, 260) * deep * 2.6                             # and the quiet under it
a += np.sin(2 * np.pi * np.cumsum(150 - 75 * np.clip((x - 0.5) / 0.9, 0, 1)) / R) * deep * 0.34
for i in range(26):
    bubble(0.66 + 1.35 * rng.random() ** 1.5, 380 + 900 * rng.random(), 0.05 + 0.12 * rng.random(), 0.10 + 0.15 * rng.random(), a)
save(a * np.clip((2.3 - x) / 0.35, 0, 1), 'plunge', out)
x = t(1.5); a = np.zeros(len(x))
bubble(0.0, 300, 0.12, 0.9, a)                                   # it opens
a += band(1.5, 900, 7000) * np.exp(-26 * x) * 0.9
for i, f in enumerate((1046.5, 1318.5, 1568.0, 2093.0, 2637.0)): # light: a chord that runs up
    y = t(1.5 - 0.055 * i); k = int(0.055 * i * R)
    a[k:k + len(y)] += (np.sin(2 * np.pi * f * y) + 0.3 * np.sin(2 * np.pi * f * 2.76 * y) * np.exp(-9 * y)) * np.exp(-4.2 * y) * 0.16
for i in range(9): bubble(0.08 + 0.5 * rng.random(), 900 + 900 * rng.random(), 0.06, 0.12, a)
save(a * np.clip((1.5 - x) / 0.3, 0, 1), 'pop', out)
