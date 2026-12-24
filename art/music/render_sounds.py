#!/usr/bin/env python3
# Copyright 2026 Alizé contributors. GPLv2 or any later version.
"""The small sounds of our menus (assets/sounds): drops of water and glass, all made here."""
import subprocess
import sys

import numpy as np
from scipy.signal import butter, fftconvolve, sosfilt

R = 48000
rng = np.random.default_rng(7)


def hz(m):
    return 440 * 2 ** ((m - 69) / 12)


def glass(m, dur, bright=1.0):
    t = np.arange(int(dur * R)) / R
    f = hz(m)
    s = np.sin(2 * np.pi * f * t) * np.exp(-t * 14) + .30 * bright * np.sin(2 * np.pi * f * 2.76 * t) * np.exp(-t * 30)
    s += .12 * bright * np.sin(2 * np.pi * f * 5.4 * t) * np.exp(-t * 60)
    return s * np.minimum(1, t / .0012)


def drop(m, dur, up=7):
    """A bubble: the pitch rises as it closes."""
    t = np.arange(int(dur * R)) / R
    f = hz(m) * 2 ** (up / 12 * (1 - np.exp(-t * 45)))
    return np.sin(2 * np.pi * np.cumsum(f) / R) * np.exp(-t * 26) * np.minimum(1, t / .002)


def mix(length, parts):
    out = np.zeros((int(length * R), 2))
    for at, s, gain, pan in parts:
        i = int(at * R)
        s = s[:len(out) - i]
        out[i:i + len(s), 0] += s * gain * np.cos((pan + 1) * np.pi / 4)
        out[i:i + len(s), 1] += s * gain * np.sin((pan + 1) * np.pi / 4)
    return out


def room(x, wet, decay):
    n = int(.5 * R)
    t = np.arange(n) / R
    out = x.copy()
    for c in range(2):
        ir = sosfilt(butter(1, [500, 6000], 'band', fs=R, output='sos'), rng.normal(size=n)) * np.exp(-t * decay)
        out[:, c] += fftconvolve(x[:, c], ir / np.sqrt((ir ** 2).sum()))[:len(x)] * wet
    return out


def rush(dur):
    n = int(dur * R)
    t = np.arange(n) / n
    s = sosfilt(butter(2, [500, 3600], 'band', fs=R, output='sos'), rng.normal(size=n))
    return s * np.sin(np.pi * t ** .55) ** 2


SOUNDS = {
    'move': (.16, [(0, drop(86, .12, 4), .5, 0), (0, glass(98, .1), .16, 0)], .10, 24, .34),
    'ok': (.42, [(0, glass(86, .3), .5, -.2), (.055, glass(93, .35), .55, .2), (0, drop(74, .15), .3, 0)], .22, 11, .46),
    'back': (.34, [(0, glass(81, .25, .5), .5, .2), (.06, glass(74, .27, .5), .5, -.2)], .16, 13, .40),
    'open': (.62, [(i * .042, glass(m, .4), .34, -.5 + i * .25) for i, m in enumerate((74, 78, 81, 86, 90))]
             + [(i * .05, drop(70 + i * 5, .12), .2, .4 - i * .25) for i in range(4)], .28, 8, .46),
    'enter': (1.15, [(0, rush(.5), .5, 0)] + [(.26 + i * .035, glass(m, .7), .3, -.5 + i * .2) for i, m in enumerate((62, 69, 74, 78, 81, 86))],
              .35, 6, .50),
    # A rush of wind that climbs, then a chord of glass that opens
    'mega': (1.7, [(0, rush(.62), .55, 0)] + [(.05 + i * .045, drop(58 + i * 3, .16, 9), .22, -.6 + i * .13) for i in range(10)]
             + [(.52, glass(m, 1.1), .30, -.6 + i * .2) for i, m in enumerate((50, 57, 62, 69, 74, 78, 81))]
             + [(.60 + i * .05, glass(m, .7), .22, .6 - i * .17) for i, m in enumerate((86, 90, 93, 98, 102, 105, 110))], .45, 4.5, .55),
}
for name, (length, parts, wet, decay, peak) in SOUNDS.items():
    x = room(mix(length, parts), wet, decay)
    x *= np.clip((length - np.arange(len(x)) / R) / .04, 0, 1)[:, None]
    x *= peak / np.abs(x).max()
    subprocess.run(['ffmpeg', '-y', '-loglevel', 'error', '-f', 's16le', '-ar', str(R), '-ac', '2', '-i', '-', '-c:a', 'libvorbis',
                    '-q:a', '5', f'{sys.argv[1]}/{name}.ogg'], input=(x * 32767).astype('<i2').tobytes(), check=True)
    print(name, length, 'ends at', round(float(np.abs(x[-20:]).max()), 4))
