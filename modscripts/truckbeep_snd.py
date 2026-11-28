"""truckbeep_snd.py OUT - (Wunsch 20.11. 19:06) "Beim Abliefern des Oels haelt der Oeltanker kurz und es ertoent so ein Lastwagenpiepen
(wie beim Rueckwaertsfahren), nicht so laut, wie weit weg. Das erzeugt eine Stadtatmosphaere."
Drei Piepser (Rechteck-aehnlicher Ton ~1,1 kHz, 0,45 s an / 0,45 s aus), weich gefiltert und mit etwas Strassenhall, damit es aus der
Ferne klingt. Schreibt OUT/audio/mf/truckbeep.ogg (Ladeliste: mfwrf.py) und den audio.json-Eintrag (leise, Gruppe ModTruckBeep).
Die Engine (modoil) spielt ihn beim Abliefern des Oeltankers."""
import sys, os, json, subprocess, wave
import numpy as np

OUT = sys.argv[1]
SR = 22050
AD = os.path.join(OUT, "audio", "mf")
os.makedirs(AD, exist_ok=True)

on, off, beeps = 0.45, 0.45, 3
n = int(SR * (beeps * (on + off) + 0.6))
t = np.arange(n) / SR
y = np.zeros(n)
f0 = 1120.0
for b in range(beeps):
    s0 = int(SR * b * (on + off)); s1 = s0 + int(SR * on)
    tt = t[s0:s1] - t[s0]
    tone = np.sign(np.sin(2 * np.pi * f0 * tt)) * 0.55 + 0.45 * np.sin(2 * np.pi * f0 * tt)   # piepsiger Summer
    env = np.clip(tt / 0.012, 0, 1) * np.clip((on - tt) / 0.02, 0, 1)
    y[s0:s1] += tone * env
# Ferne: Hoehen abdaempfen (einfacher Tiefpass) und Strassenhall (ein paar verzoegerte, leisere Echos)
alpha = 0.35
lp = np.zeros_like(y)
for i in range(1, n):
    lp[i] = lp[i - 1] + alpha * (y[i] - lp[i - 1])
out = lp.copy()
for d, g in ((0.061, 0.32), (0.113, 0.22), (0.187, 0.14), (0.29, 0.08)):
    k = int(SR * d)
    out[k:] += g * lp[:-k]
out = out / (np.abs(out).max() + 1e-9) * 0.6
wav = os.path.join(AD, "truckbeep.wav")
with wave.open(wav, "wb") as w:
    w.setnchannels(1); w.setsampwidth(2); w.setframerate(SR)
    w.writeframes((out * 32767).astype("<i2").tobytes())
ogg = os.path.join(AD, "truckbeep.ogg")
subprocess.run(["ffmpeg", "-hide_banner", "-loglevel", "error", "-y", "-i", wav, "-ac", "1", "-c:a", "libvorbis", "-q:a", "3",
                "-fflags", "+bitexact", "-flags:a", "+bitexact", ogg], check=True)
os.remove(wav)
ap = os.path.join(OUT, "audio", "audio.json")
A = json.load(open(ap, encoding="utf-8"))
A["ModTruckBeep"] = {"_name": "Truck reverse beep", "data": [{"fileName": "truckbeep.ogg", "loop": False, "range": 1800, "volume": 35}]}
json.dump(A, open(ap, "w"), indent=1)
print("Lkw-Piepen: truckbeep.ogg")
