"""PAK (Panzerabwehrkanone, 2.-Weltkriegs-Form) im WZ-Stil: Sandsack-Hufeisen (vorn offen) mit Geschuetz.
Wunsch 17.11. 15:34: "Die WW2-artige PAK-Stellung sollte eher eine WZ-Kanone haben, die kleine Kanone (nicht das Schnellfeuergeschuetz,
das keine Muendung hat!). Und ansonsten auch mit dem Schild einfach im WZ-Stil gehalten sein. Ebenso die Textur: Metallschild und die
kleine Kanone."  -> Rohr = das WZ-Modell der leichten Kanone (gnlcan, mit Muendungsbremse), auf PAK-Laenge gestreckt; Schild, Lafette,
Holme und Raeder sind auf der WZ-Waffen-Texturseite (page-17) texturiert: graue WZ-Panzerplatten mit Fugen, oben ein schmaler
Warnstreifen, dunkler Stahl, Reifen aus dem dunklen Rillenblech.
Das ganze Geschuetz ist ein Waffenmodell (bbapak.pie) und dreht sich als Ganzes; Hoehenwinkel eng begrenzt.
Waffe "BabaPAK": Panzerabwehr (ANTI TANK), langsam, weit, starker Einzelschuss.
  A0BaBaPak : Struktur mit Sandsack-Hufeisen, Infanterie darf hinein (bemannbar wie die Gruben)   pak.py OUT"""
import sys, os, json, math
import numpy as np
from PIL import Image

OUT = sys.argv[1]
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import ammobox as A      # Model, box, cylinder (Textur-Seite und Bereiche werden hier ueberschrieben)
import trench as T

PAGE = "page-17-droid-weapons.png"      # WZ-Waffenseite (1024 x 1024)
A.PAGE = PAGE
A.SZ = 1024.0
R_PLATE = (342, 562, 448, 631)    # graue WZ-Panzerplatten mit Fugen (Schild)
R_STRIPE = (2, 305, 94, 317)      # gelb-schwarzer Warnstreifen (Schild-Oberkante)
R_STEEL = (2, 322, 88, 400)       # dunkler, gerillter Stahl (Lafette, Holme, Achse)
R_TIRE = (2, 704, 88, 756)        # dunkles Rillenblech (Reifen)
R_PAINT = R_PLATE
R_RUST = R_STEEL
GNLCAN = "/tmp/claude-0/cmp/base/components/weapons/gnlcan.pie"   # WZ leichte Kanone (Originalgroesse)


def wz_barrel(m, length=54.0, width=0.85, y=18.5, z0=2.0):
    """WZ-Rohr der leichten Kanone: Punkte und Texturkoordinaten aus gnlcan.pie, auf length gestreckt (Muendung nach -z)"""
    lines = open(GNLCAN, encoding="latin-1").read().split("\n")
    i = next(k for k, l in enumerate(lines) if l.startswith("POINTS"))
    n = int(lines[i].split()[1]); P = [tuple(float(x) for x in lines[i + 1 + k].split()[:3]) for k in range(n)]
    j = next(k for k, l in enumerate(lines) if l.startswith("POLYGONS"))
    npol = int(lines[j].split()[1])
    zs = [q[2] for q in P]; zmax, zmin = max(zs), min(zs)
    def tf(q):   # Querschnitt mittig auf (0, y), hinten bei z0, vorne bei z0 - length
        return (q[0] * width, y + (q[1] - 4.5) * width, z0 - (zmax - q[2]) / (zmax - zmin) * length)
    for k in range(npol):
        t = lines[j + 1 + k].split()
        a, b, c = (int(x) for x in t[2:5]); uv = [float(x) * 4.0 for x in t[5:11]]   # 256er-Pixel -> 1024er-Seite
        m.tri_uv([tf(P[a]), tf(P[b]), tf(P[c])], [(uv[0], uv[1]), (uv[2], uv[3]), (uv[4], uv[5])], np.array([0.0, y, z0 - length / 2.0]))   # konvex: Achsmitte liegt innen


