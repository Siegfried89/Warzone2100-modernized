#!/usr/bin/env python3
# Eigene Sci-Fi-Klaenge fuer das 3D-Ladekabel (Collapse Protocol): Traktorstrahl, Anklappen mit Funken, Auswerfen.
# Ausgabe: data/base/audio/mod/modcable_{beam,clamp,release}.ogg (mono, 44,1 kHz, Vorbis)
import os, subprocess, sys, tempfile
import numpy as np
from scipy.io import wavfile
from scipy.signal import butter, sosfilt

SR = 44100
ROOT = sys.argv[1] if len(sys.argv) > 1 else __import__('os').path.abspath(__import__('os').path.join(__import__('os').path.dirname(__file__), '..', '..'))
OUT = os.path.join(ROOT, 'data/base/audio/mod')
rng = np.random.default_rng(2921)


def t_of(sec):
    return np.arange(int(SR * sec)) / SR


def band(x, lo, hi, order=4):
    return sosfilt(butter(order, [lo, hi], btype='band', fs=SR, output='sos'), x)


def low(x, f, order=4):
    return sosfilt(butter(order, f, btype='low', fs=SR, output='sos'), x)


def high(x, f, order=4):
    return sosfilt(butter(order, f, btype='high', fs=SR, output='sos'), x)


def env(t, a, d_start, d_len):
    e = np.clip(t / a, 0, 1) ** 1.5
    rel = np.clip(1 - (t - d_start) / d_len, 0, 1) ** 2
    return e * np.where(t < d_start, 1.0, rel)


def sweep_osc(t, f0, f1, curve=1.6, harmonics=7, detune=0.0):
    f = f0 + (f1 - f0) * (t / t[-1]) ** curve
    f = f * (1 + detune)
    ph = 2 * np.pi * np.cumsum(f) / SR
    out = np.zeros_like(t)
    for h in range(1, harmonics + 1):
        out += np.sin(h * ph + rng.uniform(0, 6.28)) / h ** 1.15
    return out


def beam():
    T = 1.15
    t = t_of(T)
    e = env(t, 0.07, 0.8, 0.35)
    # Kern: ansteigender Ton, dreifach verstimmt (Chorus), Tiefpass oeffnet sich
    core = sum(sweep_osc(t, 150, 430, detune=d) for d in (-0.009, 0.0, 0.011)) / 3
    opened = np.zeros_like(core)
    for i, (a, b) in enumerate(((0, 0.25), (0.25, 0.55), (0.55, 1.0))):
        seg = low(core, 600 + 2200 * b)
        w = np.clip((t / T - a) / (b - a + 1e-9), 0, 1)
        opened = opened * (1 - w) + seg * w if i else seg
    # Phaser-artiges Schweben
    lfo = 0.75 + 0.25 * np.sin(2 * np.pi * (5 + 9 * t / T) * t)
    # Funkeln: gefiltertes Rauschen, 24-Hz-moduliert
    shimmer = band(rng.standard_normal(len(t)), 4500, 9500) * (0.5 + 0.5 * np.sin(2 * np.pi * 24 * t)) ** 2
    # tiefes Wummern
    sub = np.sin(2 * np.pi * 52 * t) * (0.6 + 0.4 * np.sin(2 * np.pi * 7 * t))
    x = (opened * lfo * 0.75 + shimmer * 0.12 * (t / T) + sub * 0.35 * np.clip(1 - t / 0.6, 0, 1)) * e
    return x


def clamp():
    T = 0.85
    t = t_of(T)
    x = np.zeros_like(t)
    # mechanischer Schlag: tiefer Puls + kurzer Rauschstoss
    x += np.sin(2 * np.pi * 68 * t * (1 - 0.35 * t)) * np.exp(-t / 0.05) * 0.9
    x += low(rng.standard_normal(len(t)), 900) * np.exp(-t / 0.012) * 0.8
    # metallisches Nachklingen: unharmonische Teiltoene
    for f, dcy, a in ((1180, 0.32, 0.22), (1915, 0.24, 0.16), (2710, 0.18, 0.13), (3480, 0.14, 0.10), (4530, 0.09, 0.08), (6120, 0.06, 0.05)):
        x += np.sin(2 * np.pi * f * t + rng.uniform(0, 6.28)) * np.exp(-t / dcy) * a
    # magnetisches Einrasten: kurzes Brummen mit Obertoenen
    buzz = np.sign(np.sin(2 * np.pi * 118 * t)) * 0.5 + np.sin(2 * np.pi * 236 * t) * 0.3
    x += low(buzz, 2500) * np.clip(t / 0.01, 0, 1) * np.exp(-np.clip(t - 0.03, 0, None) / 0.06) * 0.28
    # Funken: Knistern mit abnehmender Dichte
    crackle = np.zeros_like(t)
    n = int(SR * 0.3)
    for i in range(90):
        p = int(abs(rng.normal(0, 0.09)) * SR)
        if p < n:
            L = rng.integers(20, 160)
            crackle[p:p + L] += rng.standard_normal(min(L, len(t) - p)) * rng.uniform(0.3, 1.0) * np.exp(-np.arange(min(L, len(t) - p)) / 40)
    x += high(crackle, 2200) * 0.55
    # elektrisches Zischen
    x += band(rng.standard_normal(len(t)), 3000, 8000) * np.exp(-t / 0.07) * 0.18
    return x


def release():
    T = 0.6
    t = t_of(T)
    x = np.zeros_like(t)
    # pneumatisches Zischen
    hiss = band(rng.standard_normal(len(t)), 1800, 7000)
    x += hiss * env(t, 0.01, 0.12, 0.35) * 0.45
    # kleines Klacken
    for f, dcy, a in ((1450, 0.08, 0.2), (2320, 0.06, 0.14), (3710, 0.04, 0.1)):
        x += np.sin(2 * np.pi * f * t + rng.uniform(0, 6.28)) * np.exp(-t / dcy) * a
    x += low(rng.standard_normal(len(t)), 1200) * np.exp(-t / 0.008) * 0.5
    # fallender Ton (Strahl/Spannung weg)
    x += sweep_osc(t, 520, 140, curve=0.7, harmonics=4) * env(t, 0.005, 0.05, 0.3) * 0.25
    return x


def write(name, x):
    x = x - np.mean(x)
    fade = int(SR * 0.01)
    x[-fade:] *= np.linspace(1, 0, fade)
    x = x / (np.max(np.abs(x)) + 1e-9) * 0.89   # -1 dBFS
    os.makedirs(OUT, exist_ok=True)
    with tempfile.TemporaryDirectory() as td:
        wav = os.path.join(td, name + '.wav')
        wavfile.write(wav, SR, (x * 32767).astype(np.int16))
        subprocess.run(['ffmpeg', '-v', 'error', '-y', '-i', wav, '-c:a', 'libvorbis', '-q:a', '6', os.path.join(OUT, name + '.ogg')], check=True)
    print(name, '%.2f s' % (len(x) / SR))


if __name__ == '__main__':
    write('modcable_beam', beam())
    write('modcable_clamp', clamp())
    write('modcable_release', release())
