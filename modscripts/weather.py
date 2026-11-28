"""weather.py OUT -> Wetter-Grafiken und -Klaenge fuer src/modweather.cpp.

Himmel (texpages/):  page-436-sky-storm.png (Gewitterwolken), page-437-sky-sand.png (Sandsturm), page-438-sky-night.png (Nacht mit Sternen
und Mond), page-439-sky-snow.png (Schneehimmel). Alle aus den vorhandenen WZ-Himmeln (Arizona/Urban) umgefaerbt.
Klaenge (audio/weather/): wx_thunder_0..5, wx_rain_0..2, wx_wind_0..3, wx_sand_0..2 (Kunstklaenge aus gefiltertem Rauschen; echte Aufnahmen mit
denselben Dateinamen koennen sie ersetzen). Eintrag in audio.json (Gruppe Weather) und wrf/audio.wrf."""
import sys, os, json, subprocess, tempfile
import numpy as np
from PIL import Image
from scipy.ndimage import gaussian_filter
from scipy.signal import butter, sosfilt
import scipy.io.wavfile as wavfile

OUT = sys.argv[1]
SRC = "/home/claude/w/tex/texpages"
CACHE = "/home/claude/w/wx_cache"
os.makedirs(CACHE, exist_ok=True)
os.makedirs(os.path.join(OUT, "texpages"), exist_ok=True)
rng = np.random.default_rng(436)

# ---------------------------------------------------------------- Himmel
def load_lum(name, size=512):
    im = Image.open(os.path.join(SRC, name)).convert("RGB").resize((size, size), Image.BICUBIC)
    a = np.asarray(im).astype(np.float32) / 255.0
    return 0.299 * a[..., 0] + 0.587 * a[..., 1] + 0.114 * a[..., 2]

def lerp3(c0, c1, t):
    c0 = np.array(c0, np.float32); c1 = np.array(c1, np.float32)
    return c0[None, None, :] * (1 - t[..., None]) + c1[None, None, :] * t[..., None]

def norm(L):
    lo, hi = np.percentile(L, 2), np.percentile(L, 98)
    return np.clip((L - lo) / max(hi - lo, 1e-3), 0, 1)

def save(name, rgb):
    a = np.clip(rgb, 0, 255).astype(np.uint8)
    im = Image.fromarray(a, "RGB").convert("RGBA")
    im.save(os.path.join(OUT, "texpages", name), optimize=True)

H = W = 512
yy = np.linspace(0, 1, H, dtype=np.float32)[:, None] * np.ones((1, W), np.float32)   # 0 oben, 1 unten

urban = norm(gaussian_filter(load_lum("page-25-sky-urban.png"), 0.8, mode="wrap"))
arizona = norm(gaussian_filter(load_lum("page-25-sky-arizona.png"), 1.6, mode="wrap"))

# Gewitter: dunkle, schwere Wolken, nach unten gruenlich-grau aufgehellt
t = np.clip(urban * 1.15 - 0.10, 0, 1) ** 1.5
storm = lerp3((18, 22, 32), (118, 126, 142), t)
storm *= (0.60 + 0.50 * yy)[..., None]
storm += (np.array([4, 9, 3], np.float32)[None, None, :]) * (yy ** 2)[..., None] * 3
save("page-436-sky-storm.png", storm)

# Sandsturm: ockerfarbener Dunst, wenig Kontrast, Horizont-Silhouette entfernt
t = gaussian_filter(arizona, 1.2, mode="wrap")
sand = lerp3((126, 88, 46), (224, 176, 108), t * 0.8 + 0.1)
haze = np.array([196, 152, 94], np.float32)[None, None, :]
mix = np.clip(0.30 + 0.70 * (yy ** 2), 0, 1)[..., None]
sand = sand * (1 - mix) + haze * mix
save("page-437-sky-sand.png", sand)

# Schnee: weisslich-blaugrauer Himmel, weiche Wolken
t = gaussian_filter(urban, 1.0, mode="wrap")
snow = lerp3((146, 158, 174), (234, 240, 248), np.clip(t * 0.9 + 0.1 * yy, 0, 1))
save("page-439-sky-snow.png", snow)

# Nacht: dunkelblauer Himmel, schwache Wolken, Sterne, Mond mit Hof
top, bot = np.array([3, 6, 20], np.float32), np.array([20, 34, 70], np.float32)
night = top[None, None, :] * (1 - yy[..., None]) + bot[None, None, :] * yy[..., None]
cloud = gaussian_filter(np.clip((urban - 0.55) * 2.2, 0, 1), 2.0, mode="wrap")
night += cloud[..., None] * np.array([20, 26, 46], np.float32)[None, None, :] * (0.4 + 0.8 * yy[..., None])
xs, ys = np.meshgrid(np.arange(W, dtype=np.float32), np.arange(H, dtype=np.float32))
star = np.zeros((H, W), np.float32)
for i in range(420):
    x = int(rng.integers(0, W)); y = int(rng.integers(0, int(H * 0.75)))
    b = float(rng.uniform(0.25, 1.0)) ** 1.6
    star[y, x] = max(star[y, x], b)
    if b > 0.7:
        star[y, (x + 1) % W] = max(star[y, (x + 1) % W], b * 0.6)
        star[(y + 1) % H, x] = max(star[(y + 1) % H, x], b * 0.6)
