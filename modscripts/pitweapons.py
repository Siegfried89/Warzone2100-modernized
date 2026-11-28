"""pitweapons.py OUT - Wunsch 17.11. 16:10: "Die Sandsackstellungen die die Infanterie baut (die quadratischen oder hexagonalen Stellungen -
uebrigens: baue noch eine ganz runde Version) haben ab und zu - je nach Bewaffnung der Infanterie - die Scav-Raketenstellung, oder die
Scav-Antitankstellung, oder das Scav-MG (vom Turm, wo der Schuetze auf der Plattform steht - NUR das MG mit dem Schuetzen). DIESES kann auch
an einen Graben-Weg platziert werden und braucht keine Stellung, kann dort aber auch sein. Pro Netzwerk mindestens 2, manchmal 3
Verteidigungswaffen. Plus eben die bemannende Infanterie."
 - Runde Grube A0BaBaPitRound (Modell pitrd.pie + 16 Varianten pitrd_m<maske>.pie mit Gaengen zu den offenen Seiten fuer das Stellungsnetz).
 - Waffe "BabaNestMG": das MG des Scav-MG-Turms mit seinem Schuetzen auf der kleinen Metallplattform (bbaaturret.pie + bbaamuzzle.pie).
   Die MG-Nester (quadratisch, sechseckig, neu: rund) bekommen dieses sichtbare MG; dazu "A0BaBaMGNestPost": nur das MG mit Schuetze
   (ohne Grube) - die Infanterie stellt es direkt neben den Verbindungsgraben.
 - Bewaffnete Gruben je Form: A0BaBaPit<Square|Hex|Round>Rkt (Scav-Raketenstellung) und ...AT (Panzerabwehr-Raketenstellung).
 - Alle Gruben/Nester gehoeren zum Stellungsnetz (mf/fort.txt: Gaenge zu Graeben); die Waffe sitzt am Anschluss des eigenen Modells
   (Engine display3d). Welche Gruben bewaffnet sind, entscheidet die Engine beim Bau des Komplexes (modbuild, Waffe des Bauenden).
Laeuft NACH trench.py, nest.py, pak.py, bbaagunner.py; VOR passable.py/infbuild.py.   pitweapons.py OUT"""
import sys, os, json, math, copy
import numpy as np

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import trench as T

OUT = sys.argv[1]
SD = os.path.join(OUT, "structs"); ST = os.path.join(OUT, "stats")
J = lambda n: json.load(open(os.path.join(ST, n + ".json"), encoding="utf-8"))
def W(n, d): json.dump(d, open(os.path.join(ST, n + ".json"), "w", encoding="utf-8"), indent="\t", sort_keys=True)

RI = 35.0                          # lichter Radius der runden Grube - (18.11. 12:25) kleiner (war 39), Waende duenner (trench.PIT_FLAT)
NSEG = 24
GAP = math.radians(30.0)           # halber Oeffnungswinkel eines Gangs (Sehne innen = Grabenbreite)
DIRS = {1: (0.0, 1.0), 2: (1.0, 0.0), 4: (0.0, -1.0), 8: (-1.0, 0.0)}   # Maske -> Richtung (x, z) wie trench.mask_arms


def ring_pt(r, a):
    return (r * math.cos(a), r * math.sin(a))


