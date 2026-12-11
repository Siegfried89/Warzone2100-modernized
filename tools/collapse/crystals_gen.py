#!/usr/bin/env python3
# Kristallhoehlen im Untergrund (Collapse Protocol, Wunsch 07.12. 15:38 mit zwei Bildern: Boden voller violetter Kristallsplitter, dunkle
# Felswaende mit violetten Kristallflaechen, schraege Kristallsaeulen - "so in der art soll es auch in den kristallhoehlen aussehen. Es soll
# auch solche Saeulen geben die stehen bleiben" / "Mit ab und zu kristallen in den Waenden"). Eigene Modelle, alles erzeugt:
#   modcrystal_cluster1..3.pie  Bodengruppen aus 6-14 Splittern (Sechskant-Prismen mit Spitze, schraeg), fuer dichte Kristallfelder
#   modcrystal_pillar1..2.pie   hohe, schraege Kristallsaeule (bis 2,5 Felder) auf Felssockel mit kleinen Splittern am Fuss
#   modcrystal_wall1..2.pie     flache Gruppe fuer Felswaende (Splitter zeigen nach vorn = -z, aus der Wand heraus)
# Facetten flach schattiert (Kristall), Farbe violett -> lavendel zur Spitze, innere Adern; Glanzkarte hoch (funkelt), Leuchtkarte
# (leuchten im dunklen Untergrund schwach von innen). Texturseite data/base/modtex/page-2926-modcrystal{,_spec,_glow}.png.
import math, os, sys
import numpy as np
from PIL import Image
from scipy.ndimage import gaussian_filter

ROOT = sys.argv[1] if len(sys.argv) > 1 else os.path.abspath(os.path.join(os.path.dirname(__file__), '..', '..'))
PAGE = 'page-2926-modcrystal'
TW, TH = 1024, 512
rng = np.random.default_rng(2926)

# ---------------------------------------------------------------------------------------------------------------- Texturseite
# links (u 0..0.75): 6 Facetten-Streifen (je 128 breit): unten (v=1) Fuss dunkelviolett, oben (v=0) Spitze hell; rechts (u 0.75..1): Fels
FACETS = 6