star = gaussian_filter(star, 0.55, mode="wrap") * 2.4
star *= (1 - 0.8 * cloud)
night += star[..., None] * np.array([210, 220, 255], np.float32)[None, None, :]
mx, my, mr = 372.0, 150.0, 17.0
d = np.sqrt((xs - mx) ** 2 + (ys - my) ** 2)
disk = np.clip((mr - d) / 1.5, 0, 1)
glow = np.exp(-(d / 70.0) ** 2) * 0.55 + np.exp(-(d / 22.0) ** 2) * 0.45
night += glow[..., None] * np.array([46, 58, 92], np.float32)[None, None, :]
night = night * (1 - disk[..., None]) + disk[..., None] * np.array([238, 240, 226], np.float32)[None, None, :]
save("page-438-sky-night.png", night)

# ---------------------------------------------------------------- Klaenge
SR = 32000

def noise(n):
    return rng.standard_normal(n).astype(np.float32)

def bp(x, lo, hi, order=2):
    sos = butter(order, [lo, hi], btype="band", fs=SR, output="sos")
    return sosfilt(sos, x).astype(np.float32)

def lp(x, f, order=2):
    return sosfilt(butter(order, f, btype="low", fs=SR, output="sos"), x).astype(np.float32)

def hp(x, f, order=2):
    return sosfilt(butter(order, f, btype="high", fs=SR, output="sos"), x).astype(np.float32)

def fade(x, a, b):
    n = len(x); fi = int(a * SR); fo = int(b * SR)
    e = np.ones(n, np.float32)
    if fi: e[:fi] = np.linspace(0, 1, fi) ** 2
    if fo: e[-fo:] = np.linspace(1, 0, fo) ** 2
    return x * e

def smooth_noise(n, hz):
    """langsame Modulation 0..1"""
    k = max(4, int(n * hz / SR) + 4)
    pts = rng.random(k).astype(np.float32)
    x = np.interp(np.linspace(0, k - 1, n), np.arange(k), pts)
    return gaussian_filter(x.astype(np.float32), SR / hz / 6)

def write_ogg(name, x, gain):
    x = x / (np.max(np.abs(x)) + 1e-6) * gain
    pcm = (np.clip(x, -1, 1) * 32767).astype(np.int16)
    with tempfile.TemporaryDirectory() as td:
        wav = os.path.join(td, "a.wav"); wavfile.write(wav, SR, pcm)
        os.makedirs(os.path.join(OUT, "audio", "weather"), exist_ok=True)
        subprocess.run(["ffmpeg", "-y", "-loglevel", "error", "-i", wav, "-ac", "1", "-c:a", "libvorbis", "-q:a", "3",
                        os.path.join(OUT, "audio", "weather", name)], check=True)

def thunder(i):
    close = [0.0, 0.0, 0.5, 0.5, 1.0, 1.0][i]           # 0 fern, 1 nah
    dur = [7.0, 6.2, 5.0, 4.4, 4.0, 3.4][i]
    n = int(dur * SR)
    t = np.arange(n, dtype=np.float32) / SR
    base = noise(n)
    low = lp(base, 70 + 90 * close, 3)
    mid = bp(base, 90, 700, 2)
    # Grollen: Huellkurve aus mehreren Spitzen
    env = np.zeros(n, np.float32)
    peaks = int(rng.integers(3, 6))
    for p in range(peaks):
        c = rng.uniform(0.05, 0.75) * dur if p else 0.02 * dur
        w = rng.uniform(0.25, 0.7) * (1.3 - 0.4 * close)
        a = rng.uniform(0.4, 1.0) if p else 1.0
        env += a * np.exp(-((t - c) / w) ** 2)
    env *= np.exp(-t / (dur * 0.55))
    env = gaussian_filter(env, SR * 0.02)
    x = (low * 1.4 + mid * (0.35 + 0.4 * close)) * env
    if close > 0.4:    # Knall am Anfang
        crack = hp(noise(n), 700, 2) * np.exp(-t / 0.05) * (0.8 + 0.6 * close)
        crack += bp(noise(n), 200, 2500, 2) * np.exp(-t / 0.12) * 0.7
        x = x + crack * np.max(np.abs(x)) * 0.9
    x = fade(x, 0.01 if close > 0.4 else 0.8, 0.8)
    write_ogg("wx_thunder_%d.ogg" % i, np.tanh(x / (np.max(np.abs(x)) + 1e-6) * 1.6), 0.9)

