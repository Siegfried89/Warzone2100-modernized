#!/usr/bin/env python3
# Untergrund-Soundtrack (Collapse Protocol, Nutzer 10.12. 22:26 "Guten relaxenden Untergrund soundtrack (Mischung aus mysterioes,
# gefaehrlich, aber auch relaxend beruhigend und ganz leicht verspielt, im sinne von Core Keeper). Lieber lange sehr wenige dafuer
# hochwertige tracks als viele kurze."; Wunsch 06.12. "ruhig ... beruhigende, leicht mysterioese Untergrund-/Unterwassermusik mit
# Anklaengen an leuchtende Edelsteine"):
#   ugtrack1 "Leuchtende Tiefe"  ~4:40  D-dorisch, warme Flaechen, Kalimba-Arpeggien, Kristall-Glocken, tiefe Bordun-Toene
#   ugtrack2 "Pilzgrotten"       ~5:10  E-moll/lydisch, langsamer, Spieluhr-Motiv, Glasharmonika, Tropfen, gelegentlich ein dunkles Anschwellen
# Alles selbst synthetisiert (additive Klaenge, Faltungshall aus erzeugter Impulsantwort), Ausgabe Ogg Vorbis Stereo 44,1 kHz.
# Aufruf: ug_music_gen.py [ROOT] [1|2]
import os, subprocess, sys, tempfile
import numpy as np
from scipy.io import wavfile
from scipy.signal import butter, sosfilt, oaconvolve

SR = 44100
ROOT = sys.argv[1] if len(sys.argv) > 1 and os.path.isdir(sys.argv[1]) else os.path.abspath(os.path.join(os.path.dirname(__file__), '..', '..'))
ONLY = [a for a in sys.argv[1:] if not os.path.isdir(a)]
OUT = os.path.join(ROOT, 'data', 'base', 'audio', 'mod', 'music')


def mtof(m):
    return 440.0 * 2 ** ((m - 69) / 12.0)


class Track:
    def __init__(self, seconds, seed):
        self.n = int(seconds * SR)
        self.L = np.zeros(self.n)
        self.R = np.zeros(self.n)
        self.rng = np.random.default_rng(seed)

    def add(self, t0, sig, pan=0.0, gain=1.0):
        i = int(t0 * SR)
        if i >= self.n or i < 0:
            return
        m = min(len(sig), self.n - i)
        gl, gr = np.cos((pan + 1) * np.pi / 4) * 1.414, np.sin((pan + 1) * np.pi / 4) * 1.414
        if sig.ndim == 1:
            self.L[i:i + m] += sig[:m] * gain * gl
            self.R[i:i + m] += sig[:m] * gain * gr
        else:
            self.L[i:i + m] += sig[0, :m] * gain * gl
            self.R[i:i + m] += sig[1, :m] * gain * gr


def env_adsr(n, a, d, s, r, total):
    t = np.arange(n) / SR
    e = np.where(t < a, t / max(a, 1e-4), np.where(t < a + d, 1 - (1 - s) * (t - a) / max(d, 1e-4), s))
    rel = np.clip((total - t) / max(r, 1e-4), 0, 1)
    return e * np.where(t > total - r, rel, 1.0)


TAB = 4096
_tabs = {}


def _table(nh, roll):
    """bandbegrenzte Wellenform (Teiltoene 1..nh, Abfall 1/h^roll) als Tabelle - schnell statt Sinus je Teilton"""
    key = (nh, roll)
    if key not in _tabs:
        ph = np.arange(TAB) / TAB
        _tabs[key] = sum(np.sin(2 * np.pi * h * ph + 0.37 * h) / h ** roll for h in range(1, nh + 1))
    return _tabs[key]


def pad(f, dur, rng, bright=0.5, detune=0.004):
    """warme Flaeche: verstimmte Saegezahn-Teiltoene mit weichem Abfall, links/rechts leicht verschieden"""
    n = int((dur + 3.0) * SR)
    t = np.arange(n) / SR
    out = np.zeros((2, n))
    nh = max(1, min(6 + int(6 * bright), int(9000 / f)))
    tab = _table(nh, round(1.35 - 0.35 * bright, 2))
    for ch in range(2):
        for v in (-1, 0, 1):
            ff = f * (1 + detune * v + (0.0011 if ch else -0.0011))
            idx = ((ff * t + rng.uniform(0, 1)) * TAB).astype(np.int64) & (TAB - 1)
            out[ch] += tab[idx]
    lfo = 0.85 + 0.15 * np.sin(2 * np.pi * rng.uniform(0.08, 0.2) * t + rng.uniform(0, 6.28))
    e = env_adsr(n, 1.8, 1.0, 0.85, 2.8, dur + 3.0)
    return out * (e * lfo)[None] * 0.05


