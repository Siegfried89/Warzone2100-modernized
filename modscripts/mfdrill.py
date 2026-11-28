"""mfdrill.py OUT - (Wunsch 22.11. 17:03 "Der Tunnelbohrer soll der aus MF sein", 17:43 bestaetigt: die Teile 14-19 aus 3DVehicles)
Der Drill Truck aus Metal Fatigue: Kabinen-Schale (Objekt 47 = Kontaktbogen mfveh14) + fuenfeckige Bohrtrommel (Objekt 49 = mfveh15),
beide in ihrer Original-Lage zueinander (die Trommel liegt vorn auf Bodenhoehe und greift halb in den Boden - wie in MF).
 - Modell components/bodies/mfdrilltruck.pie: Ebene 1 Schale, Ebene 2 Bohrtrommel, die sich um ihre Laengsachse dreht (ANIMOBJECT).
   Vorn = -z (wie alle WZ-Ruempfe), darum gegenueber pieout.pie() um 180 Grad gedreht.
 - Rumpf B2MFDrill (Werte des bisherigen Bohrer-Rumpfs Body18TRK-Scav), beide Bohrer-Vorlagen (DrillTruckScav, DrillTruck) bekommen ihn.
 - Das Bohrwerkzeug DrillRig zeigt kein eigenes Modell mehr (die Trommel ist das Werkzeug) und ist nicht mehr frei konstruierbar.
 - Die Einzelteile als eigene Fahrzeuge (B3MFV14-19 / MFV14-19 aus mfveh.py) fallen weg (sinnlos ohne einander, spart Rumpf-Plaetze).
Laeuft NACH mfveh.py und drilltruck.py, VOR headlights.py/impostors.py.   mfdrill.py OUT"""
import sys, os, json, math
sys.path.insert(0, "/home/claude/w/mf_src")
import tbd, pieout
import numpy as np

OUT = sys.argv[1]
B = os.path.join(OUT, "components", "bodies"); W = os.path.join(OUT, "components", "weapons"); ST = os.path.join(OUT, "stats")
SC = float(os.environ.get("MFSC", 3.5))   # wie mfveh.py
PAGE = "page-601-mfveh.png"
SHELL, DRUM = 47, 49

data, T = tbd.load("/home/claude/w/mf_src/3DVehicles.tbd")
O = tbd.objects(data, T)
P = tbd.palettes("/home/claude/w/mf_src/GobjectPalettes.tbd")[7]
keys = []
for k in sorted(O):   # gleiche Auswahl wie mfveh.py -> gleiche Atlas-Lage auf page-601
    V = np.array([v[:3] for x in O[k]["meshes"] for v in x["V"]]); e = V.max(0) - V.min(0)
    if e.max() >= 6 and len(V) >= 8 and O[k]["bpp"] == 8 and O[k]["tex"] is not None:
        keys.append(k)
_, pos, H = pieout.atlas(O, P, keys)


def verts(k):
    return np.array([v[:3] for x in O[k]["meshes"] for v in x["V"]])


allv = np.vstack([verts(SHELL), verts(DRUM)])
X0 = (allv[:, 0].min() + allv[:, 0].max()) / 2      # Drehpunkt: Mitte des ganzen Fahrzeugs
Y0 = (allv[:, 1].min() + allv[:, 1].max()) / 2
Z0 = verts(SHELL)[:, 2].min()                        # Boden = Unterkante der Schale
dv = verts(DRUM)
CX = (dv[:, 0].min() + dv[:, 0].max()) / 2           # Trommelachse (laeuft in MF entlang y)
CZ = (dv[:, 2].min() + dv[:, 2].max()) / 2


def level(k, ox, oz):
    """Punkte und Polygone eines Objekts; MF (x, y, z hoch) -> WZ (x, y hoch, z), vorn = -z"""
    pts, polys, base = [], [], 0
    for mi, x in enumerate(O[k]["meshes"]):
        ent = pos[k][mi]
        V = x["V"]; I = x["idx"]
        for v in V:
            pts.append((-(v[0] - ox) * SC, (v[2] - oz) * SC, (v[1] - Y0) * SC))
        for t in range(0, len(I), 3):
            tri = [base + I[t], base + I[t + 1], base + I[t + 2]]
            uv = [(V[I[t + j]][6], -V[I[t + j]][7]) for j in range(3)]
            polys.append((tri, pieout._uvmap(ent, uv, H)))
        base += len(V)
    L = ["POINTS %d" % len(pts)] + ["\t%.2f %.2f %.2f" % p for p in pts]
    pl = []
    for tri, q in polys:   # beidseitig wie pieout.pie(both=True)
        pl.append("\t200 3 %d %d %d %.5f %.5f %.5f %.5f %.5f %.5f" % (tri[0], tri[1], tri[2], q[0][0], q[0][1], q[1][0], q[1][1], q[2][0], q[2][1]))
        pl.append("\t200 3 %d %d %d %.5f %.5f %.5f %.5f %.5f %.5f" % (tri[0], tri[2], tri[1], q[0][0], q[0][1], q[2][0], q[2][1], q[1][0], q[1][1]))
    return L + ["POLYGONS %d" % len(pl)] + pl, pts