def gun_model():
    A.R_GOLD = R_PAINT; A.R_COPPER = R_STEEL           # nur zur Sicherheit; hier eigene Bereiche direkt verwenden
    m = A.Model()
    box, cyl = A.box, A.cylinder
    # Achse + Raeder (Achse laeuft in x, Rad = Reifen + Nabe)
    cyl(m, (-19, 9, 2), (19, 9, 2), 1.3, R_STEEL, 6)
    for sx in (-1, 1):
        x0 = sx * 15.0; x1 = sx * 18.6
        cyl(m, (x0, 9, 2), (x1, 9, 2), 9.0, R_TIRE, 12, R_TIRE)
        cyl(m, (x0 - sx * 0.4, 9, 2), (x1 + sx * 0.6, 9, 2), 4.2, R_STEEL, 8, R_STEEL)
    # Wiege/Lafette ueber der Achse
    box(m, 0, 14, 0, 12, 6, 16, R_PAINT)
    box(m, 0, 18.5, -1, 8, 3, 12, R_STEEL)
    # Verschluss (Rohrende) und WZ-Rohr der leichten Kanone nach vorn (-z), Muendungsbremse kommt aus dem WZ-Modell (Textur)
    box(m, 0, 18.5, 8, 5.5, 5.5, 8, R_STEEL)
    wz_barrel(m)
    # Schutzschild: vier Platten um das Rohr, oben nach hinten geneigt, dazu zwei abgewinkelte Seitenfluegel
    def plate(x0, x1, y0, y1, zf, lean):
        z0f = zf; z1f = zf + lean
        v = [(x0, y0, z0f), (x1, y0, z0f), (x1, y1, z1f), (x0, y1, z1f)]
        cen = np.array([(x0 + x1) / 2, (y0 + y1) / 2, zf + 12.0])
        m.quad(v, R_PAINT, cen)                                                  # Vorderseite
        vb = [(x1, y0, zf + 1.4), (x0, y0, zf + 1.4), (x0, y1, z1f + 1.4), (x1, y1, z1f + 1.4)]
        m.quad(vb, R_STEEL, np.array([(x0 + x1) / 2, (y0 + y1) / 2, zf - 12.0]))  # Rueckseite (Staerke 1,4)
        for (a, b) in (((x0, y0, z0f), (x0, y1, z1f)), ((x1, y1, z1f), (x1, y0, z0f))):
            ab = [a, (a[0], a[1], a[2] + 1.4), (b[0], b[1], b[2] + 1.4), b]
            m.quad(ab, R_STEEL, np.array([(x0 + x1) / 2, (y0 + y1) / 2, zf + 0.7]))
        top = [(x0, y1, z1f), (x1, y1, z1f), (x1, y1, z1f + 1.4), (x0, y1, z1f + 1.4)]
        m.quad(top, R_STRIPE, np.array([(x0 + x1) / 2, y0, zf + 0.7]))
    zs = -10.0
    plate(-13, -2.2, 10, 29, zs, 4)         # links
    plate(2.2, 13, 10, 29, zs, 4)           # rechts
    plate(-2.2, 2.2, 10, 16.2, zs, 0.6)     # unter dem Rohr
    plate(-2.2, 2.2, 20.8, 29, zs, 3.2)     # ueber dem Rohr
    for sx in (-1, 1):                      # Seitenfluegel
        a = (sx * 13.0, 11.0, zs); b = (sx * 13.0, 26.0, zs + 3.4)
        c = (sx * 22.0, 26.0, zs + 15.0); d = (sx * 22.0, 11.0, zs + 11.6)
        m.quad([a, b, c, d] if sx > 0 else [b, a, d, c], R_PAINT, np.array([sx * 8.0, 18.0, zs - 6.0]))
        m.quad([b, a, d, c] if sx > 0 else [a, b, c, d], R_STEEL, np.array([sx * 8.0, 18.0, zs + 20.0]))
    # Holm: zwei Rohrbeine nach hinten, am Ende Sporn-Platten
    for sx in (-1, 1):
        cyl(m, (sx * 4, 14, 6), (sx * 21, 2.0, 46), 1.6, R_STEEL, 5, R_STEEL)
        box(m, sx * 21, 1.0, 47, 8, 1.6, 7, R_RUST)
    # Sitz/Zielfernrohr (kleines Fernrohr links am Rohr)
    cyl(m, (-6, 21, 8), (-6, 21, -8), 0.9, R_STEEL, 6, R_STEEL)
    return m


