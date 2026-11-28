"""shields.py OUT - Schildsystem wie in Supreme Commander (Engine: modshield.cpp). Wunsch: "Schildsystem (SupCom-Schildblase,
Schildtuerme + Vorschlaege fuer Gebaeude)".
 - texpages/page-1351-shield.png: Wabenmuster der Kuppel (nach unten heller, wie der helle Rand einer SupCom-Kuppel), Bodensaum,
   Einschlag-Aufblitzen (Ring + Kern), Emitter-Leuchtkugel
 - effects/modshielddome.pie  Halbkugel Radius 100 (beidseitig), Wabenmuster je 60-Grad-Sektor (nahtlos), additiv
 - effects/modshieldrim.pie   heller Saum am Boden (flacher Ring)
 - effects/modshieldhit.pie   Aufblitzen am Einschlagpunkt (Scheibe, Normale +y)
 - components/weapons/modshieldemit*.pie  Emitter auf dem Turm (Leuchtkugel mit Ring / Spulen), als "Sensor-Turm" gezeichnet (dreht langsam)
 - audio/battle: modshield_hit.ogg (Einschlag), modshield_down.ogg (Zusammenbruch), modshield_up.ogg (wieder aufgebaut)
 - Bauwerke (Werte siehe unten) + Forschung (nach dem Satelliten-Uplink-/Sensor-Zweig), alle mit Strombedarf
Vorschau: shields.py --preview PNG
Laeuft NACH satellite.py und voice_install.py (Audio-Eintraege)."""
import sys, os, math, json, subprocess
import numpy as np
from PIL import Image, ImageDraw, ImageFilter

PAGE = "page-1351-shield.png"
STYLE = "supcom"     # (14:44) Kuppel wie Supreme Commander; "hex" = Wabenkuppel (in Reserve, Datei modshielddome_hex.pie liegt immer bei)
N = 512
rng = np.random.default_rng(1351)


# ---------------------------------------------------------------- Textur
def hex_pattern(w, h, period):
    """leuchtende Wabenkanten (spitze Sechsecke), nahtlos kachelbar in x bei w = k * period * sqrt(3)"""
    yy, xx = np.mgrid[0:h, 0:w].astype(np.float32)
    s = period
    # Achsen eines Sechseckgitters: Abstand zu den naechsten Kanten ueber drei Richtungen
    q = xx / (s * math.sqrt(3))
    r = yy / (s * 1.5)
    best = np.full((h, w), 1e9, np.float32)
    for oy in range(-1, 3):
        for ox in range(-1, 3):
            cyc = (np.floor(r) + oy)
            cxc = (np.floor(q) + ox) + 0.5 * (cyc % 2)
            px = cxc * s * math.sqrt(3); py = cyc * s * 1.5
            d = np.hypot(xx - px, yy - py)
            best = np.minimum(best, d)
    # Abstand zur Wabenkante ~ (Radius - Abstand zur Mitte) - einfache Naeherung ueber zweitnaechste Mitte
    second = np.full((h, w), 1e9, np.float32)
    for oy in range(-1, 3):
        for ox in range(-1, 3):
            cyc = (np.floor(r) + oy)
            cxc = (np.floor(q) + ox) + 0.5 * (cyc % 2)
            px = cxc * s * math.sqrt(3); py = cyc * s * 1.5
            d = np.hypot(xx - px, yy - py)
            second = np.where((d > best + 1e-3) & (d < second), d, second)
    edge = (second - best) / 2.0
    line = np.exp(-(edge / 1.6) ** 2)
    return np.clip(line, 0, 1)


