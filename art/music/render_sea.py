#!/usr/bin/env python3
# Copyright 2026 Alizé contributors. GPLv2 or any later version.
"""The opening theme of the sea (assets/title/theme-sea.m4a): an original piece, all of it made here.

96 to the minute, so that a bar is 120000 samples at 48 kHz. Two bars of introduction, 24 bars, and
the first two again: the loop goes from bar 5 to bar 29, where what still rings is the same.
"""
import subprocess
import sys

import numpy as np
from scipy.signal import butter, fftconvolve, lfilter, sosfilt

R = 48000
BEAT = 30000
BAR = 4 * BEAT
INTRO, BODY, AGAIN = 2, 24, 2
N = (INTRO + BODY + AGAIN) * BAR + 2 * R
rng = np.random.default_rng(20261224)
buses = {k: np.zeros((N + 6 * R, 2)) for k in ('dry', 'wet')}


def hz(m):
    return 440.0 * 2 ** ((m - 69) / 12)


def put(sound, at, gain, pan=0.0, wet=0.4):
    at = int(at)
    if sound.ndim == 1:
        a = (pan + 1) * np.pi / 4
        sound = np.stack([sound * np.cos(a), sound * np.sin(a)], 1) * 1.2
    end = min(at + len(sound), len(buses['dry']))
    if at < 0 or end <= at:
        return
    buses['dry'][at:end] += sound[:end - at] * gain * (1 - wet * 0.4)
    buses['wet'][at:end] += sound[:end - at] * gain * wet


def env(n, attack, release, hold=None):
    t = np.arange(n) / R
    e = np.minimum(1, t / max(attack, 1e-4))
    left = (n / R) - t
    return e * np.clip(left / max(release, 1e-4), 0, 1) ** 1.5


cache = {}


def harp(m, dur=2.6):
    key = ('harp', m)
    if key not in cache:
        n = int(dur * R)
        t = np.arange(n) / R
        f = hz(m)
        s = np.zeros(n)
        for k in range(1, 9):
            fk = f * k * (1 + 0.00018 * k * k)
            if fk > 15000:
                break
            s += np.sin(2 * np.pi * fk * t + k) * np.exp(-t * (1.5 + 0.9 * k) * (f / 330) ** 0.35) / k ** 1.25 * (1 if k % 5 else .3)
        s += sosfilt(butter(2, [1500, 6000], 'band', fs=R, output='sos'), np.random.default_rng(m).normal(size=n)) * np.exp(-t * 160) * .5
        cache[key] = s * np.minimum(1, t / .0015) * np.clip((dur - t) / .3, 0, 1) * .5
    return cache[key]


def bell(m, dur=3.2):
    key = ('bell', m)
    if key not in cache:
        t = np.arange(int(dur * R)) / R
        f = hz(m)
        s = np.sin(2 * np.pi * f * t + 1.4 * np.exp(-t * 7) * np.sin(2 * np.pi * f * 3.5 * t)) * np.exp(-t * 2.3)
        s += .35 * np.sin(2 * np.pi * f * 2.76 * t) * np.exp(-t * 5)
        cache[key] = s * np.clip((dur - t) / .4, 0, 1) * .4
    return cache[key]


def marimba(m):
    key = ('mar', m)
    if key not in cache:
        t = np.arange(int(.9 * R)) / R
        f = hz(m)
        s = np.sin(2 * np.pi * f * t) * np.exp(-t * 6.5) + .32 * np.sin(2 * np.pi * f * 3.93 * t) * np.exp(-t * 20)
        s += .1 * np.sin(2 * np.pi * f * 9.2 * t) * np.exp(-t * 45)
        cache[key] = s * np.minimum(1, t / .001) * np.clip((.9 - t) / .1, 0, 1) * .6
    return cache[key]


def flute(m, beats, before=None):
    n = int(beats * BEAT + .16 * R)
    t = np.arange(n) / R
    f = np.full(n, hz(m))
    if before is not None:  # slides a little from the note before
        f = f * 2 ** ((before - m) / 12 * .5 * np.exp(-t * 55))
    vib = np.clip((t - .22) / .35, 0, 1) * .0052 * np.sin(2 * np.pi * 5.1 * t)
    p = 2 * np.pi * np.cumsum(f * (1 + vib)) / R
    trem = 1 + np.clip((t - .22) / .35, 0, 1) * .10 * np.sin(2 * np.pi * 5.1 * t + .6)
    s = np.sin(p) + .34 * np.sin(2 * p + .3) + .13 * np.sin(3 * p) + .05 * np.sin(4 * p)
    air = sosfilt(butter(2, [hz(m) * .8, min(hz(m) * 3.2, 14000)], 'band', fs=R, output='sos'), rng.normal(size=n))
    s = s * trem + air * (.10 + .4 * np.exp(-t * 28))
    return s * env(n, .045, .17) * .42


