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


# (Nutzer 10.12. 22:26 "Recharge fuer Cyborgs ... Animation etwas traeger und schwerfaelliger/massiger. Begleitet von metallischen scifi
# klick geraeuschen beim anschluss (AAA game qualitaet!!), blitzen soll es auch beim anschliessen. Ausserdem fehlt der Traktorstrahl
# (vom supreme commander starlifter)"): schwere Fassungen - Strahl 1,9 s (tiefes Gravitationsbrummen, langsam steigend, Teilchen-
# Rauschen), Servo beim Anklappen, Einrasten mit schwerem Metallschlag, zwei Riegel-Klicks, Magnetverschluss und Entladungsblitz.
def metal(t, freqs, base_decay, amp, spread=0.0):
    x = np.zeros_like(t)
    for i, (f, a) in enumerate(freqs):
        ff = f * (1 + spread * rng.uniform(-1, 1))
        x += np.sin(2 * np.pi * ff * t + rng.uniform(0, 6.28)) * np.exp(-t / (base_decay / (1 + 0.35 * i))) * a
    return x * amp


def at(x, sig, sec):
    i = int(sec * SR)
    n = min(len(sig), len(x) - i)
    if n > 0:
        x[i:i + n] += sig[:n]
    return x


def beam_heavy():
    T = 1.9
    t = t_of(T)
    e = env(t, 0.18, 1.45, 0.45)
    core = sum(sweep_osc(t, 70, 210, curve=1.3, harmonics=9, detune=d) for d in (-0.012, 0.0, 0.013)) / 3
    core = low(core, 1400)
    ring = np.sin(2 * np.pi * 31 * t)                      # Ringmodulation: schweres Schweben
    grav = core * (0.6 + 0.4 * ring)
    sub = np.sin(2 * np.pi * (38 + 14 * t / T) * t) * 0.7
    wob = 0.7 + 0.3 * np.sin(2 * np.pi * (3.0 + 5.0 * t / T) * t)
    parts = band(rng.standard_normal(len(t)), 2500, 9000) * (0.5 + 0.5 * np.sin(2 * np.pi * 17 * t)) ** 3
    rise = sweep_osc(t, 300, 900, curve=2.2, harmonics=3) * (t / T) ** 2
    x = (grav * wob * 0.8 + sub * 0.45 + parts * 0.10 * (0.3 + t / T) + low(rise, 2500) * 0.15) * e
    return x


def servo():
    T = 0.5
    t = t_of(T)
    whine = sweep_osc(t, 420, 980, curve=0.8, harmonics=6)
    whine = band(whine, 300, 4000) * env(t, 0.03, 0.38, 0.1) * 0.5
    gear = band(rng.standard_normal(len(t)), 900, 2600) * (0.5 + 0.5 * np.sign(np.sin(2 * np.pi * 46 * t))) * env(t, 0.02, 0.38, 0.1) * 0.12
    hiss = band(rng.standard_normal(len(t)), 2000, 7000) * env(t, 0.005, 0.05, 0.25) * 0.08
    return whine + gear + hiss


def clamp_heavy():
    T = 1.7
    t = t_of(T)
    x = np.zeros_like(t)
    # schwerer Schlag: tiefer Puls mit Tonhoehen-Fall, dumpfer Koerper
    x += np.sin(2 * np.pi * 52 * t * (1 - 0.3 * t)) * np.exp(-t / 0.11) * 1.0
    x += low(rng.standard_normal(len(t)), 700) * np.exp(-t / 0.02) * 0.9
    # Metall: unharmonische Teiltoene (schwere Platte), langer Nachklang
    x += metal(t, ((612, 0.30), (1034, 0.24), (1577, 0.18), (2219, 0.14), (3105, 0.10), (4380, 0.07), (5920, 0.05)), 0.55, 0.9, spread=0.01)
    # zwei Riegel-Klicks
    for sec, f in ((0.16, 2900), (0.24, 3400)):
        tt = t_of(0.08)
        clk = (band(rng.standard_normal(len(tt)), 1500, 9000) * np.exp(-tt / 0.004) * 0.7
               + metal(tt, ((f, 0.5), (f * 1.53, 0.3), (f * 2.21, 0.2)), 0.03, 0.6))
        at(x, clk, sec)
    # Magnetverschluss: Brummen mit Obertoenen, schwillt kurz an
    tb = t_of(0.5)
    buzz = np.sign(np.sin(2 * np.pi * 92 * tb)) * 0.45 + np.sin(2 * np.pi * 184 * tb) * 0.3 + np.sin(2 * np.pi * 276 * tb) * 0.15
    at(x, low(buzz, 3000) * np.clip(tb / 0.02, 0, 1) * np.exp(-tb / 0.16) * 0.35, 0.05)
    # Entladungsblitz: dichtes Knistern + Zisch + kurzer Hochton
    crackle = np.zeros(int(SR * 0.6))
    for i in range(220):
        p = int(abs(rng.normal(0, 0.12)) * SR)
        if p < len(crackle) - 200:
            L = int(rng.integers(15, 200))
            crackle[p:p + L] += rng.standard_normal(L) * rng.uniform(0.3, 1.0) * np.exp(-np.arange(L) / 35)
    at(x, high(crackle, 1800) * 0.65, 0.03)
    tz = t_of(0.35)
    at(x, band(rng.standard_normal(len(tz)), 3500, 10000) * np.exp(-tz / 0.09) * 0.3, 0.03)
    at(x, sweep_osc(tz, 2600, 900, curve=0.6, harmonics=3) * np.exp(-tz / 0.07) * 0.12, 0.04)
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
    write('modcable_beam', beam_heavy())
    write('modcable_servo', servo())
    write('modcable_clamp', clamp_heavy())
    write('modcable_release', release())
