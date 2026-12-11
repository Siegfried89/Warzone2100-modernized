#!/usr/bin/env python3
# splash_sounds.py - Klaenge fuer Granaten-Einschlaege im Wasser (modwatersplash; Nutzer 11.12. 03:54 "spektakulaer").
# Ausgabe: data/base/audio/mod/modsplash_{medium,heavy}.ogg (mono, 44,1 kHz, Vorbis). Alles synthetisiert:
#   Aufschlag (dumpfer Schlag + Rauschstoss), aufsteigende Wassersaeule (rauschendes Zischen), herabprasselnde Tropfen (viele kurze
#   Plopp-Laute mit fallender Tonhoehe), beim schweren Einschlag zusaetzlich tiefes Wummern und lang ausrauschender Regen.
import os, subprocess, sys, tempfile
import numpy as np
from scipy.io import wavfile
from scipy.signal import butter, sosfilt

SR = 44100
ROOT = sys.argv[1] if len(sys.argv) > 1 else os.path.abspath(os.path.join(os.path.dirname(__file__), '..', '..'))
OUT = os.path.join(ROOT, 'data/base/audio/mod')
rng = np.random.default_rng(2979)


def t_of(sec):
    return np.arange(int(SR * sec)) / SR


def band(x, lo, hi, order=4):
    return sosfilt(butter(order, [lo, hi], btype='band', fs=SR, output='sos'), x)


def low(x, f, order=4):
    return sosfilt(butter(order, f, btype='low', fs=SR, output='sos'), x)


def high(x, f, order=4):
    return sosfilt(butter(order, f, btype='high', fs=SR, output='sos'), x)


def plops(t, n, t0, t1, f_lo, f_hi, amp):
    out = np.zeros_like(t)
    for _ in range(n):
        st = rng.uniform(t0, t1) ** 1.0
        i0 = int(st * SR)
        L = int(SR * rng.uniform(0.012, 0.04))
        if i0 + L >= len(t):
            continue
        tt = np.arange(L) / SR
        f = rng.uniform(f_lo, f_hi)
        ph = 2 * np.pi * np.cumsum(f * (1 + 0.9 * tt / tt[-1])) / SR   # Tropfen: Ton steigt kurz an
        e = np.exp(-tt / (L / SR / 4)) * (1 - np.exp(-tt * 3000))
        out[i0:i0 + L] += np.sin(ph) * e * amp * rng.uniform(0.3, 1.0)
    return out


def splash(T, heavy):
    t = t_of(T)
    n = rng.standard_normal(len(t))
    # Aufschlag: Rauschstoss (breit) + dumpfer Schlag
    hit = band(n, 300, 6000) * np.exp(-t / 0.05) * 0.9
    thump_f = 55 if heavy else 80
    thump = np.sin(2 * np.pi * thump_f * t * (1 - 0.3 * t)) * np.exp(-t / (0.35 if heavy else 0.18)) * (1.0 if heavy else 0.6)
    # aufsteigende Saeule: Zischen, das anschwillt und abklingt
    rise = 0.45 if heavy else 0.3
    hiss_env = np.clip(t / 0.04, 0, 1) * np.exp(-np.maximum(t - rise, 0) / (0.9 if heavy else 0.5))
    hiss = high(band(n, 900, 9000), 700) * hiss_env * 0.45
    # Wasser faellt zurueck: Rauschen (breiter Regen) + viele Tropfen
    fall0 = rise + (0.35 if heavy else 0.2)
    rain_env = np.clip((t - fall0) / 0.25, 0, 1) * np.exp(-np.maximum(t - fall0 - 0.3, 0) / (1.4 if heavy else 0.7))
    rain = band(n, 1500, 7000) * rain_env * (0.35 if heavy else 0.25)
    drops = plops(t, 260 if heavy else 110, fall0, min(T - 0.05, fall0 + (2.6 if heavy else 1.2)), 500, 1600, 0.16)
    out = hit + thump + hiss + rain + drops
    if heavy:   # tiefes Wummern (Druckwelle unter Wasser)
        rumble = low(n, 120) * np.exp(-t / 0.9) * 2.2
        out += rumble
    out = out / np.max(np.abs(out)) * 0.92
    fade = np.clip((T - t) / 0.3, 0, 1)
    return out * fade


def save(name, x):
    os.makedirs(OUT, exist_ok=True)
    with tempfile.TemporaryDirectory() as d:
        wav = os.path.join(d, name + '.wav')
        wavfile.write(wav, SR, (x * 32767).astype(np.int16))
        subprocess.run(['ffmpeg', '-v', 'error', '-y', '-i', wav, '-c:a', 'libvorbis', '-q:a', '6', os.path.join(OUT, name + '.ogg')], check=True)
    print(name)


if __name__ == '__main__':
    save('modsplash_medium', splash(2.2, False))
    save('modsplash_heavy', splash(4.2, True))