def horn(m, beats):
    n = int(beats * BEAT + .22 * R)
    t = np.arange(n) / R
    f = hz(m) * (1 + .003 * np.clip((t - .3) / .4, 0, 1) * np.sin(2 * np.pi * 4.6 * t))
    p = 2 * np.pi * np.cumsum(f) / R
    bright = .35 + .65 * np.minimum(1, t / .16)
    s = sum(np.sin(k * p + .2 * k) / k ** (1.9 - .5 * bright) for k in range(1, 9))
    return s * env(n, .07, .24) * .24


def strings(notes, beats, bright=2200, attack=.5):
    n = int(beats * BEAT + .7 * R)
    t = np.arange(n) / R
    out = np.zeros((n, 2))
    for m in notes:
        for d, pan in ((-7, -.8), (-3, .5), (2, -.4), (6, .85)):
            f = hz(m) * 2 ** (d / 1200) * (1 + .0016 * np.sin(2 * np.pi * (4.7 + d * .05) * t + d + m))
            p = np.cumsum(f) / R + rng.random()
            saw = 2 * (p % 1) - 1
            a = (pan + 1) * np.pi / 4
            out[:, 0] += saw * np.cos(a)
            out[:, 1] += saw * np.sin(a)
    out = sosfilt(butter(3, bright, fs=R, output='sos'), out, axis=0)
    out = sosfilt(butter(1, 150, 'high', fs=R, output='sos'), out, axis=0)
    return out * env(n, attack, .7)[:, None] / (len(notes) ** .6) * .085


def bass(m, beats):
    n = int(beats * BEAT + .1 * R)
    t = np.arange(n) / R
    p = 2 * np.pi * hz(m) * t
    s = np.sin(p) + .38 * np.sin(2 * p) * np.exp(-t * 2.2) + .14 * np.sin(3 * p) * np.exp(-t * 4)
    return s * env(n, .012, .14) * (.55 + .45 * np.exp(-t * 2)) * .5


def drum(f0=62, dur=.9):
    t = np.arange(int(dur * R)) / R
    p = 2 * np.pi * np.cumsum(f0 * (1 + 1.1 * np.exp(-t * 34))) / R
    s = np.sin(p) * np.exp(-t * 5.2)
    return s + sosfilt(butter(2, 900, fs=R, output='sos'), rng.normal(size=len(t))) * np.exp(-t * 60) * .7


def shaker():
    t = np.arange(int(.09 * R)) / R
    return sosfilt(butter(2, 5500, 'high', fs=R, output='sos'), rng.normal(size=len(t))) * np.minimum(1, t / .012) * np.exp(-t * 42) * .3


def cymbal(dur, swell):
    n = int(dur * R)
    t = np.arange(n) / R
    s = sosfilt(butter(2, 3800, 'high', fs=R, output='sos'), rng.normal(size=(n, 2)), axis=0)
    e = (t / dur) ** 2.6 if swell else np.exp(-t * 1.7) * np.minimum(1, t / .003)
    return s * (e * np.clip((dur - t) / .02, 0, 1))[:, None] * .16


def wave(dur):
    n = int(dur * R)
    t = np.arange(n) / dur / R
    out = np.zeros((n, 2))
    for c in range(2):
        s = sosfilt(butter(1, 420, fs=R, output='sos'), rng.normal(size=n)) * 2.4
        h = sosfilt(butter(1, [900, 4200], 'band', fs=R, output='sos'), rng.normal(size=n))
        out[:, c] = (s + h * np.sin(np.pi * t) ** 3) * np.sin(np.pi * t) ** 1.6
    return out * .085


