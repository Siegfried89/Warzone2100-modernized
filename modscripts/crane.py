"""crane.py OUT -> Scav-Baukran (Gebaeude A0BaBaCrane): Gittermast + drehbarer Ausleger (Sensor-Turm-Mechanik der Engine, Drehzeit per
Stat turretSpinMs) mit Gegengewicht, Fuehrerhaus, Abspannseilen und Haken. In Reichweite beschleunigt er die Bagger (Engine: modbuild::craneBonus).
Dateien: structs/scavcrane.pie (Sockel + Mast), components/weapons/scavcranemount.pie, scavcranejib.pie"""
import sys, os, json
sys.path.insert(0, "/home/claude/w")
from scavmodel import *

OUT = sys.argv[1]
H = 300.0         # Mastspitze

# ---- Sockel + Mast
m = Model()
m.box(-42, 42, 0, 7, -42, 42, FAC_SIDE, FAC_SIDE, front=FAC_SIDE, back=FAC_SIDE, full_front=True, full_side=True)   # Betonsockel
m.box(-30, 30, 7, 13, -30, 30, STEEL, DARKP)                                                                       # Auflageplatte
for sx in (-1, 1):                                                                                                # Eckpfosten (Stahl)
    for sz in (-1, 1):
        m.box(sx * 11 - 2.5, sx * 11 + 2.5, 13, H, sz * 11 - 2.5, sz * 11 + 2.5, STEEL, STEEL)
# Fachwerkfelder (X-Streben) auf allen vier Seiten, Feld fuer Feld
seg = 30.0; n = int((H - 13) / seg)
for k in range(n):
    y0 = 13 + k * seg; y1 = y0 + seg
    c = (0, (y0 + y1) / 2, 0)
    m.quad((-11, y0, 11.5), (11, y0, 11.5), (11, y1, 11.5), (-11, y1, 11.5), TRUSS, c, full=True)     # Sueden (+z ist Norden: wirkt egal)
    m.quad((11, y0, -11.5), (-11, y0, -11.5), (-11, y1, -11.5), (11, y1, -11.5), TRUSS, c, full=True)
    m.quad((11.5, y0, 11), (11.5, y0, -11), (11.5, y1, -11), (11.5, y1, 11), TRUSS, c, full=True)
    m.quad((-11.5, y0, -11), (-11.5, y0, 11), (-11.5, y1, 11), (-11.5, y1, -11), TRUSS, c, full=True)
    for sx in (-1, 1):                                                                                           # Quergurte
        m.box(sx * 11 - 1, sx * 11 + 1, y0 - 1, y0 + 1, -11, 11, STEEL, STEEL)
m.box(-14, 14, H - 2, H + 2, -14, 14, STEEL, STEEL)                                                                 # Mastkopf-Ring
# Leiter an der Suedwand (gelb) und Warnlicht
m.box(-2, 2, 13, H - 4, -13.5, -12, YELLOW, YELLOW)
m.box(-3, 3, H + 2, H + 7, -3, 3, ORANGE, ORANGE)
base_txt = m.text(connectors=[(0, int(H + 4), 0)])
os.makedirs(os.path.join(OUT, "structs"), exist_ok=True)
open(os.path.join(OUT, "structs", "scavcrane.pie"), "w", encoding="latin-1", newline="").write(base_txt)

# ---- Drehkranz (Sensor-Mount, feststehend)
mm = Model()
mm.prism(0, 0, 13, 0, 5, 10, STEEL, DARKP)
os.makedirs(os.path.join(OUT, "components", "weapons"), exist_ok=True)
open(os.path.join(OUT, "components", "weapons", "scavcranemount.pie"), "w", encoding="latin-1", newline="").write(mm.text())

