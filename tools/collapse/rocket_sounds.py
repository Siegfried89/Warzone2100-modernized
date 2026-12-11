#!/usr/bin/env python3
# rocket_sounds.py - Abschussklang der Raketen und Lenkflugkoerper (Nutzer 11.12. 19:02 "Auch ein besserer Raketensound hinzufuegen. AAA Top
# Qualitaet wie in Supreme commander."). Synthetisiert, Schichten nach dem Gemini-Rat (ref/1212_0020/gemini_rat2.txt):
#   Zuenden: Klappe/Klick (0-50 ms) -> dumpfer Druckstoss (60-120 Hz) -> scharfes Zischen/Krachen (2-6 kHz)
#   Flug:    tiefes Grollen (80-200 Hz) + Schubstrahl-Rauschen (rosa) + leises Pfeifen der Luftstroemung; die Rakete beschleunigt und
#            entfernt sich -> das Rauschen wird erst lauter und heller (Schub), dann leiser und tiefer (Doppler beim Wegfliegen)
# Ausgabe: data/base/audio/mod/modrocket_launch.ogg (leichte Raketen, 1,9 s) und modmissile_launch.ogg (schwere Flugkoerper, 2,6 s),
# mono, 44,1 kHz, Vorbis.
import os, subprocess, sys, tempfile
import numpy as np
from scipy.io import wavfile
from scipy.signal import butter, sosfilt, lfilter

SR = 44100
ROOT = sys.argv[1] if len(sys.argv) > 1 else os.path.abspath(os.path.join(os.path.dirname(__file__), '..', '..'))
OUT = os.path.join(ROOT, 'data/base/audio/mod')


def band(x, lo, hi, order=4):
    return sosfilt(butter(order, [lo, hi], btype='band', fs=SR, output='sos'), x)


def low(x, f, order=4):
    return sosfilt(butter(order, f, btype='low', fs=SR, output='sos'), x)


def high(x, f, order=4):
    return sosfilt(butter(order, f, btype='high', fs=SR, output='sos'), x)


def pink(n, rng):
    # Voss-artig ueber ein einfaches IIR-Filter (Paul Kellett)
    w = rng.standard_normal(n)
    b = [0.049922035, -0.095993537, 0.050612699, -0.004408786]
    a = [1, -2.494956002, 2.017265875, -0.522189400]
    return lfilter(b, a, w)


def tv_lowpass(x, fc):
    """zeitveraenderlicher Tiefpass 1. Ordnung (fc je Abtastwert) - fuer Doppler/Entfernung"""
    y = np.zeros_like(x)
    acc = 0.0
    k = 1.0 - np.exp(-2 * np.pi * np.clip(fc, 20, SR * 0.45) / SR)
    for i in range(len(x)):
        acc += k[i] * (x[i] - acc)
        y[i] = acc
    return y


def env(t, pts):
    xs, ys = zip(*pts)
    return np.interp(t, xs, ys)


