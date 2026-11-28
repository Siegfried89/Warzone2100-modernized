"""loadfix.py OUT - (23.11. 04:00, Log 03:44) Fehlermeldungen beim Laden vermeiden, ohne das Spiel zu veraendern.
1. Forschungs-Kategorien pruefen. Warzone verlangt: alle Themen einer Kategorie ("category")
bilden EINE gerade Voraussetzungs-Kette. Sonst meldet das Spiel beim Laden einen Fehler und verwirft die Kategorie.
Seit kanon.py die Kampagnenwerte zurueckholt, haben R-Struc-Power-Upgrade01/02 die Kampagnen-Voraussetzungen (01 -> 02), die
Mehrspieler-Zwischenstufen 01b/01c haengen daneben -> die Kette "Power" verzweigt.
2. Waffen mit gleicher kurzer und langer Reichweite (MF-Nahkampfarme): Warzone verlangt dann gleiche Trefferchancen und meldet
   sonst ~60 Fehler. Bei gleichen Reichweiten zaehlt im Spiel ohnehin nur die kurze Trefferchance -> longHit = shortHit.
Dieses Skript macht genau das, was das Spiel ohnehin tut (Kategorie verwerfen), nur ohne Fehlermeldung: verzweigte Kategorien
verlieren das Feld "category" bei allen ihren Themen. Am Spielablauf aendert sich nichts. NACH kanon.py."""
import sys, os, json

OUT = sys.argv[1]
p = os.path.join(OUT, "stats", "research.json")
R = json.load(open(p, encoding="utf-8"))
T = {k: v for k, v in R.items() if isinstance(v, dict) and k != "_config_"}

anc = {}


def ancestors(k, stack=()):
    if k in anc:
        return anc[k]
    if k in stack:   # Kreis - nicht weiter verfolgen
        return set()
    out = set()
    for q in T.get(k, {}).get("requiredResearch", []) or []:
        if q in T:
            out.add(q)
            out |= ancestors(q, stack + (k,))
    anc[k] = out
    return out


cats = {}
for k, v in T.items():
    c = v.get("category")
    if c:
        cats.setdefault(c, []).append(k)

dropped = []
for c, mem in sorted(cats.items()):
    ok = all(a == b or a in ancestors(b) or b in ancestors(a) for i, a in enumerate(mem) for b in mem[i + 1:])
    if not ok:
        for k in mem:
            T[k].pop("category", None)
        dropped.append("%s (%d Themen)" % (c, len(mem)))

if dropped:
    json.dump(R, open(p, "w", encoding="utf-8"), indent="\t", sort_keys=True)
print("Forschungs-Kategorien: %d geprueft, verzweigt und entfernt: %s" % (len(cats), ", ".join(dropped) or "keine"))

wp = os.path.join(OUT, "stats", "weapons.json")
W = json.load(open(wp, encoding="utf-8"))
nh = 0
for k, v in W.items():
    if not isinstance(v, dict) or "longRange" not in v:
        continue
    sr = v.get("shortRange", v["longRange"])
    sh = v.get("shortHit", v.get("longHit"))
    if sr == v["longRange"] and sh is not None and v.get("longHit") != sh:
        v["longHit"] = sh; nh += 1
if nh:
    json.dump(W, open(wp, "w", encoding="utf-8"), indent="\t", sort_keys=True)
print("Waffen mit gleichen Reichweiten, Trefferchancen angeglichen:", nh)