def build_texture():
    tex = np.zeros((N, N, 4), np.float32)
    # A: Kuppel 256 x 256 (oben = Kuppelspitze, unten = Boden), Wabenperiode so, dass 256 Pixel genau 5 Waben breit sind
    W_, H_ = 256, 256
    per = W_ / (5 * math.sqrt(3))
    hx = hex_pattern(W_, H_, per)
    v = np.linspace(0, 1, H_)[:, None]                        # 0 Spitze .. 1 Boden
    grad = 0.10 + 0.55 * v ** 2.2                              # nach unten heller (Rand der Kuppel)
    shimmer = 0.5 + 0.5 * np.sin(np.linspace(0, 6 * math.pi, W_))[None, :] * np.sin(np.linspace(0, 3 * math.pi, H_))[:, None]
    fill = 0.08 + 0.05 * shimmer
    val = np.clip(fill * (0.6 + 0.8 * v) + hx * (0.35 + 0.65 * v) * 0.85, 0, 1) * (0.55 + 0.45 * grad / 0.65)
    col = np.array([0.55, 0.82, 1.0])
    tex[0:H_, 0:W_, :3] = val[..., None] * col[None, None, :]
    tex[0:H_, 0:W_, 3] = 1.0
    # A2 (Wunsch 18.11. 14:44 "den Schildeffekt in der Hinterhand behalten, aber zuerst den von SupCom nehmen"): Kuppel wie in Supreme
    # Commander - weich fliessende Energie (mehrlagiges Rauschen, in Laengsrichtung gezogene Schlieren), kaum sichtbar oben, zum Boden
    # hin heller (Lichtsaum am Rand der Blase), 256 x 192 bei (256, 64). Zwei gegenlaeufig drehende Lagen (Engine) lassen sie wabern.
    from scipy import ndimage as ndi
    W2, H2 = 256, 192
    def tile_noise(sx, sy, seed):
        g = np.random.default_rng(seed).random((H2, W2)).astype(np.float32)
        g = ndi.gaussian_filter(g, (sy, sx), mode="wrap")
        return (g - g.min()) / (g.max() - g.min() + 1e-6)
    n = 0.45 * tile_noise(10, 3, 11) + 0.30 * tile_noise(4, 1.5, 12) + 0.25 * tile_noise(1.6, 0.8, 13)
    streak = tile_noise(14, 1.2, 14)
    wisps = np.clip((n - 0.55) / 0.25, 0, 1) ** 1.5
    v2 = np.linspace(0, 1, H2)[:, None]
    lum = (0.04 + 0.10 * n + 0.24 * wisps + 0.08 * streak) * (0.35 + 0.65 * v2 ** 0.8) + 0.14 * v2 ** 6.0
    lum = np.clip(lum, 0, 1)
    tex[64:64 + H2, 256:256 + W2, :3] = lum[..., None] * np.array([0.62, 0.86, 1.0])[None, None, :]
    tex[64:64 + H2, 256:256 + W2, 3] = 1.0
    # B: Bodensaum 256 x 64: helle Mittellinie, weich auslaufend (u = rundherum, v = quer)
    y = np.linspace(-1, 1, 64)[:, None]
    band = np.exp(-(y / 0.28) ** 2) * 0.95 + np.exp(-(y / 0.75) ** 2) * 0.25
    tex[0:64, 256:512, :3] = (band * np.ones((1, 256)))[..., None] * np.array([0.6, 0.88, 1.0])[None, None, :]
    tex[0:64, 256:512, 3] = 1.0
    # C: Einschlag 128 x 128 bei (256, 256): heller Kern + Ring (+ Wabenrest beim Wabenstil)
    yy, xx = np.mgrid[0:128, 0:128].astype(np.float32)
    rr = np.hypot(xx - 63.5, yy - 63.5) / 64.0
    core = np.exp(-(rr / 0.22) ** 2)
    ring = np.exp(-((rr - 0.62) / 0.10) ** 2) * 0.75
    hx2 = hex_pattern(128, 128, 128 / (5 * math.sqrt(3))) * np.clip(1 - rr, 0, 1) * 0.6 if STYLE == "hex" else \
        np.clip(1 - rr, 0, 1) ** 2 * 0.25    # SupCom: weicher Lichthof statt Waben
    vc = np.clip(core + ring + hx2, 0, 1) * np.clip((1.0 - rr) / 0.12, 0, 1)
    tex[256:384, 256:384, :3] = vc[..., None] * np.array([0.75, 0.92, 1.0])[None, None, :]
    tex[256:384, 256:384, 3] = 1.0
    # D: Emitter-Leuchtkugel 128 x 128 (heller Kern, blaue Huelle) bei (0, 256)
    yy, xx = np.mgrid[0:128, 0:128].astype(np.float32)
    r3 = np.hypot(xx - 63.5, yy - 63.5) / 64.0
    orb = np.clip(1.15 - r3 ** 1.6, 0, 1)
    tex[256:384, 0:128, :3] = np.stack([0.55 + 0.45 * orb, 0.75 + 0.25 * orb, np.ones_like(orb)], -1) * orb[..., None]
    tex[256:384, 0:128, 3] = 1.0
    # E: Metall (dunkles Stahlblau mit Kanten) 128 x 128 bei (128, 256) fuer Ring/Spulen
    n = rng.random((128, 128)).astype(np.float32)
    from scipy import ndimage as ndi
    n = ndi.gaussian_filter(n, 1.2); n = (n - n.min()) / (n.max() - n.min())
    stripes = 0.5 + 0.5 * np.sin(np.linspace(0, 16 * math.pi, 128))[None, :]
    metal = 0.22 + 0.16 * n + 0.08 * stripes
    tex[256:384, 128:256, :3] = np.stack([metal * 0.85, metal * 0.95, metal * 1.15], -1)
    tex[256:384, 128:256, 3] = 1.0
    # F: Kupferspule 128 x 128 bei (0, 384)
    coil = 0.5 + 0.5 * np.sin(np.linspace(0, 22 * math.pi, 128))[:, None] * np.ones((1, 128))
    cu = 0.35 + 0.35 * coil + 0.1 * n
    tex[384:512, 0:128, :3] = np.stack([cu * 1.05, cu * 0.62, cu * 0.30], -1)
    tex[384:512, 0:128, 3] = 1.0
    # G: Lichtrand 128 x 128 bei (128, 384) fuer modshieldedge.pie (zur Kamera gedrehter Ring genau auf dem Umriss der Kuppel):
    #    eine echte Blase leuchtet am Rand, weil man dort flach durch die Haut schaut (Fresnel). Zeile = Abstand von der Mitte
    #    (Zeile 0 = 55 %, Zeile 127 = 106 % des Umrisses), Spalte = rundherum (nahtlos, mit fliessenden Schlieren).
    rr_ = 0.55 + np.linspace(0, 1, 128)[:, None] * 0.51
    inside = np.clip((rr_ - 0.58) / 0.42, 0, 1)
    inside = inside * inside * (3 - 2 * inside)
    prof = np.where(rr_ <= 1.0, inside ** 2.4, np.exp(-((rr_ - 1.0) / 0.022) ** 2))
    def wrap_noise(sx, sy, seed):
        g = np.random.default_rng(seed).random((128, 128)).astype(np.float32)
        g = ndi.gaussian_filter(g, (sy, sx), mode="wrap")
        return (g - g.min()) / (g.max() - g.min() + 1e-6)
    sh = 0.55 * wrap_noise(9, 4, 21) + 0.45 * wrap_noise(3, 2, 22)
    val = np.clip(prof * (0.74 + 0.38 * sh), 0, 1)
    col_e = np.array([0.66, 0.88, 1.0])[None, None, :]
    tex[384:512, 128:256, :3] = val[..., None] * col_e
    tex[384:512, 128:256, 3] = 1.0
    # G2/G3: dieselbe Kachel, links weich einblendend (384, 256) bzw. rechts ausblendend (256, 384) - fuer die Enden des Bogens am Boden
    ramp = np.linspace(0, 1, 128)[None, :]
    ramp = ramp * ramp * (3 - 2 * ramp)
    tex[256:384, 384:512, :3] = (val * ramp)[..., None] * col_e
    tex[256:384, 384:512, 3] = 1.0
    tex[384:512, 256:384, :3] = (val * ramp[:, ::-1])[..., None] * col_e
    tex[384:512, 256:384, 3] = 1.0
    return np.clip(tex * 255, 0, 255).astype(np.uint8)