def launch(seed, dur, heavy):
    rng = np.random.default_rng(seed)
    n = int(dur * SR)
    t = np.arange(n) / SR
    out = np.zeros(n)
    # 1 Klappe/Verriegelung: zwei kurze metallische Klicks
    for at, f, a in ((0.000, 3100, 0.35), (0.018, 2200, 0.25)):
        tt = np.clip(t - at, 0, None)
        out += np.sin(2 * np.pi * f * tt) * np.exp(-tt / 0.004) * (t >= at) * a
        out += band(rng.standard_normal(n), 1500, 7000) * np.exp(-tt / 0.003) * (t >= at) * a * 0.6
    # 2 Druckstoss (Thump): abfallender Sinus 110 -> 55 Hz, dazu tiefes Rauschen
    t0 = 0.035
    tt = np.clip(t - t0, 0, None)
    fth = 55 + 60 * np.exp(-tt / 0.05)
    ph = 2 * np.pi * np.cumsum(fth) / SR
    thump = np.sin(ph) * np.exp(-tt / (0.16 if heavy else 0.11)) * (t >= t0)
    thump += low(rng.standard_normal(n), 180) * np.exp(-tt / 0.09) * (t >= t0) * 1.6
    out += thump * (1.25 if heavy else 0.95)
    # 3 Zuend-Krachen/Zischen 2-6 kHz (scharfer Einsatz)
    cr = band(rng.standard_normal(n), 1800, 6500) * np.exp(-tt / 0.045) * (t >= t0) * (1.0 - np.exp(-tt / 0.002))
    out += cr * 0.9
    # 4 Schubstrahl: rosa Rauschen, Einsatz nach 60 ms, schwillt mit der Beschleunigung an, dann entfernt es sich
    t1 = 0.06
    tj = np.clip(t - t1, 0, None)
    jet = pink(n, rng)
    jet /= np.max(np.abs(jet)) + 1e-9
    rise = 1.0 - np.exp(-tj / (0.22 if heavy else 0.16))
    away = np.exp(-np.clip(tj - (0.55 if heavy else 0.4), 0, None) / (0.75 if heavy else 0.55))
    loud = rise * away * (t >= t1)
    # Helligkeit: erst heller (Schub), dann dunkler (Entfernung + Doppler)
    fc = 900 + 5200 * rise * (0.25 + 0.75 * away)
    jetf = tv_lowpass(jet, fc)
    jetf = high(jetf, 60)
    # Rauhigkeit der Flamme: schnelle Amplitudenschwankung
    crackle = 1.0 + 0.35 * low(rng.standard_normal(n), 40) / 0.6
    out += jetf * loud * crackle * (1.5 if heavy else 1.2)
    # 5 tiefes Grollen 80-200 Hz mit leichtem Tonhoehen-Abfall (Doppler beim Wegfliegen)
    fr = (140 if heavy else 170) * (1.0 - 0.18 * np.clip((tj - 0.3) / 1.6, 0, 1))
    rum = np.sin(2 * np.pi * np.cumsum(fr) / SR) * 0.5 + band(rng.standard_normal(n), 70, 210) * 1.4
    out += rum * loud * (0.75 if heavy else 0.45)
    # 6 leises Pfeifen der Luftstroemung (nur kurz, wenn die Rakete schnell wird)
    fw = 2400 - 700 * np.clip((tj - 0.3) / 1.2, 0, 1)
    wh = np.sin(2 * np.pi * np.cumsum(fw) / SR + 0.3 * np.sin(2 * np.pi * 7 * t))
    out += wh * env(t, [(0, 0), (0.25, 0), (0.5, 0.05), (0.9, 0.035), (dur, 0)]) * (0.6 if heavy else 0.8)
    # Ausblenden, Raum (kurzer Nachhall ueber zwei Verzoegerungen)
    out *= env(t, [(0, 1), (dur - 0.35, 1), (dur, 0)])
    for d, g in ((0.037, 0.25), (0.083, 0.16), (0.141, 0.09)):
        k = int(d * SR)
        out[k:] += low(out[:-k], 2500) * g
    out /= np.max(np.abs(out)) + 1e-9
    return (out * 0.92).astype(np.float32)


def write_ogg(x, name):
    os.makedirs(OUT, exist_ok=True)
    with tempfile.TemporaryDirectory() as td:
        wav = os.path.join(td, 'a.wav')
        wavfile.write(wav, SR, (x * 32767).astype(np.int16))
        dst = os.path.join(OUT, name)
        subprocess.check_call(['ffmpeg', '-loglevel', 'error', '-y', '-i', wav, '-ac', '1', '-c:a', 'libvorbis', '-q:a', '6', dst])
    print(name, '%.2f s' % (len(x) / SR))


if __name__ == '__main__':
    write_ogg(launch(1907, 1.9, False), 'modrocket_launch.ogg')
    write_ogg(launch(2611, 2.6, True), 'modmissile_launch.ogg')
