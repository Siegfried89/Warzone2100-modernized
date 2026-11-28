"""Legt die Original-Zwillinge (<Name>-Orig) der neu eingekleideten Gebaeude an (Fraktions-Optik als Daten: Karten/Skripte duerfen sie ausdruecklich waehlen, z. B. New Paradigm in der Karte Wueste). Es gibt KEINE Sonderregel je Spielart oder Mission mehr. sc_maps.py WRF_DIR OUT"""
import json, os, sys, glob, struct, copy
WRF, OUT = sys.argv[1], sys.argv[2]
st = json.load(open(os.path.join(OUT, "stats", "structure.json"), encoding="utf-8"))
tp = json.load(open(os.path.join(OUT, "stats", "templates.json"), encoding="utf-8"))
orig = json.load(open(os.path.join(OUT, "stats", "structure_orig.json"), encoding="utf-8"))
reskinned = {k for k in st if k in orig and st[k].get("structureModel") != orig[k].get("structureModel")}
# Original-Duplikate
n_dup = 0
for k in reskinned:
    d = copy.deepcopy(orig[k]); d["id"] = k + "-Orig"; st[k + "-Orig"] = d; n_dup += 1
json.dump(st, open(os.path.join(OUT, "stats", "structure.json"), "w", encoding="utf-8"), indent="\t", sort_keys=True)
print("Duplikate (-Orig):", n_dup)
