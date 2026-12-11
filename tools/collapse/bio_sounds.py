#!/usr/bin/env python3
# bio_sounds.py - Klang des Bio-Schleimwerfers (Nutzer 11.12. 03:54 Biowaffe wie in Red Alert 2). Ausgabe: data/base/audio/mod/modbio_spray.ogg
# (mono, 44,1 kHz, Vorbis): Druckstoss mit Zischen, zaeh blubbernder Schleimstrahl (tiefe Gluckser mit steigender Tonhoehe), nasses Klatschen.
import os, subprocess, sys, tempfile
import numpy as np
from scipy.io import wavfile
from scipy.signal import butter, sosfilt

SR = 44100
ROOT = sys.argv[1] if len(sys.argv) > 1 else os.path.abspath(os.path.join(os.path.dirname(__file__), '..', '..'))
OUT = os.path.join(ROOT, 'data/base/audio/mod')
rng = np.random.default_rng(2982)


def band(x, lo, hi, order=4):
    return sosfilt(butter(order, [lo, hi], btype='band', fs=SR, output='sos'), x)


def low(x, f, order=4):
    return sosfilt(butter(order, f, btype='low', fs=SR, output='sos'), x)


T = 1.3
t = np.arange(int(SR * T)) / SR
n = rng.standard_normal(len(t))
env = np.clip(t / 0.03, 0, 1) * np.clip((1.0 - t) / 0.35, 0, 1)
hiss = band(n, 1200, 7000) * env * 0.35
body = low(n, 500) * env * 0.9
glug = np.zeros_like(t)
for _ in range(38):
    st = rng.uniform(0.02, 0.95)
    i0 = int(st * SR); L = int(SR * rng.uniform(0.025, 0.07))
    if i0 + L >= len(t):
        continue
    tt = np.arange(L) / SR
    f0 = rng.uniform(140, 320)
    ph = 2 * np.pi * np.cumsum(f0 * (1 + 1.4 * tt / tt[-1])) / SR
    e = np.clip(np.sin(np.pi * tt / tt[-1]), 0, None) ** 1.5
    glug[i0:i0 + L] += np.sin(ph) * e * rng.uniform(0.3, 0.8)
splat = band(n, 300, 2500) * np.exp(-np.clip(t - 1.0, 0, None) / 0.06) * (t > 1.0) * 0.7
x = hiss + body + glug * 0.7 + splat
x = x / np.max(np.abs(x)) * 0.9 * np.clip((T - t) / 0.08, 0, 1)
os.makedirs(OUT, exist_ok=True)
with tempfile.TemporaryDirectory() as d:
    wav = os.path.join(d, 'b.wav')
    wavfile.write(wav, SR, (x * 32767).astype(np.int16))
    subprocess.run(['ffmpeg', '-v', 'error', '-y', '-i', wav, '-c:a', 'libvorbis', '-q:a', '6', os.path.join(OUT, 'modbio_spray.ogg')], check=True)
print('modbio_spray')