def pit_round(mask):
    T.rng_state[0] = 9201 + mask * 31
    m = T.Model()
    opens = [math.atan2(DIRS[b][1], DIRS[b][0]) for b in (1, 2, 4, 8) if mask & b]

    def in_gap(a):
        return any(abs((a - o + math.pi) % (2 * math.pi) - math.pi) < GAP for o in opens)

    for (y0, y1, w) in T.PIT_FLAT:
        ro = RI + w
        for k in range(NSEG):
            a0 = 2 * math.pi * k / NSEG; a1 = 2 * math.pi * (k + 1) / NSEG
            if in_gap((a0 + a1) / 2): continue
            i0, i1, o0, o1 = ring_pt(RI, a0), ring_pt(RI, a1), ring_pt(ro, a0), ring_pt(ro, a1)
            c = np.array([(i0[0] + i1[0] + o0[0] + o1[0]) / 4, (y0 + y1) / 2, (i0[1] + i1[1] + o0[1] + o1[1]) / 4])
            T.side_seg(m, i1, i0, y0, y1, c)                 # innen (zur Grube)
            T.side_seg(m, o0, o1, y0, y1, c)                 # aussen
            T.top_quad(m, i0, i1, o1, o0, y1, c, math.hypot(i1[0] - i0[0], i1[1] - i0[1]), w)
            # Stirnseiten an den Gang-Oeffnungen
            for (aa, ii, oo, nb) in ((a0, i0, o0, a0 - 0.01), (a1, i1, o1, a1 + 0.01)):
                if in_gap(nb):
                    T.side_seg(m, ii, oo, y0, y1, c)
        # Gaenge: zwei Sandsackwaende in Grabenbreite vom Ring bis zur Feldkante (Oberseite minimal hoeher - kein Flimmern)
        for o in opens:
            e = (math.cos(o), math.sin(o)); n = (-e[1], e[0])
            a_start = RI * math.cos(GAP)
            for side in (1.0, -1.0):
                l0, l1 = T.HI * side, (T.HI + w) * side
                def P(al, lat): return (e[0] * al + n[0] * lat, e[1] * al + n[1] * lat)
                bl, br, tr, tl = P(a_start, l0), P(T.LEN, l0), P(T.LEN, l1), P(a_start, l1)
                c = np.array([(bl[0] + tr[0]) / 2, (y0 + y1) / 2, (bl[1] + tr[1]) / 2])
                T.side_seg(m, bl, br, y0, y1 + 0.15, c)      # zum Gang
                T.side_seg(m, tr, tl, y0, y1 + 0.15, c)      # nach aussen
                T.top_quad(m, bl, br, tr, tl, y1 + 0.15, c, T.LEN - a_start, w)
    # Boden: Scheibe + Gangboeden
    fy = 0.6
    cen = np.array([0.0, fy - 100.0, 0.0])
    def uv(x, z): return ((T.TX.MUD_AT[0] + (x + 64.0)) / T.SIZE, (T.TX.MUD_AT[1] + (z + 64.0)) / T.SIZE)
    c0 = m.p(0.0, fy, 0.0)
    for k in range(NSEG):
        a0 = 2 * math.pi * k / NSEG; a1 = 2 * math.pi * (k + 1) / NSEG
        p0, p1 = ring_pt(RI + 1.0, a0), ring_pt(RI + 1.0, a1)
        m.tri(c0, m.p(p0[0], fy, p0[1]), m.p(p1[0], fy, p1[1]), uv(0, 0), uv(*p0), uv(*p1), cen)
    for o in opens:
        e = (math.cos(o), math.sin(o)); n = (-e[1], e[0])
        def P(al, lat): return (e[0] * al + n[0] * lat, e[1] * al + n[1] * lat)
        q = [P(RI * math.cos(GAP) - 2.0, -T.HI), P(T.LEN, -T.HI), P(T.LEN, T.HI), P(RI * math.cos(GAP) - 2.0, T.HI)]
        m.quad_px(*[(x, fy + 0.05, z) for (x, z) in q], [(T.TX.MUD_AT[0] + x + 64.0, T.TX.MUD_AT[1] + z + 64.0) for (x, z) in q], cen)
    return m


def with_conn(text, z):
    i = text.rfind("CONNECTORS")
    base = text[:i] if i >= 0 else text.rstrip("\n") + "\n"
    return base + "CONNECTORS 1\n\t0 0 %g\n" % z


def post_model():
    """nur ein kleiner festgetretener Erdfleck unter der Plattform des Schuetzen (die Waffe bringt Plattform, Treppchen, MG, Schuetze mit)"""
    m = T.Model()
    fy = 0.4
    cen = np.array([0.0, fy - 100.0, 0.0])
    def uv(x, z): return ((T.TX.MUD_AT[0] + (x + 64.0)) / T.SIZE, (T.TX.MUD_AT[1] + (z + 64.0)) / T.SIZE)
    c0 = m.p(0.0, fy, 0.0)
    for k in range(12):
        a0 = 2 * math.pi * k / 12; a1 = 2 * math.pi * (k + 1) / 12
        r0 = 15.0 + 2.0 * math.sin(k * 2.3); r1 = 15.0 + 2.0 * math.sin((k + 1) * 2.3)
        p0, p1 = ring_pt(r0, a0), ring_pt(r1, a1)
        m.tri(c0, m.p(p0[0], fy, p0[1]), m.p(p1[0], fy, p1[1]), uv(0, 0), uv(*p0), uv(*p1), cen)
    return with_conn(m.text(), 0.5)


# ---------------------------------------------------------------- Modelle
for mask in range(16):
    open(os.path.join(SD, "pitrd_m%d.pie" % mask), "w", encoding="latin-1", newline="").write(pit_round(mask).text())