def rain(i):
    n = int(7.0 * SR); base = noise(n)
    x = bp(base, 1200 + 300 * i, 9000, 2) * 0.9 + bp(noise(n), 300, 1100, 2) * 0.35
    mod = 0.75 + 0.25 * smooth_noise(n, 1.8)
    # einzelne dicke Tropfen
    drops = np.zeros(n, np.float32)
    for _ in range(int(7.0 * 55)):
        p = int(rng.integers(0, n - 900)); a = rng.uniform(0.3, 1.0)
        drops[p:p + 900] += a * hp(noise(900), 2500, 1) * np.exp(-np.arange(900) / 90.0)
    x = x * mod + drops * 0.45
    write_ogg("wx_rain_%d.ogg" % i, fade(x, 0.9, 0.9), 0.55)

def wind(i):
    n = int(7.2 * SR); base = noise(n)
    m1 = smooth_noise(n, 0.55 + 0.1 * i)
    low = lp(base, 260 + 80 * i, 2) * (0.5 + m1)
    howl = bp(noise(n), 380 + 150 * i, 620 + 220 * i, 2) * (0.1 + 1.4 * smooth_noise(n, 0.4) ** 2)
    air = bp(noise(n), 1500, 4500, 2) * 0.25 * (0.3 + m1)
    x = low * 1.2 + howl * 1.0 + air
    write_ogg("wx_wind_%d.ogg" % i, fade(x, 1.1, 1.1), 0.6)

def sandstorm(i):
    n = int(7.0 * SR); base = noise(n)
    m = 0.55 + 0.45 * smooth_noise(n, 0.9)
    x = bp(base, 2200, 7000, 2) * m + bp(noise(n), 700, 2200, 2) * 0.5 * m + lp(noise(n), 300, 2) * 0.8 * (0.4 + m)
    # rieselnde Koerner
    x += hp(noise(n), 4000, 1) * (rng.random(n) < 0.02).astype(np.float32) * 1.2
    write_ogg("wx_sand_%d.ogg" % i, fade(x, 1.0, 1.0), 0.58)

for i in range(6): thunder(i)
for i in range(3): rain(i)
for i in range(4): wind(i)
for i in range(3): sandstorm(i)

# ---------------------------------------------------------------- Eintrag in audio.json + audio.wrf
files = sorted(f for f in os.listdir(os.path.join(OUT, "audio", "weather")) if f.endswith(".ogg"))
ap = os.path.join(OUT, "audio", "audio.json"); A = json.load(open(ap, encoding="utf-8"))
A["Weather"] = {"_name": "Weather", "data": [
    {"fileName": f, "loop": False, "range": 2000, "volume": (90 if f.startswith("wx_thunder") else 60)} for f in files]}
json.dump(A, open(ap, "w"), indent=1)
wp = os.path.join(OUT, "wrf", "audio.wrf"); w = open(wp, "rb").read().decode("latin-1")
if "audio/weather" not in w:
    marker = 'directory\t"audio"\r\nfile\t\tAUDIOCFG\t"audio.json"'
    assert w.count(marker) == 1, "AUDIOCFG-Block nicht gefunden"
    block = 'directory\t"audio/weather"\r\n' + "".join('file\t\tWAV\t"%s"\r\n' % f for f in files)
    open(wp, "wb").write(w.replace(marker, block + marker).encode("latin-1"))
print("Wetter: 4 Himmel +", len(files), "Klaenge eingetragen")

# Sandsturm-Teilchen (16.11.): die Engine (atmos.cpp) sucht effects/misand.pie - fehlte bisher (Fehlermeldung je Teilchen, kostete Leistung)
import numpy as _np
from PIL import Image as _Image
_S = 32
_yy, _xx = _np.mgrid[0:_S, 0:_S].astype(float)
_r = _np.hypot(_xx - (_S - 1) / 2, _yy - (_S - 1) / 2) / (_S / 2)
_a = _np.clip(1.0 - _r, 0, 1) ** 1.6
_img = _np.zeros((_S, _S, 4), _np.uint8)
_img[..., 0], _img[..., 1], _img[..., 2] = 196, 156, 104
_img[..., 3] = (_a * 210).astype(_np.uint8)
_Image.fromarray(_img, "RGBA").save(os.path.join(OUT, "texpages", "page-441-sand.png"))
os.makedirs(os.path.join(OUT, "effects"), exist_ok=True)
open(os.path.join(OUT, "effects", "misand.pie"), "w", newline="\n").write("""PIE 3
TYPE 200
TEXTURE 0 page-441-sand.png 0 0
LEVELS 1
LEVEL 1
POINTS 4
\t3 -3 0
\t-3 -3 0
\t-3 3 0
\t3 3 0
POLYGONS 4
\t200 3 0 1 2 1 1 0 1 0 0
\t200 3 0 2 3 1 1 0 0 1 0
\t200 3 3 2 1 1 0 0 0 0 1
\t200 3 3 1 0 1 0 0 1 1 1
""")
print("Sandsturm-Teilchen: effects/misand.pie")
