"""cnc3units.py OUT [vorschau-ordner] - (19.11.) Einheiten nach Command & Conquer 3, nur aus WZ-Teilen und mit WZ-Texturen gebaut:
 - Harvester (Uranabbauer, Wunsch 19.11. 00:41): Kettenfahrzeug mit Erntekopf vorn (zwei Krallenrotoren in der Schaufel, wie der erste
   C&C-Sammler), Fahrerkabine vorn links mit leichtem MG obendrauf (Waffenplatz 0, schiesst wie jedes WZ-MG von selbst), Motorblock mit
   Auspuff vorn rechts, grosser Erzbehaelter hinten (Rippen, Luke). Rumpf "HarvesterBody" auf eigenem Kettenlaufwerk.
   Die Engine (modharvest) laesst ihn im Untergrund Uran an den Lavafeldern schuerfen.
Rumpfe der Einzelteile: Python (schwarz, Warnstreifen), Mantis (sandfarben wie GDI), Cobra (grau), Retribution (schwarz) - alle auf
der WZ-Rumpfseite page-14. Laufwerk: Python-Ketten mit der laufenden Kettentextur (tracksanim.py).  Laeuft NACH fatboy.py."""
import sys, os, json, math, copy
import numpy as np

OUT = sys.argv[1]
PREV = sys.argv[2] if len(sys.argv) > 2 else None
HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
_argv = sys.argv[:]
sys.argv = [sys.argv[0], OUT]
import fatboy as FB          # Netz-Werkzeuge (read_pie, xform, fit, write_pie, split_x, Mesh)
sys.argv = _argv
Mesh, read_pie, xform, fit, write_pie, split_x = FB.Mesh, FB.read_pie, FB.xform, FB.fit, FB.write_pie, FB.split_x

ST = os.path.join(OUT, "stats")
BODIES = os.path.join(OUT, "components", "bodies")
PROP = os.path.join(OUT, "components", "prop")
WEAP = os.path.join(OUT, "components", "weapons")
P14 = 1024.0


def J(n):
    return json.load(open(os.path.join(ST, n + ".json"), encoding="utf-8"))


def W(n, d):
    json.dump(d, open(os.path.join(ST, n + ".json"), "w", encoding="utf-8"), indent="\t", sort_keys=True)


def body(name):
    p = os.path.join(BODIES, name)
    if not os.path.exists(p):
        p = os.path.join("/tmp/claude-0/cmp/base/components/bodies", name)
    return read_pie(p)[0]


# ------------------------------------------------------------------------------------------------ eigene Grundkoerper (WZ-Texturen)
def R(x0, y0, x1, y1):
    """Bereich auf page-14 (Pixel 1024er Seite) -> (u0, v0, u1, v1)"""
    return (x0 / P14, y0 / P14, x1 / P14, y1 / P14)


def _quad(m, pts, uvr, ctr):
    """Viereck (4 Punkte im Umlauf), Flaechen nach aussen (cross(b-a, c-a) zeigt von ctr weg), Textur uvr"""
    P = np.array(pts, float)
    a, b, c = P[0], P[1], P[2]
    n = np.cross(b - a, c - a)
    if np.dot(n, P.mean(0) - np.asarray(ctr, float)) < 0:
        P = P[::-1]
    u0, v0, u1, v1 = uvr
    uv = [(u0, v1), (u1, v1), (u1, v0), (u0, v0)]
    off = len(m.P)
    m.P = np.vstack([m.P, P]) if len(m.P) else P
    m.F.append(("200", [off, off + 1, off + 2], [uv[0], uv[1], uv[2]], None))
    m.F.append(("200", [off, off + 2, off + 3], [uv[0], uv[2], uv[3]], None))


def box(m, lo, hi, uvr, faces="xXyYzZ"):
    x0, y0, z0 = lo; x1, y1, z1 = hi
    c = ((x0 + x1) / 2, (y0 + y1) / 2, (z0 + z1) / 2)
    F = {"x": [(x0, y0, z0), (x0, y0, z1), (x0, y1, z1), (x0, y1, z0)], "X": [(x1, y0, z1), (x1, y0, z0), (x1, y1, z0), (x1, y1, z1)],
         "y": [(x0, y0, z1), (x0, y0, z0), (x1, y0, z0), (x1, y0, z1)], "Y": [(x0, y1, z0), (x0, y1, z1), (x1, y1, z1), (x1, y1, z0)],
         "z": [(x1, y0, z0), (x0, y0, z0), (x0, y1, z0), (x1, y1, z0)], "Z": [(x0, y0, z1), (x1, y0, z1), (x1, y1, z1), (x0, y1, z1)]}
    for f in faces:
        _quad(m, F[f], uvr if not isinstance(uvr, dict) else uvr.get(f, uvr["*"]), c)


def cyl(m, c, r, h0, h1, uvr, n=10, axis="y", caps=True):
    """Zylinder (Achse y: Mitte c=(x,z); Achse x: c=(y,z) von h0..h1 entlang x)"""
    ang = [2 * math.pi * k / n for k in range(n)]
    def P(t, a):
        if axis == "y":
            return (c[0] + r * math.cos(a), t, c[1] + r * math.sin(a))
        return (t, c[0] + r * math.cos(a), c[1] + r * math.sin(a))
    ctr = (c[0], (h0 + h1) / 2, c[1]) if axis == "y" else ((h0 + h1) / 2, c[0], c[1])
    u0, v0, u1, v1 = uvr
    for k in range(n):
        a, b = ang[k], ang[(k + 1) % n]
        ua, ub = u0 + (u1 - u0) * k / n, u0 + (u1 - u0) * (k + 1) / n
        _quad(m, [P(h0, a), P(h0, b), P(h1, b), P(h1, a)], (ua, v0, ub, v1), ctr)
    if caps:
        for t in (h0, h1):
            cc = (c[0], t, c[1]) if axis == "y" else (t, c[0], c[1])
            off = len(m.P)
            ring = [P(t, a) for a in ang]
            m.P = np.vstack([m.P, np.array([cc] + ring, float)])
            for k in range(n):
                i0, i1, i2 = off, off + 1 + k, off + 1 + (k + 1) % n
                A, B, C = m.P[i0], m.P[i1], m.P[i2]
                out = np.array(cc) - np.array(ctr)
                tri = [i0, i1, i2] if np.dot(np.cross(B - A, C - A), out) > 0 else [i0, i2, i1]
                um, vm = (u0 + u1) / 2, (v0 + v1) / 2
                m.F.append(("200", tri, [(um, vm), (u0, v0), (u1, v0)], None))


# Texturbereiche page-14 (aus der Seitenansicht ausgesucht)
T_DARK = R(402, 198, 506, 254)       # dunkelgraue Platte
T_GREY = R(266, 66, 394, 194)        # graue Maschinerie
T_GLASS = R(142, 632, 250, 734)      # Glaskuppel (Fenster)
T_HAZ = R(136, 257, 232, 267)        # Warnstreifen schwarz/gelb
T_TAN = R(2, 142, 96, 234)           # sandfarbene Platten (Mantis)
T_STEEL = R(6, 6, 58, 58)            # helles Blech