pitrd = pit_round(4).text()   # (18.11. 12:49) Grundmodell = fertige einzelne Grube (Oeffnung nach Sueden, wird beim Platzieren gedreht)
open(os.path.join(SD, "pitrd.pie"), "w", encoding="latin-1", newline="").write(pitrd)
src = {"Square": open(os.path.join(SD, "pitsq.pie"), encoding="latin-1").read(), "Hex": open(os.path.join(SD, "pithx.pie"), encoding="latin-1").read(),
       "Round": pitrd}
KEY = {"Square": "pitsq", "Hex": "pithx", "Round": "pitrd"}
CONN = {"MG": 1.0, "Rkt": 10.0, "AT": 12.0}       # Hoehe des Waffenanschlusses (Wand 22 hoch; MG-Schuetze steht auf seiner Plattform)
for shape, t in src.items():
    for kind, z in CONN.items():
        open(os.path.join(SD, "%s_%s.pie" % (KEY[shape], kind.lower())), "w", encoding="latin-1", newline="").write(with_conn(t, z))
open(os.path.join(SD, "mgpost.pie"), "w", encoding="latin-1", newline="").write(post_model())

# ---------------------------------------------------------------- Waffe: MG mit Schuetze (vom Scav-MG-Turm)
Wp = J("weapons")
mg = copy.deepcopy(Wp["bbaawep"])
mg.update({"id": "BabaNestMG", "name": "Scavenger Nest MG", "rotate": 360, "minElevation": -30})
Wp["BabaNestMG"] = mg
W("weapons", Wp)

# ---------------------------------------------------------------- Bauwerke
S = J("structure")
pit = S["A0BaBaPitSquare"]; nest = S["A0BaBaMGNestSquare"]; rk = S["A0BaBaRocketPit"]; at = S["A0BaBaRocketPitAT"]
ids = []
def add(sid, base, **kw):
    e = copy.deepcopy(base); e.update(kw); e["id"] = sid; S[sid] = e; ids.append(sid)

add("A0BaBaPitRound", pit, name="Round Pit", structureModel=["pitrd.pie"], infantryPassable=True)
for shape in ("Square", "Hex", "Round"):
    k = KEY[shape]
    add("A0BaBaMGNest" + shape, nest, name="MG Nest (%s)" % shape.lower(), structureModel=[k + "_mg.pie"], weapons=["BabaNestMG"], infantryPassable=True)
    add("A0BaBaPit%sRkt" % shape, nest, name="Rocket Pit (%s)" % shape.lower(), structureModel=[k + "_rkt.pie"], weapons=list(rk["weapons"]),
        hitpoints=max(rk.get("hitpoints", 180), 220), infantryPassable=True, sensorID=rk.get("sensorID", "DefaultSensor1Mk1"))
    add("A0BaBaPit%sAT" % shape, nest, name="AT Rocket Pit (%s)" % shape.lower(), structureModel=[k + "_at.pie"], weapons=list(at["weapons"]),
        hitpoints=max(at.get("hitpoints", 180), 220), buildPower=80, infantryPassable=True, sensorID=at.get("sensorID", "DefaultSensor1Mk1"))
S["A0BaBaMGNestSquare"]["name"] = "MG Nest"
add("A0BaBaMGNestPost", nest, name="MG Post", structureModel=["mgpost.pie"], weapons=["BabaNestMG"], hitpoints=160, buildPower=40, buildPoints=20,
    infantryPassable=False)
W("structure", S)

# Stellungsnetz: alle Gruben/Nester (nicht der MG-Posten) - Gaenge zu den Graeben, Modelle nach Form
F = os.path.join(OUT, "mf", "fort.txt")
lines = [l for l in open(F, encoding="utf-8").read().split("\n") if l.strip()]
have = {l.split()[0] for l in lines}
for sid in ids:
    if sid == "A0BaBaMGNestPost" or sid in have: continue
    shape = next(s for s in ("Square", "Hex", "Round") if s in sid)
    lines.append("%s %s" % (sid, KEY[shape]))
open(F, "w", newline="\n").write("\n".join(lines) + "\n")

R = J("research")
res = R["R-Sys-Spade1Mk1"]["resultStructures"]
for i in ids:
    if i not in res: res.append(i)
W("research", R)
print("Bewaffnete Stellungen: %d Bauwerke (rund, MG mit Schuetze, Raketen, Panzerabwehr, MG-Posten), fort.txt %d Eintraege" % (len(ids), len(lines)))