# ---------------------------------------------------------------- Modelle
class Model:
    def __init__(self):
        self.pts, self.tris = [], []

    def p(self, x, y, z):
        self.pts.append((x, y, z)); return len(self.pts) - 1

    def tri(self, a, b, c, ua, ub, uc):
        self.tris.append((a, b, c, ua, ub, uc))

    def text(self, typ="202", conns=()):
        out = ["PIE 3", "TYPE %s" % typ, "TEXTURE 0 %s 0 0" % PAGE, "LEVELS 1", "LEVEL 1", "POINTS %d" % len(self.pts)]
        out += ["\t%.3f %.3f %.3f" % q for q in self.pts]
        out.append("POLYGONS %d" % len(self.tris))
        for (a, b, c, ua, ub, uc) in self.tris:
            out.append("\t200 3 %d %d %d %.6f %.6f %.6f %.6f %.6f %.6f" % (a, b, c, ua[0], ua[1], ub[0], ub[1], uc[0], uc[1]))
        if conns:
            out.append("CONNECTORS %d" % len(conns)); out += ["\t%d %d %d" % c for c in conns]
        return "\n".join(out) + "\n"


def uv(px, py):
    return (px / N, py / N)


def dome(style=None):
    """Halbkugel r=100, 48 Segmente rundherum, 14 Ringe; je 60 Grad ein Texturfeld (nahtlos); beidseitig.
    style "supcom" (Standard, Supreme-Commander-Blase) oder "hex" (Wabenmuster, in Reserve)"""
    style = style or STYLE
    m = Model()
    SEG, RING = 48, 14
    rx, ry, rw, rh = (0, 0, 255, 255) if style == "hex" else (256, 64, 255, 191)
    idx = {}
    for j in range(RING + 1):
        lat = (math.pi / 2) * (1 - j / RING)                      # j=0 Spitze, j=RING Boden
        for i in range(SEG + 1):
            lon = 2 * math.pi * i / SEG
            x = 100 * math.cos(lat) * math.cos(lon); z = 100 * math.cos(lat) * math.sin(lon); y = 100 * math.sin(lat)
            idx[(i, j)] = m.p(x, y, z)
    per = SEG // 6
    for j in range(RING):
        for i in range(SEG):
            a, b, c, d = idx[(i, j)], idx[(i + 1, j)], idx[(i + 1, j + 1)], idx[(i, j + 1)]
            u0 = rx + (i % per) / per * rw; u1 = rx + ((i % per) + 1) / per * rw
            v0 = ry + j / RING * rh; v1 = ry + (j + 1) / RING * rh
            A, Bq, C, D = uv(u0, v0), uv(u1, v0), uv(u1, v1), uv(u0, v1)
            m.tri(a, b, c, A, Bq, C); m.tri(a, c, d, A, C, D)
            m.tri(a, c, b, A, C, Bq); m.tri(a, d, c, A, D, C)          # Rueckseite (innen sichtbar)
    return m


def rim():
    m = Model()
    SEG = 64
    for i in range(SEG):
        a0 = 2 * math.pi * i / SEG; a1 = 2 * math.pi * (i + 1) / SEG
        q = []
        for (r, vv) in ((92.0, 0), (108.0, 63)):
            for a in (a0, a1):
                q.append(m.p(r * math.cos(a), 0.6, r * math.sin(a)))
        u0 = 256 + (i % 8) * 32; u1 = u0 + 32
        A, Bq, C, D = uv(u0, 0), uv(u1, 0), uv(u1, 63), uv(u0, 63)
        # q: inner a0, inner a1, outer a0, outer a1
        m.tri(q[0], q[1], q[3], A, Bq, C); m.tri(q[0], q[3], q[2], A, C, D)
        m.tri(q[0], q[3], q[1], A, C, Bq); m.tri(q[0], q[2], q[3], A, D, C)
    return m


