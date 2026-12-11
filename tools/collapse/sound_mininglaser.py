"""sound_mininglaser.py - Klaenge der Minenlaser (rot klein, gruen stark).

Nutzer 10.12. 22:26: "Die Minenlaser (rot) sollen eher schnell zucken und nicht lange draufbleiben ... (der staerkere Minenlaser soll gruen
sein). Auch dieser soll pulsen ... Dann der Sound - cooler Lasersound AAA Qualitaet."

Eigene Synthese, passend zum Bild (drei Zuckungen im Abstand von 85 ms, modbeam::pulseEnvelope):
 - jede Zuckung: Traeger mit schnellem Abwaerts-Glissando (FM, leicht verzerrt), heller Anschlag-Klick, feines Knistern (Rauschen,
   hochpass), kurzer metallischer Nachhall
 - rot: hoeher, spitzer, kuerzer; gruen: tiefer, voller (Sub-Anteil, Brummen), etwas laenger
Ausgabe: data/base/audio/mod/modmining_laser_red.ogg, modmining_laser_green.ogg (Mono 44,1 kHz - die Engine setzt den Klang in den Raum)
"""
import os
import subprocess
import numpy as np
from scipy.signal import butter, sosfilt, fftconvolve

SR = 44100
ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", "data", "base", "audio", "mod")
rng = np.random.default_rng(1012)


def zap(f0, f1, dur, bright, sub):
    n = int(dur * SR)
    t = np.arange(n) / SR
    # Frequenzverlauf: exponentiell von f0 nach f1
    f = f1 + (f0 - f1) * np.exp(-t / (dur * 0.28))
    ph = 2 * np.pi * np.cumsum(f) / SR
    mod = np.sin(ph * 2.01) * (2.2 * np.exp(-t / (dur * 0.35)))       # FM: am Anfang rau, dann reiner
    car = np.sin(ph + mod)
    car = np.tanh(car * (1.8 + bright))                                 # leichte Saettigung
    env = np.minimum(t / 0.0015, 1.0) * np.exp(-t / (dur * 0.33))
    s = car * env
    # Anschlag-Klick + Knistern
    sos = butter(2, 4500, btype="high", fs=SR, output="sos")
    crack = sosfilt(sos, rng.standard_normal(n)) * np.exp(-t / 0.012) * (0.35 + 0.25 * bright)
    s += crack
    if sub > 0:
        s += sub * np.sin(2 * np.pi * (f1 * 0.5) * t) * env
    return s


def render(name, f0, f1, dur, bright, sub, gap=0.085, total=0.42, ring=0.14):
    n = int(total * SR)
    out = np.zeros(n)
    for i in range(3):
        z = zap(f0 * (1 - 0.04 * i), f1 * (1 - 0.03 * i), dur, bright, sub) * (1.0 if i == 0 else 0.82)
        st = int(i * gap * SR)
        end = min(n, st + len(z))
        out[st:end] += z[:end - st]
    # kurzer metallischer Nachhall (Kammfilter-artige Raumantwort)
    irn = int(ring * SR)
    t = np.arange(irn) / SR
    ir = rng.standard_normal(irn) * np.exp(-t / (ring * 0.25))
    for dly, g in ((0.0071, 0.5), (0.0113, 0.35), (0.0167, 0.25)):
        k = int(dly * SR)
        ir[k] += g * 8
    ir /= np.sqrt(np.sum(ir ** 2))
    wet = fftconvolve(out, ir)[:n]
    mix = out + 0.28 * wet
    mix[-int(0.03 * SR):] *= np.linspace(1, 0, int(0.03 * SR))
    mix *= 0.85 / np.abs(mix).max()
    pcm = (mix * 32767).astype("<i2").tobytes()
    os.makedirs(ROOT, exist_ok=True)
    path = os.path.join(ROOT, name)
    subprocess.run(["ffmpeg", "-y", "-hide_banner", "-loglevel", "error", "-f", "s16le", "-ar", str(SR), "-ac", "1", "-i", "-",
                    "-c:a", "libvorbis", "-q:a", "5", path], input=pcm, check=True)
    print(path, os.path.getsize(path), "Bytes")


if __name__ == "__main__":
    render("modmining_laser_red.ogg", f0=3400, f1=900, dur=0.07, bright=0.8, sub=0.0)
    render("modmining_laser_green.ogg", f0=2300, f1=420, dur=0.095, bright=0.4, sub=0.45, total=0.48, ring=0.18)
