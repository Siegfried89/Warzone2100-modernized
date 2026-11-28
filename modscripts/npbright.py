"""npbright.py OUT - (Wunsch 28.11. 17:36 "Es gibt mehrere Varianten der 3 New-Paradigm-Ruempfe, deren Texturen sind unterschiedlich hell.
In der Spalte NP die drei bekannten ... ziemlich dunkel im Vergleich zu denen, die ein Mod hereinbringt (schoen hell). Bitte fuer beide die
helle Variante verwenden"): Bug, Scorpion und Mantis (Body4ABT/Body8MBT/Body12SUP) bekommen die helle Seite der WZ2120-Fassungen
(page-1341-w2-14b = WZ2120 page-14b, gleiche Aufteilung wie page-14, die UV sind identisch). Normalen-/Glanzkarten bleiben (gleiche
Aufteilung). Dazu eine Teamfarben-Maske fuer die helle Seite (aus page-14, gleiche Aufteilung) - damit zeigen die Originale UND die
"II"-Fassungen die Teamfarbe. NACH wz2120bodies.py (legt page-1341 an), VOR impostors.py (Fern-Sprites aus den Modellen)."""
import sys, os
from PIL import Image

OUT = sys.argv[1]
BRIGHT = "page-1341-w2-14b-droid-hubs.png"
MASK_SRC = "/tmp/claude-0/cmp/base/texpages/page-14_tcmask.png"
TP = os.path.join(OUT, "texpages")
if not os.path.exists(os.path.join(TP, BRIGHT)):
    print("NP hell: %s fehlt (wz2120bodies.py nicht gelaufen?) - uebersprungen" % BRIGHT); sys.exit(0)
n = 0
for f in ("drlbod04.pie", "drmbod08.pie", "drhbod12.pie"):
    p = os.path.join(OUT, "components", "bodies", f)
    if not os.path.exists(p):
        continue
    s = open(p, encoding="latin-1").read()
    t = s.replace("TEXTURE 0 page-14-droid-hubs.png", "TEXTURE 0 " + BRIGHT)
    if t != s:
        open(p, "w", encoding="latin-1", newline="\n").write(t); n += 1
mask = os.path.join(TP, "page-1341_tcmask.png")
if not os.path.exists(mask) and os.path.exists(MASK_SRC):
    im = Image.open(MASK_SRC)
    (im.getchannel("A") if im.mode in ("RGBA", "LA") else im.convert("L")).save(mask, optimize=True)
print("NP hell: %d Rumpfmodelle auf %s, Teamfarben-Maske %s" % (n, BRIGHT, "da" if os.path.exists(mask) else "FEHLT"))
