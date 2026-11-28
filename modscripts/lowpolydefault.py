"""lowpolydefault.py OUT - (Wunsch 22.11. 20:01 "Standardmaessig immer die Low-Poly-Variante benutzen. Die High-Poly nur fuer spaetere Zwecke
(AR-Mod) in der Hinterhand halten."): Jedes Modell X_lp.pie (rodinscav.py --lp) ersetzt im Paket sein X.pie - unter dem ORIGINALNAMEN, damit
alle Namensregeln weiter greifen (Stats, Animations-Ereignisse, Ziel-Varianten -shoulder/-kneel/-aim, Modell-Leiter). Verweise in den
Low-Poly-Dateien auf andere *_lp.pie werden auf die Originalnamen umgestellt. Danach liegen keine *_lp.pie mehr im Paket (die Engine-LOD-Umschaltung
findet nichts mehr und tut nichts). High-Poly-Texturseiten, auf die kein Modell mehr verweist, fliegen aus dem Paket (weniger Ladezeit/Speicher).
Die High-Poly-Modelle bleiben ausserhalb des Pakets erhalten: rodinscav.py erzeugt sie bei jedem Bau neu (Zwischenablage cache_rodinscav),
eine Kopie des letzten Stands liegt in /home/claude/w/hp_reserve/.   lowpolydefault.py OUT"""
import sys, os, re, glob, shutil

OUT = sys.argv[1]
RES = "/home/claude/w/hp_reserve"
os.makedirs(RES, exist_ok=True)
DIRS = [os.path.join(OUT, d) for d in ("components/bodies", "components/weapons", "components/prop", "structs", "features", "effects")]
lp = []
for d in DIRS:
    lp += glob.glob(os.path.join(d, "*_lp.pie"))
names = {os.path.basename(p)[:-len("_lp.pie")] for p in lp}
pat = re.compile(r"([A-Za-z0-9_\-]+)_lp\.pie", re.I)
n = 0
for p in sorted(lp):
    base = os.path.basename(p)[:-len("_lp.pie")]
    hp = os.path.join(os.path.dirname(p), base + ".pie")
    if os.path.exists(hp):
        shutil.copyfile(hp, os.path.join(RES, base + ".pie"))   # High-Poly in Reserve
    txt = open(p, encoding="latin-1").read()
    txt = pat.sub(lambda m: m.group(1) + ".pie" if m.group(1) in names else m.group(0), txt)
    open(hp, "w", encoding="latin-1", newline="").write(txt)
    os.remove(p)
    n += 1
# Texturseiten, auf die nichts mehr verweist (nur die High-Poly-Rodin-Seiten), in die Reserve verschieben
used = set()
for d in DIRS:
    for f in glob.glob(os.path.join(d, "*.pie")):
        for line in open(f, encoding="latin-1"):
            if line.startswith(("TEXTURE", "NORMALMAP", "SPECULARMAP")):
                parts = line.split()
                if len(parts) >= 3:
                    used.add(parts[2].lower())
moved = []
TP = os.path.join(OUT, "texpages")
for f in glob.glob(os.path.join(TP, "page-13*-rodin*.png")):
    b = os.path.basename(f)
    if b.lower() not in used:
        shutil.move(f, os.path.join(RES, b)); moved.append(b)
left = glob.glob(os.path.join(OUT, "**", "*_lp.pie"), recursive=True)
print("Low-Poly als Standard: %d Modelle ersetzt, High-Poly-Seiten in Reserve: %s, uebrige _lp: %d" % (n, ", ".join(sorted(moved)) or "-", len(left)))
