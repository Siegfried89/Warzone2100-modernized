"""mechs.py OUT - Wunsch vom ersten Tag ("Battle Mechs") und 12.11. 21:34 ("Mech-Beine (Forum t=11005) als neue Antriebsart"),
Material am 17.11. gefunden (NRS-main\\mech, Quelle w/mech_src): zweibeiniger Kampf-Mech mit eigener Laufanimation (8 Bilder) und
Waffen-Rumpfteilen (Kanonenarme, Gatling, Flammenwerfer, Raketenkapseln, Lenkraketen, Schienenkanone, Laser), Torso gruen/schwarz.
 - Rumpf "Battle Mech" (Typ Supercyborg, Beine mit Laufanimation), Modelle auf 0,5 wie alle Mod-Einheiten (dann ~2,4x so hoch wie ein
   Cyborg). Eigene Dateinamen (mech_*.pie), damit die normalen Cyborg-Modelle unveraendert bleiben.
 - Texturen: Beine auf einer Kopie der Original-WZ-Laufwerksseite (page-477-mechlegs.png), Torso page-478-mechtorso.png (NRS),
   Waffen auf den WZ-Seiten 17/14 (wie im Original).
 - Sieben Waffen (Werte von den WZ-Cyborg-/Supercyborg-Waffen, staerker), sieben Fabrik-Vorlagen "Battle Mech ..." (Cyborg-Fabrik),
   fuer alle Spieler ab Spielbeginn baubar (modsetup.js).   Laeuft NACH combotsonly.py.   mechs.py OUT"""
import sys, os, json, copy, re, shutil

sys.path.insert(0, "/home/claude/w")
from wz_scale import scale_pie

OUT = sys.argv[1]
SRC = "/home/claude/w/mech_src"
BASE_TP = "/tmp/claude-0/cmp/base/texpages"
ST = os.path.join(OUT, "stats"); TP = os.path.join(OUT, "texpages")
BD = os.path.join(OUT, "components", "bodies"); WD = os.path.join(OUT, "components", "weapons")
J = lambda n: json.load(open(os.path.join(ST, n + ".json"), encoding="utf-8"))
def W(n, d): json.dump(d, open(os.path.join(ST, n + ".json"), "w", encoding="utf-8"), indent="\t", sort_keys=True)

F = 0.5
LEGS, TORSO = "page-477-mechlegs.png", "page-478-mechtorso.png"
shutil.copyfile(os.path.join(BASE_TP, "page-16-droid-drives.png"), os.path.join(TP, LEGS))
shutil.copyfile(os.path.join(SRC, "page-314-droid-hubs.png"), os.path.join(TP, TORSO))
# Teamfarben-Masken: Torso wie im NRS-Mech (gruene Panzerplatten = Spielerfarbe), Beine wie das Original-Laufwerk
shutil.copyfile(os.path.join(SRC, "page-314_tcmask.png"), os.path.join(TP, TORSO.replace("-mechtorso.png", "_tcmask.png")))
if os.path.exists(os.path.join(BASE_TP, "page-16_tcmask.png")):
    shutil.copyfile(os.path.join(BASE_TP, "page-16_tcmask.png"), os.path.join(TP, LEGS.replace("-mechlegs.png", "_tcmask.png")))


def conv(src, dst, ddir, extra=()):
    t = open(os.path.join(SRC, src), encoding="latin-1").read()
    t = re.sub(r"page-16-droid-drives\.png", LEGS, t)
    t = re.sub(r"page-314-droid-hubs\.png", TORSO, t)
    for a, b in extra:
        t = t.replace(a, b)
    open(os.path.join(ddir, dst), "w", encoding="latin-1", newline="\n").write(scale_pie(t, F))


