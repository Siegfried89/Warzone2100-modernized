"""powerdown.py OUT -> PowerDown (Plan K, MF): Fabriken, Cyborgfabriken, VTOL-Fabriken, Forschungsstationen und die Raffinerie brauchen Strom
(Kraftwerk im Umkreis von 9 Feldern oder gespeister Strommast). Ohne Strom schaltet das Gebaeude ab ("PowerDown"), kehrt der Strom zurueck, fahren
sie einzeln nacheinander wieder hoch. Gilt nur fuer Spieler mit Fass-Wirtschaft und Kraftwerk (Engine: modgrid::powerDownGate)."""
import json, os, sys
OUT = sys.argv[1]
fp = os.path.join(OUT, "stats", "structure.json"); S = json.load(open(fp, encoding="utf-8"))
n = 0
for k, v in S.items():
    if v.get("type") in ("FACTORY", "CYBORG FACTORY", "VTOL FACTORY", "RESEARCH") or k.startswith("A0BaBaRefinery"):
        v["requiresPower"] = True; n += 1
json.dump(S, open(fp, "w", encoding="utf-8"), indent="\t", sort_keys=True)
print("PowerDown: %d Gebaeude brauchen Strom" % n)
