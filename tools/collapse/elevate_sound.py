#!/usr/bin/env python3
# elevate_sound.py - Klang beim Hochrichten in den Steilfeuermodus (modrocketfx::onElevate; Nutzer 11.12. 03:54 "Beim nach oben Richten
# sollen sie einen hochqualitativen Sound abspielen. So wie sich das eben anhoert, wenn eine schwere Batterieeinheit von Elektromotoren
# bewegt wird"). Ausgabe: data/base/audio/mod/modarty_elevate.ogg (mono, 44,1 kHz, Vorbis), synthetisiert:
#   Relais-Klick, zwei Elektromotoren laufen an (Heulen steigt, leicht verstimmt -> Schwebung), Getriebe-Brummen mit Zahneingriff,
#   Last (die Batterie hebt sich: Ton sinkt etwas, Rumpeln), Motoren laufen aus, Hydraulik-Zischen, Endanschlag (schwerer Metall-Klonk)
#   und Verriegelung (zwei Klicks).
import os, subprocess, sys, tempfile
import numpy as np
from scipy.io import wavfile
from scipy.signal import butter, sosfilt

SR = 44100
ROOT = sys.argv[1] if len(sys.argv) > 1 else os.path.abspath(os.path.join(os.path.dirname(__file__), '..', '..'))
OUT = os.path.join(ROOT, 'data/base/audio/mod')
rng = np.random.default_rng(2981)


def band(x, lo, hi, order=4):
    return sosfilt(butter(order, [lo, hi], btype='band', fs=SR, output='sos'), x)


def low(x, f, order=4):
    return sosfilt(butter(order, f, btype='low', fs=SR, output='sos'), x)


def click(t, at, f=2600, dec=0.006, amp=0.5):
    tt = np.clip(t - at, 0, None)
    return np.sin(2 * np.pi * f * tt) * np.exp(-tt / dec) * (t >= at) * amp


def clonk(t, at, amp=1.0):
    tt = np.clip(t - at, 0, None)
    out = np.zeros_like(t)
    for ratio, a, dec in ((1.0, 1.0, 0.09), (2.3, 0.6, 0.06), (3.9, 0.35, 0.04), (6.1, 0.2, 0.025)):
        out += np.sin(2 * np.pi * 140 * ratio * tt + ratio) * a * np.exp(-tt / dec)
    n = band(rng.standard_normal(len(t)), 200, 3000) * np.exp(-tt / 0.02) * 0.6
    return (out + n) * (t >= at) * amp


def elevate(T=2.1):
    t = np.arange(int(SR * T)) / SR
    n = rng.standard_normal(len(t))
    run0, run1 = 0.08, 1.55
    # Drehzahlverlauf: Anlauf, unter Last leicht sinkend, Auslauf
    up = np.clip((t - run0) / 0.25, 0, 1) ** 0.7
    down = np.clip((run1 + 0.25 - t) / 0.25, 0, 1)
    rpm = up * down * (1 - 0.08 * np.clip((t - 0.5) / 0.8, 0, 1))
    out = np.zeros_like(t)
    for base, det, amp in ((410.0, 1.0, 0.5), (410.0, 1.013, 0.4)):   # zwei Motoren, leicht verstimmt
        f = base * det * (0.35 + 0.65 * rpm)
        ph = 2 * np.pi * np.cumsum(f) / SR
        out += (np.sin(ph) + 0.4 * np.sin(2 * ph) + 0.2 * np.sin(3 * ph + 0.5)) * amp * rpm
    # Getriebe: Zahneingriff (raue Brummfrequenz ~ 1/7 der Motordrehzahl) + Rattern
    fg = 410 / 7 * (0.35 + 0.65 * rpm)
    phg = 2 * np.pi * np.cumsum(fg) / SR
    gear = np.sign(np.sin(phg)) * 0.25 * rpm
    gear = low(gear, 900)
    rattle = band(n, 600, 2500) * (0.5 + 0.5 * np.sin(phg * 3)) * 0.12 * rpm
    rumble = low(n, 160) * 0.9 * rpm
    hyd = band(n, 2500, 9000) * np.clip((t - 1.35) / 0.1, 0, 1) * np.exp(-np.clip(t - 1.45, 0, None) / 0.25) * 0.25
    out = out * 0.55 + gear + rattle + rumble + hyd
    out += click(t, 0.02, 2900, 0.005, 0.6) + click(t, 0.05, 2200, 0.004, 0.4)          # Relais
    out += clonk(t, run1 + 0.2, 1.3)                                                      # Endanschlag
    out += click(t, run1 + 0.38, 3200, 0.004, 0.5) + click(t, run1 + 0.46, 2800, 0.004, 0.45)   # Verriegelung
    out = out / np.max(np.abs(out)) * 0.92
    out *= np.clip((T - t) / 0.1, 0, 1)
    return out


def save(name, x):
    os.makedirs(OUT, exist_ok=True)
    with tempfile.TemporaryDirectory() as d:
        wav = os.path.join(d, name + '.wav')
        wavfile.write(wav, SR, (x * 32767).astype(np.int16))
        subprocess.run(['ffmpeg', '-v', 'error', '-y', '-i', wav, '-c:a', 'libvorbis', '-q:a', '6', os.path.join(OUT, name + '.ogg')], check=True)
    print(name)


if __name__ == '__main__':
    save('modarty_elevate', elevate())