conv("cybd_std.pie", "mech_std.pie", BD, [("EVENT 1 cybd_run.pie", "EVENT 1 mech_run.pie")])
conv("cybd_run.pie", "mech_run.pie", BD)
conv("cybody.pie", "mech_torso.pie", WD)
WEP = [   # (Mod-ID, Name, Modell, Vorlage aus den WZ-Werten, Schadensfaktor)
    ("MechCannon", "Mech Twin Cannon", "cy_can.pie", "Cyb-Hvywpn-Mcannon", 1.6),
    ("MechGatling", "Mech Gatling", "cy_gun.pie", "CyborgChaingun", 2.6),
    ("MechFlamer", "Mech Flamer", "cy_flame.pie", "Cyb-Wpn-Thermite", 1.6),
    ("MechRockets", "Mech Rocket Pods", "cy_rkt.pie", "CyborgRocket", 1.5),
    ("MechMissile", "Mech Missiles", "cy_miss.pie", "Cyb-Wpn-Atmiss", 1.4),
    ("MechRail", "Mech Railgun", "cy_rail.pie", "Cyb-Wpn-Rail1", 1.4),
    ("MechLaser", "Mech Laser", "cy_las.pie", "Cyb-Wpn-Laser", 1.4),
]
B = J("body"); Wp = J("weapons"); P = J("propulsion"); Tp = J("templates")
b = copy.deepcopy(B["CyborgHeavyBody"])
b.update({"id": "MechBody", "name": "Battle Mech", "model": "mech_std.pie", "hitpoints": 1100, "armourKinetic": 22, "armourHeat": 14,
          "buildPower": 180, "buildPoints": 900, "weight": 900, "designable": 0})
B["MechBody"] = b
made, parts = [], {"MechBody", "CyborgLegs"}
for wid, name, model, base, fac in WEP:
    if base not in Wp:
        print("Mech-Waffe %s: Vorlage %s fehlt - uebersprungen" % (wid, base)); continue
    conv(model, "mech_" + model.replace("cy_", ""), WD)
    w = copy.deepcopy(Wp[base])
    w.update({"id": wid, "name": name, "model": "mech_" + model.replace("cy_", ""), "mountModel": "mech_torso.pie", "designable": 0})
    for k in ("damage", "radiusDamage", "periodicalDamage"):
        if isinstance(w.get(k), (int, float)) and w[k]:
            w[k] = int(round(w[k] * fac))
    for k in ("longRange", "shortRange"):
        if isinstance(w.get(k), (int, float)):
            w[k] = int(w[k] * 1.15)
    Wp[wid] = w
    tid = "Mech_" + wid
    Tp[tid] = {"available": True, "body": "MechBody", "id": tid, "name": "Battle Mech " + name.replace("Mech ", ""),
               "propulsion": "CyborgLegs", "type": "CYBORG_SUPER", "weapons": [wid]}
    parts.add(wid); made.append(Tp[tid]["name"])
# ---------------------------------------------------------------------------------------------------------------------------------
# (19.11. "Den Battlemech mit 2 weiteren Waffentuermen (Slots) ausstatten (damit man eine Mad Cat/Timberwolf nachbauen kann), auf den
# Schultern jeweils eine Raketenbatterie"): zwei Schulter-Waffenplaetze mit je einer Raketenbatterie (WZ-Mini-Raketenwerfer-Kasten mit
# 2x4 Rohren, Original-Textur page-17). Die Plaetze 1/2 sitzen am selben Drehpunkt wie der Torso (Bein-Modell: 3 gleiche Connectors);
# die Halterung (mountModel) traegt die Batterie seitlich oben auf der Schulter -> die Batterien drehen sich mit dem Torso mit.
RACK_S = 0.65
RACK_X, RACK_D, RACK_H = 16, 8, 21          # Lage auf der Schulter (Torso-Raum): seitlich, etwas hinten, oben auf Arm/Torso


def _pie2_load(path):
    t = open(path, encoding="latin-1").read().replace("\r", "").split("\n")
    pts, polys, i = [], [], 0
    while i < len(t):
        a = t[i].split()
        if a and a[0] == "POINTS":
            n = int(a[1]); pts = [[float(v) for v in t[i + 1 + k].split()[:3]] for k in range(n)]; i += n
        elif a and a[0] == "POLYGONS":
            n = int(a[1])
            for k in range(n):
                v = t[i + 1 + k].split(); nv = int(v[1]); idx = [int(x) for x in v[2:2 + nv]]
                uv = [float(x) / 256.0 for x in v[2 + nv:2 + 3 * nv]]
                polys.append((idx, uv))
            i += n
        i += 1
    return pts, polys