def kalimba(f, rng, dur=2.6):
    n = int(dur * SR)
    t = np.arange(n) / SR
    x = np.zeros(n)
    for ratio, a, dcy in ((1.0, 1.0, 1.2), (5.93, 0.22, 0.15), (13.4, 0.06, 0.05), (2.01, 0.12, 0.5)):
        x += np.sin(2 * np.pi * f * ratio * t + rng.uniform(0, 6.28)) * a * np.exp(-t / dcy)
    click = rng.standard_normal(n) * np.exp(-t / 0.002) * 0.15
    return (x + click) * np.clip(t / 0.003, 0, 1) * 0.22


def bell(f, rng, dur=6.0):
    n = int(dur * SR)
    t = np.arange(n) / SR
    x = np.zeros(n)
    for ratio, a, dcy in ((1.0, 1.0, 3.2), (2.0, 0.5, 2.2), (3.0, 0.25, 1.4), (4.2, 0.22, 0.9), (5.43, 0.15, 0.6), (6.8, 0.08, 0.35)):
        x += np.sin(2 * np.pi * f * ratio * t + rng.uniform(0, 6.28)) * a * np.exp(-t / dcy)
    shimmer = 1 + 0.04 * np.sin(2 * np.pi * 5.2 * t)
    return x * shimmer * np.clip(t / 0.002, 0, 1) * 0.09


def musicbox(f, rng, dur=3.0):
    n = int(dur * SR)
    t = np.arange(n) / SR
    x = np.zeros(n)
    for ratio, a, dcy in ((1.0, 1.0, 1.6), (3.0, 0.3, 0.4), (4.07, 0.25, 0.25), (6.9, 0.08, 0.12)):
        x += np.sin(2 * np.pi * f * ratio * t + rng.uniform(0, 6.28)) * a * np.exp(-t / dcy)
    return x * np.clip(t / 0.001, 0, 1) * 0.16


def glass(f, dur, rng):
    """Glasharmonika: reiner Ton mit langsamem Einschwingen und Schweben"""
    n = int((dur + 2.5) * SR)
    t = np.arange(n) / SR
    x = np.sin(2 * np.pi * f * t) + 0.3 * np.sin(2 * np.pi * f * 2.0 * t + 1.0) + 0.12 * np.sin(2 * np.pi * f * 3.0 * t + 2.0)
    x *= 1 + 0.08 * np.sin(2 * np.pi * 4.3 * t)
    return x * env_adsr(n, 0.7, 0.4, 0.8, 2.2, dur + 2.5) * 0.06


def drone(f, dur, rng):
    n = int(dur * SR)
    t = np.arange(n) / SR
    x = np.sin(2 * np.pi * f * t) + 0.35 * np.sin(2 * np.pi * f * 2 * t + 0.7) + 0.12 * np.sin(2 * np.pi * f * 3.01 * t)
    swell = 0.6 + 0.4 * np.sin(2 * np.pi * 0.045 * t + rng.uniform(0, 6.28))
    return x * swell * env_adsr(n, 6.0, 1.0, 1.0, 8.0, dur) * 0.12


def drip(rng):
    n = int(0.5 * SR)
    t = np.arange(n) / SR
    f0 = rng.uniform(900, 1700)
    f = f0 * (1 + 0.9 * np.exp(-t / 0.012))
    return np.sin(2 * np.pi * np.cumsum(f) / SR) * np.exp(-t / 0.06) * 0.05


def knock(rng, f=180.0):
    n = int(0.25 * SR)
    t = np.arange(n) / SR
    x = np.sin(2 * np.pi * f * t) * np.exp(-t / 0.03) + 0.5 * np.sin(2 * np.pi * f * 2.6 * t) * np.exp(-t / 0.015)
    return x * 0.11


def shaker(rng):
    n = int(0.12 * SR)
    t = np.arange(n) / SR
    x = sosfilt(butter(2, [5000, 12000], btype='band', fs=SR, output='sos'), rng.standard_normal(n))
    return x * np.exp(-t / 0.025) * 0.035


def dark_swell(f, dur, rng):
    """gefaehrliches Anschwellen: tiefer Cluster (kleine Sekunde) mit sich oeffnendem Rauschen"""
    n = int(dur * SR)
    t = np.arange(n) / SR
    x = np.zeros(n)
    for m, a in ((0.0, 1.0), (1.0, 0.7), (7.0, 0.4)):
        ff = f * 2 ** (m / 12.0)
        for h in range(1, 6):
            x += np.sin(2 * np.pi * ff * h * t + rng.uniform(0, 6.28)) * a / h ** 1.6
    noise = sosfilt(butter(2, [150, 900], btype='band', fs=SR, output='sos'), rng.standard_normal(n)) * 0.6
    e = np.sin(np.pi * np.clip(t / dur, 0, 1)) ** 2
    return (x * 0.06 + noise * 0.04 * e) * e