def claw_rotor(m, cx, cz, y0, y1, r, spin=0.0, n=6):
    """Krallenrotor mit senkrechter Achse: Nabe + n gebogene Krallen (je zwei Glieder)"""
    cyl(m, (cx, cz), r * 0.32, y0, y1, T_GREY, n=8)
    for k in range(n):
        a = spin + 2 * math.pi * k / n
        for (r0, r1, da, yy0, yy1) in ((r * 0.30, r * 0.72, 0.0, y0 + 0.6, y1 - 0.6), (r * 0.70, r * 1.0, 0.45, y0 + 1.0, y1 - 1.6)):
            a0, a1 = a + da * 0.0, a + da
            p0 = (cx + r0 * math.cos(a0), cz + r0 * math.sin(a0)); p1 = (cx + r1 * math.cos(a1), cz + r1 * math.sin(a1))
            dx, dz = p1[0] - p0[0], p1[1] - p0[1]; L = math.hypot(dx, dz)
            nx, nz = -dz / L * 0.8, dx / L * 0.8
            pts_lo = [(p0[0] - nx, yy0, p0[1] - nz), (p0[0] + nx, yy0, p0[1] + nz), (p1[0] + nx, yy0, p1[1] + nz), (p1[0] - nx, yy0, p1[1] - nz)]
            pts_hi = [(x, yy1, z) for x, _, z in pts_lo]
            c = ((p0[0] + p1[0]) / 2, (yy0 + yy1) / 2, (p0[1] + p1[1]) / 2)
            _quad(m, pts_lo, T_DARK, c); _quad(m, pts_hi, T_DARK, c)
            for i in range(4):
                j = (i + 1) % 4
                _quad(m, [pts_lo[i], pts_lo[j], pts_hi[j], pts_hi[i]], T_STEEL if i == 2 else T_DARK, c)


# ------------------------------------------------------------------------------------------------ Harvester
HV_S = 0.86          # Gesamtmassstab (Python 20 x 51; Harvester gut doppelt so lang)
HV_MG = (-9.0, -26.0, 35.2)          # MG-Platz auf dem Kabinendach (x, Tiefe, Hoehe) vor dem Massstab


def build_harvester():
    py = body("drhbod11.pie"); mantis = body("drhbod12.pie"); cobra = body("drmbod05.pie"); retri = body("drmbod07.pie")
    m = Mesh()
    # Wanne zwischen den Ketten
    m.add(fit(py, (-17, 6, -36), (17, 19, 38)))
    # Erntekopf: breites Schaufelgehaeuse (Python schwarz mit Warnstreifen), Dach, Seitenwangen, Schaufellippe
    m.add(fit(xform(py, rot=180), (-26, 8, -46), (26, 18, -33)))
    box(m, (-27, 2, -50), (-24, 17, -33), T_DARK)
    box(m, (24, 2, -50), (27, 17, -33), T_DARK)
    box(m, (-24, 15, -52), (24, 17.5, -40), {"*": T_DARK, "Y": T_HAZ, "z": T_HAZ})
    box(m, (-24, 0.5, -55), (24, 2.2, -44), T_STEEL)               # Schaufellippe unten
    box(m, (-24, 2, -36), (24, 15, -33), T_DARK, faces="z")        # Rueckwand der Schaufel (dunkel)
    # zwei Krallenrotoren in der Schaufel (senkrechte Achsen)
    claw_rotor(m, -11.5, -43.5, 2.5, 14.0, 10.5, spin=0.2)
    claw_rotor(m, 11.5, -43.5, 2.5, 14.0, 10.5, spin=0.7)
    # Fahrerkabine vorn links (Cobra grau), hoch, mit grossen Fenstern vorn (schraeg) und links
    m.add(fit(cobra, (-17, 19, -36), (-1, 34, -16)))
    _quad(m, [(-16.5, 23, -36.7), (-1.5, 23, -36.7), (-1.5, 32, -33.6), (-16.5, 32, -33.6)], T_GLASS, (-9, 27, -26))
    _quad(m, [(-17.7, 23.5, -34), (-17.7, 23.5, -21), (-17.7, 31.5, -21), (-17.7, 31.5, -33)], T_GLASS, (-9, 27, -26))
    _quad(m, [(-0.3, 23.5, -21), (-0.3, 23.5, -34), (-0.3, 31.5, -33), (-0.3, 31.5, -21)], T_GLASS, (-9, 27, -26))
    box(m, (-14, 34, -30), (-4, 35.2, -22), T_GREY)                 # Sockel des MG
    # Motorblock vorn rechts (Retribution schwarz) + zwei Auspuffrohre
    m.add(fit(retri, (1, 19, -36), (17, 28, -17)))
    cyl(m, (14.0, -20.5), 1.4, 24, 41, T_STEEL, n=8)
    cyl(m, (10.5, -20.5), 1.4, 24, 39, T_STEEL, n=8)
    box(m, (9, 39, -22), (15.5, 40, -19), T_DARK)                   # Regenkappen
    # Erzbehaelter hinten: kantiger Kasten (sandfarbene Mantis-Platten), oben abgesetzt, Rippen, Luke, Rueckwand
    box(m, (-17, 19, -15), (17, 37, 38), {"*": T_TAN, "y": T_DARK})
    box(m, (-14.5, 37, -12), (14.5, 40, 35), {"*": T_TAN, "y": T_DARK})
    for z in (-9, 3, 15, 27):
        box(m, (-18.2, 19.5, z), (-17, 36.5, z + 2.2), T_DARK)
        box(m, (17, 19.5, z), (18.2, 36.5, z + 2.2), T_DARK)
        box(m, (-15.5, 37, z), (15.5, 40.6, z + 1.6), T_DARK, faces="xXY")
    box(m, (-9, 40.6, -4), (9, 41.6, 25), {"*": T_GREY, "Y": T_GREY})          # Luke
    box(m, (-10, 40.4, -5), (10, 40.9, 26), T_HAZ, faces="xXzZ")                 # Lukenrand
    box(m, (-15, 20, 38), (15, 35, 39.5), {"*": T_DARK, "Z": T_GREY})           # Rueckwand mit Klappe
    # hoher Kuehler-Kamm hinten rechts oben (senkrechte Rippen, wie auf dem C&C3-Bild)
    box(m, (4, 40, 26), (15, 42, 36), T_DARK)
    for k in range(6):
        x = 5.0 + k * 1.8
        box(m, (x, 42, 27), (x + 0.9, 51, 35), {"*": T_STEEL, "z": T_GREY, "Z": T_GREY})
    box(m, (4.5, 50.5, 26.5), (15, 51.5, 35.5), T_DARK)
    box(m, (-27.3, 4, -50), (-26.9, 15, -34), T_HAZ, faces="x"); box(m, (26.9, 4, -50), (27.3, 15, -34), T_HAZ, faces="X")
    box(m, (-17.5, 18.4, -16), (17.5, 19.2, 38.5), T_HAZ, faces="xXzZ")          # Warnstreifen unten am Behaelter
    # Laufwerk: zwei lange Python-Ketten (laufende Glieder aus tracksanim)
    both, _ = read_pie(os.path.join(PROP, "prhtrk3.pie"))
    tl, tr = split_x(both)
    prop = Mesh()
    prop.add(fit(tl, (17, 0, -40), (28, 21, 40)))
    prop.add(fit(tr, (-28, 0, -40), (-17, 21, 40)))
    s = HV_S
    m = xform(m, scale=(s, s, s)); prop = xform(prop, scale=(s, s, s))
    conn = [(HV_MG[0] * s, HV_MG[1] * s, HV_MG[2] * s)]
    return m, prop, conn


