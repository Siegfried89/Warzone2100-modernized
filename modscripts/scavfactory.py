"""scavfactory.py OUT - (Wunsch 23.11. 19:29 "Die Scavenger koennen in der Fabrik selbst mit research all und Modul 3 nicht alle
Scavenger-Einheiten (Jeeps, Raketen etc.) ausbilden"): Die Scav-Fahrzeugvorlagen (BabaJeep, BabaRKJeep, BarbarianBuggy/-Trike,
Bus- und Feuerwehr-Kanonen, Kartenautos mit MG, ...) stehen in templates.json mit "available": true, aber ihre Teile (Rumpf, Raeder,
Waffe) bekommt kein Spieler je - es gibt keine Forschung dafuer. Hier werden alle Teile dieser Vorlagen fuer Spieler der
Scavenger-Fraktion (Fraktion 0 = Standard) in modSetupPlayer(P) freigeschaltet; andere Fraktionen bekommen sie nicht.
Infanterie (PERSON) bleibt bei ihren eigenen Regeln, Schienenfahrzeuge baut der Lokschuppen.
GANZ AM ENDE (nach scavcars.py, kanon.py, lowpolydefault.py; vor clean.py), schreibt in script/modsetup.js.   scavfactory.py OUT"""
import sys, os, json, re

OUT = sys.argv[1]
T = json.load(open(os.path.join(OUT, "stats", "templates.json"), encoding="utf-8"))
known = {}
for fn in ("body", "propulsion", "weapons", "sensor", "construction", "repair", "brain", "ecm"):
    p = os.path.join(OUT, "stats", fn + ".json")
    if os.path.exists(p):
        known.update({k: fn for k in json.load(open(p, encoding="utf-8"))})

SCAV = re.compile(r"^(Baba|Barbarian|Scav)")
comps, names = [], []
for k, v in sorted(T.items()):
    if not v.get("available") or v.get("type") == "PERSON" or not SCAV.match(k):
        continue
    if "Train" in k or v.get("propulsion") == "RailBogie":
        continue
    parts = [v.get("body"), v.get("propulsion")] + list(v.get("weapons", [])) + [v.get(x) for x in ("sensor", "construct", "repair", "brain", "ecm")]
    parts = [c for c in parts if c]
    missing = [c for c in parts if c not in known]
    if missing:
        print("   scavfactory: %s uebersprungen, unbekannte Teile %s" % (k, missing)); continue
    names.append(k)
    for c in parts:
        if c not in comps:
            comps.append(c)

M = os.path.join(OUT, "script", "modsetup.js")
js = open(M, encoding="utf-8").read()
TAG = "// Scav-Fahrzeuge (scavfactory.py)"
if TAG not in js:
    head = "function modSetupPlayer(P)\n{\n"
    i = js.find(head)
    if i < 0:
        print("scavfactory: modSetupPlayer nicht gefunden - nichts geaendert"); sys.exit(0)
    line = ('\ttry { var fS = 0; try { fS = playerData[P].faction; } catch (e2) {} if (!fS) { %s.forEach(function (c) { try { '
            'makeComponentAvailable(c, P); } catch (e3) {} }); } } catch (e) {}   %s (23.11. 19:29)\n') % (json.dumps(comps), TAG)
    js = js[:i + len(head)] + line + js[i + len(head):]
    open(M, "w", encoding="utf-8").write(js)
print("Scav-Fabrik: %d Fahrzeugvorlagen baubar fuer Scavenger-Spieler (%d Teile): %s" % (len(names), len(comps), ", ".join(names)))