# Chords: bass, then the notes above. D major, with borrowed colours at the end
CH = {
    'D': (38, (62, 66, 69, 76)), 'A/C#': (37, (61, 64, 69, 76)), 'Bm7': (35, (62, 66, 69, 74)), 'G': (43, (62, 67, 71, 74)),
    'D/F#': (42, (62, 66, 69, 74)), 'Em7': (40, (62, 64, 67, 71)), 'A': (45, (61, 64, 69, 73)), 'Asus': (45, (62, 64, 69, 74)),
    'Gmaj7': (43, (62, 66, 71, 74)), 'F#m7': (42, (61, 64, 69, 73)), 'Bm': (35, (62, 66, 71, 74)), 'C/D': (38, (60, 64, 67, 74)),
    'G/B': (35, (62, 67, 71, 74)), 'Gm/Bb': (34, (62, 67, 70, 74)), 'D/A': (45, (62, 66, 69, 74)), 'A7': (45, (61, 64, 67, 73)),
}
A = ['D', 'A/C#', 'Bm7', 'G', 'D/F#', 'Em7', 'G', ('Asus', 'A')]
B = ['Gmaj7', 'A', 'F#m7', 'Bm', 'Em7', 'F#m7', 'G', ('Asus', 'A')]
C = ['D', 'C/D', 'G/B', 'Gm/Bb', 'D/A', 'Bm7', ('Em7', 'A7'), 'D']
SONG = A + B + C
_ = None
TUNE = [
    [(69, 1.5), (74, .5), (78, 1.5), (76, .5)], [(76, 2), (73, 1), (69, 1)], [(71, 1.5), (74, .5), (78, 1), (81, 1)],
    [(79, 1), (78, .5), (76, .5), (74, 2)], [(78, 1.5), (79, .5), (81, 1.5), (86, .5)], [(83, 1.5), (81, .5), (79, 2)],
    [(79, 1), (81, .5), (83, .5), (81, 1), (79, 1)], [(76, 3), (_, 1)],
    [(83, 1.5), (81, .5), (78, 2)], [(81, 1.5), (79, .5), (76, 2)], [(81, 1), (85, 1), (88, 1.5), (85, .5)], [(86, 3), (85, .5), (83, .5)],
    [(79, 1), (83, 1), (86, 1.5), (83, .5)], [(85, 1.5), (81, .5), (78, 2)], [(79, .5), (81, .5), (83, 1), (86, 1), (88, 1)], [(85, 3), (_, 1)],
    [(78, 1.5), (81, .5), (86, 2)], [(88, 1.5), (86, .5), (84, 1), (79, 1)], [(83, 1), (86, 1), (83, 1), (79, 1)], [(82, 2), (79, 1), (74, 1)],
    [(78, 1.5), (81, .5), (86, 1), (88, 1)], [(86, 2), (85, .5), (83, .5), (81, 1)], [(79, 1), (78, 1), (76, 1), (73, 1)], [(74, 3), (_, 1)],
]


def parts(chord):
    return [(chord, 4)] if isinstance(chord, str) else [(chord[0], 2), (chord[1], 2)]


def bar(k, at):
    global rng
    rng = np.random.default_rng(1000 + k)  # a bar sounds the same each time it comes
    part = k // 8
    full = part == 2
    # Harmony, bass, harp
    pos = 0
    for name, beats in parts(SONG[k]):
        low, notes = CH[name]
        start = at + pos * BEAT
        put(strings(notes, beats, (1700, 2300, 3300)[part], .45 if part < 2 else .22), start - .05 * R, (.62, .85, 1.12)[part], 0, .55)
        if k >= 4:
            put(bass(low, 2.5 if beats == 4 else 1.8), start, .60)
            if beats == 4:
                put(bass(low + (12 if k % 2 else 7), 1.3), start + 2.5 * BEAT, .42)
        else:
            put(bass(low, beats), start, .45)
        up = sorted(set(notes) | {notes[0] + 12, notes[1] + 12, notes[2] + 12})
        order = [0, 2, 4, 5, 3, 5, 4, 2] if part != 1 else [0, 3, 2, 5, 4, 6, 5, 3]
        for i in range(int(beats * 2)):
            m = up[order[i % 8] % len(up)]
            put(harp(m), start + i * BEAT / 2 + rng.integers(-250, 250), (.34 if i % 4 else .44) * (1, 1, .85)[part], -.35 + .1 * (i % 8), .5)
        if part >= 1:
            for i in range(int(beats * 4)):
                if (i * 5) % 16 in (0, 3, 5, 8, 10, 13):
                    put(marimba(up[(i * 3 + k) % 4] + 12), start + i * BEAT / 4, .13 if part == 1 else .17, .45, .35)
        pos += beats
    # The tune: a flute, then a horn under it
    pos, before = 0, None
    for m, beats in TUNE[k]:
        if m is not None:
            start = at + pos * BEAT
            put(flute(m, beats, before), start, (.50, .56, .60)[part], .08, .5)
            if part == 2:
                put(horn(m - 12, beats), start, .50, -.25, .55)
            elif part == 1:
                put(horn(m - 9 if (m - 9) % 12 in (2, 4, 6, 7, 9, 11, 1) else m - 8, beats), start, .16, -.3, .6)
            before = m
        pos += beats
    # Light on the water
    for i in ((1.75, 3.25) if part == 0 else (.75, 2.25, 3.5)):
        n = CH[parts(SONG[k])[0][0]][1]
        put(bell(n[int(i * 4 + k) % 4] + 24), at + i * BEAT, .085, .6 if int(i * 4) % 2 else -.6, .75)
    # Rhythm
    if k >= 4:
        for i in range(16):
            put(shaker(), at + i * BEAT / 4 + (900 if i % 2 else 0), (.34 if i % 4 == 2 else .15) * (.7, .9, 1.1)[part], .3, .15)
    if part >= 1 or k >= 6:
        for i, g in ((0, 1), (1.5, .45), (2.5, .65)) + (((3.5, .5), (3.75, .38)) if full else ()):
            put(drum(58 if i in (0, 2.5) else 74), at + i * BEAT, .46 * g * (.7, .85, 1.15)[part], 0 if i == 0 else .2, .3)
    if k % 8 == 7:
        put(cymbal(2.4, True), at + BAR - 2.4 * R, .8, 0, .5)
    if k in (8, 16):
        put(cymbal(3.5, False), at, .75, 0, .5)
    if k % 4 == 0:
        put(wave(9), at, .55, 0, .2)