# ------------------------------------------------------------------------------------------------ Mammut (C&C3 Mammoth Mk III)
# kleiner als der Fatboy (110 x 160): 4 getrennte Kettenlaufwerke, flacher gepanzerter Rumpf, grosser Turm mit Doppelkanone,
# an beiden Turmseiten je eine Raketenkapsel (4 Rohre). Plaetze 1/2 am selben Drehpunkt wie der Turm, die Halterungen tragen die
# Kapseln seitlich -> sie drehen sich mit dem Turm (wie die Mech-Batterien).
MM_PIVOT = (0.0, 4.0, 19.0)          # Turm-Drehpunkt (x, Tiefe, Hoehe)
MM_TURRET_S = 1.5
MM_POD = (17.5, 3.0, 4.0)            # Kapsel relativ zum Drehpunkt (x, Tiefe, Hoehe)


def build_mammoth():
    py = body("drhbod11.pie"); tiger = body("drhbod09.pie"); veng = body("drhbod10.pie")
    m = Mesh()
    m.add(fit(veng, (-16, 7, -34), (16, 19, 36)))                     # Hauptrumpf (Vengeance: flach, gepanzert)
    m.add(fit(py, (-15, 4, -30), (15, 9, 32)))                        # Wanne
    m.add(fit(tiger, (-12, 18.5, -14), (12, 20.5, 22)))               # Turmring/Deck
    box(m, (-17, 15, -37), (17, 16.5, -33), T_HAZ, faces="zyY")      # Warnstreifen am Bug
    for sx in (-1, 1):                                                 # Kettenschuerzen zwischen den Laufwerken
        box(m, (sx * 16 - (2 if sx > 0 else 0), 8, -6), (sx * 16 + (0 if sx > 0 else 2), 16, 6), T_DARK)
    both, _ = read_pie(os.path.join(PROP, "prhtrk3.pie"))
    tl, tr = split_x(both)
    prop = Mesh()
    for z0, z1 in ((-40, -6), (6, 40)):
        prop.add(fit(tl, (14, 0, z0), (26, 16, z1)))
        prop.add(fit(tr, (-26, 0, z0), (-14, 16, z1)))
    conn = [MM_PIVOT, MM_PIVOT, MM_PIVOT]
    # Waffenmodelle
    tur = read_pie(os.path.join(WEAP, "trhcan.pie"))[0]
    turret = xform(tur, scale=(MM_TURRET_S, MM_TURRET_S * 1.05, MM_TURRET_S))
    a, b = turret.P.min(0), turret.P.max(0)
    # Seitenpanzer mit der Textur der groessten Seitenflaeche des Turms (gleiche Seite page-17)
    best, side_uv = 0.0, None
    for fl, idx, uv, an in turret.F:
        q = turret.P[idx]
        n = np.cross(q[1] - q[0], q[2] - q[0]); area = np.linalg.norm(n)
        if area > best and abs(n[0]) > 0.8 * area:
            best = area; us = [u for u, v in uv]; vs = [v for u, v in uv]; side_uv = (min(us), min(vs), max(us), max(vs))
    sa = side_uv or (0.30, 0.55, 0.36, 0.60)
    box(turret, (a[0] - 1.5, 2, a[2] + 4), (a[0], b[1] - 2, b[2] - 3), sa)          # Seitenpanzer
    box(turret, (b[0], 2, a[2] + 4), (b[0] + 1.5, b[1] - 2, b[2] - 3), sa)
    gun1 = read_pie(os.path.join(WEAP, "gnhcan.pie"))[0]
    # (19.11. Pruefung) die Mündungsbremse der WZ-Schwerkanone ist tuerkis (v 62..72/256); das Mammut-Vorbild hat dunkle Rohre ->
    # die Laengsflaechen nur auf den grauen Rohrteil der Textur (v 48..61) legen
    v0, v1, v2 = 48 / 256, 61 / 256, 72 / 256
    gun1.F = [(fl, idx, [(u, v0 + (v - v0) * (v1 - v0) / (v2 - v0)) if v0 - 1e-6 <= v <= v2 + 1e-6 and u < 6 / 256 else (u, v) for u, v in uv], an)
              for fl, idx, uv, an in gun1.F]
    # Stirnflaeche der Muendung (13..15, 61..63) liegt ebenfalls im Tuerkis -> dunkler Rand des Rohrteils
    gun1.F = [(fl, idx, [(u - 11 / 256, v - 12 / 256) if u > 12 / 256 and v > 60 / 256 else (u, v) for u, v in uv], an) for fl, idx, uv, an in gun1.F]
    gun = Mesh()
    for sx in (-3.6, 3.6):
        gun.add(xform(gun1, scale=(1.15, 1.15, 1.3), move=(sx, 1.5, 2.0)))
    gb = gun.P.min(0)
    gconn = [(-3.6, gb[2] - 1, 6.5), (3.6, gb[2] - 1, 6.5)]
    pod0 = read_pie(os.path.join(WEAP, "gnhmsli.pie"))[0]
    pod = xform(pod0, scale=(0.62, 0.5, 0.42))
    pa, pb = pod.P.min(0), pod.P.max(0)
    pod = xform(pod, move=(-(pa[0] + pb[0]) / 2, -pa[1], -(pa[2] + pb[2]) / 2))
    pa, pb = pod.P.min(0), pod.P.max(0)
    pconn = [(0, pa[2] - 1, (pb[1] - pa[1]) * 0.6)]
    mounts = {}
    for side, sgn in (("l", -1), ("r", 1)):
        mm = Mesh()
        xa, xb = sorted((sgn * (b[0] - 1), sgn * (MM_POD[0] - 2)))
        box(mm, (xa, MM_POD[2] - 1, MM_POD[1] - 4), (xb, MM_POD[2] + 1.5, MM_POD[1] + 4), T_DARK)
        mounts[side] = (mm, [(sgn * MM_POD[0], MM_POD[1], MM_POD[2])])
    return m, prop, conn, (turret, gun, gconn), (pod, pconn), mounts


