"""sound_crystalcave.py - Klangfeld der grossen Kristallvorkommen (Engine modcrystals::tickSound).

Nutzer 10.12. 22:26: "Ausserdem Sound(feld?) dazu ... Wenn die Kamera in der Naehe von einer groesseren Kristallansammlung ist (nicht bei
mittleren oder kleinen) dann soll es so eine Kristall-Ambience als Sound abspielen. Wie in Skyrim in der Blackreach"

Eigene Synthese (keine fremden Klaenge): 75 s nahtlose Schleife, Stereo 44,1 kHz.
 - tiefer, langsam atmender Grundton (zwei leicht verstimmte Sinus-Paare, sanftes Tremolo) - weit, ruhig, ein wenig unheimlich
 - Glasglocken: unharmonische Teiltoene (wie angeschlagenes Glas / Kristall: 1, 2.76, 5.40, 8.93), weicher Anschlag, 2-5 s Nachklang,
   Tonhoehen aus einer schwebenden Skala (pentatonisch, mit einer Moll-Farbe), zufaellig im Stereofeld
 - feines Klirren/Funkeln: sehr kurze, hohe Glanzpunkte (gefiltertes Rauschen mit Klang), selten
 - Hall: synthetische Raumantwort (3,8 s, dunkel), damit es nach einer grossen Hoehle klingt
Die Schleife: 75 s + Nachklang erzeugt, der Nachklang wird in den Anfang gefaltet (keine Luecke beim Wiederholen).

Aufruf: python3 tools/collapse/sound_crystalcave.py  -> data/base/audio/mod/modcrystal_cave.ogg
"""
import os
import subprocess
import numpy as np
from scipy.signal import fftconvolve, butter, sosfilt

SR = 44100
LOOP = 75.0
TAIL = 8.0
rng = np.random.default_rng(2971)
ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", "data", "base", "audio", "mod")

N = int((LOOP + TAIL) * SR)
t = np.arange(N) / SR
L = np.zeros(N)
R = np.zeros(N)


def pan_add(sig, start, pan):
    """sig ab Probe start einmischen, pan -1..1 (gleiche Leistung)"""
    a = (pan + 1) * np.pi / 4
    end = min(N, start + len(sig))
    L[start:end] += sig[:end - start] * np.cos(a)
    R[start:end] += sig[:end - start] * np.sin(a)


# ---- Grundton: A1/E2 sehr leise, langsames Atmen
for f, amp, ph in ((55.0, 0.050, 0.0), (55.35, 0.045, 1.3), (82.4, 0.030, 0.7), (82.0, 0.028, 2.1), (110.2, 0.012, 0.4)):
    breathe = 0.65 + 0.35 * np.sin(2 * np.pi * t / LOOP * 3 + ph)    # ganzzahlig je Schleife -> nahtlos
    s = np.sin(2 * np.pi * f * t + ph) * amp * breathe
    pan_add(s, 0, np.sin(ph) * 0.4)

# ---- Glasglocken
scale = [69, 72, 74, 76, 79, 81, 84, 86, 88, 91, 93, 96]   # A4..C7 (Moll-pentatonisch)
time_pos = 0.6
while time_pos < LOOP:
    note = scale[int(rng.integers(0, len(scale)))]
    f0 = 440.0 * 2 ** ((note - 69) / 12)
    dur = rng.uniform(2.0, 5.0)
    n = int(dur * SR)
    tt = np.arange(n) / SR
    s = np.zeros(n)
    for ratio, amp, dec in ((1.0, 1.0, 1.0), (2.76, 0.42, 1.8), (5.40, 0.20, 3.0), (8.93, 0.09, 4.5)):
        det = 1 + rng.uniform(-0.002, 0.002)
        s += amp * np.sin(2 * np.pi * f0 * ratio * det * tt) * np.exp(-tt * dec * 1.6 / dur * 2.2)
    attack = np.clip(tt / rng.uniform(0.004, 0.02), 0, 1)
    vel = rng.uniform(0.03, 0.085) * (0.6 if note > 88 else 1.0)
    s *= attack * vel
    pan_add(s, int(time_pos * SR), rng.uniform(-0.85, 0.85))
    # manchmal ein zweiter, leiserer Ton kurz danach (wie ein antwortender Kristall)
    if rng.random() < 0.35:
        note2 = scale[int(rng.integers(0, len(scale)))]
        f2 = 440.0 * 2 ** ((note2 - 69) / 12)
        s2 = 0.5 * vel * np.sin(2 * np.pi * f2 * tt) * np.exp(-tt * 2.0) * attack
        pan_add(s2, int((time_pos + rng.uniform(0.15, 0.6)) * SR), rng.uniform(-0.9, 0.9))
    time_pos += rng.uniform(0.9, 3.2)

# ---- feines Funkeln (kurze helle Glanzpunkte)
sos_hi = butter(4, [5500, 12000], btype="bandpass", fs=SR, output="sos")
time_pos = 0.3
while time_pos < LOOP:
    n = int(0.09 * SR)
    tt = np.arange(n) / SR
    noise = sosfilt(sos_hi, rng.standard_normal(n))
    ring = np.sin(2 * np.pi * rng.uniform(6000, 9500) * tt)
    s = (0.5 * noise + ring) * np.exp(-tt * 55) * rng.uniform(0.006, 0.016)
    pan_add(s, int(time_pos * SR), rng.uniform(-1, 1))
    time_pos += rng.uniform(0.25, 1.4)

# ---- Hall (dunkle, lange Raumantwort, Stereo-dekorreliert)
irn = int(3.8 * SR)
tt = np.arange(irn) / SR
sos_lp = butter(2, 3800, btype="low", fs=SR, output="sos")
irL = sosfilt(sos_lp, rng.standard_normal(irn)) * np.exp(-tt * 1.9)
irR = sosfilt(sos_lp, rng.standard_normal(irn)) * np.exp(-tt * 1.9)
irL[:int(0.02 * SR)] *= np.linspace(0, 1, int(0.02 * SR))
irR[:int(0.02 * SR)] *= np.linspace(0, 1, int(0.02 * SR))
irL /= np.sqrt(np.sum(irL ** 2)); irR /= np.sqrt(np.sum(irR ** 2))
wetL = fftconvolve(L, irL)[:N]
wetR = fftconvolve(R, irR)[:N]
outL = 0.55 * L + 0.75 * wetL
outR = 0.55 * R + 0.75 * wetR

# ---- nahtlose Schleife: Nachklang in den Anfang falten
ln = int(LOOP * SR)
loopL = outL[:ln].copy(); loopR = outR[:ln].copy()
tail = N - ln
loopL[:tail] += outL[ln:]; loopR[:tail] += outR[ln:]
peak = max(np.abs(loopL).max(), np.abs(loopR).max())
loopL *= 0.7 / peak; loopR *= 0.7 / peak

pcm = (np.stack([loopL, loopR], 1) * 32767).astype("<i2").tobytes()
os.makedirs(ROOT, exist_ok=True)
out = os.path.join(ROOT, "modcrystal_cave.ogg")
subprocess.run(["ffmpeg", "-y", "-hide_banner", "-loglevel", "error", "-f", "s16le", "-ar", str(SR), "-ac", "2", "-i", "-",
                "-c:a", "libvorbis", "-q:a", "4", out], input=pcm, check=True)
print(out, os.path.getsize(out) // 1024, "KB")
