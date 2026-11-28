"""gantry.py OUT -> Combot-Reparaturgeruest (Wunsch 5c): Portal ueber einer Betonplatte, Gittertuerme, Querbalken mit Roboterarmen und Kabinenhaus.
Nutzt die vorhandene Reparaturstation der Engine (Typ REPAIR FACILITY): Einheiten fahren hinein und werden repariert (hohe Reparaturleistung fuer schwere Combots).
structs/scavgantry.pie, stats/structure.json (A0BaBaGantry), Forschung R-Sys-Spade1Mk1."""
import sys, os, json
sys.path.insert(0, "/home/claude/w")
from scavmodel import *

OUT = sys.argv[1]
m = Model()
# Betonplatte mit Warnstreifen
m.box(-64, 64, 0, 4, -64, 64, FAC_SIDE, FAC_SIDE, front=FAC_SIDE, back=FAC_SIDE, full_front=True, full_side=True)
for sx in (-1, 1):
    for k in range(5):
        z0 = -56 + k * 24
        m.box(sx * 62 - 3, sx * 62 + 3, 4, 4.6, z0, z0 + 12, YELLOW, YELLOW)
        m.box(sx * 62 - 3, sx * 62 + 3, 4, 4.6, z0 + 12, z0 + 24, DARKP, DARKP)
# Tuerme (Gitter) links/rechts
TH = 150.0
for sx in (-1, 1):
    X = sx * 54.0
    for sz in (-1, 1):
        m.box(X - 3, X + 3, 4, TH, sz * 11 - 3, sz * 11 + 3, STEEL, STEEL)
    seg = 25.0
    for k in range(int((TH - 4) / seg)):
        y0 = 4 + k * seg; y1 = y0 + seg; c = (X, (y0 + y1) / 2, 0)
        m.quad((X - 6.5, y0, 14), (X - 6.5, y0, -14), (X - 6.5, y1, -14), (X - 6.5, y1, 14), TRUSS, c, full=True) if sx < 0 else \
            m.quad((X + 6.5, y0, -14), (X + 6.5, y0, 14), (X + 6.5, y1, 14), (X + 6.5, y1, -14), TRUSS, c, full=True)
        m.quad((X - 6, y0, 14.5), (X + 6, y0, 14.5), (X + 6, y1, 14.5), (X - 6, y1, 14.5), TRUSS, c, full=True)
        m.quad((X + 6, y0, -14.5), (X - 6, y0, -14.5), (X - 6, y1, -14.5), (X + 6, y1, -14.5), TRUSS, c, full=True)
    m.box(X - 9, X + 9, TH - 2, TH + 6, -16, 16, STEEL, STEEL)
# Querbalken (Gitter) und Laufschiene
m.box(-62, 62, TH + 6, TH + 22, -12, 12, TRUSS, STEEL, front=TRUSS, back=TRUSS, full_front=True, full_side=True)
m.box(-58, 58, TH + 22, TH + 26, -16, 16, STEEL, STEEL)
m.box(-7, 7, TH + 26, TH + 34, -6, 6, ORANGE, ORANGE)                                   # Rundumleuchte oben
# Robotertarme: 2 links, 2 rechts, je zwei Glieder + Greifer
def arm(x0, z0, sx):
    top = (x0, TH + 6, z0)
    elbow = (x0 + sx * 20, TH - 34, z0)
    hand = (x0 + sx * 4, 64, z0)
    m.box(x0 - 6, x0 + 6, TH + 2, TH + 8, z0 - 6, z0 + 6, DARKP, DARKP)                      # Schulter
    m.bar(top, elbow, 5.5, STEEL)
    m.box(elbow[0] - 4, elbow[0] + 4, elbow[1] - 4, elbow[1] + 4, elbow[2] - 4, elbow[2] + 4, ORANGE, ORANGE)   # Gelenk
    m.bar(elbow, hand, 4.5, YELLOW)
    m.box(hand[0] - 4, hand[0] + 4, hand[1] - 8, hand[1], hand[2] - 3, hand[2] + 3, DARKP, DARKP)              # Greifer
    m.bar((hand[0] - 3, hand[1] - 8, hand[2]), (hand[0] - 6, hand[1] - 16, hand[2]), 2.2, STEEL)
    m.bar((hand[0] + 3, hand[1] - 8, hand[2]), (hand[0] + 6, hand[1] - 16, hand[2]), 2.2, STEEL)
for z0 in (-22.0, 22.0):
    arm(-34.0, z0, 1); arm(34.0, z0, -1)
# Mitte: Reparaturstrahler (Verbindungspunkt 0) an Abspannung
m.bar((0, TH + 6, 0), (0, TH - 26, 0), 3.0, DARKP)
m.box(-6, 6, TH - 34, TH - 26, -6, 6, ORANGE, ORANGE)
# Kabinenhaus (Steuerstand) hinten rechts
m.box(40, 62, 4, 40, 36, 62, YELLOW, YELLOW, front=YELLOW, back=YELLOW)
m.box(42, 60, 20, 34, 35.4, 36, DARKP, DARKP, front=DARKP, full_front=True)
m.box(38, 64, 40, 44, 34, 64, STEEL, STEEL)
os.makedirs(os.path.join(OUT, "structs"), exist_ok=True)
open(os.path.join(OUT, "structs", "scavgantry.pie"), "w", encoding="latin-1", newline="").write(m.text(connectors=[(0, int(TH - 36), 0)]))

tp = os.path.join(OUT, "stats", "structure.json"); st = json.load(open(tp, encoding="utf-8"))
st["A0BaBaGantry"] = {"armour": 15, "breadth": 1, "buildPoints": 180, "buildPower": 160, "ecmID": "RepairCentre", "height": 3, "hitpoints": 600,
                      "id": "A0BaBaGantry", "name": "Combot Repair Gantry", "repairPoints": 70, "resistance": 150, "sensorID": "DefaultSensor1Mk1",
                      "strength": "MEDIUM", "structureModel": ["scavgantry.pie"], "thermal": 15, "type": "REPAIR FACILITY", "width": 1}
# (16.11. 19:28) "bei der Combot Assembly Bay nimm mal das MF zuerst. Aber behalte das eigene mal drin": das Reparaturgeruest bekommt das
# Original-MF-Modell "Combot Assembly Bay" (mfs_x25.pie aus mfstruct.py); das Eigenbau-Geruest bleibt zum Vergleich als eigener Eintrag baubar.
import copy as _copy
st["A0BaBaGantryOld"] = _copy.deepcopy(st["A0BaBaGantry"])
st["A0BaBaGantryOld"].update({"id": "A0BaBaGantryOld", "name": "Combot Repair Gantry (old)"})
st["A0BaBaGantry"]["structureModel"] = ["mfs_x25.pie"]
st["A0BaBaGantry"]["height"] = 1
json.dump(st, open(tp, "w", encoding="utf-8"), indent="\t", sort_keys=True)
rp = os.path.join(OUT, "stats", "research.json"); rs = json.load(open(rp, encoding="utf-8"))
res = rs["R-Sys-Spade1Mk1"]["resultStructures"]
if "A0BaBaGantry" not in res: res.append("A0BaBaGantry")
if "A0BaBaGantryOld" not in res: res.append("A0BaBaGantryOld")
json.dump(rs, open(rp, "w", encoding="utf-8"), indent="\t", sort_keys=True)
print("Reparaturgeruest: %d Punkte, %d Flaechen" % (len(m.pts), len(m.pol)))