EDGE_STEP = 3          # Grad je Variante
EDGE_VARIANTS = 31     # 0 .. -90 Grad (Bogenende unter der Waagrechten), dazu "full" = geschlossener Ring


def edge(a0deg=0.0, full=False):
    """Lichtrand: flacher Bogen in der x-y-Ebene (Normale +z), innen 55, aussen 106 (100 = Umriss der Kuppel). Die Engine dreht ihn
    zur Kamera und setzt ihn genau auf den Umriss der Kuppel. Der Umriss trifft je nach Blickwinkel bei a0 (Grad, <= 0, unterhalb
    der Waagrechten der Ringebene) auf den Boden: der Bogen reicht von a0 bis 180 - a0 und blendet an beiden Enden weich aus
    (Kacheln G2/G3), damit er nicht hart abgeschnitten am Boden endet. full = geschlossener Ring (Blick fast senkrecht von oben)."""
    m = Model()
    R0, R1 = 55.0, 106.0
    if full:
        start, span, n = 0.0, 360.0, 24
    else:
        start, span = a0deg, 180.0 - 2 * a0deg
        n = max(4, int(round(span / 10.0)))      # Kacheln von etwa 10 Grad, die erste/letzte blendet ein/aus
    per = 4                                       # Segmente je Kachel
    for t in range(n):
        if full or 0 < t < n - 1:
            ux = 128; vy = 384
        elif t == 0:
            ux = 384; vy = 256
        else:
            ux = 256; vy = 384
        for k in range(per):
            a0 = math.radians(start + span * (t * per + k) / (n * per)); a1 = math.radians(start + span * (t * per + k + 1) / (n * per))
            q = [m.p(R0 * math.cos(a0), R0 * math.sin(a0), 0), m.p(R0 * math.cos(a1), R0 * math.sin(a1), 0),
                 m.p(R1 * math.cos(a0), R1 * math.sin(a0), 0), m.p(R1 * math.cos(a1), R1 * math.sin(a1), 0)]
            u0 = ux + k / per * 127; u1 = ux + (k + 1) / per * 127
            A, Bq, C, D = uv(u0, vy), uv(u1, vy), uv(u1, vy + 127), uv(u0, vy + 127)
            m.tri(q[0], q[1], q[3], A, Bq, C); m.tri(q[0], q[3], q[2], A, C, D)
            m.tri(q[0], q[3], q[1], A, C, Bq); m.tri(q[0], q[2], q[3], A, D, C)
    return m


def write_edges(d):
    for k in range(EDGE_VARIANTS):
        open(os.path.join(d, "modshieldedge%02d.pie" % k), "w").write(edge(-EDGE_STEP * k).text())
    open(os.path.join(d, "modshieldedgefull.pie"), "w").write(edge(full=True).text())


def hitdisc():
    m = Model()
    c = m.p(0, 0, 0)
    SEG = 28
    ring = [m.p(100 * math.cos(2 * math.pi * k / SEG), 0, 100 * math.sin(2 * math.pi * k / SEG)) for k in range(SEG)]
    uc = uv(256 + 63.5, 256 + 63.5)
    for k in range(SEG):
        a, b = ring[k], ring[(k + 1) % SEG]
        ua = uv(256 + 63.5 + 63 * math.cos(2 * math.pi * k / SEG), 256 + 63.5 + 63 * math.sin(2 * math.pi * k / SEG))
        ub = uv(256 + 63.5 + 63 * math.cos(2 * math.pi * (k + 1) / SEG), 256 + 63.5 + 63 * math.sin(2 * math.pi * (k + 1) / SEG))
        m.tri(c, a, b, uc, ua, ub); m.tri(c, b, a, uc, ub, ua)
    return m


def sphere(m, cx, cy, cz, r, region, seg=12, ring=7):
    x0, y0, w = region
    idx = {}
    for j in range(ring + 1):
        lat = math.pi / 2 - math.pi * j / ring
        for i in range(seg + 1):
            lon = 2 * math.pi * i / seg
            idx[(i, j)] = m.p(cx + r * math.cos(lat) * math.cos(lon), cy + r * math.sin(lat), cz + r * math.cos(lat) * math.sin(lon))
    for j in range(ring):
        for i in range(seg):
            a, b, c, d = idx[(i, j)], idx[(i + 1, j)], idx[(i + 1, j + 1)], idx[(i, j + 1)]
            # Kugel bekommt die Mitte der Leuchtkugel-Textur (Rand dunkler -> kugelig)
            def U(ii, jj):
                lat = math.pi / 2 - math.pi * jj / ring; lon = 2 * math.pi * ii / seg
                rr = 0.5 * (1 - abs(math.sin(lat))) * 0.9
                return uv(x0 + w / 2 + rr * w * math.cos(lon), y0 + w / 2 + rr * w * math.sin(lon))
            m.tri(a, b, c, U(i, j), U(i + 1, j), U(i + 1, j + 1)); m.tri(a, c, d, U(i, j), U(i + 1, j + 1), U(i, j + 1))


