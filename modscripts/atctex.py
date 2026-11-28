"""atctex.py OUT - (Wunsch 20.11. 02:13 "Die Textur vom ATC tower sehr viel schaerfer machen. Sie ist extrem pixelig. Aber nicht nur
verschwommen machen, sondern mit etwas mehr Detail. Aber immer noch 'schlecht' genug fuer classic WZ Grafik!")
Der Flugkontrollturm (miairtrf.pie) benutzt page-10-laboratories - im Spiel 1024 x 1024, aber eigentlich die 256er Vorlage mit 4 x 4
grossen Pixelbloecken. Fuer den Turm entsteht eine eigene Seite page-1800-atc.png:
  - wo die Seite aus Pixelbloecken besteht: Real-ESRGAN 4x (esrgan_np, nur Gewichte) aus der 256er Vorlage -> echte Einzelheiten
    (Fugen, Risse, Kanten) statt Bloecke; 22 % der Original-Pixel bleiben beigemischt, feines Korn auf Beton, leicht nachgeschaerft
    -> schaerfer, aber noch klassischer WZ-Look
  - schon feine Stellen der Seite bleiben unveraendert
Spielerfarben-Maske page-10_tcmask -> page-1800_tcmask (gleiche Lage). Die anderen Gebaeude mit page-10 bleiben wie sie sind."""
import sys, os, shutil
import numpy as np, cv2
from PIL import Image
sys.path.insert(0, "/home/claude/w")
import esrgan_np

OUT = sys.argv[1]
TP = os.path.join(OUT, "texpages"); SD = os.path.join(OUT, "structs")
SRC = "/tmp/claude-0/cmp/base/texpages/page-10-laboratories.png"
NEW = "page-1800-atc.png"
b = np.array(Image.open(SRC).convert("RGBA"))
rgb = b[..., :3].astype(np.float32)
small = b[2::4, 2::4, :3].astype(np.float32)
sr = esrgan_np.sr4(small)
# Pixelblock-Stellen finden: Streuung innerhalb der 4x4-Bloecke klein
H, W = rgb.shape[:2]
blk = rgb.reshape(H // 4, 4, W // 4, 4, 3).std(axis=(1, 3)).mean(-1)
blocky = (blk < 3.0).astype(np.float32)
blocky = cv2.resize(cv2.GaussianBlur(blocky, (0, 0), 1.0), (W, H), interpolation=cv2.INTER_LINEAR)[..., None]
mix = 0.78 * sr + 0.22 * rgb
rng = np.random.default_rng(3)
sat = (mix.max(-1, keepdims=True) - mix.min(-1, keepdims=True)) / np.maximum(mix.max(-1, keepdims=True), 1)
g = cv2.GaussianBlur(rng.normal(0, 1, (H, W)).astype(np.float32), (0, 0), 0.6)[..., None]
mix = mix * (1 + 0.06 * g * (1 - np.clip(sat * 2, 0, 1)))
mix = mix + 0.45 * (mix - cv2.GaussianBlur(mix, (0, 0), 1.2))
res = blocky * mix + (1 - blocky) * rgb
out = np.dstack([np.clip(res, 0, 255).astype(np.uint8), b[..., 3]])
Image.fromarray(out, "RGBA").save(os.path.join(TP, NEW), optimize=True)
tc = os.path.join(TP, "page-10_tcmask.png")
if not os.path.exists(tc):
    tc = "/tmp/claude-0/cmp/base/texpages/page-10_tcmask.png"
if os.path.exists(tc):
    shutil.copyfile(tc, os.path.join(TP, "page-1800_tcmask.png"))
n = 0
for fn in os.listdir(SD):
    if fn.lower() == "miairtrf.pie":
        p = os.path.join(SD, fn)
        t = open(p, encoding="latin-1").read()
        t2 = t.replace("page-10-laboratories.png", NEW)
        if t2 != t:
            open(p, "w", encoding="latin-1", newline="\n").write(t2); n += 1
print("ATC-Turm: eigene scharfe Textur %s (%d Modell), Pixelblock-Anteil %.0f %%" % (NEW, n, float(blocky.mean()) * 100))