def reverb(tr, seconds=4.2, mix=0.36, seed=5):
    rng = np.random.default_rng(seed)
    n = int(seconds * SR)
    t = np.arange(n) / SR
    decay = np.exp(-6.9 * t / seconds)
    irs = []
    for ch in range(2):
        ir = rng.standard_normal(n) * decay
        ir = sosfilt(butter(2, 5500, btype='low', fs=SR, output='sos'), ir)
        for k in range(14):   # fruehe Reflexionen
            d = int(rng.uniform(0.008, 0.09) * SR)
            ir[d] += rng.uniform(-0.6, 0.6)
        ir /= np.sqrt(np.sum(ir ** 2))
        irs.append(ir)
    wl = oaconvolve(tr.L, irs[0])[:tr.n]
    wr = oaconvolve(tr.R, irs[1])[:tr.n]
    tr.L = tr.L * (1 - mix) + wl * mix * 2.2
    tr.R = tr.R * (1 - mix) + wr * mix * 2.2


def finish(tr, name):
    x = np.stack([tr.L, tr.R], 1)
    x = sosfilt(butter(2, 28, btype='high', fs=SR, output='sos'), x, axis=0)
    # weicher Begrenzer, Ein-/Ausblenden
    peak = np.max(np.abs(x)) + 1e-9
    x = np.tanh(x / peak * 1.4) / np.tanh(1.4) * 0.86
    fi, fo = int(3 * SR), int(8 * SR)
    x[:fi] *= np.linspace(0, 1, fi)[:, None]
    x[-fo:] *= np.linspace(1, 0, fo)[:, None] ** 1.5
    os.makedirs(OUT, exist_ok=True)
    with tempfile.TemporaryDirectory() as td:
        wav = os.path.join(td, name + '.wav')
        wavfile.write(wav, SR, (x * 32767).astype(np.int16))
        subprocess.run(['ffmpeg', '-v', 'error', '-y', '-i', wav, '-c:a', 'libvorbis', '-q:a', '4', os.path.join(OUT, name + '.ogg')], check=True)
    print(name, '%.0f s' % (len(x) / SR), os.path.getsize(os.path.join(OUT, name + '.ogg')) // 1024, 'KB')


def track1():
    """Leuchtende Tiefe - D dorisch, 72 bpm"""
    bpm = 72.0
    beat = 60.0 / bpm
    bar = 4 * beat
    bars = 84
    tr = Track(bars * bar + 10, 101)
    rng = tr.rng
    # Akkorde (MIDI): Dm9, Bbmaj7, Fmaj7/A, C6/9 - dann Gm9, Am7, Bbmaj7, Asus4
    progA = [[50, 57, 60, 64, 65], [46, 53, 57, 62, 65], [45, 53, 57, 60, 64], [48, 55, 57, 62, 64]]
    progB = [[43, 50, 53, 57, 58], [45, 52, 55, 60, 64], [46, 53, 57, 62, 65], [45, 52, 57, 62, 64]]
    scale = [62, 64, 65, 67, 69, 71, 72, 74, 76, 77, 79, 81]   # D dorisch
    for b in range(bars):
        sect = (b // 16) % 4          # 0 ruhig, 1 + Kalimba, 2 + Glocken/verspielt, 3 dunkler
        prog = progA if sect != 3 else progB
        ch = prog[(b // 2) % 4]
        t0 = b * bar
        if b % 2 == 0:
            for m in ch[1:]:
                tr.add(t0, pad(mtof(m), 2 * bar, rng, bright=0.35 + 0.2 * (sect == 2)), pan=rng.uniform(-0.5, 0.5))
            tr.add(t0, drone(mtof(ch[0] - 12), 2 * bar + 4, rng), gain=0.9)
        if sect >= 1 and b < bars - 4:
            # Kalimba: Arpeggio mit leichten Auslassungen und Verzierungen (verspielt)
            pat = [0, 2, 4, 2, 5, 4, 2, 1] if sect != 2 else [0, 4, 2, 5, 4, 7, 5, 2]
            root = scale.index(min(scale, key=lambda s: abs(s - (ch[2] + 12))))
            for i, st in enumerate(pat):
                if rng.random() < 0.18:
                    continue
                m = scale[min(len(scale) - 1, root + st)]
                when = t0 + i * beat / 2 + rng.normal(0, 0.008)
                tr.add(when, kalimba(mtof(m), rng), pan=-0.35 + 0.1 * i, gain=0.85 + 0.3 * rng.random())
                if sect == 2 and rng.random() < 0.15:
                    tr.add(when + beat / 4, kalimba(mtof(scale[min(len(scale) - 1, root + st + 2)]), rng), pan=0.3, gain=0.5)
        if sect >= 2 and b % 2 == 1 and rng.random() < 0.7:
            for k in range(rng.integers(1, 4)):
                m = scale[rng.integers(5, len(scale))] + 12
                tr.add(t0 + rng.uniform(0, bar), bell(mtof(m), rng), pan=rng.uniform(-0.8, 0.8), gain=0.7)
        if sect == 2:
            for i in range(8):
                if i % 2 == 1 or rng.random() < 0.3:
                    tr.add(t0 + i * beat / 2, shaker(rng), pan=0.45, gain=0.8)
            if b % 2 == 0:
                tr.add(t0 + 1.5 * beat, knock(rng, 190.0), pan=-0.3)
                tr.add(t0 + 3.0 * beat, knock(rng, 150.0), pan=-0.3)
        if sect == 3 and b % 8 == 4:
            tr.add(t0, dark_swell(mtof(38), 2.5 * bar, rng), gain=0.9)
        if rng.random() < 0.35:
            tr.add(t0 + rng.uniform(0, bar), drip(rng), pan=rng.uniform(-0.9, 0.9))
    reverb(tr, 4.6, 0.38, 7)
    finish(tr, 'ugtrack1')


def track2():
    """Pilzgrotten - E moll / lydisch, 64 bpm, Spieluhr und Glasharmonika"""
    bpm = 64.0
    beat = 60.0 / bpm
    bar = 4 * beat
    bars = 80
    tr = Track(bars * bar + 10, 202)
    rng = tr.rng
    progA = [[40, 47, 52, 55, 59], [36, 43, 48, 52, 55, 59], [38, 45, 50, 54, 57], [35, 42, 47, 50, 54]]   # Em9, Cmaj7, D6, Bm
    progB = [[40, 47, 51, 54, 58], [38, 45, 49, 52, 57], [36, 43, 47, 50, 55], [35, 42, 46, 49, 54]]      # lydisch-hell
    scale = [64, 66, 67, 69, 71, 72, 74, 76, 78, 79, 81, 83]
    motif = [7, 9, 11, 9, 7, 4, 6, 7, None, 4, 6, 7, 9, 7, 4, None]   # Spieluhr-Motiv (Stufen)
    for b in range(bars):
        sect = (b // 16) % 5   # 0 Hoehle, 1 Spieluhr, 2 Glas + Tropfen, 3 hell/lydisch, 4 Gefahr
        prog = progB if sect == 3 else progA
        ch = prog[(b // 2) % 4]
        t0 = b * bar
        if b % 2 == 0:
            for m in ch[1:]:
                tr.add(t0, pad(mtof(m), 2 * bar, rng, bright=0.25 + 0.25 * (sect == 3), detune=0.006), pan=rng.uniform(-0.6, 0.6), gain=0.9)
            tr.add(t0, drone(mtof(ch[0] - 12), 2 * bar + 4, rng))
        if sect in (1, 3) and b < bars - 4:
            for i in range(8):
                st = motif[(b % 2) * 8 + i]
                if st is None or rng.random() < 0.1:
                    continue
                m = scale[min(len(scale) - 1, st)] + (12 if sect == 3 else 0)
                tr.add(t0 + i * beat / 2 + rng.normal(0, 0.012), musicbox(mtof(m), rng), pan=0.25, gain=0.9)
        if sect == 2 and b % 2 == 0:
            for k in range(2):
                m = scale[rng.integers(0, 8)] + 12
                tr.add(t0 + k * bar, glass(mtof(m), bar * 1.2, rng), pan=rng.uniform(-0.7, 0.7))
        if sect in (2, 3) and rng.random() < 0.5:
            tr.add(t0 + rng.uniform(0, bar), bell(mtof(scale[rng.integers(6, 12)] + 12), rng), pan=rng.uniform(-0.8, 0.8), gain=0.55)
        if sect == 4:
            if b % 4 == 0:
                tr.add(t0, dark_swell(mtof(35), 3.5 * bar, rng))
            if b % 2 == 1:
                tr.add(t0 + 2 * beat, knock(rng, 110.0), gain=1.2)
                tr.add(t0 + 3.5 * beat, knock(rng, 95.0), gain=1.0)
        for _ in range(rng.poisson(0.9)):
            tr.add(t0 + rng.uniform(0, bar), drip(rng), pan=rng.uniform(-0.9, 0.9))
    reverb(tr, 5.2, 0.42, 9)
    finish(tr, 'ugtrack2')


if __name__ == '__main__':
    if not ONLY or '1' in ONLY:
        track1()
    if not ONLY or '2' in ONLY:
        track2()