def box(m, x0, x1, y0, y1, z0, z1, region):
    rx, ry, rw = region
    P = [m.p(x, y, z) for x in (x0, x1) for y in (y0, y1) for z in (z0, z1)]
    def I(ix, iy, iz): return P[ix * 4 + iy * 2 + iz]
    U = [uv(rx, ry), uv(rx + rw, ry), uv(rx + rw, ry + rw), uv(rx, ry + rw)]
    faces = [((0, 0, 0), (1, 0, 0), (1, 1, 0), (0, 1, 0)), ((1, 0, 1), (0, 0, 1), (0, 1, 1), (1, 1, 1)),
             ((0, 0, 1), (0, 0, 0), (0, 1, 0), (0, 1, 1)), ((1, 0, 0), (1, 0, 1), (1, 1, 1), (1, 1, 0)),
             ((0, 1, 0), (1, 1, 0), (1, 1, 1), (0, 1, 1)), ((0, 0, 1), (1, 0, 1), (1, 0, 0), (0, 0, 0))]
    for f in faces:
        a, b, c, d = [I(*q) for q in f]
        m.tri(a, b, c, U[0], U[1], U[2]); m.tri(a, c, d, U[0], U[2], U[3])


def ring_torus(m, cy, R, r, region, seg=24, tube=6):
    rx, ry, rw = region
    idx = {}
    for i in range(seg + 1):
        a = 2 * math.pi * i / seg
        for j in range(tube + 1):
            b = 2 * math.pi * j / tube
            x = (R + r * math.cos(b)) * math.cos(a); z = (R + r * math.cos(b)) * math.sin(a); y = cy + r * math.sin(b)
            idx[(i, j)] = m.p(x, y, z)
    for i in range(seg):
        for j in range(tube):
            a, b, c, d = idx[(i, j)], idx[(i + 1, j)], idx[(i + 1, j + 1)], idx[(i, j + 1)]
            U = lambda ii, jj: uv(rx + rw * ii / seg, ry + rw * jj / tube)
            m.tri(a, b, c, U(i, j), U(i + 1, j), U(i + 1, j + 1)); m.tri(a, c, d, U(i, j), U(i + 1, j + 1), U(i, j + 1))


ORB, METAL, COPPER = (0, 256, 128), (128, 256, 128), (0, 384, 128)


def emitter_std(scale=1.0):
    """Emitter: drei Stuetzen, ein Ring, die Leuchtkugel in der Mitte (Ursprung = Anschluss oben auf dem Turm)"""
    m = Model(); s = scale
    for k in range(3):
        a = 2 * math.pi * k / 3
        cx, cz = 7 * s * math.cos(a), 7 * s * math.sin(a)
        box(m, cx - 1.2 * s, cx + 1.2 * s, 0, 13 * s, cz - 1.2 * s, cz + 1.2 * s, METAL)
    ring_torus(m, 12 * s, 8.5 * s, 1.1 * s, METAL)
    sphere(m, 0, 11 * s, 0, 4.6 * s, ORB)
    return m


def emitter_scav(scale=1.0):
    """Scav-Emitter: Kupferspule (gestapelte Ringe) auf einem Rohr, oben die Leuchtkugel"""
    m = Model(); s = scale
    box(m, -1.3 * s, 1.3 * s, 0, 9 * s, -1.3 * s, 1.3 * s, METAL)
    for k in range(5):
        ring_torus(m, (2.5 + k * 1.6) * s, 3.2 * s, 0.75 * s, COPPER, seg=16, tube=5)
    sphere(m, 0, 13 * s, 0, 3.6 * s, ORB)
    return m


def emitter_large(scale=1.0):
    m = Model(); s = scale
    box(m, -2.0 * s, 2.0 * s, 0, 16 * s, -2.0 * s, 2.0 * s, METAL)
    ring_torus(m, 13 * s, 13 * s, 1.6 * s, METAL, seg=32)
    ring_torus(m, 17 * s, 9 * s, 1.2 * s, METAL, seg=28)
    for k in range(4):
        a = 2 * math.pi * k / 4 + math.pi / 4
        cx, cz = 11 * s * math.cos(a), 11 * s * math.sin(a)
        box(m, cx - 1.0 * s, cx + 1.0 * s, 4 * s, 15 * s, cz - 1.0 * s, cz + 1.0 * s, METAL)
    sphere(m, 0, 18 * s, 0, 6.5 * s, ORB, seg=16, ring=9)
    return m


# ---------------------------------------------------------------- Toene
SR = 22050


def write_ogg(y, path):
    y = y / (np.abs(y).max() + 1e-9) * 0.85
    r = subprocess.run(["ffmpeg", "-hide_banner", "-loglevel", "error", "-y", "-f", "f32le", "-ar", str(SR), "-ac", "1", "-i", "-",
                        "-c:a", "libvorbis", "-q:a", "4", path], input=y.astype("<f4").tobytes(), capture_output=True)
    if r.returncode != 0: raise RuntimeError(r.stderr.decode())