# ---- Ausleger (dreht sich um die Hochachse)
j = Model()
ZB, ZF = -78.0, 232.0           # Gegenausleger bis Spitze
j.box(-7, 7, 5, 21, ZB + 20, ZF, TRUSS, STEEL, front=TRUSS, back=TRUSS, full_front=True, full_side=True)   # Gitterausleger (laenglich)
j.box(-9, 9, 5, 9, ZB, ZF - 6, STEEL, STEEL)                                                                  # untere Gurte (Doppel-T)
j.box(-9, 9, 19, 23, ZB + 24, ZF - 6, STEEL, STEEL)                                                           # obere Gurte
j.box(-11, 11, 5, 27, -20, 14, YELLOW, YELLOW, front=YELLOW, back=YELLOW)                                     # Fuehrerhaus + Drehkranzgehaeuse
j.box(-9, 9, 14, 24, 6, 13.1, DARKP, DARKP, front=DARKP, full_front=True)                                      # Fensterband
j.box(-12, 12, -4, 22, ZB, ZB + 24, DARKP, DARKP, front=DARKP, back=DARKP)                                    # Gegengewicht oben
j.box(-12, 12, -26, -4, ZB + 4, ZB + 22, FAC_SIDE, FAC_SIDE, front=FAC_SIDE, back=FAC_SIDE)                   # Gegengewicht unten (Betonbloecke)
# A-Rahmen + Abspannseile
APEX = (0, 82, 0)
j.bar((-8, 27, -6), APEX, 3.5, STEEL); j.bar((8, 27, -6), APEX, 3.5, STEEL)
j.bar((-8, 27, 8), APEX, 3.5, STEEL); j.bar((8, 27, 8), APEX, 3.5, STEEL)
j.bar(APEX, (0, 22, ZF - 2), 1.8, DARKP)           # vorderes Abspannseil
j.bar(APEX, (0, 22, ZF * 0.55), 1.8, DARKP)
j.bar(APEX, (0, 22, ZB + 14), 1.8, DARKP)          # hinteres Abspannseil
# Laufkatze + Hubseil + Haken
TZ = 150.0
j.box(-6, 6, 1, 6, TZ - 6, TZ + 6, STEEL, STEEL)
j.bar((0, 1, TZ), (0, -86, TZ), 1.6, DARKP)
j.box(-5, 5, -104, -86, TZ - 5, TZ + 5, ORANGE, ORANGE)                                                        # Hakenblock
j.bar((0, -104, TZ), (0, -112, TZ), 2.4, STEEL)
open(os.path.join(OUT, "components", "weapons", "scavcranejib.pie"), "w", encoding="latin-1", newline="").write(j.text())

# ---- Stats
sp = os.path.join(OUT, "stats", "sensor.json"); sens = json.load(open(sp, encoding="utf-8"))
sens["ScavCraneSensor"] = {"buildPoints": 25, "buildPower": 5, "hitpoints": 250, "id": "ScavCraneSensor", "location": "TURRET",
                           "name": "Scavenger Crane Jib", "range": 128, "sensorModel": "scavcranejib.pie", "mountModel": "scavcranemount.pie", "type": "STANDARD", "weight": 100}
json.dump(sens, open(sp, "w", encoding="utf-8"), indent="\t", sort_keys=True)
tp = os.path.join(OUT, "stats", "structure.json"); st = json.load(open(tp, encoding="utf-8"))
st["A0BaBaCrane"] = {"armour": 10, "breadth": 1, "buildPoints": 45, "buildPower": 140, "ecmID": "ZNULLECM", "height": 4, "hitpoints": 420,
                     "id": "A0BaBaCrane", "name": "Scavenger Construction Crane", "resistance": 100, "sensorID": "ScavCraneSensor", "strength": "MEDIUM",
                     "structureModel": ["scavcrane.pie"], "thermal": 10, "type": "DEFENSE", "width": 1, "turretSpinMs": 42000}
json.dump(st, open(tp, "w", encoding="utf-8"), indent="\t", sort_keys=True)
rp = os.path.join(OUT, "stats", "research.json"); rs = json.load(open(rp, encoding="utf-8"))
res = rs["R-Sys-Spade1Mk1"]["resultStructures"]
if "A0BaBaCrane" not in res: res.append("A0BaBaCrane")
json.dump(rs, open(rp, "w", encoding="utf-8"), indent="\t", sort_keys=True)
print("Kran: Mast %d Punkte, Ausleger %d Punkte" % (len(m.pts), len(j.pts)))
