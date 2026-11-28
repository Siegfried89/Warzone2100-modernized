"""tanksnd.py OUT - Wunsch 17.11. 15:34: "Motor- und Kettengeraeusche bei mittleren und schweren Panzern (z. B. Cobra Halbkette/Ketten,
Python Halbketten/Ketten). Das gilt fuer alle mittleren und schweren Ruempfe."
Aus echten Aufnahmen (keine Synthese): Dieselmotor aus Mayday ("losfahr*", "motorstart*", schon fuer die MG-Sounds benutzt, Quellen in
w/mayday_src) und das WZ-Kettenrasseln tread.ogg. Je Groesse (mittel / schwer) und Laufwerk (Ketten / Halbketten):
  tank_<m|h>_<trk|ht>_move.ogg  nahtlose Schleife 7,7 s: Motor-Dauerton (tiefer bei schwer) + Kettenrasseln (Halbkette leiser, Ketten
                                 schwerer: langsamer abgespielt)
  tank_<m|h>_start.ogg           Anlassen + Gas geben (Mayday motorstart), geht in die Schleife ueber (Engine: Start-Ton, dann Schleife)
  tank_<m|h>_stop.ogg            Motor laeuft aus (Ende der Motorschleife, Drehzahl sinkt)
Die Engine (move.cpp, modTankTrack) nimmt sie fuer alle Ketten-/Halbkettenfahrzeuge mit mittlerem oder schwerem Rumpf statt tread.ogg.
Eintraege in audio.json (Gruppe ModTankSounds); Ladeliste: mfwrf.py (laeuft danach).   tanksnd.py OUT"""
import sys, os, json, subprocess
import numpy as np

OUT = sys.argv[1]
SRC = "/home/claude/w/mayday_src"
TREAD = "/tmp/claude-0/cmp/base/audio/sfx/vehicle/tread.ogg"
AD = os.path.join(OUT, "audio", "mf"); os.makedirs(AD, exist_ok=True)
SR = 22050


def load(p, rate=1.0):
    """Datei als float-Mono; rate < 1 = langsamer/tiefer (Resampling ueber ffmpeg asetrate)"""
    af = "asetrate=%d,aresample=%d" % (int(SR * rate), SR) if rate != 1.0 else "aresample=%d" % SR
    raw = subprocess.run(["ffmpeg", "-v", "error", "-i", p, "-ac", "1", "-af", af, "-f", "s16le", "-"], capture_output=True, check=True).stdout
    return np.frombuffer(raw, "<i2").astype(np.float64) / 32768.0


def loop_of(x, L, seg=(0.0, 1.0), xf=0.35, seed=1):
    """nahtlose Schleife der Laenge L Sekunden aus dem Abschnitt seg (Anteile) von x: ueberlappende Stuecke mit
    Gleichleistungs-Ueberblendung, das Ende wird in den Anfang geblendet"""
    rng = np.random.RandomState(seed)
    a, b = int(len(x) * seg[0]), int(len(x) * seg[1])
    s = x[a:b]
    n, f = int(L * SR), int(xf * SR)
    out = np.zeros(n + 3 * f)
    w = np.sin(np.linspace(0, np.pi / 2, f)) ** 2
    pos = 0
    while pos < n + f:          # auch das Stueck hinter dem Ende fuellen (wird in den Anfang geblendet)
        st = rng.randint(0, max(1, len(s) - f * 3))
        piece = s[st:st + min(len(s) - st, n + 3 * f - pos)].copy()
        if len(piece) <= 2 * f:
            break
        piece[:f] *= w if pos > 0 else 1.0
        piece[-f:] *= w[::-1]
        out[pos:pos + len(piece)] += piece
        pos += len(piece) - f
    y = out[:n].copy()
    y[:f] = y[:f] * w + out[n:n + f] * w[::-1]       # Ende in den Anfang
    return y


def norm(y, peak=0.8):
    m = np.abs(y).max()
    return y * (peak / m) if m > 0 else y