def install_mammoth(mb, mp, mc, tg, pd, mounts):
    write_pie(os.path.join(BODIES, "modmammoth.pie"), mb, "page-14-droid-hubs.png", "page-14-droid-hubs_sm.png", mc)
    write_pie(os.path.join(PROP, "modmammoth_trk.pie"), mp, "page-16-droid-drives.png")
    turret, gun, gconn = tg
    write_pie(os.path.join(WEAP, "modmammoth_tur.pie"), turret, "page-17-droid-weapons.png")
    write_pie(os.path.join(WEAP, "modmammoth_gun.pie"), gun, "page-17-droid-weapons.png", None, gconn)
    pod, pconn = pd
    write_pie(os.path.join(WEAP, "modmammoth_pod.pie"), pod, "page-17-droid-weapons.png", None, pconn)
    for side, (mm, mcn) in mounts.items():
        write_pie(os.path.join(WEAP, "modmammoth_pod%s.pie" % side), mm, "page-14-droid-hubs.png", None, mcn)
    B, Wp, T, R = J("body"), J("weapons"), J("templates"), J("research")
    b = copy.deepcopy(B["Body9MBT"] if "Body9MBT" in B else B["Body11ABT"])
    b.update({"id": "MammothBody", "name": "Mammoth Tank", "model": "modmammoth.pie", "size": "SUPER HEAVY", "weaponSlots": 3, "designable": 0,
              "hitpoints": 900, "armourKinetic": 34, "armourHeat": 26, "weight": 5200, "powerOutput": 32000, "buildPower": 520, "buildPoints": 3600,
              "collisionRadius": 60, "propulsionExtraModels": {"tracked01": {"left": "modmammoth_trk.pie"}}})
    for k in ("variantGroup", "variantWeight", "variantRank", "variantRoll", "headlight"):
        b.pop(k, None)
    B["MammothBody"] = b
    c = copy.deepcopy(Wp["Cannon375mmMk1"])
    c.update({"id": "MammothCannon", "name": "Mammoth Twin Cannon", "model": "modmammoth_gun.pie", "mountModel": "modmammoth_tur.pie", "designable": 0})
    c["damage"] = int(round(c["damage"] * 1.25)); c["numRounds"] = 2; c["reloadTime"] = int(c.get("firePause", 100) * 1.4); c["firePause"] = 25
    Wp["MammothCannon"] = c
    for side in ("L", "R"):
        r = copy.deepcopy(Wp["Rocket-HvyA-T"])
        r.update({"id": "MammothRockets" + side, "name": "Mammoth Missile Pod", "model": "modmammoth_pod.pie",
                  "mountModel": "modmammoth_pod%s.pie" % side.lower(), "designable": 0, "flags": "ShootAir"})
        Wp[r["id"]] = r
    T["MammothTank"] = {"id": "MammothTank", "name": "Mammoth Tank", "body": "MammothBody", "propulsion": "tracked01",
                        "weapons": ["MammothCannon", "MammothRocketsL", "MammothRocketsR"], "type": "WEAPON", "available": True}
    pre = [x for x in ("R-Vehicle-Body09", "R-Wpn-Cannon3Mk1", "R-Wpn-Rocket07-Tank-Killer", "R-Vehicle-Prop-Tracks") if x in R]
    R["R-Vehicle-Body-Mammoth"] = {"id": "R-Vehicle-Body-Mammoth", "name": "Mammoth Tank", "iconID": "IMAGE_RES_DROIDTECH",
                                   "requiredResearch": pre, "researchPoints": 9000, "researchPower": 600, "statID": "MammothBody",
                                   "resultComponents": ["MammothBody", "MammothCannon", "MammothRocketsL", "MammothRocketsR"]}
    W("body", B); W("weapons", Wp); W("templates", T); W("research", R)
    M = os.path.join(OUT, "script", "modsetup.js")
    if os.path.exists(M):
        js = open(M, encoding="utf-8").read()
        line = '\ttry { enableResearch("R-Vehicle-Body-Mammoth", P); } catch (e) {}   // Mammut (19.11.)\n'
        if "R-Vehicle-Body-Mammoth" not in js:
            js = js.replace("function modSetupPlayer(P)\n{\n", "function modSetupPlayer(P)\n{\n" + line, 1)
            open(M, "w", encoding="utf-8").write(js)
    print("Mammut: Rumpf %d Punkte, 4 Kettenlaufwerke, Doppelkanone + 2 Raketenkapseln, Forschung nach %s" % (len(mb.P), ", ".join(pre)))


# ------------------------------------------------------------------------------------------------ Pitbull (C&C3 CC-6) aus Scavenger-Teilen
# Wunsch 19.11.: "Den Pitbull mit Scavenger Teilen nachbilden": schneller Spaehwagen auf 4 grossen Raedern, offener Ueberrollkaefig,
# Doppel-Raketenwerfer hinten (trifft auch Flieger). Rumpf ganz auf der Scavenger-Seite page-7 (rostgelbe Bleche, Warnstreifen, Rohre),
# Teile des Scavenger-Jeeps (Kuehlergrill/Motorhaube); Raeder: WZ-Raeder (page-16). Werfer: zwei Rohre aus Scavenger-Blech.
def R7(x0, y0, x1, y1):
    return (x0 / 1024.0, y0 / 1024.0, x1 / 1024.0, y1 / 1024.0)


T7_YEL = R7(104, 334, 266, 410)
T7_HAZ = R7(2, 425, 88, 436)
T7_GREY = R7(4, 442, 86, 500)
T7_RUST = R7(4, 164, 60, 250)
T7_CONC = R7(292, 404, 380, 520)
PB_GUN = (0.0, 7.0, 11.0)            # Werfer auf dem Heck (x, Tiefe, Hoehe)


T16_TREAD = (64 / 1024.0, 545 / 1024.0, 118 / 1024.0, 690 / 1024.0)
T16_HUB = (392 / 1024.0, 646 / 1024.0, 440 / 1024.0, 690 / 1024.0)


def wheel(mesh, cx, cy, cz, r, w, n=14):
    """Rad mit Achse x: Laufflaeche (Profil) + beide Seiten mit runder Felge (Textur radial)"""
    ang = [2 * math.pi * k / n for k in range(n)]
    x0, x1 = cx - w / 2, cx + w / 2
    P = lambda x, a: (x, cy + r * math.cos(a), cz + r * math.sin(a))
    ctr = (cx, cy, cz)
    u0, v0, u1, v1 = T16_TREAD
    for k in range(n):
        a, b = ang[k], ang[(k + 1) % n]
        _quad(mesh, [P(x0, a), P(x0, b), P(x1, b), P(x1, a)], (u0, v0 + (v1 - v0) * k / n, u1, v0 + (v1 - v0) * (k + 1) / n), ctr)
    hu, hv = (T16_HUB[0] + T16_HUB[2]) / 2, (T16_HUB[1] + T16_HUB[3]) / 2
    hr = min(T16_HUB[2] - T16_HUB[0], T16_HUB[3] - T16_HUB[1]) / 2
    for x, sgn in ((x0, -1), (x1, 1)):
        off = len(mesh.P)
        ring = [P(x, a) for a in ang]
        mesh.P = np.vstack([mesh.P, np.array([(x, cy, cz)] + ring, float)])
        for k in range(n):
            i0, i1, i2 = off, off + 1 + k, off + 1 + (k + 1) % n
            A, B_, C = mesh.P[i0], mesh.P[i1], mesh.P[i2]
            uvs = [(hu, hv), (hu + hr * math.cos(ang[k]), hv + hr * math.sin(ang[k])), (hu + hr * math.cos(ang[(k + 1) % n]), hv + hr * math.sin(ang[(k + 1) % n]))]
            if np.dot(np.cross(B_ - A, C - A), np.array([sgn, 0, 0])) > 0:
                mesh.F.append(("200", [i0, i1, i2], uvs, None))
            else:
                mesh.F.append(("200", [i0, i2, i1], [uvs[0], uvs[2], uvs[1]], None))