def main(out):
    put(wave(7), 0, 1.3, 0, .25)
    # The introduction: the harp climbs out of the water, the light spreads
    for i, m in enumerate((38, 45, 50, 54, 57, 62, 64, 66, 69, 74, 76, 78, 81, 86, 88, 90)):
        put(harp(m, 2.6), .30 * R + i * BEAT * .235 + 60 * i * i, .30 + .014 * i, -.6 + i * .075, .6)
    put(strings((50, 57, 62, 66), 8, 1500, 2.2), 0, 1.0, 0, .6)
    put(bell(86), .95 * R, .30, 0, .8)
    put(bell(93), .97 * R, .18, .3, .8)
    put(drum(48, 1.6), .95 * R, .80, 0, .5)
    put(cymbal(4, False), .95 * R, .65, 0, .6)
    put(strings((57, 61, 64, 69), 4, 2200, .8), BAR + 2 * BEAT - .1 * R, .7, 0, .6)
    for i, m in enumerate((69, 73, 76, 81, 85, 88)):
        put(harp(m), BAR + (2 + i / 3) * BEAT, .34, -.3 + .1 * i, .6)
    put(cymbal(2.2, True), 2 * BAR - 2.2 * R, .8, 0, .5)
    for k in range(BODY + AGAIN):
        bar(k % BODY, (INTRO + k) * BAR)
    # A hall
    n = int(2.9 * R)
    t = np.arange(n) / R
    wet = np.zeros_like(buses['wet'])
    for c in range(2):
        ir = rng.normal(size=n) * np.exp(-t * 2.5) * np.minimum(1, t / .02)
        ir = sosfilt(butter(1, 5200, fs=R, output='sos'), ir)
        ir = sosfilt(butter(1, 220, 'high', fs=R, output='sos'), ir)
        ir /= np.sqrt((ir ** 2).sum())
        wet[:, c] = fftconvolve(buses['wet'][:, c], ir)[:len(wet)]
    mix = buses['dry'] + wet * .85
    mix = sosfilt(butter(2, 28, 'high', fs=R, output='sos'), mix, axis=0)
    mix = mix[:N]
    # Even, never harsh
    level = np.sqrt(lfilter([1 - .99992], [1, -.99992], (mix ** 2).mean(1)))
    mix = mix / (1 + 1.6 * np.maximum(0, level - np.percentile(level, 55)) / np.percentile(level, 95))[:, None]
    mix = np.tanh(mix / np.percentile(np.abs(mix), 99.93) * .86) * .44
    fade = np.ones(N)
    fade[-R:] = np.linspace(1, 0, R)
    mix *= fade[:, None]
    raw = (mix * 32767).astype('<i2').tobytes()
    subprocess.run(['ffmpeg', '-y', '-loglevel', 'error', '-f', 's16le', '-ar', str(R), '-ac', '2', '-i', '-',
                    '-c:a', 'aac', '-b:a', '160k', out], input=raw, check=True)
    d = subprocess.run(['ffmpeg', '-loglevel', 'error', '-i', out, '-f', 's16le', '-'], capture_output=True).stdout
    a = np.frombuffer(d, '<i2').reshape(-1, 2)
    first = int(np.argmax((np.abs(a.astype(int)) >= 104).any(1)))
    s, e = (INTRO + AGAIN) * BAR, (INTRO + BODY + AGAIN) * BAR
    # What comes just before the two ends of the loop must be the same
    x, y = a[s - R:s].astype(float), a[e - R:e].astype(float)
    print('frames', len(a), 'first', first, 'loop', s, e, 'peak', np.abs(a).max(), 'rms', round(np.sqrt((a.astype(float) ** 2).mean())),
          'loop match', round(float(np.corrcoef(x.ravel(), y.ravel())[0, 1]), 3), 'jump', np.abs(a[e - 1].astype(int) - a[s].astype(int)))


main(sys.argv[1])