def _pie3(pts, polys, page, conns):
    L = ["PIE 3", "TYPE 200", "TEXTURE 0 %s 0 0" % page, "LEVELS 1", "LEVEL 1", "POINTS %d" % len(pts)]
    L += ["\t%s %s %s" % tuple(("%.2f" % c).rstrip("0").rstrip(".") for c in p) for p in pts]
    L.append("POLYGONS %d" % len(polys))
    for idx, uv in polys:
        L.append("\t200 %d %s %s" % (len(idx), " ".join(map(str, idx)), " ".join("%.5f" % u for u in uv)))
    L.append("CONNECTORS %d" % len(conns))
    L += ["\t%d %d %d" % c for c in conns]
    return "\n".join(L) + "\n"


rp, rpolys = _pie2_load(os.path.join("/tmp/claude-0/cmp/base/components/weapons", "gnmrckt.pie"))
y0 = min(p[1] for p in rp)
rack_pts = [[p[0] * RACK_S, (p[1] - y0) * RACK_S, p[2] * RACK_S] for p in rp]       # Drehpunkt = Unterseite Mitte
zf = min(p[2] for p in rack_pts); hh = max(p[1] for p in rack_pts)


def _rack5():
    """(Wunsch 19.11. 21:12) Raketenbatterie nach unten laenger: 4 Rohre nebeneinander (wie bisher), 5 Reihen untereinander.
    Oberkante bleibt, wo sie war (Lage auf der Schulter unveraendert), der Kasten waechst nach unten. Gerader Kasten mit den
    Original-Texturen des WZ-Mini-Raketenwerfers: Front aus 2 + 2 + 1 Reihen (je zwei Reihen = eine Front-Kachel), Seiten/Rueckseite
    gekachelt. 20 Muendungen (eine je Rohr, das Spiel schiesst sie reihum ab)."""
    XH = 12.0 * RACK_S                  # halbe Breite (wie die Unterkante des Originals)
    ZH = 14.0 * RACK_S                  # halbe Tiefe
    ROW = 4.2                           # Reihenhoehe (Rohre etwa rund: 4 Rohre auf 15,6 Breite)
    top = hh
    bot = top - 5 * ROW
    P, polys = [], []
    def q(a, b, c, d, uv4, outward):
        import numpy as _np
        base = len(P); P.extend([a, b, c, d])
        A, B, C = (_np.array(v, float) for v in (a, b, c))
        n = _np.cross(B - A, C - A)
        ctr = _np.array(outward, float)
        idx = [0, 1, 2, 3]
        if _np.dot(n, (A + B + C) / 3 - ctr) < 0:
            idx = [0, 3, 2, 1]
        uvq = [uv4[k] for k in idx]; ids = [base + k for k in idx]
        polys.append(([ids[0], ids[1], ids[2]], uvq[0] + uvq[1] + uvq[2]))
        polys.append(([ids[0], ids[2], ids[3]], uvq[0] + uvq[2] + uvq[3]))
    def R(u0, v0, u1, v1):                # Rechteck in 256er-Einheiten -> (unten-links, unten-rechts, oben-rechts, oben-links)
        return [[u0 / 256, v1 / 256], [u1 / 256, v1 / 256], [u1 / 256, v0 / 256], [u0 / 256, v0 / 256]]
    ctr = (0.0, (top + bot) / 2, 0.0)
    # Front (-z): Reihen von oben: [2 Reihen][2 Reihen][1 Reihe = obere Haelfte der Front-Kachel]
    rows = [(top, top - 2 * ROW, R(0, 152, 22, 164)), (top - 2 * ROW, top - 4 * ROW, R(0, 152, 22, 164)), (top - 4 * ROW, bot, R(0, 152, 22, 158))]
    for y_hi, y_lo, uv in rows:
        q([-XH, y_lo, -ZH], [XH, y_lo, -ZH], [XH, y_hi, -ZH], [-XH, y_hi, -ZH], uv, ctr)
    # Rueckseite und Seiten: je zwei Reihen eine Kachel
    for k in range(3):
        y_hi = top - 2 * ROW * k; y_lo = max(bot, y_hi - 2 * ROW)
        frac = (y_hi - y_lo) / (2 * ROW)
        q([-XH, y_lo, ZH], [XH, y_lo, ZH], [XH, y_hi, ZH], [-XH, y_hi, ZH], R(0, 164, 22, 164 + 12 * frac), ctr)
        for sx in (-1, 1):
            q([sx * XH, y_lo, -ZH], [sx * XH, y_lo, ZH], [sx * XH, y_hi, ZH], [sx * XH, y_hi, -ZH], R(0, 102, 26, 102 + 12 * frac), ctr)
    q([-XH, top, -ZH], [XH, top, -ZH], [XH, top, ZH], [-XH, top, ZH], R(0, 76, 22, 102), ctr)        # Deckel
    q([-XH, bot, -ZH], [XH, bot, -ZH], [XH, bot, ZH], [-XH, bot, ZH], R(120, 114, 131, 126), ctr)    # Boden
    conns = []
    for r_ in range(5):
        yc = top - ROW * (r_ + 0.5)
        for c_ in range(4):
            xc = -XH + (2 * XH) * (c_ + 0.5) / 4
            conns.append((round(xc, 1), round(-ZH - 1.0, 1), round(yc, 1)))
    return P, polys, conns