def build_pitbull():
    jeep = read_pie("/tmp/claude-0/cmp/base/components/bodies/exjeep.pie")[0]
    m = Mesh()
    box(m, (-6.5, 3.5, -14), (6.5, 6.5, 14), {"*": T7_GREY, "Y": T7_RUST})                     # Rahmen
    # Bug: Motorhaube (schraeg), Kuehlergrill, Stossstange mit Warnstreifen, Scheinwerfer
    _quad(m, [(-6.0, 9.5, -12.5), (6.0, 9.5, -12.5), (6.0, 10.6, -4.0), (-6.0, 10.6, -4.0)], T7_YEL, (0, 5, -9))
    box(m, (-6.0, 5.5, -12.5), (6.0, 9.5, -4.0), {"*": T7_YEL, "Y": T7_YEL}, faces="xXy")
    box(m, (-5.2, 5.6, -13.6), (5.2, 9.4, -12.5), {"*": T7_GREY, "z": T7_GREY})
    box(m, (-6.8, 4.2, -15.6), (6.8, 5.8, -13.4), T7_HAZ)
    for sx in (-4.0, 4.0):
        cyl(m, (sx, -13.9), 0.9, 7.2, 8.4, T7_CONC, n=6)
    box(m, (-7.2, 5.5, -6), (-6.0, 10.0, 12), T7_YEL); box(m, (6.0, 5.5, -6), (7.2, 10.0, 12), T7_YEL)   # Seitenbleche
    box(m, (-6.0, 6.5, -4), (6.0, 8.0, 3), T7_RUST)                                             # Fahrerraum-Boden
    box(m, (-4.8, 8.0, -1.5), (-1.2, 11.5, 1.5), T7_GREY); box(m, (1.2, 8.0, -1.5), (4.8, 11.5, 1.5), T7_GREY)   # Sitze
    box(m, (-6.5, 6.5, 3), (6.5, 9.5, 14.5), {"*": T7_YEL, "Y": T7_CONC})                       # Heck-Ladeflaeche
    box(m, (-6.6, 9.3, 13.5), (6.6, 10.3, 14.6), T7_HAZ, faces="zZY")                           # Warnstreifen hinten
    # Ueberrollkaefig: 4 Pfosten + Dachrahmen + Strebe
    for (x, z) in ((-5.6, -4.0), (5.6, -4.0), (-5.6, 2.6), (5.6, 2.6)):
        cyl(m, (x, z), 0.45, 7.5, 15.0, T7_GREY, n=6)
    for x in (-5.6, 5.6):
        box(m, (x - 0.45, 14.6, -4.3), (x + 0.45, 15.4, 2.9), T7_GREY)
    for z in (-4.0, 2.6):
        box(m, (-5.9, 14.6, z - 0.45), (5.9, 15.4, z + 0.45), T7_GREY)
    box(m, (-6.0, 13.0, -6.5), (6.0, 13.6, -4.4), T7_HAZ, faces="zZY")                         # Lichtbalken vorn
    cyl(m, (-5.6, 13.0), 0.28, 9.5, 24.0, T7_GREY, n=5)                                       # Antenne hinten links mit gelbem Wimpel
    _quad(m, [(-5.5, 23.8, 13.0), (-5.5, 23.8, 16.6), (-5.5, 21.6, 16.0), (-5.5, 21.2, 13.0)], T7_HAZ, (-9, 22.5, 14.5))
    _quad(m, [(-5.7, 23.8, 13.0), (-5.7, 21.2, 13.0), (-5.7, 21.6, 16.0), (-5.7, 23.8, 16.6)], T7_HAZ, (-2, 22.5, 14.5))
    # Raeder: WZ-Raeder, gross (Gelaendewagen)
    # vier offene Gelaenderaeder (Reifen mit Profil, Felge rund) auf page-16
    prop = Mesh()
    for wx in (-9.6, 9.6):
        for wz in (-9.5, 9.0):
            wheel(prop, wx, 4.6, wz, 4.6, 3.6)
    # Werfer: Drehsockel + zwei Rohre (Blech) mit Halterahmen
    mount = Mesh()
    cyl(mount, (0.0, 0.0), 3.0, 0.0, 1.6, T7_GREY, n=10)
    box(mount, (-1.2, 1.6, -1.5), (1.2, 4.0, 1.5), T7_RUST)
    gun = Mesh()
    for sx in (-1.9, 1.9):
        cyl(gun, (2.2, 0.0), 1.55, -9.0, 5.0, T7_GREY, n=8, axis="z") if False else None
    # Rohre entlang z (Achse z): eigene kleine Funktion
    def tube(mesh, x, y, z0, z1, r, uvr, n=8):
        ang = [2 * math.pi * k / n for k in range(n)]
        P = lambda zz, a: (x + r * math.cos(a), y + r * math.sin(a), zz)
        ctr = (x, y, (z0 + z1) / 2)
        u0, v0, u1, v1 = uvr
        for k in range(n):
            a, b = ang[k], ang[(k + 1) % n]
            _quad(mesh, [P(z0, a), P(z0, b), P(z1, b), P(z1, a)], (u0 + (u1 - u0) * k / n, v0, u0 + (u1 - u0) * (k + 1) / n, v1), ctr)
        for zz, rr in ((z1, r), (z0, r * 0.62)):                                                   # Rueckseite zu, vorn dunkle Muendung
            off = len(mesh.P)
            ring = [P(zz, a) for a in ang]
            mesh.P = np.vstack([mesh.P, np.array([(x, y, zz)] + ring, float)])
            for k in range(n):
                i0, i1, i2 = off, off + 1 + k, off + 1 + (k + 1) % n
                A, B_, C = mesh.P[i0], mesh.P[i1], mesh.P[i2]
                out = np.array([0, 0, 1.0 if zz == z1 else -1.0])
                tri = [i0, i1, i2] if np.dot(np.cross(B_ - A, C - A), out) > 0 else [i0, i2, i1]
                uvc = T7_RUST if zz == z0 else uvr
                mesh.F.append(("200", tri, [((uvc[0] + uvc[2]) / 2, (uvc[1] + uvc[3]) / 2), (uvc[0], uvc[1]), (uvc[2], uvc[1])], None))
    for sx in (-1.9, 1.9):
        tube(gun, sx, 2.6, -8.5, 5.5, 1.5, T7_YEL)
    box(gun, (-3.8, 1.0, -3.0), (3.8, 1.8, 2.0), T7_RUST)                                         # Halterahmen
    box(gun, (-3.8, 1.0, -3.0), (-3.3, 4.4, 2.0), T7_GREY); box(gun, (3.3, 1.0, -3.0), (3.8, 4.4, 2.0), T7_GREY)
    T7_RED = R7(458, 254, 470, 262)
    for sx in (-1.9, 1.9):                                                                        # rote Raketenspitzen vorn in den Rohren
        off = len(gun.P)
        ring = [(sx + 1.1 * math.cos(2 * math.pi * k / 6), 2.6 + 1.1 * math.sin(2 * math.pi * k / 6), -8.6) for k in range(6)]
        gun.P = np.vstack([gun.P, np.array([(sx, 2.6, -10.4)] + ring, float)])
        for k in range(6):
            i0, i1, i2 = off, off + 1 + k, off + 1 + (k + 1) % 6
            A, B_, C = gun.P[i0], gun.P[i1], gun.P[i2]
            tri = [i0, i1, i2] if np.dot(np.cross(B_ - A, C - A), (A + B_ + C) / 3 - np.array([sx, 2.6, -8.0])) > 0 else [i0, i2, i1]
            gun.F.append(("200", tri, [(T7_RED[0], T7_RED[1]), (T7_RED[2], T7_RED[1]), (T7_RED[2], T7_RED[3])], None))
    gconn = [(-1.9, -11, 3), (1.9, -11, 3)]
    return m, prop, [PB_GUN], (mount, gun, gconn)