def page():
    col = np.zeros((TH, TW, 3), np.float32)
    spec = np.zeros((TH, TW), np.float32)
    glow = np.zeros((TH, TW, 3), np.float32)
    yy, xx = np.mgrid[0:TH, 0:TW].astype(np.float32)
    v = yy / (TH - 1)                      # 0 oben (Spitze) .. 1 unten (Fuss)
    for f in range(FACETS):
        x0, x1 = f * 128, (f + 1) * 128
        sl = (slice(None), slice(x0, x1))
        u = (xx[sl] - x0) / 127.0
        n = gaussian_filter(rng.standard_normal((TH, 128)).astype(np.float32), (14, 3))
        n = (n - n.min()) / (n.max() - n.min() + 1e-6)
        veins = np.abs(np.sin((yy[sl] * 0.035 + u * (2 + f) + n * 4.0) * 3.0)) < 0.08
        tip = 1 - v[sl]
        # (Nutzer 10.12. 22:26 "Ale Kristalle sollen dieses leuchtende gruen sein"): Energiekristall-Gruen (Rock Raiders), Fuss tief
        # smaragdgruen, Spitze hell gelbgruen
        # (Nutzer 11.12. 03:54 "Das gruen weniger kraeftig machen (Saettigung)"): gedecktere Gruentoene (vorher 0.04/0.32/0.10 .. 0.60/1.00/0.52)
        base = np.array([0.07, 0.29, 0.13]) * (1 - tip[..., None]) + np.array([0.66, 0.94, 0.64]) * tip[..., None]
        shade = (0.55, 1.0, 0.68, 0.92, 0.6, 0.85)[f]               # (10.12.) Facetten deutlich unterschiedlich hell (geschliffen, nicht wie Blaetter)
        c = base * shade * (0.88 + 0.24 * n[..., None])
        c = np.where(veins[..., None], c * 1.12 + 0.03, c)   # (10.12.) Adern dezenter (auf Gruen wirkten sie wie weisse Kritzel)
        # helle Kante an den Facettenraendern
        edge = np.clip(1 - np.minimum(u, 1 - u) / 0.06, 0, 1)
        c = c + edge[..., None] * 0.18
        col[sl] = c
        spec[sl] = 0.55 + 0.35 * tip + 0.25 * edge
        # Leuchtkarte: leuchtet kraeftig von innen (im Fuss am staerksten), Adern hell - "schoen leuchtend gruen"
        glow[sl] = np.array([0.16, 0.66, 0.28]) * (0.28 + 0.50 * (1 - tip[..., None]) * (0.6 + 0.4 * n[..., None])) + veins[..., None] * np.array([0.32, 0.58, 0.30]) + edge[..., None] * np.array([0.12, 0.28, 0.12])
    # Fels (Sockel): dunkelbraungrau, koernig
    sl = (slice(None), slice(768, 1024))
    n = gaussian_filter(rng.standard_normal((TH, 256)).astype(np.float32), 2.0)
    n2 = gaussian_filter(rng.standard_normal((TH, 256)).astype(np.float32), 10.0)
    n = (n - n.min()) / (n.max() - n.min()); n2 = (n2 - n2.min()) / (n2.max() - n2.min())
    rock = np.array([0.20, 0.17, 0.16]) * (0.7 + 0.5 * n[..., None]) * (0.8 + 0.4 * n2[..., None])
    col[sl] = rock
    spec[sl] = 0.12 + 0.1 * n
    glow[sl] = 0
    d = os.path.join(ROOT, 'data', 'base', 'modtex')
    Image.fromarray((np.clip(col, 0, 1) * 255).astype(np.uint8)).save(os.path.join(d, PAGE + '.png'))
    Image.fromarray((np.clip(spec, 0, 1) * 255).astype(np.uint8)).convert('RGB').save(os.path.join(d, PAGE + '_spec.png'))
    Image.fromarray((np.clip(glow, 0, 1) * 255).astype(np.uint8)).save(os.path.join(d, PAGE + '_glow.png'))


# ---------------------------------------------------------------------------------------------------------------- Geometrie
class Mesh:
    def __init__(self):
        self.P, self.F = [], []    # F: (i, j, k, uvs, normal)

    def add(self, p):
        self.P.append(tuple(float(c) for c in p)); return len(self.P) - 1

    def tri(self, a, b, c, uvs):
        pa, pb, pc = (np.array(self.P[i]) for i in (a, b, c))
        n = np.cross(pb - pa, pc - pa)
        ln = np.linalg.norm(n)
        if ln < 1e-9:
            return
        self.F.append((a, b, c, uvs, n / ln))


def rot_to(direction):
    """Drehmatrix, die +y auf direction dreht"""
    d = np.asarray(direction, float); d /= np.linalg.norm(d)
    y = np.array([0, 1.0, 0])
    v = np.cross(y, d); s = np.linalg.norm(v); c = float(np.dot(y, d))
    if s < 1e-8:
        return np.eye(3) if c > 0 else np.diag([1, -1, -1.0])
    vx = np.array([[0, -v[2], v[1]], [v[2], 0, -v[0]], [-v[1], v[0], 0]])
    return np.eye(3) + vx + vx @ vx * ((1 - c) / s ** 2)