def sounds(d):
    from scipy.signal import butter, sosfilt
    t = lambda s: np.arange(int(s * SR)) / SR
    # Einschlag: kurzer elektrischer Schlag (Rauschknall + fallender Brumm + Knistern)
    a = t(0.42)
    zap = sosfilt(butter(2, [700, 6000], btype='band', fs=SR, output='sos'), rng.standard_normal(len(a))) * np.exp(-a / 0.05)
    hum = np.sin(2 * np.pi * np.cumsum(220 * np.exp(-a / 0.25) + 70) / SR) * np.exp(-a / 0.18) * 0.7
    crack = (rng.random(len(a)) < 0.004) * rng.standard_normal(len(a)) * np.exp(-a / 0.15) * 2.0
    write_ogg(zap * 0.9 + hum + crack, os.path.join(d, "modshield_hit.ogg"))
    # Zusammenbruch: abfallendes Heulen + Knistern + dumpfer Schlag
    b = t(1.25)
    f = 900 * np.exp(-b / 0.35) + 60
    wail = np.sin(2 * np.pi * np.cumsum(f) / SR) * np.exp(-b / 0.6)
    crk = sosfilt(butter(2, [1500, 7000], btype='band', fs=SR, output='sos'), rng.standard_normal(len(b))) * (rng.random(len(b)) < 0.02) * 1.5
    thump = np.sin(2 * np.pi * 55 * b) * np.exp(-b / 0.2)
    write_ogg(wail + crk * np.exp(-b / 0.5) + thump, os.path.join(d, "modshield_down.ogg"))
    # Aufbau: ansteigendes Summen
    c = t(0.9)
    f2 = 80 + 420 * (c / c[-1]) ** 1.5
    up = np.sin(2 * np.pi * np.cumsum(f2) / SR) * np.clip(c / 0.15, 0, 1) * np.clip((c[-1] - c) / 0.2, 0, 1)
    up += 0.4 * np.sin(2 * np.pi * np.cumsum(f2 * 2.01) / SR) * np.clip(c / 0.3, 0, 1) * np.clip((c[-1] - c) / 0.2, 0, 1)
    write_ogg(up, os.path.join(d, "modshield_up.ogg"))


# ---------------------------------------------------------------- Bauwerke
# (Kennung, Name, Turm-Modell, Emitter, Radius Welt, Punkte, Aufladung/s, Ausfall ms, Breite, Kosten, Bauzeit, Lebenspunkte)
BASE = "/tmp/claude-0/cmp/base"


def EMITTERS():
    return (("modshieldemit.pie", emitter_std(2.2)), ("modshieldemit_scav.pie", emitter_scav(2.0)), ("modshieldemit_large.pie", emitter_large(2.4)),
            # (18.11. 15:22 "Die Schildturmaufsaetze auch als Systemturm fuer Fahrzeuge"): dieselben Aufsaetze, auf Fahrzeug-Turmgroesse
            # 16:24 "nein nur eine variante. Die mittlere bitte." -> nur der mittlere Aufsatz als Fahrzeug-Systemturm
            ("modshieldemit_mob.pie", emitter_std(1.2)),)


# Fahrender Schildgenerator wie UEL0307 in Supreme Commander 1 (ShieldSize 16 statt 26, 3000 statt 9000 Punkte, keine Aufladung im Betrieb -
# nach dem Zusammenbruch 18 s aus und dann wieder voll, Kugelmitte 3/8 des Radius unter dem Boden): Radius 0,6-fach, Punkte 1/3 der Tuerme.
# (Sensor-ID, Name, Aufsatz, Halterung, Radius, Punkte, Ausfall ms, Kosten, Bauzeit, Forschung, Vorlagen [(ID, Name, Rumpf, Antrieb, Scav)])
MOBILE = [
    ("ShieldEmitterMobile", "Mobile Shield Emitter", "modshieldemit_mob.pie", "TRLSNSR1.PIE", 472, 1350, 18000, 180, 700, "R-Def-Shield01",
     [("ShieldCobraHT", "Mobile Shield Generator", "Body5REC", "HalfTrack", False)]),
]


# Verhalten wie der UEF-Schildgenerator in Supreme Commander 1 (UEB4202: 9000 Punkte, 1800 je Sekunde Aufladung - aber erst 10 s nach
# dem letzten Treffer -, nach dem Zusammenbruch 15 s aus und dann wieder voll): Aufladung = 20 % der Punkte je Sekunde.
REGEN_DELAY_MS = 10000
DEFS = [
    ("A0ShieldScav", "Scavenger Shield Tower", "modshieldtow_scav.pie", "modshieldemit_scav.pie", 4 * 128, 1500, 300, 15000, 1, 180, 300, 700),
    ("A0ShieldGen", "Shield Generator", "blguardr.pie", "modshieldemit.pie", 6 * 128, 4000, 800, 15000, 1, 400, 600, 1100),
    ("A0ShieldGenLarge", "Large Shield Generator", "miupbase.pie", "modshieldemit_large.pie", 9 * 128, 9000, 1800, 15000, 2, 900, 1200, 2200),
]
# Original-Texturen der SupCom-Kuppel (aus dem Spielordner des Nutzers, nur lokal - nie ins oeffentliche Repo):
# Shield01_Albedo/_Secondary/_Specular und ShieldSection01_Albedo/_Normals als PNG
SUPCOM_LOCAL = os.path.join(os.path.dirname(os.path.abspath(__file__)), "supcom_local")
SUPCOM_TEX = ("modshield_uef_dome.png", "modshield_uef_grain.png", "modshield_uef_noise.png", "modshield_uef_hitring.png", "modshield_uef_hitdetail.png")


