#!/usr/bin/env python3
# ricochet_sounds.py - Abprallton fuer Kanonen-Granaten (modtracer; Nutzer 11.12. 03:54 "mit einem Abprallton der es in sich hat und
# realistisch ist"). Ausgabe: data/base/audio/mod/modricochet{1,2,3}.ogg (mono, 44,1 kHz, Vorbis), alles synthetisiert:
#   harter Metallschlag (unharmonische Teiltoene einer Panzerplatte, kurz), heller Funken-Zisch, dann das typische singende
#   "Pjiuuu" der davonfliegenden Granate (Ton faellt, Lautstaerke schwillt kurz an und entfernt sich, leichtes Taumeln), Nachhall.
import os, subprocess, sys, tempfile
import numpy as np
from scipy.io import wavfile
from scipy.signal import butter, sosfilt

SR = 44100
ROOT = sys.argv[1] if len(sys.argv) > 1 else os.path.abspath(os.path.join(os.path.dirname(__file__), '..', '..'))
OUT = os.path.join(ROOT, 'data/base/audio/mod')


def band(x, lo, hi, order=4):
    return sosfilt(butter(order, [lo, hi], btype='band', fs=SR, output='sos'), x)


def low(x, f, order=4):
    return sosfilt(butter(order, f, btype='low', fs=SR, output='sos'), x)


def reverb(x, rng, length=0.9, mix=0.22):
    L = int(SR * length)
    ir = rng.standard_normal(L) * np.exp(-np.arange(L) / SR / (length / 5))
    ir = low(ir, 5000)
    wet = np.convolve(x, ir)[:len(x)]
    wet /= np.max(np.abs(wet)) + 1e-9
    return x * (1 - mix) + wet * mix * np.max(np.abs(x))


def ricochet(seed, T, f0, f1, whine_len):
    rng = np.random.default_rng(seed)
    t = np.arange(int(SR * T)) / SR
    n = rng.standard_normal(len(t))
    # Metallschlag: unharmonische Teiltoene (Platte), sehr kurz
    clang = np.zeros_like(t)
    for ratio, amp, dec in ((1.0, 1.0, 0.05), (2.76, 0.7, 0.035), (5.40, 0.45, 0.025), (8.93, 0.3, 0.018), (13.3, 0.2, 0.012)):
        f = 620 * ratio * rng.uniform(0.97, 1.03)
        clang += np.sin(2 * np.pi * f * t + rng.uniform(0, 6)) * amp * np.exp(-t / dec)
    crack = band(n, 1500, 12000) * np.exp(-t / 0.012) * 1.6
    # Funken-Zisch
    hiss = band(n, 4000, 14000) * np.exp(-t / 0.09) * 0.35
    # singende Granate: Ton faellt (Doppler), Taumeln als Vibrato, Lautstaerke schwillt an und entfernt sich
    t0 = 0.02
    tw = np.clip(t - t0, 0, None)
    k = np.clip(tw / whine_len, 0, 1)
    f = f0 * (f1 / f0) ** (k ** 0.8)
    f *= 1 + 0.035 * np.sin(2 * np.pi * rng.uniform(9, 15) * tw)          # Taumeln
    ph = 2 * np.pi * np.cumsum(f) / SR
    tone = np.sin(ph) + 0.35 * np.sin(2 * ph + 0.7) + 0.15 * np.sin(3 * ph)
    whoosh = band(n, 1800, 7000) * 0.25
    amp = np.clip(tw / 0.03, 0, 1) * (1 - k) ** 1.6 * (1 + 0.6 * np.exp(-((k - 0.15) / 0.12) ** 2))
    whine = (tone * 0.55 + whoosh) * amp * (t > t0)
    out = clang * 0.55 + crack + hiss + whine
    out = reverb(out, rng)
    out = out / np.max(np.abs(out)) * 0.93
    out *= np.clip((T - t) / 0.08, 0, 1)
    return out


def save(name, x):
    os.makedirs(OUT, exist_ok=True)
    with tempfile.TemporaryDirectory() as d:
        wav = os.path.join(d, name + '.wav')
        wavfile.write(wav, SR, (x * 32767).astype(np.int16))
        subprocess.run(['ffmpeg', '-v', 'error', '-y', '-i', wav, '-c:a', 'libvorbis', '-q:a', '6', os.path.join(OUT, name + '.ogg')], check=True)
    print(name)


if __name__ == '__main__':
    save('modricochet1', ricochet(1, 1.2, 3400, 900, 0.85))
    save('modricochet2', ricochet(2, 1.0, 2900, 1100, 0.6))
    save('modricochet3', ricochet(3, 1.4, 3900, 700, 1.05))
