"""clink_snd.py OUT - (Wunsch 22.11. 16:37 "Die Artillerie-Shells sollen mit einem 'Kliing'-Sound zu Boden fallen"): hell klingender
Aufprall einer Messinghuelse - kurzer Anschlag, unharmonische Eigentoene eines kleinen Messingrohrs (Schwebung = metallisches Schimmern),
ein zweiter, leiserer Hopser kurz danach und ein dumpfes Tock vom Boden. 3 Fassungen. Die Engine (effects.cpp, Huelse) spielt einen
davon beim ersten Bodenkontakt am Ort. Schreibt OUT/audio/mf/casing_clink_0..2.ogg + audio.json (Gruppe ModCasing); VOR mfwrf.py
(Ladeliste) - steht der Eintrag dort schon nicht, wird er in eine vorhandene wrf/audio.wrf nachgetragen."""
import sys, os, json, subprocess, wave
import numpy as np

OUT = sys.argv[1]
SR = 44100
AD = os.path.join(OUT, "audio", "mf")
os.makedirs(AD, exist_ok=True)


def ring(t, f0, amp, rng):
    ratios = [1.0, 2.32, 3.88, 5.31, 6.94]
    taus = [0.42, 0.26, 0.16, 0.10, 0.065]
    amps = [1.0, 0.72, 0.48, 0.30, 0.18]
    y = np.zeros_like(t)
    for r, tau, a in zip(ratios, taus, amps):
        f = f0 * r * (1 + rng.uniform(-0.01, 0.01))
        det = f * rng.uniform(0.002, 0.005)               # zwei nahe Toene -> Schwebung (Schimmern)
        ph = rng.uniform(0, 6.3)
        y += a * np.exp(-t / tau) * (np.sin(2 * np.pi * f * t + ph) + 0.6 * np.sin(2 * np.pi * (f + det) * t + ph * 0.7))
    # Anschlag: sehr kurzes, hohes Rauschen
    n = rng.standard_normal(t.size) * np.exp(-t / 0.0025)
    n = np.diff(np.concatenate([[0.0], n]))                # hochpass
    return amp * (y / 2.6 + 0.9 * n)


def make(seed, f0, gap):
    rng = np.random.default_rng(seed)
    dur = 0.95
    t = np.arange(int(SR * dur)) / SR
    y = ring(t, f0, 1.0, rng)
    # zweiter Hopser, leiser und etwas hoeher (andere Lage)
    k = int(SR * gap)
    t2 = np.arange(t.size - k) / SR
    y[k:] += ring(t2, f0 * 1.04, 0.45, rng)
    # dumpfes Tock vom Boden
    y += 0.35 * np.exp(-t / 0.018) * np.sin(2 * np.pi * 240 * t) * (1 - np.exp(-t / 0.001))
    y[:int(SR * 0.0008)] *= np.linspace(0, 1, int(SR * 0.0008))
    y[-int(SR * 0.05):] *= np.linspace(1, 0, int(SR * 0.05))
    return y / (np.abs(y).max() + 1e-9) * 0.82


VARIANTS = [(3701, 2350.0, 0.11), (3702, 2050.0, 0.14), (3703, 2650.0, 0.09)]
files = []
for k, (seed, f0, gap) in enumerate(VARIANTS):
    y = make(seed, f0, gap)
    wav = os.path.join(AD, "casing_clink_%d.wav" % k)
    with wave.open(wav, "wb") as w:
        w.setnchannels(1); w.setsampwidth(2); w.setframerate(SR)
        w.writeframes((y * 32767).astype("<i2").tobytes())
    ogg = os.path.join(AD, "casing_clink_%d.ogg" % k)
    subprocess.run(["ffmpeg", "-hide_banner", "-loglevel", "error", "-y", "-i", wav, "-ac", "1", "-ar", "22050", "-c:a", "libvorbis", "-q:a", "5",
                    "-fflags", "+bitexact", "-flags:a", "+bitexact", ogg], check=True)
    os.remove(wav)
    files.append("casing_clink_%d.ogg" % k)

ap = os.path.join(OUT, "audio", "audio.json")
A = json.load(open(ap, encoding="utf-8"))
A["ModCasing"] = {"_name": "Shell casing clink", "data": [{"fileName": f, "loop": False, "range": 1300, "volume": 70} for f in files]}
json.dump(A, open(ap, "w"), indent=1)
wp = os.path.join(OUT, "wrf", "audio.wrf")
if os.path.exists(wp):
    s = open(wp, "rb").read().decode("latin-1")
    marker = 'directory\t"audio/mf"\r\n'
    add = "".join('file\t\tWAV\t"%s"\r\n' % f for f in files if ('"%s"' % f) not in s)
    if add and marker in s:
        s = s.replace(marker, marker + add, 1)
        open(wp, "wb").write(s.encode("latin-1"))
print("Huelsen-Klang:", ", ".join(files))