def install_supcom(OUT):
    have = [f for f in SUPCOM_TEX if os.path.exists(os.path.join(SUPCOM_LOCAL, f))]
    if len(have) != len(SUPCOM_TEX):
        print("Schilde: SupCom-Texturen fehlen (%d/%d) - Spiel nimmt die Ersatz-Kuppel" % (len(have), len(SUPCOM_TEX)))
        return
    import shutil
    for f in SUPCOM_TEX:
        shutil.copyfile(os.path.join(SUPCOM_LOCAL, f), os.path.join(OUT, "texpages", f))
    print("Schilde: Kuppel wie Supreme Commander (Original-Texturen)")


def install(OUT):
    os.makedirs(os.path.join(OUT, "effects"), exist_ok=True); os.makedirs(os.path.join(OUT, "texpages"), exist_ok=True)
    os.makedirs(os.path.join(OUT, "components", "weapons"), exist_ok=True)
    Image.fromarray(build_texture(), "RGBA").save(os.path.join(OUT, "texpages", PAGE))
    install_supcom(OUT)
    open(os.path.join(OUT, "effects", "modshielddome.pie"), "w").write(dome().text())
    open(os.path.join(OUT, "effects", "modshielddome_hex.pie"), "w").write(dome("hex").text())
    open(os.path.join(OUT, "effects", "modshieldrim.pie"), "w").write(rim().text())
    write_edges(os.path.join(OUT, "effects"))
    open(os.path.join(OUT, "effects", "modshieldhit.pie"), "w").write(hitdisc().text())
    for nm, m in EMITTERS():
        open(os.path.join(OUT, "components", "weapons", nm), "w").write(m.text(typ="200"))
    # Scav-Aussichtsturm hat keinen Anschluss fuer den Emitter: Kopie mit Anschluss oben auf dem Dach
    src = open(os.path.join(BASE, "structs", "blbrlook.pie"), encoding="latin-1").read().rstrip("\n")
    os.makedirs(os.path.join(OUT, "structs"), exist_ok=True)
    open(os.path.join(OUT, "structs", "modshieldtow_scav.pie"), "w", encoding="latin-1").write(src + "\nCONNECTORS 1\n\t0 0 131\n")
    ad = os.path.join(OUT, "audio", "battle"); os.makedirs(ad, exist_ok=True)
    sounds(ad)
    # Ton-Eintraege (audio.json + audio.wrf), wie voice_install.py
    ap = os.path.join(OUT, "audio", "audio.json"); A = json.load(open(ap, encoding="utf-8"))
    A["ModShield"] = {"_name": "Shield generator", "data": [
        {"fileName": f, "loop": False, "range": 2200, "volume": 90} for f in ("modshield_hit.ogg", "modshield_down.ogg", "modshield_up.ogg")]}
    json.dump(A, open(ap, "w"), indent=1)
    wp = os.path.join(OUT, "wrf", "audio.wrf"); w = open(wp, "rb").read().decode("latin-1")
    if "modshield_hit.ogg" not in w:
        marker = 'directory\t"audio/battle"\r\n'
        assert marker in w, "audio/battle-Block fehlt (voice_install.py zuerst)"
        w = w.replace(marker, marker + "".join('file\t\tWAV\t"%s"\r\n' % f for f in ("modshield_hit.ogg", "modshield_down.ogg", "modshield_up.ogg")), 1)
        open(wp, "wb").write(w.encode("latin-1"))
    # Sensor (Emitter, dreht langsam), Bauwerke, Forschung
    SN = json.load(open(os.path.join(OUT, "stats", "sensor.json"), encoding="utf-8"))
    ST = json.load(open(os.path.join(OUT, "stats", "structure.json"), encoding="utf-8"))
    RS = json.load(open(os.path.join(OUT, "stats", "research.json"), encoding="utf-8"))
    base_sensor = dict(SN["DefaultSensor1Mk1"])
    tmpl = dict(ST["Sys-SensoTower02"]) if "Sys-SensoTower02" in ST else dict(next(v for v in ST.values() if v.get("type") == "DEFENSE"))
    ids = []
    for (sid, name, tower, emit, rad, hp, regen, rech, size, cost, pts, body) in DEFS:
        sn = dict(base_sensor); sn.update({"id": sid + "Emitter", "name": name + " Emitter", "sensorModel": emit,
                                           "location": "TURRET", "designable": 0})
        sn.pop("mountModel", None)          # (21:09-Log) leerer Name -> "Could not find:" beim Laden; ohne Eintrag gibt es keinen Sockel
        SN[sid + "Emitter"] = sn
        e = dict(tmpl)
        for k in ("weapons", "ecmID"): e.pop(k, None)
        e.update({"id": sid, "name": name, "type": "DEFENSE", "structureModel": [tower], "sensorID": sid + "Emitter", "width": size, "breadth": size,
                  "buildPower": cost, "buildPoints": pts, "hitpoints": body, "armour": 18, "thermal": 12, "strength": "HARD",
                  "requiresPower": True, "shieldRadius": rad, "shieldHP": hp, "shieldRegen": regen, "shieldRecharge": rech, "shieldRegenDelay": REGEN_DELAY_MS, "turretSpinMs": 9000})
        ST[sid] = e; ids.append(sid)
    # fahrende Schildgeneratoren: Systemturm (Sensor-Teil mit Schildwerten, Engine modshield) + fertige Vorlagen
    TP = json.load(open(os.path.join(OUT, "stats", "templates.json"), encoding="utf-8"))
    BD = json.load(open(os.path.join(OUT, "stats", "body.json"), encoding="utf-8"))
    PR = json.load(open(os.path.join(OUT, "stats", "propulsion.json"), encoding="utf-8"))
    turret_base = dict(SN["SensorTurret1Mk1"])
    mob_research = {}
    for (sid, name, model, mount, rad, hp, rech, cost, pts, res, tpls) in MOBILE:
        e = dict(turret_base)
        e.update({"id": sid, "name": name, "sensorModel": model, "location": "TURRET", "type": "STANDARD", "designable": 1, "range": rad,
                  "buildPower": cost, "buildPoints": pts, "weight": 400 + hp // 4,
                  "shieldRadius": rad, "shieldHP": hp, "shieldRegen": 0, "shieldRecharge": rech, "shieldRegenDelay": REGEN_DELAY_MS, "shieldDrop": 375})
        if mount:
            e["mountModel"] = mount
        else:
            e.pop("mountModel", None)
        SN[sid] = e
        mob_research.setdefault(res, []).append(sid)
        for (tid, tname, body, prop, scav) in tpls:
            if body in BD and prop in PR:
                TP[tid] = {"id": tid, "name": tname, "body": body, "propulsion": prop, "sensor": sid, "type": "DROID", "available": True}
            else:
                print("  WARNUNG: Vorlage %s ohne Rumpf/Antrieb (%s / %s)" % (tid, body, prop))
    json.dump(TP, open(os.path.join(OUT, "stats", "templates.json"), "w", encoding="utf-8"), indent="\t", sort_keys=True)
    json.dump(SN, open(os.path.join(OUT, "stats", "sensor.json"), "w", encoding="utf-8"), indent="\t", sort_keys=True)
    json.dump(ST, open(os.path.join(OUT, "stats", "structure.json"), "w", encoding="utf-8"), indent="\t", sort_keys=True)
    # Forschung: kleiner Scav-Schild frueh (mit den Scav-Verteidigungen), die beiden anderen ueber eine eigene Schild-Forschung
    if "R-Sys-Spade1Mk1" in RS:
        r0 = RS["R-Sys-Spade1Mk1"].setdefault("resultStructures", [])
        if "A0ShieldScav" not in r0: r0.append("A0ShieldScav")
    base_r = dict(RS.get("R-Sys-Sensor-Upgrade01") or RS.get("R-Sys-Sensor-Tower02") or next(iter(RS.values())))
    for rid, name, req, res, pts in (("R-Def-Shield01", "Shield Generator", ["R-Sys-Spade1Mk1"], ["A0ShieldGen"], 3600),
                                     ("R-Def-Shield02", "Large Shield Generator", ["R-Def-Shield01"], ["A0ShieldGenLarge"], 7200)):
        r = dict(base_r)
        for k in ("resultComponents", "results", "redComponents", "redStructures", "resultStructures", "replacedComponents",
                  "category"): r.pop(k, None)     # (21:09-Log) ohne "category": sonst verzweigt die Sensor-Kette und das Spiel verwirft sie
        r.update({"id": rid, "name": name, "requiredResearch": req, "resultStructures": res, "researchPoints": pts, "researchPower": pts // 20})
        RS[rid] = r
    for res, comps in mob_research.items():
        if res in RS:
            rc = RS[res].setdefault("resultComponents", [])
            for c in comps:
                if c not in rc:
                    rc.append(c)
    json.dump(RS, open(os.path.join(OUT, "stats", "research.json"), "w", encoding="utf-8"), indent="\t", sort_keys=True)
    print("Schilde: %s, Kuppel/Saum/Aufblitzen, 3 Emitter, 3 Toene, Forschung R-Def-Shield01/02; fahrend: %s" % (", ".join(ids), ", ".join(m[0] for m in MOBILE)))


if __name__ == "__main__":
    if len(sys.argv) > 2 and sys.argv[1] == "--assets":
        install_dir = sys.argv[2]
        os.makedirs(os.path.join(install_dir, "texpages"), exist_ok=True)
        Image.fromarray(build_texture(), "RGBA").save(os.path.join(install_dir, "texpages", PAGE))
        os.makedirs(os.path.join(install_dir, "effects"), exist_ok=True); os.makedirs(os.path.join(install_dir, "components", "weapons"), exist_ok=True)
        open(os.path.join(install_dir, "effects", "modshielddome.pie"), "w").write(dome().text())
        open(os.path.join(install_dir, "effects", "modshielddome_hex.pie"), "w").write(dome("hex").text())
        open(os.path.join(install_dir, "effects", "modshieldrim.pie"), "w").write(rim().text())
        write_edges(os.path.join(install_dir, "effects"))
        open(os.path.join(install_dir, "effects", "modshieldhit.pie"), "w").write(hitdisc().text())
        for nm, m in EMITTERS():
            open(os.path.join(install_dir, "components", "weapons", nm), "w").write(m.text(typ="200"))
        print("Assets ->", install_dir)
    else:
        install(sys.argv[1])