shell_lines, shell_pts = level(SHELL, X0, Z0)
drum_lines, drum_pts = level(DRUM, CX, CZ)
# Trommel dreht sich: 36 Bilder je Umdrehung, 30 ms je Bild (gut 1 Umdrehung pro Sekunde); Rollwinkel = 5. Zahl (Engine: roll = -ry)
FR, MS = 36, 30
tx = int(round(-(CX - X0) * SC * 1000)); ty_up = int(round((CZ - Z0) * SC * 1000))
anim = ["ANIMOBJECT %d 0 %d" % (MS, FR)]
for f in range(FR):
    anim.append("\t%d %d %d %d %d %d %d 1 1 1" % (f, tx, 0, ty_up, 0, int(round(f * 360000 / FR)), 0))
pie = ["PIE 3", "TYPE 200", "TEXTURE 0 %s %d %d" % (PAGE, pieout.AW, H), "LEVELS 2", "LEVEL 1"] + shell_lines + ["LEVEL 2"] + drum_lines + anim
open(os.path.join(B, "mfdrilltruck.pie"), "w", encoding="latin-1", newline="\n").write("\n".join(pie) + "\n")
# leeres Werkzeug-Modell (die Trommel ist das Werkzeug)
open(os.path.join(W, "mfdrill_none.pie"), "w", encoding="latin-1", newline="\n").write(
    "PIE 3\nTYPE 200\nTEXTURE 0 %s %d %d\nLEVELS 1\nLEVEL 1\nPOINTS 3\n\t0 0 0\n\t0 0 0.01\n\t0.01 0 0\nPOLYGONS 1\n\t200 3 0 1 2 0 0 0 0 0 0\n" % (PAGE, pieout.AW, H))

# ---- Werte
bp = os.path.join(ST, "body.json"); bs = json.load(open(bp, encoding="utf-8"))
tp = os.path.join(ST, "templates.json"); ts = json.load(open(tp, encoding="utf-8"))
cp = os.path.join(ST, "construction.json"); cs = json.load(open(cp, encoding="utf-8"))
src = bs.get("Body18TRK-Scav") or bs.get("Body5REC")
b = json.loads(json.dumps(src))
top = max(p[1] for p in shell_pts); zf = min(p[2] for p in shell_pts)
xs = max(abs(p[0]) for p in shell_pts)
b.update({"id": "B2MFDrill", "name": "Drill Truck", "model": "mfdrilltruck.pie", "designable": 0,
          "headlight": [round(xs * 0.55, 2), round(top * 0.62, 2), round(zf * 0.15 + 2.0, 2)]})
b.pop("propulsionExtraModels", None)
bs["B2MFDrill"] = b
gone = []
for n in range(14, 20):
    for d_, k in ((bs, "B3MFV%02d" % n), (ts, "MFV%02d" % n)):
        if k in d_:
            del d_[k]; gone.append(k)
for k in ("DrillTruckScav", "DrillTruck"):
    if k in ts:
        ts[k]["body"] = "B2MFDrill"
if "DrillRig" in cs:
    cs["DrillRig"]["sensorModel"] = "mfdrill_none.pie"
    cs["DrillRig"]["designable"] = 0
json.dump(bs, open(bp, "w", encoding="utf-8"), indent="\t", sort_keys=True)
json.dump(ts, open(tp, "w", encoding="utf-8"), indent="\t", sort_keys=True)
json.dump(cs, open(cp, "w", encoding="utf-8"), indent="\t", sort_keys=True)
# (26.11.) der Rumpf muss ab Spielbeginn verfuegbar sein, sonst blendet die Fabrik beide Bohrer-Vorlagen aus (modsetup.py sammelt die Zeile ein)
for rel, anchor in (("multiplay/script/rules/events/gameinit.js", "\t\tsetupBase(playnum);"), ("script/rules.js", "function eventGameInit()\n{")):
    f = os.path.join(OUT, *rel.split("/"))
    if not os.path.exists(f): continue
    t = open(f, encoding="utf-8").read()
    if "B2MFDrill" in t or anchor not in t: continue
    var = "playnum" if "setupBase" in anchor else "selectedPlayer"
    ind = "\t\t" if var == "playnum" else "\t"
    t = t.replace(anchor, anchor + "\n" + ind + "try { makeComponentAvailable(\"B2MFDrill\", %s); } catch (e) {}" % var, 1)
    open(f, "w", encoding="utf-8").write(t)
ip = os.path.join(ST, "impostors.json")
if os.path.exists(ip):
    d = json.load(open(ip, encoding="utf-8")); u = d.get("units", {})
    for k in [k for k in u if any(("mfveh%02d.pie" % n) in k for n in range(14, 20))]:
        del u[k]
    json.dump(d, open(ip, "w", encoding="utf-8"), separators=(",", ":"))
for n in range(14, 20):
    p = os.path.join(B, "mfveh%02d.pie" % n)
    if os.path.exists(p):
        os.remove(p)
print("MF-Bohrer: mfdrilltruck.pie (Schale + drehende Trommel), Rumpf B2MFDrill; entfernt:", gone,
      "Achse x=%.2f z=%.2f, Laenge %.1f" % (CX, CZ, (allv[:, 1].max() - allv[:, 1].min()) * SC))
