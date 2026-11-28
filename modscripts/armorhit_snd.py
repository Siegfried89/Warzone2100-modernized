"""armorhit_snd.py OUT - (Wunsch 23.11. 03:05) "Mehr Funken, wenn z. B. eine Kanone auf einen Rumpf trifft ... und auch metallisch laut!
Klapperndes Metall, das durchschossen wurde (die Panzerung)." Synthetisch (wie casing_clink): pro Treffer
 - harter Knall der Panzerplatte (tiefe unharmonische Plattenschwingungen, kurzer Riss-Anschlag, dumpfer Schlag),
 - kreischendes Durchschlagen (Reissen von Stahl: schmalbandiges Rauschen, kurz),
 - Klappern: 6-10 Splitter, die nacheinander scheppernd herumfliegen und aufschlagen (kleine hohe Klaenge, immer leiser).
6 Fassungen audio/mf/armorhit_0..5.ogg + audio.json (Gruppe ModArmorHit, Reichweite gross, laut). Die Engine (modarmorhit.cpp)
spielt bei Kanonen-/Raketen-/Gauss-Treffern auf Fahrzeuge eine davon am Trefferort. VOR mfwrf.py (Ladeliste).   armorhit_snd.py OUT"""
import sys, os, json, subprocess, wave
import numpy as np

OUT = sys.argv[1]
SR = 44100
AD = os.path.join(OUT, "audio", "mf")
os.makedirs(AD, exist_ok=True)


def bandnoise(rng, n, lo, hi):
    x = rng.standard_normal(n)
    X = np.fft.rfft(x); f = np.fft.rfftfreq(n, 1 / SR)
    X[(f < lo) | (f > hi)] = 0
    y = np.fft.irfft(X, n)
    return y / (np.abs(y).max() + 1e-9)


def plate(t, f0, rng, decay):
    ratios = [1.0, 1.59, 2.14, 2.65, 3.16, 3.61, 4.26, 5.07]
    y = np.zeros_like(t)
    for k, r in enumerate(ratios):
        f = f0 * r * (1 + rng.uniform(-0.015, 0.015))
        tau = decay / (1 + 0.55 * k)
        a = 1.0 / (1 + 0.35 * k)
        det = f * rng.uniform(0.003, 0.008)
        ph = rng.uniform(0, 6.3)
        y += a * np.exp(-t / tau) * (np.sin(2 * np.pi * f * t + ph) + 0.5 * np.sin(2 * np.pi * (f + det) * t))
    return y


def clink(t, f0, rng):
    y = np.zeros_like(t)
    for r, tau, a in zip((1.0, 2.41, 3.93, 5.6), (0.07, 0.045, 0.03, 0.02), (1.0, 0.6, 0.4, 0.25)):
        f = f0 * r * (1 + rng.uniform(-0.02, 0.02))
        y += a * np.exp(-t / tau) * np.sin(2 * np.pi * f * t + rng.uniform(0, 6.3))
    n = rng.standard_normal(t.size) * np.exp(-t / 0.0015)
    return y + 0.5 * np.diff(np.concatenate([[0.0], n]))


def make(seed):
    rng = np.random.default_rng(seed)
    dur = 1.25
    n = int(SR * dur); t = np.arange(n) / SR
    y = np.zeros(n)
    # Knall der Platte
    y += 1.0 * plate(t, rng.uniform(330, 560), rng, rng.uniform(0.22, 0.38))
    crack = rng.standard_normal(n) * np.exp(-t / 0.004)
    y += 2.2 * np.diff(np.concatenate([[0.0], crack]))
    y += 1.4 * np.exp(-t / 0.05) * np.sin(2 * np.pi * rng.uniform(70, 110) * t) * (1 - np.exp(-t / 0.002))
    # Durchschlagen: kreischendes Reissen
    rip = bandnoise(rng, n, rng.uniform(1800, 2600), rng.uniform(4500, 6500))
    env = np.exp(-np.maximum(0, t - 0.004) / rng.uniform(0.035, 0.07)) * (t > 0.004)
    y += 0.65 * rip * env * (1 + 0.6 * np.sin(2 * np.pi * rng.uniform(55, 95) * t))
    # Splitter klappern
    k = rng.integers(6, 11)
    times = np.sort(rng.uniform(0.06, 0.85, k))
    for j, t0 in enumerate(times):
        s = int(SR * t0)
        tt = np.arange(n - s) / SR
        a = 0.55 * (1 - 0.6 * j / k) * rng.uniform(0.6, 1.0)
        y[s:] += a * clink(tt, rng.uniform(1700, 4600), rng)
    y[:int(SR * 0.0006)] *= np.linspace(0, 1, int(SR * 0.0006))
    y[-int(SR * 0.06):] *= np.linspace(1, 0, int(SR * 0.06))
    y = np.tanh(1.6 * y / (np.abs(y).max() + 1e-9)) / np.tanh(1.6)   # etwas Saettigung: laut und hart
    return y * 0.95


files = []
for k in range(6):
    y = make(4101 + k)
    wav = os.path.join(AD, "armorhit_%d.wav" % k)
    with wave.open(wav, "wb") as w:
        w.setnchannels(1); w.setsampwidth(2); w.setframerate(SR)
        w.writeframes((y * 32767).astype("<i2").tobytes())
    ogg = os.path.join(AD, "armorhit_%d.ogg" % k)
    subprocess.run(["ffmpeg", "-hide_banner", "-loglevel", "error", "-y", "-i", wav, "-ac", "1", "-ar", "32000", "-c:a", "libvorbis", "-q:a", "5",
                    "-fflags", "+bitexact", "-flags:a", "+bitexact", ogg], check=True)
    os.remove(wav)
    files.append("armorhit_%d.ogg" % k)

ap = os.path.join(OUT, "audio", "audio.json")
A = json.load(open(ap, encoding="utf-8"))
A["ModArmorHit"] = {"_name": "Armour hit (metal clatter)", "data": [{"fileName": f, "loop": False, "range": 2600, "volume": 100} for f in files]}
json.dump(A, open(ap, "w"), indent=1)
wp = os.path.join(OUT, "wrf", "audio.wrf")
if os.path.exists(wp):
    s = open(wp, "rb").read().decode("latin-1")
    marker = 'directory\t"audio/mf"\r\n'
    add = "".join('file\t\tWAV\t"%s"\r\n' % f for f in files if ('"%s"' % f) not in s)
    if add and marker in s:
        s = s.replace(marker, marker + add, 1)
        open(wp, "wb").write(s.encode("latin-1"))
print("Panzerungs-Treffer-Klang:", ", ".join(files))