def install_pitbull(pbm, pbp, pbc, mg):
    write_pie(os.path.join(BODIES, "modpitbull.pie"), pbm, "page-7-barbarians-arizona.png", None, pbc)
    write_pie(os.path.join(PROP, "modpitbull_whl.pie"), pbp, "page-16-droid-drives.png")
    mount, gun, gconn = mg
    write_pie(os.path.join(WEAP, "modpitbull_mnt.pie"), mount, "page-7-barbarians-arizona.png")
    write_pie(os.path.join(WEAP, "modpitbull_gun.pie"), gun, "page-7-barbarians-arizona.png", None, gconn)
    B, Wp, P, T, R = J("body"), J("weapons"), J("propulsion"), J("templates"), J("research")
    b = copy.deepcopy(B["Body4ABT"] if "Body4ABT" in B else B["Body1REC"])
    b.update({"id": "PitbullBody", "name": "Pitbull", "model": "modpitbull.pie", "size": "LIGHT", "weaponSlots": 1, "designable": 0,
              "hitpoints": 140, "armourKinetic": 8, "armourHeat": 6, "weight": 700, "powerOutput": 14000, "buildPower": 90, "buildPoints": 500,
              "propulsionExtraModels": {"wheeled01": {"left": "modpitbull_whl.pie"}}})
    for k in ("variantGroup", "variantWeight", "variantRank", "variantRoll", "headlight"):
        b.pop(k, None)
    B["PitbullBody"] = b
    w = copy.deepcopy(Wp["Rocket-LtA-T"])
    w.update({"id": "PitbullMissiles", "name": "Pitbull Missiles", "model": "modpitbull_gun.pie", "mountModel": "modpitbull_mnt.pie",
              "designable": 0, "flags": "ShootAir", "numRounds": 2})
    w["damage"] = int(round(w["damage"] * 0.8))
    Wp["PitbullMissiles"] = w
    T["Pitbull"] = {"id": "Pitbull", "name": "Pitbull", "body": "PitbullBody", "propulsion": "wheeled01", "weapons": ["PitbullMissiles"],
                    "type": "WEAPON", "available": True}
    pre = [x for x in ("R-Wpn-Rocket01-LtA-T", "R-Vehicle-Prop-Wheels") if x in R]
    R["R-Vehicle-Body-Pitbull"] = {"id": "R-Vehicle-Body-Pitbull", "name": "Pitbull Scout", "iconID": "IMAGE_RES_DROIDTECH",
                                   "requiredResearch": pre, "researchPoints": 1800, "researchPower": 120, "statID": "PitbullBody",
                                   "resultComponents": ["PitbullBody", "PitbullMissiles"]}
    W("body", B); W("weapons", Wp); W("templates", T); W("research", R)
    M = os.path.join(OUT, "script", "modsetup.js")
    if os.path.exists(M):
        js = open(M, encoding="utf-8").read()
        line = '\ttry { enableResearch("R-Vehicle-Body-Pitbull", P); } catch (e) {}   // Pitbull (19.11.)\n'
        if "R-Vehicle-Body-Pitbull" not in js:
            js = js.replace("function modSetupPlayer(P)\n{\n", "function modSetupPlayer(P)\n{\n" + line, 1)
            open(M, "w", encoding="utf-8").write(js)
    print("Pitbull: Rumpf %d Punkte (Scavenger-Teile), 4 Raeder, Doppel-Raketenwerfer (auch gegen Flieger), Forschung nach %s" % (len(pbm.P), ", ".join(pre)))


# ------------------------------------------------------------------------------------------------ Rig (C&C3 GDI Rig) - Rover
# Wunsch 19.11.: "Den Rig aus C&C so genau wie moeglich ... Das wird ein guter Rover fuer spaetere weitere Ebenen (Mars/Mond)".
# Schwerer Sechsradwagen: Fahrerkabine vorn (Glas), langer Rahmen, hinten das zusammengelegte Gefechtsbasis-Paket (Plattform, zwei
# eingeklappte Waechter-Kanonen, Werfer-Kasten, Sensorkuppel), Stuetzbeine eingefahren an den Seiten. Unbewaffnet; der Reparatur-Mast
# (Reparaturdrohnen der Gefechtsbasis) ist der Turm-Platz. Rumpf page-14, Raeder page-16.
RG_MAST = (0.0, 20.0, 22.0)