def lowboost(y, amount):
    """leichter Tiefen-Schub (einfacher Tiefpass dazugemischt)"""
    k = int(SR / 180)
    lp = np.convolve(y, np.ones(k) / k, "same")
    return y + lp * amount


def save(name, y):
    wav = os.path.join(AD, name.replace(".ogg", ".wav"))
    import wave
    with wave.open(wav, "wb") as w:
        w.setnchannels(1); w.setsampwidth(2); w.setframerate(SR)
        w.writeframes((np.clip(y, -1, 1) * 32767).astype("<i2").tobytes())
    subprocess.run(["ffmpeg", "-hide_banner", "-loglevel", "error", "-y", "-i", wav, "-ac", "1", "-c:a", "libvorbis", "-q:a", "4",
                    "-fflags", "+bitexact", "-flags:a", "+bitexact", os.path.join(AD, name)], check=True)
    os.remove(wav)


L = 7.7     # Schleifenlaenge (2 x tread.ogg), damit Motor und Kette an derselben Stelle nahtlos umspringen
files = []
for size, rate, engines, starts in (("m", 1.0, ["losfahr02.wav", "losfahr07.wav"], "motorstart02.wav"),
                                     ("h", 0.84, ["losfahr03.wav", "losfahr09.wav"], "motorstart03.wav")):
    # Motor: zwei Aufnahmen gemischt, Dauerteil (ohne Anfahr-Spitze), bei schwer tiefer
    eng = None
    for i, f in enumerate(engines):
        e = loop_of(load(os.path.join(SRC, f), rate), L, seg=(0.18, 0.92), seed=11 + i)
        eng = e if eng is None else eng + e * 0.8
    eng = norm(lowboost(eng, 0.6 if size == "h" else 0.3), 0.8)
    for prop, tread_gain, tread_rate in (("trk", 0.85, 0.92 if size == "m" else 0.82), ("ht", 0.5, 1.0)):
        tr = load(TREAD, tread_rate)
        tr = loop_of(tr, L, seg=(0.0, 1.0), xf=0.2, seed=3)
        mix = norm(eng * 0.75 + norm(tr, 0.8) * tread_gain, 0.85)
        nm = "tank_%s_%s_move.ogg" % (size, prop)
        save(nm, mix); files.append((nm, True))
    # Anlassen: Aufnahme + weicher Uebergang in den Motorton (letzte 0,4 s)
    st = load(os.path.join(SRC, starts), rate)
    tail = eng[:int(0.6 * SR)]
    f = int(0.4 * SR)
    w = np.linspace(0, 1, f)
    st2 = np.concatenate([st[:-f], st[-f:] * (1 - w) + tail[:f] * w, tail[f:] * np.linspace(1, 0.6, len(tail) - f)])
    save("tank_%s_start.ogg" % size, norm(lowboost(st2, 0.4), 0.8)); files.append(("tank_%s_start.ogg" % size, False))
    # Auslaufen: Motorton, Drehzahl sinkt (abschnittsweise langsamer abgespielt) und blendet aus
    seg = eng[:int(1.6 * SR)]
    t = np.linspace(0, 1, len(seg))
    speed = 1.0 - 0.35 * t                                  # Drehzahl faellt
    idx = np.cumsum(speed); idx = idx / idx[-1] * (len(seg) - 1)
    stop = np.interp(idx, np.arange(len(seg)), seg) * (1 - t) ** 1.5
    save("tank_%s_stop.ogg" % size, norm(stop, 0.7)); files.append(("tank_%s_stop.ogg" % size, False))

ap = os.path.join(OUT, "audio", "audio.json")
A = json.load(open(ap, encoding="utf-8"))
A["ModTankSounds"] = {"_name": "Medium/heavy tank engine and tracks",
                      "data": [{"fileName": f, "loop": lp, "range": 2000, "volume": 30 if lp else 34} for f, lp in files]}
json.dump(A, open(ap, "w"), indent=1)
print("Panzer-Motor/Ketten: " + ", ".join(f for f, _ in files))