def shard(m, base, direction, length, radius, sides=6, tipFrac=0.22, spin=0.0, bury=0.15):
    """Kristall: Prisma (sides Kanten) mit Spitze, Fuss etwas im Boden; je Facette ein Texturstreifen (u), v Fuss->Spitze"""
    R = rot_to(direction)
    b = np.asarray(base, float)
    ring0, ring1 = [], []
    h0, h1, h2 = -length * bury, length * (1 - tipFrac), length
    for k in range(sides):
        a = spin + 2 * math.pi * k / sides
        rr = radius * (1 + 0.12 * math.sin(3 * a + spin * 2))
        p = np.array([math.cos(a) * rr, 0, math.sin(a) * rr])
        ring0.append(m.add(b + R @ (p * 0.92 + np.array([0, h0, 0]))))
        ring1.append(m.add(b + R @ (p + np.array([0, h1, 0]))))
    tip = m.add(b + R @ np.array([radius * 0.08, h2, -radius * 0.05]))
    vTop = 1 - (h1 - h0) / (h2 - h0) * 0.0   # Facettenstreifen ueber die ganze Hoehe
    for k in range(sides):
        f = k % FACETS
        u0, u1 = (f * 128 + 3) / TW, ((f + 1) * 128 - 3) / TW
        k2 = (k + 1) % sides
        vb, vm, vt = 0.98, 0.98 - 0.80 * (h1 - h0) / (h2 - h0), 0.02
        # Seitenflaeche (Vierer als zwei Dreiecke), aussen = CCW von aussen
        m.tri(ring0[k], ring1[k2], ring1[k], ((u0, vb), (u1, vm), (u0, vm)))
        m.tri(ring0[k], ring0[k2], ring1[k2], ((u0, vb), (u1, vb), (u1, vm)))
        m.tri(ring1[k], ring1[k2], tip, ((u0, vm), (u1, vm), ((u0 + u1) / 2, vt)))
    return m


def rock_base(m, centre, radius, height, seed):
    """unregelmaessiger Felssockel (Kegelstumpf mit Zacken)"""
    r = np.random.default_rng(seed)
    n = 9
    c = np.asarray(centre, float)
    low, high = [], []
    for k in range(n):
        a = 2 * math.pi * k / n + r.uniform(-0.15, 0.15)
        rr = radius * r.uniform(0.8, 1.15)
        low.append(m.add(c + np.array([math.cos(a) * rr, -4, math.sin(a) * rr])))
        high.append(m.add(c + np.array([math.cos(a) * rr * 0.55, height * r.uniform(0.7, 1.1), math.sin(a) * rr * 0.55])))
    top = m.add(c + np.array([0, height * 1.05, 0]))
    U0, U1 = 772 / TW, 1020 / TW
    for k in range(n):
        k2 = (k + 1) % n
        ua, ub = U0 + (U1 - U0) * k / n, U0 + (U1 - U0) * (k + 1) / n
        m.tri(low[k], high[k2], high[k], ((ua, 0.95), (ub, 0.4), (ua, 0.4)))
        m.tri(low[k], low[k2], high[k2], ((ua, 0.95), (ub, 0.95), (ub, 0.4)))
        m.tri(high[k], high[k2], top, ((ua, 0.4), (ub, 0.4), ((ua + ub) / 2, 0.1)))


def cluster(seed, count, spread, lmin, lmax, rmin, rmax, lean=0.55, wall=False):
    r = np.random.default_rng(seed)
    m = Mesh()
    for i in range(count):
        if wall:
            # Wandgruppe: Fuesse auf der Ebene z ~ 0 (Wand), Spitzen nach vorn (-z) und etwas nach oben
            bx, by = r.uniform(-spread, spread), r.uniform(4, spread * 1.4)
            base = (bx, by, r.uniform(-2, 4))
            d = (r.uniform(-0.5, 0.5), r.uniform(-0.1, 0.6), -1.0)
        else:
            ang, rad = r.uniform(0, 2 * math.pi), spread * math.sqrt(r.random())
            base = (math.cos(ang) * rad, 0, math.sin(ang) * rad)
            out = np.array([base[0], 0, base[2]]) / (spread + 1e-6)
            d = (out[0] * lean + r.uniform(-0.25, 0.25), 1.0, out[2] * lean + r.uniform(-0.25, 0.25))
        L = r.uniform(lmin, lmax) * (1.0 if i > 1 else 1.25)
        shard(m, base, d, L, r.uniform(rmin, rmax) * (L / lmax) ** 0.4, sides=6 if r.random() < 0.7 else 5, spin=r.uniform(0, 6.28))
    return m