def build_rig():
    cobra = body("drmbod05.pie"); py = body("drhbod11.pie"); tiger = body("drhbod09.pie")
    m = Mesh()
    box(m, (-11, 5, -34), (11, 9, 34), {"*": T_DARK, "Y": T_GREY})                              # Rahmen
    m.add(fit(cobra, (-12, 8, -36), (12, 22, -18)))                                            # Kabine
    _quad(m, [(-11, 15, -36.8), (11, 15, -36.8), (11, 21, -34.0), (-11, 21, -34.0)], T_GLASS, (0, 15, -27))
    for x in (-12.6, 12.6):
        _quad(m, [(x, 15.5, -34), (x, 15.5, -22), (x, 20.5, -22), (x, 20.5, -33)], T_GLASS, (0, 15, -27))
    box(m, (-12.5, 6.5, -39), (12.5, 9.0, -36), T_HAZ)                                          # Stossfaenger
    box(m, (-6, 22, -32), (6, 23.2, -22), T_GREY)                                               # Dachluke
    cyl(m, (9.5, -24.0), 0.5, 22, 31, T_STEEL, n=6); cyl(m, (-9.5, -24.0), 0.5, 22, 28, T_STEEL, n=6)   # Antennen
    # Gefechtsbasis-Paket (zusammengelegt): Plattform, Aufbau, zwei eingeklappte Kanonen, Werfer-Kasten, Sensorkuppel
    m.add(fit(xform(py, rot=180), (-12, 9, -17), (12, 16, 34)))                                 # untere Plattform
    mantis = body("drhbod12.pie")
    m.add(fit(mantis, (-10, 16, -15), (10, 22, 26)))                                            # Aufbau (sandfarben)
    box(m, (-12.6, 9.5, -14), (-11.6, 15.5, 30), T_HAZ, faces="x"); box(m, (11.6, 9.5, -14), (12.6, 15.5, 30), T_HAZ, faces="X")
    for sx in (-6.5, 6.5):                                                                      # eingeklappte Waechter-Kanonen
        box(m, (sx - 3, 22, 2), (sx + 3, 26, 12), {"*": T_DARK, "Y": T_GREY})
        cyl(m, (25.0, sx), 1.1, 0, 0, T_STEEL, n=8) if False else None
        box(m, (sx - 0.9, 23.2, -16), (sx + 0.9, 25.0, 2), T_STEEL)
    box(m, (-4, 22, 14), (4, 27, 24), {"*": T_DARK, "z": T_HAZ})                                # Werfer-Kasten
    cyl(m, (0.0, -9.0), 3.2, 22, 23.6, T_GREY, n=12)                                            # Sensorkuppel (Sockel)
    cyl(m, (0.0, -9.0), 2.4, 23.6, 25.2, T_GLASS, n=12)
    for (x, z) in ((-12.4, -12), (12.4, -12), (-12.4, 28), (12.4, 28)):                         # eingefahrene Stuetzbeine
        box(m, (x - 0.9, 6, z - 1.6), (x + 0.9, 16, z + 1.6), T_DARK)
        box(m, (x - 1.6, 5, z - 2.4), (x + 1.6, 6.5, z + 2.4), T_GREY)
    prop = Mesh()
    for wx in (-13.8, 13.8):
        for wz in (-26.0, 8.0, 24.0):
            wheel(prop, wx, 6.2, wz, 6.2, 4.2)
    # Reparatur-Mast (Turm-Platz): Mast + Drohnen-Ausleger
    mast = Mesh()
    cyl(mast, (0.0, 0.0), 1.4, 0, 6, T_GREY, n=8)
    gun = Mesh()
    box(gun, (-1.0, 0.5, -6), (1.0, 2.0, 2), T_STEEL)
    cyl(gun, (0.0, -6.5), 1.9, 0.2, 2.6, T_HAZ, n=10)
    return m, prop, [RG_MAST], (mast, gun)


def install_rig(rb, rp, rc, mg):
    write_pie(os.path.join(BODIES, "modrig.pie"), rb, "page-14-droid-hubs.png", "page-14-droid-hubs_sm.png", rc)
    write_pie(os.path.join(PROP, "modrig_whl.pie"), rp, "page-16-droid-drives.png")
    mast, gun = mg
    write_pie(os.path.join(WEAP, "modrig_mast.pie"), mast, "page-14-droid-hubs.png", None, [(0, 0, 6 * RG_S)])
    write_pie(os.path.join(WEAP, "modrig_rep.pie"), gun, "page-14-droid-hubs.png")
    B, P, T, R = J("body"), J("propulsion"), J("templates"), J("research")
    Rp = J("repair")
    b = copy.deepcopy(B["Body11ABT"])
    b.update({"id": "RigBody", "name": "Rig", "model": "modrig.pie", "size": "HEAVY", "weaponSlots": 1, "designable": 0,
              "hitpoints": 700, "armourKinetic": 22, "armourHeat": 18, "weight": 3000, "powerOutput": 26000, "buildPower": 300, "buildPoints": 2000,
              "headlight": [9.0 * RG_S, 9.0 * RG_S, -38.0 * RG_S], "propulsionExtraModels": {"wheeled01": {"left": "modrig_whl.pie"}}})
    for k in ("variantGroup", "variantWeight", "variantRank", "variantRoll"):
        b.pop(k, None)
    B["RigBody"] = b
    r = copy.deepcopy(Rp["HeavyRepair"])
    r.update({"id": "RigRepair", "name": "Rig Repair Drones", "model": "modrig_rep.pie", "mountModel": "modrig_mast.pie", "designable": 0})
    r["repairPoints"] = int(r.get("repairPoints", 30) * 1.5)
    Rp["RigRepair"] = r
    T["Rig"] = {"id": "Rig", "name": "Rig", "body": "RigBody", "propulsion": "wheeled01", "repair": "RigRepair", "type": "DROID", "available": True}
    pre = [x for x in ("R-Sys-MobileRepairTurretHvy", "R-Vehicle-Prop-Wheels") if x in R]
    R["R-Vehicle-Body-Rig"] = {"id": "R-Vehicle-Body-Rig", "name": "Rig", "iconID": "IMAGE_RES_DROIDTECH", "requiredResearch": pre,
                               "researchPoints": 4800, "researchPower": 300, "statID": "RigBody", "resultComponents": ["RigBody", "RigRepair"]}
    W("body", B); W("templates", T); W("research", R); W("repair", Rp)
    M = os.path.join(OUT, "script", "modsetup.js")
    if os.path.exists(M):
        js = open(M, encoding="utf-8").read()
        line = '\ttry { enableResearch("R-Vehicle-Body-Rig", P); } catch (e) {}   // Rig (19.11.)\n'
        if "R-Vehicle-Body-Rig" not in js:
            js = js.replace("function modSetupPlayer(P)\n{\n", "function modSetupPlayer(P)\n{\n" + line, 1)
            open(M, "w", encoding="utf-8").write(js)
    print("Rig: Rumpf %d Punkte, 6 Raeder, Gefechtsbasis-Paket, Reparatur-Mast; Forschung nach %s" % (len(rb.P), ", ".join(pre)))


def preview(parts_list, path):
    sys.path.insert(0, "/tmp/claude-0/-home-claude/1c8660c5-3dac-580f-a12d-a5b3caf5a113/scratchpad")
    sys.path.insert(0, "/tmp/claude-0/-home-claude/1c8660c5-3dac-580f-a12d-a5b3caf5a113/scratchpad/camo")
    sys.path.insert(0, "/tmp/claude-0/-home-claude/1c8660c5-3dac-580f-a12d-a5b3caf5a113/scratchpad/tools")
    import camorender as cr
    from PIL import Image
    tmp = "/tmp/claude-0/cnc3prev"; os.makedirs(tmp, exist_ok=True)
    pp = []
    for k, (mesh, page, M) in enumerate(parts_list):
        fn = os.path.join(tmp, "p%d.pie" % k)
        write_pie(fn, mesh, page)
        pp.append((fn, M))
    views = ((35, -22), (145, -18), (90, -4), (0, -10), (210, -50))
    W_ = Image.new("RGB", (330 * len(views), 330))
    for i, (y, p) in enumerate(views):
        im = cr.render(pp, (0.80, 0.68, 0.40), yaw=y, pitch=p, size=330, bg=(78, 86, 70))
        W_.paste(im if isinstance(im, Image.Image) else Image.fromarray((np.clip(im, 0, 1) * 255).astype(np.uint8)), (i * 330, 0))
    W_.save(path)


