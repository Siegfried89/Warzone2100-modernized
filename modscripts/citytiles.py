"""citytiles.py OUT - traegt die von citymap.py/roadkit.py errechneten Strassenkacheln (citytiles/) in den Mod ein:
  texpages/tertilesc1hw-128/tile-78..N.png, tileset/arizonadecals.txt, tileset/arizonaground.txt, texpages/tertilesc1hw.radar
(alle Arizona-Karten bekommen die zusaetzlichen Kacheln; ohne Verweis in einer Karte ist nichts sichtbar)"""
import sys, os, json, shutil
OUT = sys.argv[1]
KIT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "citytiles")
BASE = "/tmp/claude-0/cmp/base"
man = json.load(open(os.path.join(KIT, "manifest.json")))
first, count = man["first"], man["count"]
td = os.path.join(OUT, "texpages", "tertilesc1hw-128"); os.makedirs(td, exist_ok=True)
# (19.11. 19:54 "schwarze Stellen auf den Custom-Maps"): die Strassenkacheln sind Decals mit durchsichtigen Ecken (60-96 % durchsichtig).
# Die Klassik-Grafik zeichnet keinen Boden-Untergrund - dort waren die schraegen Strassen deshalb schwarz. Jetzt deckend:
# jede Kachel liegt auf dem Arizona-Beton (Kachel 22 = der Untergrund "a_concrete" der anderen Grafikstufen).
from PIL import Image
_bg_path = os.path.join(BASE, "texpages", "tertilesc1hw-128", "tile-22.png")
_bg = Image.open(_bg_path).convert("RGBA").resize((128, 128)) if os.path.exists(_bg_path) else Image.new("RGBA", (128, 128), (128, 124, 118, 255))
for i in range(count):
    src = Image.open(os.path.join(KIT, "tile-%02d.png" % (first + i))).convert("RGBA")
    bg = _bg.resize(src.size) if src.size != _bg.size else _bg
    Image.alpha_composite(bg, src).convert("RGB").save(os.path.join(td, "tile-%02d.png" % (first + i)))
os.makedirs(os.path.join(OUT, "tileset"), exist_ok=True)
# (16.11. 18:30) NICHT mehr die Tileset-Dateien ersetzen (das verdeckte die Listen der Klassik-/HQ-Grafik -> Klassik schwarz):
# die Engine liest "<datei>-extra.txt" zusaetzlich ein
# Decals: alle neuen Kacheln sind Decals (durchsichtiger Rand, darunter der Bodenuntergrund)
ex = [str(first + i) for i in range(count)]
open(os.path.join(OUT, "tileset", "arizonadecals-extra.txt"), "w", newline="\r\n").write("\n".join(["arizona_decals_extra,%d" % len(ex)] + ex) + "\n")
# Untergrund (Ecken): Beton
gx = ["a_concrete,a_concrete,a_concrete,a_concrete"] * count
open(os.path.join(OUT, "tileset", "arizonaground-extra.txt"), "w", newline="\r\n").write("\n".join(["arizona_ground_extra,%d,%d" % (count, first)] + gx) + "\n")
for old in ("arizonadecals.txt", "arizonaground.txt"):
    if os.path.exists(os.path.join(OUT, "tileset", old)): os.remove(os.path.join(OUT, "tileset", old))
# Radar-Farben
R = open(os.path.join(BASE, "texpages", "tertilesc1hw.radar"), encoding="latin-1").read().replace("\r", "").split("\n")
R = [r for r in R if r.strip()]
assert len(R) >= first, len(R)
R = R[:first] + man["radar"]
open(os.path.join(OUT, "texpages", "tertilesc1hw.radar"), "w", newline="\r\n").write("\n".join(R) + "\n")
print("Strassenkacheln: %d neue Kacheln ab Nr. %d in den Mod eingetragen" % (count, first))
