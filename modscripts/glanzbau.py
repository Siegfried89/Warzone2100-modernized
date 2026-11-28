"""glanzbau.py OUT - Wunsch 20.11.: "Die Specularmaps der Solarpanele deutlich kraeftiger machen (die Normalmaps auch), dass man deutliche
Sonnenreflexionen sehen kann. Ebenso aber ein kleines bisschen weniger, bei den Python und anderen Metallruempfen und auch sehr vielen
Gebaeuden."
Bisher hatten fast keine Bauwerke Glanz- oder Normalenkarten (8 von ~680 Modellen). Hier bekommen die Texturseiten der Gebaeude je eine
Glanzkarte (*_sm.png) und eine Normalenkarte (*_nm.png), halbe Groesse (glanzlib):
  - Glanz: unbunte, helle, glatte Flaechen (Bleche, Stahl) bis ~0,8 (knapp ueber der Spiegelschwelle 0,75 der Engine: nur blankes
    Metall blitzt leicht), Beton/Rost/Schmutz (unruhige Flaechen) deutlich weniger, farbiger Lack schwach, Fugen matt;
  - Normalen: Fugen, Kanten, Platten und Nieten aus der Textur (Bandpass der Helligkeit), maessig tief.
Alle Bauwerks-Modelle (Mod, Kampagne, Mehrspieler) mit diesen Seiten bekommen die Zeilen NORMALMAP/SPECULARMAP; Modelle, die nur im
Grundspiel liegen, werden dafuer in den Mod kopiert. Bauwerke mit Rumpf-/Waffenseiten bekommen die Karten aus specmaps.py.
Ausgenommen: Sand-/Erdseiten (Graeben), Lava, Asteroiden, Kettenseite.
Hinweis Engine: Modelle MIT Glanzkarte werden gerichtet beleuchtet (Licht- und Schattenseite), Modelle ohne Glanzkarte flach (doppeltes
Umgebungslicht) - die Gebaeude wirken dadurch plastischer.   glanzbau.py OUT"""
import sys, os, glob, re, shutil
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import glanzlib as G

OUT = sys.argv[1]
TP = os.path.join(OUT, "texpages")
ST = os.path.join(OUT, "structs")
BASE = "/tmp/claude-0/cmp/base"
MP = "/tmp/claude-0/cmp/mp"
SKIP = ("page-431-trench", "page-445-lava", "page-470-mfasteroid", "page-16-droid-drives", "page-14-droid-hubs", "page-17-droid-weapons")
BUILD = dict(lo=0.24, hi=0.80, paint_lo=0.14, paint_hi=0.34, rough_cut=0.6)
METAL = dict(lo=0.38, hi=0.88, paint_lo=0.18, paint_hi=0.40, rough_cut=0.3)
METAL_PAGES = ("page-438-hedgehog", "page-433-container")   # blankes Metall (Panzerigel, Container)


def find_page(name):
    for d in (TP, os.path.join(BASE, "texpages"), os.path.join(MP, "texpages")):
        p = os.path.join(d, name)
        if os.path.exists(p):
            return p
    return None


def texture_pages(path):
    head = open(path, encoding="latin-1").read(3000).split("LEVELS")[0]
    return re.findall(r"^TEXTURE\s+\d+\s+(\S+)", head, re.M)


# alle Bauwerks-Modelle: Mod zuerst, dann Mehrspieler, dann Kampagne (Dateiname ohne Gross/Klein)
models = {}
for d in (ST, os.path.join(MP, "structs"), os.path.join(BASE, "structs")):
    for f in sorted(glob.glob(os.path.join(d, "*"))):
        if not f.lower().endswith(".pie"):
            continue
        k = os.path.basename(f).lower()
        if k not in models:
            models[k] = f

# Seiten der Bauwerke -> Karten
want = {}
for k, f in models.items():
    for p in texture_pages(f):
        if p.lower().endswith(".png") and not p.startswith(SKIP):
            want.setdefault(p, 0)
            want[p] += 1
maps = {}
for p in sorted(want):
    src = find_page(p)
    if src is None:
        continue
    if os.path.exists(os.path.join(TP, p[:-4] + "_sm.png")) or os.path.exists(os.path.join(TP, p[:-4] + "_nm.png")):
        continue   # hat schon eigene Karten (Solarpaneele, NASDA, ...): nicht ueberschreiben
    metal = p.startswith(METAL_PAGES)
    maps[p] = G.make_maps(src, TP, p[:-4], METAL if metal else BUILD, 2.2 if metal else 1.8, fine=0.75)
# Rumpf-/Waffenseiten (specmaps.py) auch fuer Bauwerke (Waffentuerme, Bunker mit Rumpfteilen)
for p in ("page-14-droid-hubs.png", "page-17-droid-weapons.png"):
    nm, sm = p[:-4] + "_nm.png", p[:-4] + "_sm.png"
    if os.path.exists(os.path.join(TP, nm)) and os.path.exists(os.path.join(TP, sm)):
        maps[p] = (nm, sm)

linked = copied = 0
for k, f in sorted(models.items()):
    pages = texture_pages(f)
    if not any(p in maps for p in pages):
        continue
    dst = f if os.path.dirname(f) == ST else os.path.join(ST, os.path.basename(f))
    if dst != f:
        shutil.copyfile(f, dst)
        copied += 1
    if G.link_maps(dst, maps):
        linked += 1
print("Glanz-/Normalenkarten Gebaeude: %d Texturseiten, %d Modelle verknuepft (%d aus dem Grundspiel uebernommen)" % (len(maps), linked, copied))
