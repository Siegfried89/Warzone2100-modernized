"""infmaps.py OUT - (Wunsch 22.11. 20:26 "normal und specular maps zu allen neuen Infanteriemodellen (low und high poly) hinzufuegen"):
Die Rodin-Infanteristen (Scavenger, NP-Soldat, Projekt-Soldat, Kollektiv-Krieger, Nexus-Soldat) bekommen fuer ihre Texturseiten je eine
Normalenkarte (*_nm.png) und Glanzkarte (*_sm.png) - fuer die High-Poly-Seiten (page-1382..1386) und die Low-Poly-Seiten (page-1392..1396),
halbe Groesse, Verfahren wie glanzbau.py (glanzlib): Normalen aus Naehten, Falten, Platten der Textur; Glanz je Figur:
  - Stoff/Haut (Scav, NP, Projekt) wenig Glanz, nur helle unbunte Teile (Waffen, Schnallen) etwas mehr,
  - Kollektiv (Chrom-Panzerung) kraeftig, Nexus (schwarze Ausruestung, Helm) mittel.
Alle Modelle dieser Seiten bekommen die Zeilen NORMALMAP/SPECULARMAP. Hinweis Engine: mit Glanzkarte werden sie gerichtet beleuchtet
(Licht- und Schattenseite) statt flach. NACH allen rodinscav.py-Laeufen (auch --lp), VOR lowpolydefault.py.   infmaps.py OUT"""
import sys, os, glob
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import glanzlib as G

OUT = sys.argv[1]
TP = os.path.join(OUT, "texpages")
CLOTH = dict(lo=0.06, hi=0.45, paint_lo=0.04, paint_hi=0.16, rough_cut=0.6)
TACT = dict(lo=0.12, hi=0.62, paint_lo=0.08, paint_hi=0.24, rough_cut=0.5)
CHROME = dict(lo=0.30, hi=0.86, paint_lo=0.14, paint_hi=0.36, rough_cut=0.35)
KIND = {"rodinscav": (CLOTH, 1.6), "rodinnp": (CLOTH, 1.6), "rodinprj": (CLOTH, 1.6), "rodincol": (CHROME, 2.0), "rodinnex": (TACT, 1.8)}
maps = {}
for f in sorted(glob.glob(os.path.join(TP, "page-13[89]?-rodin*.png"))):
    b = os.path.basename(f)
    if b.endswith(("_nm.png", "_sm.png", "_tcmask.png")):
        continue
    key = b.split("-", 2)[2][:-4]                 # rodinscav / rodinscavlp ...
    key = key[:-2] if key.endswith("lp") else key
    if key not in KIND:
        continue
    kw, strength = KIND[key]
    maps[b] = G.make_maps(f, TP, b[:-4], kw, strength, fine=0.6)
linked = 0
for f in sorted(glob.glob(os.path.join(OUT, "components", "bodies", "*.pie"))):
    if G.link_maps(f, maps):
        linked += 1
print("Infanterie-Glanz-/Normalenkarten: %d Seiten (%s), %d Modelle verknuepft" % (len(maps), ", ".join(sorted(maps)), linked))
