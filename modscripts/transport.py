"""transport.py OUT - Transport-Dauerschleife (Wunsch 14.11. Punkte 7/18/23, Engine src/modferry.cpp):
 - A0BaBaATC: Flugkontrollturm (WZ-Modell miairtrf.pie aus den Kampagnen-Features), steht auf Beton, wirkt als Sensor.
 - A0BaBaTransportBeacon: Transport-Leuchtfeuer (kleiner Landeplatz, die Engine laesst an den Ecken Lichter blinken).
Beide von Spielbeginn an baubar (modsetup.js). Laeuft NACH modsetup.py."""
import sys, os, json, shutil
OUT = sys.argv[1]
sp = os.path.join(OUT, "stats", "structure.json"); S = json.load(open(sp, encoding="utf-8"))
S["A0BaBaATC"] = {
    "id": "A0BaBaATC", "name": "Air Traffic Control", "type": "DEFENSE", "width": 1, "breadth": 1, "height": 3,
    "armour": 12, "thermal": 10, "hitpoints": 650, "resistance": 150, "strength": "HARD",
    "buildPoints": 80, "buildPower": 120, "sensorID": "DefaultSensor1Mk1", "baseModel": "blbgen.pie",
    "structureModel": ["miairtrf.pie"], "combinesWithWall": False,
}
S["A0BaBaTransportBeacon"] = {
    "id": "A0BaBaTransportBeacon", "name": "Transport Beacon", "type": "GENERIC", "width": 1, "breadth": 1, "height": 1,
    "armour": 8, "thermal": 5, "hitpoints": 200, "resistance": 150, "strength": "MEDIUM",
    "buildPoints": 25, "buildPower": 20, "structureModel": ["sc_blvtolpd_blvtolpd.pie"],
}
json.dump(S, open(sp, "w", encoding="utf-8"), indent=1, sort_keys=True, ensure_ascii=False)
src = "/tmp/claude-0/cmp/base/features/miairtrf.pie"
os.makedirs(os.path.join(OUT, "structs"), exist_ok=True)
if os.path.exists(src): shutil.copyfile(src, os.path.join(OUT, "structs", "miairtrf.pie"))
mp = os.path.join(OUT, "script", "modsetup.js"); m = open(mp, encoding="utf-8").read()
add = ""
# (Wunsch 22.11. 01:11 "transportbeacon per knopf, und nicht zum Bauen! Das war falsch"): das Leuchtfeuer setzt man jetzt im Schlachtplan
# (Angriffsplaner, Knopf "Ferry Beacon") - es steht nicht mehr im Baumenue (die Daten bleiben fuer alte Spielstaende)
for sid in ("A0BaBaATC",):
    line = '\ttry { enableStructure("%s", P); } catch (e) {}\n' % sid
    if line not in m: add += line
if add:
    k = m.index("function modSetupPlayer(P)\n{\n") + len("function modSetupPlayer(P)\n{\n")
    m = m[:k] + add + m[k:]; open(mp, "w", encoding="utf-8").write(m)
print("Transport: Flugkontrollturm + Leuchtfeuer")
