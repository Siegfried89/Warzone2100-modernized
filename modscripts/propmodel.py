"""propmodel.py OUT - (20.11.) Log vom 19.11. 23:06: 2060 gleiche Asserts "No ComponentIMD" im Konstrukteur. Ursache: die baubaren
Plünderer-Laufwerke (wheeled01-Scav, HalfTrack-Scav, tracked01-Scav ... und Naval) haben in propulsion.json kein "model" - der
Konstrukteur zeichnet fuer jedes Laufwerk einen Knopf mit dessen Modell, ohne Modell blieb der Knopf leer und jedes Bild meldete den
Fehler. Jedes baubare Laufwerk ohne Modell bekommt das Modell seines Grund-Laufwerks (gleicher Name ohne "-Scav"/Stufe, sonst nach Art).
Nur Anzeige im Konstrukteur; im Spiel zeichnet WZ die Laufwerke weiter ueber bodypropulsionimd.json."""
import sys, os, json, re
OUT = sys.argv[1]
f = os.path.join(OUT, "stats", "propulsion.json")
d = json.load(open(f, encoding="utf-8"))
BYTYPE = {}
for k, v in d.items():
    if isinstance(v, dict) and v.get("model") and v.get("type") and v["type"] not in BYTYPE and "znull" not in v["model"].lower():
        BYTYPE[v["type"]] = v["model"]
BYTYPE.setdefault("Propellor", BYTYPE.get("Hover", "PRLHOV1.PIE"))
n = 0
for k, v in d.items():
    if not isinstance(v, dict) or v.get("model") or not v.get("designable"):
        continue
    base = re.sub(r"-Scav$", "", k)
    cands = [base, re.sub(r"0[2-9]$", "01", base), re.sub(r"0[1-9]$", "", base)]
    m = next((d[c]["model"] for c in cands if c in d and isinstance(d[c], dict) and d[c].get("model")), None) or BYTYPE.get(v.get("type"))
    if m and "znull" in m.lower():
        m = BYTYPE.get("Hover", "PRLHOV1.PIE")      # unsichtbares Platzhalter-Modell taugt nicht als Knopfbild
    if m:
        v["model"] = m; n += 1
json.dump(d, open(f, "w", encoding="utf-8"), indent="\t", sort_keys=True)
print("Laufwerke ohne Modell ergaenzt: %d" % n)