def weapon_parts(conn, mount="trlmg1.pie", gun="gnlmg1.pie", sc=1.0):
    """WZ-Waffe (Halterung + Rohr) an einem Anschluss fuer die Vorschau"""
    I = np.eye(4); out = []
    for cx, cd, ch in conn:
        mnt = read_pie(os.path.join(WEAP, mount))[0]
        g, gc = read_pie(os.path.join(WEAP, gun))
        T = np.eye(4); T[:3, 3] = [cx, ch, cd]
        out.append((xform(mnt, scale=(sc, sc, sc)), "page-17-droid-weapons.png", T))
        mc = read_pie(os.path.join(WEAP, mount))[1]
        T2 = T.copy()
        if mc:
            T2[:3, 3] += np.array([mc[0][0], mc[0][2], mc[0][1]]) * sc
        out.append((xform(g, scale=(sc, sc, sc)), "page-17-droid-weapons.png", T2))
    return out


def install_harvester(hb, hp, hc):
    write_pie(os.path.join(BODIES, "modharvester.pie"), hb, "page-14-droid-hubs.png", "page-14-droid-hubs_sm.png", hc)
    write_pie(os.path.join(PROP, "modharvester_trk.pie"), hp, "page-16-droid-drives.png")
    B, Wp, P, T, R = J("body"), J("weapons"), J("propulsion"), J("templates"), J("research")
    b = copy.deepcopy(B["Body11ABT"])
    b.update({"id": "HarvesterBody", "name": "Harvester", "model": "modharvester.pie", "size": "HEAVY", "weaponSlots": 1, "designable": 0,
              "hitpoints": 520, "armourKinetic": 24, "armourHeat": 16, "weight": 3400, "powerOutput": 24000, "buildPower": 220, "buildPoints": 1400,
              "headlight": [round(12 * HV_S, 2), round(15 * HV_S, 2), round(-51 * HV_S, 2)],
              "propulsionExtraModels": {"HarvesterTracks": {"left": "modharvester_trk.pie"}}})
    for k in ("variantGroup", "variantWeight", "variantRank", "variantRoll"):
        b.pop(k, None)
    B["HarvesterBody"] = b
    pr = copy.deepcopy(P["tracked01"])
    pr.update({"id": "HarvesterTracks", "name": "Harvester Tracks", "designable": 0, "speed": 52})
    P["HarvesterTracks"] = pr
    w = copy.deepcopy(Wp["MG1Mk1"])
    w.update({"id": "HarvesterMG", "name": "Harvester Machinegun", "designable": 0, "longRange": 448})
    Wp["HarvesterMG"] = w
    T["Harvester"] = {"id": "Harvester", "name": "Harvester (Uranium)", "body": "HarvesterBody", "propulsion": "HarvesterTracks",
                      "weapons": ["HarvesterMG"], "type": "WEAPON", "available": True}
    if "R-Struc-NuclearPlant" in R:
        rc = R["R-Struc-NuclearPlant"].setdefault("resultComponents", [])
        for c in ("HarvesterBody", "HarvesterTracks", "HarvesterMG"):
            if c not in rc:
                rc.append(c)
    W("body", B); W("weapons", Wp); W("propulsion", P); W("templates", T); W("research", R)
    print("Harvester: Rumpf %d Punkte / %d Flaechen, Ketten %d Punkte, MG auf der Kabine; Forschung R-Struc-NuclearPlant" % (len(hb.P), len(hb.F), len(hp.P)))


def T4(x, y, z):
    M = np.eye(4); M[:3, 3] = [x, y, z]; return M


# (Wunsch 21.11. 16:17 "Mache die Einheiten Rig und den kleinen Raketenbuggy aus den GDI-Einheiten deutlich groesser"): vorher Pitbull 32 lang,
# Rig 73 lang (Scav-Schulbus 117) - jetzt Pitbull x2 (64), Rig x1,7 (124, so lang wie der Bus); Rumpf, Raeder, Waffe und Anschluesse
PB_S, RG_S = 2.0, 1.7


def _sc(m, s):
    n = copy.copy(m); n.P = np.asarray(m.P, float) * s; return n


def _sc_conn(c, s):
    return [tuple(v * s for v in t) for t in c]


if __name__ == "__main__":
    hb, hp, hc = build_harvester()
    mm = build_mammoth()
    pb = build_pitbull()
    rg = build_rig()
    if not PREV:
        install_harvester(hb, hp, hc)
        install_mammoth(*mm)
        pbm, pbp, pbc, (pmount, pgun, pgconn) = pb
        install_pitbull(_sc(pbm, PB_S), _sc(pbp, PB_S), _sc_conn(pbc, PB_S), (_sc(pmount, PB_S), _sc(pgun, PB_S), _sc_conn(pgconn, PB_S)))
        rbm, rbp, rbc, (rmast0, rgun0) = rg
        install_rig(_sc(rbm, RG_S), _sc(rbp, RG_S), _sc_conn(rbc, RG_S), (_sc(rmast0, RG_S), _sc(rgun0, RG_S)))
    else:
        rb, rp, rc, (rmast, rgun) = rg
        pv = T4(rc[0][0], rc[0][2], rc[0][1])
        preview([(rb, "page-14-droid-hubs.png", np.eye(4)), (rp, "page-16-droid-drives.png", np.eye(4)),
                 (rmast, "page-14-droid-hubs.png", pv), (rgun, "page-14-droid-hubs.png", pv @ T4(0, 6, 0))], os.path.join(PREV, "rig.png"))
        pbm, pbp, pbc, (pmnt, pgun, pgc) = pb
        pv = T4(pbc[0][0], pbc[0][2], pbc[0][1])
        preview([(pbm, "page-7-barbarians-arizona.png", np.eye(4)), (pbp, "page-16-droid-drives.png", np.eye(4)),
                 (pmnt, "page-7-barbarians-arizona.png", pv), (pgun, "page-7-barbarians-arizona.png", pv)], os.path.join(PREV, "pitbull.png"))
        I = np.eye(4)
        preview([(hb, "page-14-droid-hubs.png", I), (hp, "page-16-droid-drives.png", I)] + weapon_parts(hc), os.path.join(PREV, "harvester.png"))
        mb, mp, mc, (tur, gun, gconn), (pod, pconn), mounts = mm
        pv = T4(mc[0][0], mc[0][2], mc[0][1])
        parts = [(mb, "page-14-droid-hubs.png", I), (mp, "page-16-droid-drives.png", I), (tur, "page-17-droid-weapons.png", pv), (gun, "page-17-droid-weapons.png", pv)]
        for side, (mmesh, mcn) in mounts.items():
            parts.append((mmesh, "page-14-droid-hubs.png", pv))
            parts.append((pod, "page-17-droid-weapons.png", pv @ T4(mcn[0][0], mcn[0][2], mcn[0][1])))
        preview(parts, os.path.join(PREV, "mammoth.png"))
        print("Vorschau fertig")