def horseshoe():
    """Sandsack-Hufeisen (Grube mit offener Vorderseite -z); Anschluss mittig, 2 hoch (Boden)"""
    orig = T.classify
    def classify(arms):
        t = orig(())
        t[2][1] = "F"          # Vorderseite mittig: Boden statt Wand (Oeffnung 76 breit); die zwei Eckpfeiler bleiben
        return t
    T.classify = classify
    T.rng_state[0] = 9301
    m = T.Model()
    courses = T.PIT_FLAT
    T.wall_courses(m, (), T.PIT_HI, courses)
    T.floor_cells(m, (), T.PIT_HI, courses, 0.6)
    T.classify = orig
    t = m.text().replace("CONNECTORS 1\n\t0 0 26", "CONNECTORS 1\n\t0 0 2")
    return t


if __name__ == "__main__":
    os.makedirs(os.path.join(OUT, "structs"), exist_ok=True); os.makedirs(os.path.join(OUT, "components", "weapons"), exist_ok=True)
    os.makedirs(os.path.join(OUT, "texpages"), exist_ok=True)
    g = gun_model()
    open(os.path.join(OUT, "components", "weapons", "bbapak.pie"), "w", encoding="latin-1", newline="").write(g.text((0, -60, 18)))
    open(os.path.join(OUT, "structs", "pakpit.pie"), "w", encoding="latin-1", newline="").write(horseshoe())
    # Waffe
    wp = os.path.join(OUT, "stats", "weapons.json"); W = json.load(open(wp, encoding="utf-8"))
    w = dict(W["Cannon2A-TMk1"])
    for k in ("designable", "mountModel"): w.pop(k, None)
    w.update({"id": "BabaPAK", "name": "Anti-Tank Gun", "model": "bbapak.pie", "damage": 58, "firePause": 32, "longRange": 640, "shortRange": 400, "longHit": 55, "shortHit": 75,
              "weaponEffect": "ANTI TANK", "rotate": 180, "minElevation": -3, "maxElevation": 10, "recoilValue": 100, "radius": 40, "radiusDamage": 8, "buildPower": 90, "buildPoints": 400,
              "hitpoints": 300, "minRange": 128, "weight": 3000})
    W["BabaPAK"] = w
    json.dump(W, open(wp, "w", encoding="utf-8"), indent="\t", sort_keys=True)
    # Struktur
    sp = os.path.join(OUT, "stats", "structure.json"); st = json.load(open(sp, encoding="utf-8"))
    e = dict(st["A0BaBaPitSquare"])
    e.update({"id": "A0BaBaPak", "name": "Anti-Tank Gun (PAK)", "structureModel": ["pakpit.pie"], "hitpoints": 280, "armour": 10, "thermal": 8, "buildPower": 110, "buildPoints": 45,
              "strength": "MEDIUM", "type": "DEFENSE", "width": 1, "breadth": 1, "height": 1, "infantryPassable": True, "weapons": ["BabaPAK"], "sensorID": "DefaultSensor1Mk1"})
    st["A0BaBaPak"] = e
    json.dump(st, open(sp, "w", encoding="utf-8"), indent="\t", sort_keys=True)
    rp = os.path.join(OUT, "stats", "research.json"); rs = json.load(open(rp, encoding="utf-8"))
    res = rs["R-Sys-Spade1Mk1"]["resultStructures"]
    if "A0BaBaPak" not in res: res.append("A0BaBaPak")
    json.dump(rs, open(rp, "w", encoding="utf-8"), indent="\t", sort_keys=True)
    print("PAK: Struktur A0BaBaPak, Waffe BabaPAK")
