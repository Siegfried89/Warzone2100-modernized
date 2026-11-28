"""scavpropimd.py OUT - (Wunsch 21.11. 15:52 "Extrem viele Sachen und Antriebe sind im Einheiteneditor unsichtbar - sowohl in der Auswahl
als auch im Anzeigemodell. Im Ingame-Editor und im Flotteneditor ebenso.")
Ursache: baubar sind nur die Pluenderer-Laufwerke (wheeled01-Scav, tracked01-Scav, HalfTrack-Scav, hover01-Scav ...). WZ zeichnet ein
Laufwerk aber nur ueber die Liste des RUMPFES (body.json "propulsionExtraModels": je Laufwerk das Modell links/rechts). Dort stehen nur
die normalen Laufwerke (wheeled01, tracked01, HalfTrack ...), die "-Scav"-Varianten fehlen bei allen Ruempfen - also war das Fahrwerk
jedes WZ-Rumpfes mit Pluenderer-Laufwerk unsichtbar (Vorschau im Designer, Fabrik-/Flottenliste und im Spiel).
Abhilfe: jeder Rumpf bekommt fuer jede "-Scav"-Variante (und jede Stufe 02/03) denselben Eintrag wie das Grund-Laufwerk, sofern der Rumpf
eins hat. Ruempfe ohne Grund-Eintrag (Scav-Fahrzeuge mit Raedern im Modell, Combots, Zuege ...) bleiben unveraendert.
Laeuft NACH allen Skripten, die Ruempfe anlegen (vor propmodel.py).   scavpropimd.py OUT"""
import sys, os, json, re

OUT = sys.argv[1]
BP = os.path.join(OUT, "stats", "body.json")
PP = os.path.join(OUT, "stats", "propulsion.json")
B = json.load(open(BP, encoding="utf-8"))
P = json.load(open(PP, encoding="utf-8"))


def bases(pid):
    """moegliche Grund-Laufwerke fuer eine Variante: ohne -Scav, dann Stufe 01/ohne Stufe"""
    b = re.sub(r"-Scav$", "", pid)
    out = [b, re.sub(r"0[2-9]$", "01", b), re.sub(r"0[1-9]$", "", b), re.sub(r"0[2-9]$", "", b)]
    seen = []
    for x in out:
        if x != pid and x not in seen:
            seen.append(x)
    return seen


n_b = n_e = 0
for bid, bd in B.items():
    if not isinstance(bd, dict):
        continue
    ex = bd.get("propulsionExtraModels")
    if not isinstance(ex, dict) or not ex:
        continue
    added = 0
    for pid in P:
        if pid in ex or not isinstance(P[pid], dict):
            continue
        src = next((b for b in bases(pid) if b in ex), None)
        if src is None:
            continue
        ex[pid] = json.loads(json.dumps(ex[src]))
        added += 1
    if added:
        n_b += 1; n_e += added
json.dump(B, open(BP, "w", encoding="utf-8"), indent="\t", sort_keys=True)
print("Fahrwerk-Modelle fuer Laufwerk-Varianten: %d Ruempfe, %d Eintraege ergaenzt" % (n_b, n_e))
