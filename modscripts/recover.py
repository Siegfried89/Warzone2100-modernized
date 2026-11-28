"""Bergen von Fahrzeugteilen + Reparatur-Funken (Wunsch 16.11. Punkt 10):
  - Feature "ModTurretPart": abgeschossener Turm, der am Boden liegt (Typ OIL DRUM = kann aufgesammelt werden).
    Die Engine (modrecover.cpp) zeichnet darauf die echte Waffe des Fahrzeugs; das Modell hier ist nur Ersatz (z. B. nach dem Laden).
  - Klang "repair_zap_0..2.ogg": elektrisches Zischen/Knistern beim Reparieren (blaue Funken).
recover.py OUT   (VOR mfwrf.py wegen audio/mf)"""
import sys, os, json, subprocess, wave
import numpy as np

OUT = sys.argv[1]
fp = os.path.join(OUT, "stats", "features.json")
F = json.load(open(fp, encoding="utf-8"))
e = dict(F["OilDrum"])
e.update({"id": "ModTurretPart", "name": "Turret (salvage)", "hitpoints": 60, "startVisible": 1})
F["ModTurretPart"] = e
json.dump(F, open(fp, "w", encoding="utf-8"), indent="\t", sort_keys=True)

SR = 22050
AD = os.path.join(OUT, "audio", "mf"); os.makedirs(AD, exist_ok=True)
names = []
for k in range(3):
    rng = np.random.default_rng(900 + k)
    dur = 0.9 + 0.25 * k
    n = int(SR * dur); t = np.arange(n) / SR
    # Lichtbogen: Brummen 100/150 Hz mit Oberwellen, stark verzerrt, dazu Knister-Impulse und helles Zischen
    hum = np.sign(np.sin(2 * np.pi * 100 * t)) * 0.25 + 0.2 * np.sin(2 * np.pi * 150 * t + 0.3)
    crackle = np.zeros(n)
    for _ in range(int(40 * dur)):
        p = rng.integers(0, n - 400); ln = rng.integers(40, 300)
        crackle[p:p + ln] += rng.standard_normal(ln) * np.exp(-np.arange(ln) / (ln / 4)) * rng.uniform(0.4, 1.0)
    hiss = rng.standard_normal(n)
    # Hochpass fuer das Zischen (einfacher Differenzfilter, zweimal)
    hiss = np.diff(np.diff(hiss, prepend=0), prepend=0) * 0.35
    flick = 0.55 + 0.45 * (rng.random(n // 220 + 1).repeat(220)[:n] > 0.35)
    y = (0.35 * hum + 0.8 * crackle + 0.5 * hiss) * flick
    env = np.minimum(1, t / 0.03) * np.minimum(1, (dur - t) / 0.12)
    y = np.tanh(2.2 * y * env)
    y = y / (np.abs(y).max() + 1e-9) * 0.8
    wav = os.path.join(AD, "repair_zap_%d.wav" % k)
    with wave.open(wav, "wb") as w:
        w.setnchannels(1); w.setsampwidth(2); w.setframerate(SR)
        w.writeframes((y * 32767).astype("<i2").tobytes())
    ogg = wav[:-4] + ".ogg"
    subprocess.run(["ffmpeg", "-hide_banner", "-loglevel", "error", "-y", "-i", wav, "-ac", "1", "-c:a", "libvorbis", "-q:a", "3",
                    "-fflags", "+bitexact", "-flags:a", "+bitexact", ogg], check=True)
    os.remove(wav)
    names.append(os.path.basename(ogg))
ap = os.path.join(OUT, "audio", "audio.json")
A = json.load(open(ap, encoding="utf-8"))
A["ModRepairZap"] = {"_name": "Repair sparks", "data": [{"fileName": f, "loop": False, "range": 1400, "volume": 70} for f in names]}
json.dump(A, open(ap, "w"), indent=1)
print("Bergen: Feature ModTurretPart, Reparatur-Klang", ", ".join(names))