rack_pts, rpolys5, rack_conns = _rack5()


def _pie3f(pts, polys, page, conns):
    L = ["PIE 3", "TYPE 200", "TEXTURE 0 %s 0 0" % page, "LEVELS 1", "LEVEL 1", "POINTS %d" % len(pts)]
    L += ["\t%s %s %s" % tuple(("%.2f" % c).rstrip("0").rstrip(".") for c in p) for p in pts]
    L.append("POLYGONS %d" % len(polys))
    for idx, uv in polys:
        L.append("\t200 %d %s %s" % (len(idx), " ".join(map(str, idx)), " ".join("%.5f" % u for u in uv)))
    L.append("CONNECTORS %d" % len(conns))
    L += ["\t%s %s %s" % tuple(("%.1f" % c).rstrip("0").rstrip(".") for c in p) for p in conns]
    return "\n".join(L) + "\n"


open(os.path.join(WD, "mech_lrm.pie"), "w", newline="\n").write(_pie3f(rack_pts, rpolys5, "page-17-droid-weapons.png", rack_conns))
# Halterung: kurzer Ausleger von der Torso-Seite unter die Batterie (Seitenflaechen-Textur des Raketenkastens)
side_uv = None
for idx, uv in rpolys:
    zs = [rp[k][2] for k in idx]
    if max(zs) - min(zs) > 1 and abs(rp[idx[0]][0] - rp[idx[1]][0]) < 1e-6 and abs(rp[idx[1]][0] - rp[idx[2]][0]) < 1e-6:
        side_uv = uv; break
def _box(x0, x1, y0_, y1, z0, z1, uvq):
    P = [[x0, y0_, z0], [x1, y0_, z0], [x1, y0_, z1], [x0, y0_, z1], [x0, y1, z0], [x1, y1, z0], [x1, y1, z1], [x0, y1, z1]]
    u0, v0 = min(uvq[0::2]), min(uvq[1::2]); u1, v1 = max(uvq[0::2]), max(uvq[1::2])
    q = [u0, v1, u1, v1, u1, v0, u0, v0]
    F = [(0, 1, 2, 3), (7, 6, 5, 4), (4, 5, 1, 0), (6, 7, 3, 2), (5, 6, 2, 1), (7, 4, 0, 3)]   # unten, oben, vorn, hinten, rechts, links
    polys = []
    for f in F:
        polys.append(([f[0], f[1], f[2]], q[0:2] + q[2:4] + q[4:6]))
        polys.append(([f[0], f[2], f[3]], q[0:2] + q[4:6] + q[6:8]))
    return P, polys
