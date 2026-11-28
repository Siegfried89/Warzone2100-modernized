"""Riesenfelsen (Feature): die drei Boulder-Modelle (Wuestenmissionen) dreifach (2x2 Felder) und fuenffach (3x3 Felder) vergroessert,
haushoch gegenueber Panzer/Infanterie, sehr viele Trefferpunkte und hohe Panzerung (nur schwere Waffen wirken wirklich).
  GiantBoulder1..3 (x3), ColossalBoulder1..3 (x5)      giantrocks.py OUT"""
import sys, os, json
OUT = sys.argv[1]
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import importlib.util
spec = importlib.util.spec_from_file_location("wz_scale", os.path.join(os.path.dirname(os.path.abspath(__file__)), "wz_scale.py"))
ws = importlib.util.module_from_spec(spec); spec.loader.exec_module(ws)
SRC = "/tmp/claude-0/cmp/base/features"
os.makedirs(os.path.join(OUT, "features"), exist_ok=True)
fp = os.path.join(OUT, "stats", "features.json"); F = json.load(open(fp, encoding="utf-8"))
for n in (1, 2, 3):
    txt = open(os.path.join(SRC, "mibould%d.pie" % n), encoding="latin-1", newline="").read()
    for tag, f, tiles, hp, arm in (("Giant", 3.0, 2, 40000, 70), ("Colossal", 5.0, 3, 100000, 95)):   # Wunsch 16.11.: Lebenspunkte drastisch erhoeht (vorher 9000/55 und 24000/80)
        fn = "%sboulder%d.pie" % (tag.lower()[:3], n)
        open(os.path.join(OUT, "features", fn), "w", encoding="latin-1", newline="").write(ws.scale_pie(txt, f))
        fid = "%sBoulder%d" % (tag, n)
        e = dict(F["Boulder3"])
        e.update({"id": fid, "name": "*%s Boulder %d*" % (tag, n), "model": fn, "width": tiles, "breadth": tiles, "hitpoints": hp, "armour": arm,
                  "damageable": 1, "lineOfSight": 0, "type": "BOULDER", "tileDraw": 1})
        F[fid] = e
json.dump(F, open(fp, "w", encoding="utf-8"), indent="\t", sort_keys=True)
print("Riesenfelsen: 6 Features")
