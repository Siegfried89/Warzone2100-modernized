"""specmaps.py OUT - Wunsch 14.11. Punkt 24: Glanzkarten (Specular-Maps) fuer Metallflaechen, z. B. die Python-Ruempfe.
(Die MF-Solarpaneele, MF-Panzer und Combot-Teile haben schon eigene Glanzkarten aus hdtex.py/mftanks.py/solarfix.py.)
(Wunsch 20.11. "Die Specularmaps der Solarpanele deutlich kraeftiger machen (die Normalmaps auch) ... Ebenso aber ein kleines bisschen
weniger, bei den Python und anderen Metallruempfen ..."): kraeftigere Glanzkarten (blanker Stahl bis 0,92 - die Engine gibt ab 0,75
einen scharfen Sonnenreflex dazu, die Solarzellen haben 1,0) und neu Normalenkarten (Fugen, Kanten, Nieten aus der Textur).
Fuer die WZ-Rumpf- und Waffen-Texturseiten (page-14-droid-hubs, page-17-droid-weapons) entsteht je eine *_sm.png und *_nm.png (glanzlib):
  - unbunte, helle, glatte Flaechen (Stahl, Panzerplatten) glaenzen stark, raue/dunkle weniger, farbiger Lack schwach,
  - Fugen und Schatten matt.
Alle Ruempfe (components/bodies) und Waffen (components/weapons) mit diesen Seiten bekommen die Zeilen NORMALMAP/SPECULARMAP
(Bauwerke mit diesen Seiten: glanzbau.py).
specmaps.py OUT"""
import sys, os, glob
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import glanzlib as G

OUT = sys.argv[1]
TP = os.path.join(OUT, "texpages")
SRC = "/tmp/claude-0/cmp/base/texpages"
PAGES = {
    "page-14-droid-hubs.png": (dict(lo=0.42, hi=0.92, paint_lo=0.18, paint_hi=0.42, rough_cut=0.2, bright_lo=0.12, bright_span=0.45), 2.4),
    "page-17-droid-weapons.png": (dict(lo=0.40, hi=0.90, paint_lo=0.18, paint_hi=0.40, rough_cut=0.25, bright_lo=0.12, bright_span=0.45), 2.1),
}

maps = {}
for p, (kw, nstr) in PAGES.items():
    src = os.path.join(TP, p) if os.path.exists(os.path.join(TP, p)) else os.path.join(SRC, p)
    if not os.path.exists(src):
        print("Glanzkarten: Textur fehlt:", p)
        continue
    maps[p] = G.make_maps(src, TP, p[:-4], kw, nstr, fine=0.6)

n = 0
for d in ("bodies", "weapons"):
    for f in glob.glob(os.path.join(OUT, "components", d, "*.pie")):
        if G.link_maps(f, maps):
            n += 1
print("Glanz-/Normalenkarten: %d Texturseiten (%s), %d Modelle verknuepft" % (len(maps), ", ".join(maps), n))