uvq = side_uv if side_uv else [0.5, 0.5, 0.6, 0.5, 0.6, 0.6]
for side, sgn in (("l", -1), ("r", 1)):
    xa, xb = sorted((sgn * 8.0, sgn * (RACK_X - 3.0)))
    P, polys = _box(xa, xb, RACK_H - 4.0, RACK_H, RACK_D - 5.0, RACK_D + 4.0, uvq)
    # Flaechen nach aussen drehen
    import numpy as _np
    Pn = _np.array(P); ctr = Pn.mean(0); fixed = []
    for idx, uv in polys:
        a, b, c = Pn[idx[0]], Pn[idx[1]], Pn[idx[2]]
        nrm = _np.cross(b - a, c - a)          # wie in den WZ-Modellen: cross(b-a, c-a) zeigt nach aussen
        if _np.dot(nrm, (a + b + c) / 3 - ctr) < 0:
            idx = [idx[0], idx[2], idx[1]]; uv = uv[0:2] + uv[4:6] + uv[2:4]
        fixed.append((idx, uv))
    open(os.path.join(WD, "mech_sh%s.pie" % side), "w", newline="\n").write(_pie3(P, fixed, "page-17-droid-weapons.png", [(sgn * RACK_X, RACK_D, RACK_H)]))
# Bein-Modelle: Connectors 1 und 2 = Torso-Drehpunkt
for fn in ("mech_std.pie", "mech_run.pie"):
    pth = os.path.join(BD, fn); t = open(pth, encoding="latin-1").read()
    m = re.search(r"CONNECTORS (\d+)\n((?:[^\n]*\n){1})", t)
    if m:
        c0 = m.group(2).strip()
        t = t[:m.start()] + "CONNECTORS 3\n\t%s\n\t%s\n\t%s\n" % (c0, c0, c0) + t[m.end():]
    else:
        t = t.rstrip("\n") + "\nCONNECTORS 3\n\t0 3 54\n\t0 3 54\n\t0 3 54\n"
    open(pth, "w", encoding="latin-1", newline="\n").write(t)
base_r = Wp.get("Rocket-MRL")
if base_r:
    for side in ("L", "R"):
        w = copy.deepcopy(base_r)
        w.update({"id": "MechLRM_" + side, "name": "Mech Rocket Battery", "model": "mech_lrm.pie", "mountModel": "mech_sh%s.pie" % side.lower(),
                  "designable": 0, "usageClass": "SuperCyborg", "buildPower": 60, "buildPoints": 300, "weight": 80})
        w["damage"] = int(round(w.get("damage", 45) * 1.3))
        Wp[w["id"]] = w; parts.add(w["id"])
    for wid, name, model, base, fac in WEP:
        tid = "Mech_" + wid
        if tid in Tp:
            Tp[tid]["weapons"] = [wid, "MechLRM_L", "MechLRM_R"]
            if wid == "MechLaser":
                Tp[tid]["name"] = "Battle Mech Timberwolf"
    B["MechBody"]["weaponSlots"] = 3
    for wid in [w_[0] for w_ in WEP] + ["MechLRM_L", "MechLRM_R"]:
        if wid in Wp:
            Wp[wid]["usageClass"] = "SuperCyborg"
    print("Battle Mechs: 2 Schulter-Raketenbatterien (Plaetze 2+3)")
W("body", B); W("weapons", Wp); W("templates", Tp)

M = os.path.join(OUT, "script", "modsetup.js")
js = open(M, encoding="utf-8").read()
add = "".join('\ttry { makeComponentAvailable("%s", P); } catch (e) {}   // Battle Mechs (17.11.)\n' % x for x in sorted(parts))
js = js.replace("function modSetupPlayer(P)\n{\n", "function modSetupPlayer(P)\n{\n" + add, 1)
assert add in js, "modSetupPlayer nicht gefunden"
open(M, "w", encoding="utf-8").write(js)
print("Battle Mechs: " + ", ".join(made))