def pillar(seed, height, radius, tilt):
    r = np.random.default_rng(seed)
    m = Mesh()
    rock_base(m, (0, 0, 0), radius * 2.0, radius * 1.1, seed + 1)
    a = r.uniform(0, 2 * math.pi)
    d = (math.cos(a) * math.tan(tilt), 1.0, math.sin(a) * math.tan(tilt))
    shard(m, (0, radius * 0.6, 0), d, height, radius, sides=6, tipFrac=0.12, spin=r.uniform(0, 6.28), bury=0.05)
    # Nebensaeule und Splitter am Fuss
    shard(m, (radius * 1.1, radius * 0.4, -radius * 0.6), (d[0] + 0.25, 1.0, d[2] - 0.2), height * 0.45, radius * 0.6, spin=r.uniform(0, 6.28))
    for i in range(7):
        ang = r.uniform(0, 2 * math.pi)
        rad = radius * r.uniform(1.4, 2.4)
        b = (math.cos(ang) * rad, 0, math.sin(ang) * rad)
        shard(m, b, (math.cos(ang) * 0.6, 1.0, math.sin(ang) * 0.6), r.uniform(10, 22), r.uniform(6, 10), spin=r.uniform(0, 6.28))   # (10.12.) dicker/kuerzer
    return m


def write_pie(m, name):
    L = ['PIE 3', 'TYPE 200', 'TEXTURE 0 %s.png 0 0' % PAGE, 'SPECULARMAP 0 %s_spec.png' % PAGE, 'LEVELS 1', 'LEVEL 1',
         'POINTS %d' % len(m.P)]
    L += ['\t%.2f %.2f %.2f' % p for p in m.P]
    L.append('NORMALS %d' % len(m.F))
    # (10.12.) Normalen nach aussen (die erzeugten Dreiecke laufen innen herum - cross zeigt nach innen, daher -n)
    L += ['\t' + ' '.join('%.4f %.4f %.4f' % tuple(-n) for _ in range(3)) for (_, _, _, _, n) in m.F]
    L.append('POLYGONS %d' % len(m.F))
    # (10.12.) Umlaufsinn umgedreht: WZ-Modelle sind aussen gegen den Uhrzeigersinn (cross(b-a, c-a) nach aussen, Volumen positiv) - die
    # Kristalle waren innen nach aussen gekehrt (man sah die Rueckseiten: "duenn", "wie gefaltetes Papier")
    L += ['\t200 3 %d %d %d ' % (a, c, b) + ' '.join('%.5f %.5f' % uv for uv in (uvs[0], uvs[2], uvs[1])) for (a, b, c, uvs, _) in m.F]
    path = os.path.join(ROOT, 'data', 'base', 'features', name)
    os.makedirs(os.path.dirname(path), exist_ok=True)
    open(path, 'w').write('\n'.join(L) + '\n')
    print(name, 'Punkte', len(m.P), 'Dreiecke', len(m.F))


if __name__ == '__main__':
    # (Nutzer 10.12. 22:26 "Kristalle sollen weniger langezogen und duenn sein, sondern eher dicker und etwas kuerzer"): Laenge ~0,62,
    # Dicke ~1,7 gegenueber der ersten Fassung
    page()
    write_pie(cluster(11, 8, 28, 14, 36, 9, 17), 'modcrystal_cluster1.pie')
    write_pie(cluster(12, 12, 42, 10, 28, 7, 15), 'modcrystal_cluster2.pie')
    write_pie(cluster(13, 6, 20, 18, 44, 11, 20, lean=0.35), 'modcrystal_cluster3.pie')
    write_pie(pillar(21, 210, 42, 0.30), 'modcrystal_pillar1.pie')
    write_pie(pillar(22, 165, 36, 0.40), 'modcrystal_pillar2.pie')
    write_pie(cluster(31, 7, 30, 11, 30, 7, 15, wall=True), 'modcrystal_wall1.pie')
    write_pie(cluster(32, 10, 44, 9, 24, 6, 13, wall=True), 'modcrystal_wall2.pie')
    # (Nutzer 10.12. 22:26 "Ausserdem fehlen immer noch einzelne Kristalle in den Waenden"): einzelne dicke Kristalle (1-2 Splitter) fuer
    # alle Felswaende des Untergrunds
    write_pie(cluster(41, 1, 4, 26, 34, 13, 16, wall=True), 'modcrystal_single1.pie')
    write_pie(cluster(42, 2, 10, 18, 30, 10, 14, wall=True), 'modcrystal_single2.pie')
