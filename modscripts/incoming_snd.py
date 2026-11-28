"""Anflug-Geraeusch einer Artilleriegranate (Wunsch 16.11. Punkt 1): hohes, bedrohliches Rauschen/Pfeifen aus der Luft,
das in der Tonhoehe faellt (Doppler) und lauter wird - endet genau beim Einschlag. 3 Fassungen, je 1,5 s.
Die Engine (modincoming.cpp) spielt eine davon 1,5 s vor dem Einschlag am Zielpunkt. incoming_snd.py OUT
Schreibt OUT/audio/mf/incoming_0..2.ogg (Ladeliste: mfwrf.py) und den audio.json-Eintrag (Gruppe ModIncoming)."""
import sys, os, json, subprocess, wave
import numpy as np

OUT = sys.argv[1]
SR = 22050
DUR = 1.5
AD = os.path.join(OUT, "audio", "mf")
os.makedirs(AD, exist_ok=True)


def bandpass_noise(n, centre, width, rng):
    """Rauschen mit zeitlich wanderndem Band (Frequenz je Abtastwert) - ueber kurze Bloecke im Frequenzraum gefiltert"""
    out = np.zeros(n)
    blk = 1024
    hop = blk // 2
    win = np.hanning(blk)
    for s in range(0, n - blk, hop):
        x = rng.standard_normal(blk) * win
        X = np.fft.rfft(x)
        f = np.fft.rfftfreq(blk, 1.0 / SR)
        c = centre[min(n - 1, s + blk // 2)]
        w = width[min(n - 1, s + blk // 2)]
        X *= np.exp(-0.5 * ((f - c) / w) ** 2)
        out[s:s + blk] += np.fft.irfft(X, blk) * win
    return out


def make(seed, f0, f1, tone_mix):
    rng = np.random.default_rng(seed)
    n = int(SR * DUR)
    t = np.arange(n) / SR
    u = t / DUR
    # Tonhoehe: faellt erst langsam, kurz vor dem Einschlag schneller (Doppler beim Herabstuerzen)
    f = f1 + (f0 - f1) * (1.0 - u ** 1.6)
    f *= 1.0 + 0.012 * np.sin(2 * np.pi * 7.0 * t + rng.uniform(0, 6))        # leichtes Flattern
    ph = 2 * np.pi * np.cumsum(f) / SR
    tone = np.sin(ph) + 0.35 * np.sin(2 * ph + 0.4) + 0.12 * np.sin(3 * ph + 1.1)
    tone *= 1.0 + 0.25 * np.sin(2 * np.pi * 23.0 * t)                          # Luftwirbel am Geschoss
    rush = bandpass_noise(n, f * 1.15, 120 + 260 * u, rng)
    rush /= np.abs(rush).max() + 1e-9
    hiss = bandpass_noise(n, np.full(n, 4200.0), np.full(n, 1800.0), rng)
    hiss /= np.abs(hiss).max() + 1e-9
    # Lautstaerke: aus der Ferne heran - steigt stark an, ganz am Ende sehr laut
    env = (0.04 + 0.96 * u ** 2.4)
    env *= np.clip(t / 0.08, 0, 1)
    y = env * (tone_mix * tone / 1.5 + (1 - tone_mix) * rush + 0.18 * hiss * u)
    y[-int(SR * 0.012):] *= np.linspace(1, 0, int(SR * 0.012))                 # keine Knackser am Schnitt (Einschlag folgt)
    y = y / (np.abs(y).max() + 1e-9) * 0.85
    return y


VARIANTS = [(1601, 1650.0, 620.0, 0.55), (1602, 1350.0, 540.0, 0.45), (1603, 1900.0, 760.0, 0.62)]
files = []
for k, (seed, f0, f1, mix) in enumerate(VARIANTS):
    y = make(seed, f0, f1, mix)
    wav = os.path.join(AD, "incoming_%d.wav" % k)
    with wave.open(wav, "wb") as w:
        w.setnchannels(1); w.setsampwidth(2); w.setframerate(SR)
        w.writeframes((y * 32767).astype("<i2").tobytes())
    ogg = os.path.join(AD, "incoming_%d.ogg" % k)
    subprocess.run(["ffmpeg", "-hide_banner", "-loglevel", "error", "-y", "-i", wav, "-ac", "1", "-c:a", "libvorbis", "-q:a", "4",
                    "-fflags", "+bitexact", "-flags:a", "+bitexact", ogg], check=True)
    os.remove(wav)
    files.append("incoming_%d.ogg" % k)

ap = os.path.join(OUT, "audio", "audio.json")
A = json.load(open(ap, encoding="utf-8"))
A["ModIncoming"] = {"_name": "Incoming shell", "data": [{"fileName": f, "loop": False, "range": 2600, "volume": 95} for f in files]}
json.dump(A, open(ap, "w"), indent=1)
print("Granaten-Anflug:", ", ".join(files))
