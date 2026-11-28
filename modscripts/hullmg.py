"""hullmg.py OUT - Wunsch 17.11. 16:43/16:56: Front-MG der Panzer (Engine modtankguns): "kann im Gegensatz zur Kanone auch waehrend der Bewegung
schiessen. Und soll einen tiefen, Sudden-Strike-artigen MG-Sound bekommen (vielleicht den Mayday-Sound nur noch tiefer und kraeftiger)."
 - Ton: ein Einzelschuss aus dem Mayday-MG (MGJeep.wav, erster Schuss der Salve), um eine Quinte tiefer (Faktor 0,70 -> ca. 115 ms, passt
   zum Takt des Rumpf-MGs), Bass verstaerkt, weich gesaettigt (kraeftiger), kurzer tiefer Nachhall -> audio/mf/tank_hullmg.ogg.
   Fuenf Schuesse je Feuerstoss ergeben das tiefe Rattern.
 - Waffe "TankHullMG": Werte wie das Zwillings-MG (MG2Mk1, mit den Forschungs-Verbesserungen des Spielers), dieser Ton, gelbes
   MG-Muendungsfeuer; nicht im Baukasten. Die Engine nimmt sie fuer das Rumpf-MG (sonst MG2Mk1).
Laeuft NACH mayday.py, VOR mfwrf.py (Ladeliste).   hullmg.py OUT"""
import sys, os, json, wave, subprocess, copy
import numpy as np
from scipy.signal import butter, sosfilt

OUT = sys.argv[1]
SRC = os.path.join(os.path.dirname(os.path.abspath(__file__)), "mayday_src", "MGJeep.wav")
SR = 44100

w = wave.open(SRC); sr = w.getframerate()
x = (np.frombuffer(w.readframes(w.getnframes()), np.uint8).astype(np.float64) - 128.0) / 128.0
x -= x.mean()
shot = x[int(sr * 0.000):int(sr * 0.082)]                       # erster Schuss der Salve
# tiefer: um Faktor 0,70 langsamer abspielen (Tonhoehe und Laenge)
r = subprocess.run(["ffmpeg", "-hide_banner", "-loglevel", "error", "-f", "f32le", "-ar", str(int(sr * 0.70)), "-ac", "1", "-i", "-",
                    "-ar", str(SR), "-f", "f32le", "-"], input=shot.astype("<f4").tobytes(), capture_output=True, check=True)
y = np.frombuffer(r.stdout, dtype="<f4").astype(np.float64)
# kraeftiger: Bass (60-180 Hz) anheben, Hoehen etwas daempfen, weich saettigen
low = sosfilt(butter(2, [55 / (SR / 2), 190 / (SR / 2)], btype="band", output="sos"), y)
y = y + 2.2 * low
y = sosfilt(butter(2, 5200 / (SR / 2), btype="low", output="sos"), y)
y = np.tanh(2.4 * y / max(1e-6, np.abs(y).max())) / np.tanh(2.4)
# kurzer tiefer Nachhall (Rumpf)
tail = np.zeros(int(SR * 0.09)); y = np.concatenate([y, tail])
rev = sosfilt(butter(2, 400 / (SR / 2), btype="low", output="sos"), y)
for d, g in ((0.021, 0.35), (0.037, 0.22), (0.058, 0.12)):
    k = int(SR * d); y[k:] += g * rev[:-k]
y[: int(SR * 0.002)] *= np.linspace(0, 1, int(SR * 0.002))
f = int(SR * 0.04); y[-f:] *= np.linspace(1, 0, f)
y *= 0.92 / max(1e-6, np.abs(y).max())
ad = os.path.join(OUT, "audio", "mf"); os.makedirs(ad, exist_ok=True)
dst = os.path.join(ad, "tank_hullmg.ogg")
r = subprocess.run(["ffmpeg", "-hide_banner", "-loglevel", "error", "-y", "-f", "f32le", "-ar", str(SR), "-ac", "1", "-i", "-", "-c:a", "libvorbis",
                    "-q:a", "5", "-fflags", "+bitexact", "-flags:a", "+bitexact", dst], input=y.astype("<f4").tobytes(), capture_output=True)
if r.returncode != 0: raise RuntimeError(r.stderr.decode())

ap = os.path.join(OUT, "audio", "audio.json"); A = json.load(open(ap, encoding="utf-8"))
A["ModHullMG"] = {"_name": "Rumpf-MG der Panzer (tiefer Mayday-Schuss)", "data": [{"fileName": "tank_hullmg.ogg", "loop": False, "range": 2000, "volume": 90}]}
json.dump(A, open(ap, "w", encoding="utf-8"), indent=1)
wp = os.path.join(OUT, "stats", "weapons.json"); W = json.load(open(wp, encoding="utf-8"))
mg = copy.deepcopy(W["MG2Mk1"])
mg.update({"id": "TankHullMG", "name": "Hull MG", "weaponWav": "tank_hullmg.ogg", "designable": 0})
mg.pop("weaponWavAlt", None)
W["TankHullMG"] = mg
json.dump(W, open(wp, "w", encoding="utf-8"), indent="\t", sort_keys=True)
print("Rumpf-MG: audio/mf/tank_hullmg.ogg (%.2f s), Waffe TankHullMG" % (len(y) / SR))
