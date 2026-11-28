"""infscale.py OUT - Wunsch 18.11. 22:58: "ALLE Infanteristen um 25 % vergroessern."
Alle Infanterie-Modelle (3D-Scavenger, NP-Soldaten, MF-Besatzung, Sprite-Scavenger; Steh-, Lauf-, Schuss- und Ziel-Modelle samt Waffe,
Helm, Brille, Haaren) und die Sterbe-Animation werden gleichmaessig um 25 % groesser: Punkte, Waffen-/Muendungspunkte (CONNECTORS) und
die Wege der Animation (ANIMOBJECT-Positionen). Normalen bleiben (gleichmaessige Vergroesserung). Cyborgs und Combots bleiben, wie sie sind.
Laeuft NACH allen Skripten, die Infanterie-Modelle bauen oder lesen (infhead.py, infskin.py), VOR impostors.py.   infscale.py OUT"""
import sys, os, re, glob
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from wz_scale import scale_pie

F = 1.25
OUT = sys.argv[1]
BD = os.path.join(OUT, "components", "bodies")
n = 0
for p in sorted(glob.glob(os.path.join(BD, "*.pie"))):
    b = os.path.basename(p).lower()
    if not (re.match(r"^(exbloke|runanim|fireknee)", b) or b == "bloodfall.pie"):
        continue
    t = open(p, encoding="latin-1", newline="").read()
    open(p, "w", encoding="latin-1", newline="").write(scale_pie(t, F))
    n += 1
print("Infanterie %d %% groesser: %d Modelle" % (round((F - 1) * 100), n))
