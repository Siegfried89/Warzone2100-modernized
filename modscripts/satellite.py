"""satellite.py OUT - Wunsch 17.11. 21:34: "Die Lasersatelliten muss man selber bauen. Baue sie aus den Solarpaneelen und vielleicht Faessern
oder anderen Parts. Nimm das WZ-Intro als Anlehnung / das Hintergrund-Menuebild mit den Satelliten (backdrop3). Die Satelliten grau mit der
roten Aufschrift NASDA." Bauweg (Antwort 21:3x): Raketensilo UND Orbit-Insel; Laser feuert die Satelliten-Uplink-Zentrale (Engine modsat).
 - Rumpf: grauer, abgerundeter Kasten (Achtkant) mit weissem Schild und roter Aufschrift NASDA (vorn und hinten)
 - Solarfluegel links/rechts im Stil der Mod-Solarpaneele (mfsolar.pie: hell-/dunkelblaue Zellen, grauer Rahmen)
 - zwei LN2-Tanks = Oelfaesser (mioil.pie, aufrecht), Sensorkuppel oben mit gruenem Licht, Gitterausleger hinten mit roter Laserlinse
 - structs/modsatellite.pie: Satellit in der Montagewiege auf einer Betonplatte (Bauwerk A0LaserSatellite, 1 x 1 Feld)
 - effects/modsatellite.pie: nur der Satellit (Engine: Start und Umlaufbahn am Orbit-Himmel)
 - Bauwerk A0LaserSatellite, Waffe LasSatUplink (Lasersatellit ohne eigenes Modell) an der Uplink-Zentrale A0Sat-linkCentre,
   Forschung R-Sys-LaserSatellite (nach R-Sys-RocketSilo): Satellit + Uplink-Zentrale (auch fuer Scavs)."""
import sys, os, json, copy, math
import numpy as np
from PIL import Image, ImageDraw, ImageFont

OUT = sys.argv[1]
B = "/tmp/claude-0/cmp/base"
TEXSRC = [os.path.join(OUT, "texpages"), "/home/claude/w/tex/texpages"]
ST = os.path.join(OUT, "stats"); SD = os.path.join(OUT, "structs"); EF = os.path.join(OUT, "effects"); TP = os.path.join(OUT, "texpages")
for d in (SD, EF): os.makedirs(d, exist_ok=True)
PAGE = "page-1330-nasda.png"
W, H = 1024, 1024   # oben: gemalt (links) + Oelfass-Seite (rechts); unten: page-10 (Nexus-Silo) fuer Silo + Satelliten-Modul

def texpath(n):
    for d in TEXSRC:
        p = os.path.join(d, n)
        if os.path.exists(p): return p
    raise SystemExit("Textur fehlt: " + n)

# ---------------------------------------------------------------- Textur (links: gemalt, rechts: page-17 fuer die Oelfaesser)
rng = np.random.default_rng(1330)
tex = np.zeros((H, 512, 3), np.float32)
def fill(x0, y0, x1, y1, col, noise=0.05):
    tex[y0:y1, x0:x1] = np.array(col, np.float32) * (1 - noise + noise * 2 * rng.random((y1 - y0, x1 - x0, 1)))
def R(x0, y0, x1, y1):            # UV-Bereich (u0, u1, v0, v1), etwas eingerueckt
    return ((x0 + 1.5) / W, (x1 - 1.5) / W, (y0 + 1.5) / H, (y1 - 1.5) / H)
# Rumpfblech: hellgrau, gebuerstet, Plattenfugen und Nieten
fill(0, 0, 256, 256, (176, 178, 184), 0.04)
tex[0:256, 0:256] *= (0.96 + 0.04 * np.sin(np.arange(256) / 1.7))[None, :, None]
for k in range(0, 256, 64):
    tex[k:k + 2, 0:256] *= 0.62; tex[0:256, k:k + 2] *= 0.62
for yy in range(8, 256, 64):
    for xx in range(8, 256, 32): tex[yy:yy + 3, xx:xx + 3] = (225, 225, 228)
R_HULL = R(0, 0, 256, 256)
# Schild NASDA: weiss, rote Schrift
fill(256, 0, 512, 96, (236, 236, 232), 0.02)
img = Image.fromarray(np.clip(tex, 0, 255).astype(np.uint8), "RGB")
dr = ImageDraw.Draw(img)
try:
    font = ImageFont.truetype("/usr/share/fonts/truetype/dejavu/DejaVuSansCondensed-Bold.ttf", 66)
except OSError:
    font = ImageFont.load_default()
bb = dr.textbbox((0, 0), "NASDA", font=font)
dr.text((384 - (bb[2] - bb[0]) / 2 - bb[0], 48 - (bb[3] - bb[1]) / 2 - bb[1]), "NASDA", fill=(196, 22, 26), font=font)
tex = np.asarray(img, np.float32).copy()
R_LABEL = R(256, 0, 512, 96)
fill(256, 96, 512, 160, (70, 72, 78), 0.08)          # Gitterausleger, dunkles Metall
R_TRUSS = R(256, 96, 512, 160)
# Sensorkuppel: Silber mit Geodaeten-Gitter
fill(256, 160, 384, 288, (196, 200, 206), 0.03)
for k in range(160, 288, 16): tex[k:k + 1, 256:384] = (120, 124, 130)
for k in range(256, 384, 16): tex[160:288, k:k + 1] = (120, 124, 130)
R_DOME = R(256, 160, 384, 288)
fill(384, 160, 448, 224, (60, 255, 90), 0.05)         # gruenes Licht
R_GREEN = R(384, 160, 448, 224)
yy, xx = np.mgrid[0:64, 0:64]; rr = np.hypot(xx - 32, yy - 32) / 32
tex[160:224, 448:512] = np.stack([255 * np.clip(1.2 - rr * 0.5, 0, 1), 40 + 140 * np.clip(1 - rr * 1.5, 0, 1), 30 + 60 * np.clip(1 - rr * 2, 0, 1)], -1)
R_LENS = R(448, 160, 512, 224)
fill(384, 224, 512, 288, (200, 90, 30), 0.06)         # orangefarbene Tankbaender
R_BAND = R(384, 224, 512, 288)
# Solarzellen wie die Mod-Solarpaneele: hell-/dunkelblaue Zellen im grauen Rahmen (4 x 6 Zellen je Kachel)
fill(0, 256, 256, 512, (120, 124, 132), 0.03)
for i in range(4):
    for j in range(6):
        x0 = 8 + i * 60; y0 = 264 + j * 41
        col = (74, 136, 214) if (i + j) % 2 == 0 else (36, 76, 150)
        fill(x0, y0, x0 + 56, y0 + 37, col, 0.04)
        tex[y0:y0 + 37, x0 + 27:x0 + 29] *= 1.25; tex[y0 + 18:y0 + 19, x0:x0 + 56] *= 1.25     # feine Zellgitter-Linien
R_CELLS = R(0, 256, 256, 512)
fill(256, 288, 512, 352, (96, 98, 104), 0.04)         # Rahmen / Rueckseite der Fluegel
R_FRAME = R(256, 288, 512, 352)
conc = np.asarray(Image.open("/home/claude/w/tex/texpages/tertilesc1hw-128/tile-22.png").convert("RGB").resize((256, 160)), np.float32)
tex[352:512, 256:512] = np.clip(conc * 1.08 + 6, 0, 255)
R_PAD = R(256, 352, 512, 512)
drum = Image.open(texpath("page-17-droid-weapons.png")).convert("RGB").resize((512, 512))
silo_tex = Image.open(texpath("page-10-laboratories.png")).convert("RGB").resize((1024, 512))
page = Image.new("RGB", (W, H)); page.paste(Image.fromarray(np.clip(tex, 0, 255).astype(np.uint8), "RGB"), (0, 0)); page.paste(drum, (512, 0)); page.paste(silo_tex, (0, 512))
page.save(os.path.join(TP, PAGE))
# Glanz: Rumpf und Kuppel spiegeln (Sonne im Orbit)
spec = np.zeros((H, W), np.float32); spec[0:256, 0:256] = 150; spec[160:288, 256:384] = 200; spec[256:512, 0:256] = 120
Image.fromarray(spec.astype(np.uint8), "L").save(os.path.join(TP, PAGE.replace(".png", "_sm.png")))

# ---------------------------------------------------------------- Netz
class Mesh:
    def __init__(self): self.pts, self.tris = [], []
    def P(self, p):
        self.pts.append(tuple(float(v) for v in p)); return len(self.pts) - 1
    def face(self, vs, uvs, outward=None, two=False):
        a, b, c = (np.array(self.pts[i]) for i in vs[:3])
        if outward is not None and np.dot(np.cross(b - a, c - a), outward) < 0: vs = vs[::-1]; uvs = uvs[::-1]
        for v_, u_ in [(vs, uvs)] + ([(vs[::-1], uvs[::-1])] if two else []):
            for t in ((0, 1, 2), (0, 2, 3)) if len(v_) == 4 else ((0, 1, 2),):
                self.tris.append(([v_[k] for k in t], [u_[k] for k in t]))
    def quad(self, corners, r, outward=None, two=False):
        u0, u1, v0, v1 = r
        self.face([self.P(c) for c in corners], [(u0, v1), (u1, v1), (u1, v0), (u0, v0)], outward, two)
    def box(self, x0, y0, z0, x1, y1, z1, r, top=True):
        for cs, n in ((((x0, y0, z0), (x1, y0, z0), (x1, y1, z0), (x0, y1, z0)), (0, 0, -1)), (((x1, y0, z1), (x0, y0, z1), (x0, y1, z1), (x1, y1, z1)), (0, 0, 1)),
                      (((x0, y0, z1), (x0, y0, z0), (x0, y1, z0), (x0, y1, z1)), (-1, 0, 0)), (((x1, y0, z0), (x1, y0, z1), (x1, y1, z1), (x1, y1, z0)), (1, 0, 0)),
                      (((x0, y1, z0), (x1, y1, z0), (x1, y1, z1), (x0, y1, z1)), (0, 1, 0))) + ((((x0, y0, z1), (x1, y0, z1), (x1, y0, z0), (x0, y0, z0)), (0, -1, 0)),) * (not top and 1 or 0):
            self.quad(cs, r, np.array(n, float))
    def beam(self, p0, p1, w, r):
        p0, p1 = np.array(p0, float), np.array(p1, float); d = p1 - p0; d /= np.linalg.norm(d)
        up = np.array([0.0, 1.0, 0.0]) if abs(d[1]) < 0.9 else np.array([1.0, 0.0, 0.0])
        s_ = np.cross(d, up); s_ /= np.linalg.norm(s_); up = np.cross(s_, d)
        cs = [[e + s_ * a * w / 2 + up * b * w / 2 for a, b in ((-1, -1), (1, -1), (1, 1), (-1, 1))] for e in (p0, p1)]
        for k in range(4):
            q = [cs[0][k], cs[0][(k + 1) % 4], cs[1][(k + 1) % 4], cs[1][k]]
            self.quad(q, r, sum(q) / 4 - (p0 + p1) / 2)
    def cyl(self, c, rad, y0, y1, r, n=12, cap=None, axis="y"):
        c = np.array(c, float)
        def pt(k, y):
            a = 2 * math.pi * k / n
            if axis == "y": return c + np.array([rad * math.cos(a), y, rad * math.sin(a)])
            return c + np.array([rad * math.cos(a), rad * math.sin(a), y])
        u0, u1, v0, v1 = r
        for k in range(n):
            q = [self.P(pt(k, y0)), self.P(pt(k + 1, y0)), self.P(pt(k + 1, y1)), self.P(pt(k, y1))]
            uu0 = u0 + (u1 - u0) * k / n; uu1 = u0 + (u1 - u0) * (k + 1) / n
            mid = (np.array(self.pts[q[0]]) + np.array(self.pts[q[2]])) / 2
            out = mid - (c + (np.array([0, (y0 + y1) / 2, 0]) if axis == "y" else np.array([0, 0, (y0 + y1) / 2])))
            self.face(q, [(uu0, v1), (uu1, v1), (uu1, v0), (uu0, v0)], out)
        if cap is not None:
            yc = y1
            cc = self.P(c + (np.array([0, yc, 0]) if axis == "y" else np.array([0, 0, yc])))
            cu, cv = (cap[0] + cap[1]) / 2, (cap[2] + cap[3]) / 2
            for k in range(n):
                a_, b_ = self.P(pt(k, yc)), self.P(pt(k + 1, yc))
                nrm = np.array([0, 1.0, 0]) if axis == "y" else np.array([0, 0, 1.0])
                self.face([cc, a_, b_], [(cu, cv), (cap[0], cap[2]), (cap[1], cap[2])], nrm * np.sign(yc if yc != 0 else 1))
    def sphere(self, c, rad, r, nlat=6, nlon=10):
        c = np.array(c, float); u0, u1, v0, v1 = r
        ring = lambda i: [c + rad * np.array([math.sin(math.pi * i / nlat) * math.cos(2 * math.pi * k / nlon), math.cos(math.pi * i / nlat),
                                              math.sin(math.pi * i / nlat) * math.sin(2 * math.pi * k / nlon)]) for k in range(nlon + 1)]
        for i in range(nlat):
            a_, b_ = ring(i), ring(i + 1)
            for k in range(nlon):
                q = [a_[k], a_[k + 1], b_[k + 1], b_[k]]
                uu0 = u0 + (u1 - u0) * k / nlon; uu1 = u0 + (u1 - u0) * (k + 1) / nlon
                vv0 = v0 + (v1 - v0) * i / nlat; vv1 = v0 + (v1 - v0) * (i + 1) / nlat
                idx = [self.P(p) for p in q]; uv = [(uu0, vv0), (uu1, vv0), (uu1, vv1), (uu0, vv1)]
                if i == 0: self.face([idx[0], idx[2], idx[3]], [uv[0], uv[2], uv[3]], sum(q) / 4 - c)
                elif i == nlat - 1: self.face([idx[0], idx[1], idx[2]], [uv[0], uv[1], uv[2]], sum(q) / 4 - c)
                else: self.face(idx, uv, sum(q) / 4 - c)
    def add_pie(self, path, scale, offset, uvmap):
        L = open(path, encoding="latin-1").read().split("\n"); pts, mode = [], 0
        polys = []
        for l in L:
            t = l.split()
            if not t: continue
            if t[0] == "POINTS": mode = 1; continue
            if t[0] == "POLYGONS": mode = 2; continue
            if t[0] in ("CONNECTORS", "LEVEL", "NORMALS"): mode = 0
            if mode == 1 and len(t) == 3: pts.append(np.array([float(x) for x in t]))
            elif mode == 2:
                fl = int(t[0], 16); n = int(t[1]); idx = [int(x) for x in t[2:2 + n]]; rest = t[2 + n:]
                if fl & 0x4000: rest = rest[4:]
                polys.append((idx, [(float(rest[2 * k]), float(rest[2 * k + 1])) for k in range(n)]))
        for idx, uv in polys:
            ii = [self.P(pts[i] * scale + np.array(offset)) for i in idx]
            for a in range(1, len(ii) - 1):
                self.tris.append(([ii[0], ii[a], ii[a + 1]], [uvmap(*uv[0]), uvmap(*uv[a]), uvmap(*uv[a + 1])]))
    def add_pie_px(self, path, uvmap):
        L = open(path, encoding="latin-1").read().split("\n"); pts, mode, polys = [], 0, []
        for l in L:
            t = l.split()
            if not t: continue
            if t[0] == "POINTS": mode = 1; continue
            if t[0] == "POLYGONS": mode = 2; continue
            if t[0] in ("CONNECTORS", "LEVEL", "NORMALS"): mode = 0
            if mode == 1 and len(t) == 3: pts.append(np.array([float(x) for x in t]))
            elif mode == 2:
                fl = int(t[0], 16); n = int(t[1]); idx = [int(x) for x in t[2:2 + n]]; rest = t[2 + n:]
                if fl & 0x4000: rest = rest[4:]
                polys.append((idx, [(float(rest[2 * k]), float(rest[2 * k + 1])) for k in range(n)]))
        for idx, uv in polys:
            ii = [self.P(pts[i]) for i in idx]
            for a in range(1, len(ii) - 1):
                self.tris.append(([ii[0], ii[a], ii[a + 1]], [uvmap(*uv[0]), uvmap(*uv[a]), uvmap(*uv[a + 1])]))
    def write(self, path, conn=None):
        out = ["PIE 3", "TYPE 10200", "TEXTURE 0 %s 0 0" % PAGE, "SPECULARMAP 0 %s" % PAGE.replace(".png", "_sm.png"), "LEVELS 1", "LEVEL 1", "POINTS %d" % len(self.pts)]
        out += ["\t%.3f %.3f %.3f" % p for p in self.pts]
        out.append("POLYGONS %d" % len(self.tris))
        for tri, uv in self.tris:
            out.append("\t200 3 %d %d %d %s" % (tri[0], tri[1], tri[2], " ".join("%.5f %.5f" % (u, v) for u, v in uv)))
        if conn: out += ["CONNECTORS %d" % len(conn)] + ["\t%d %d %d" % c for c in conn]
        open(path, "w", encoding="latin-1", newline="\n").write("\n".join(out) + "\n")

def satellite(m, o):
    """NASDA-Satellit, Rumpfmitte bei o (Hoehe 68: y -34..34)"""
    o = np.array(o, float)
    HX, HZ, CH, Y0, Y1 = 18.0, 15.0, 5.0, -34.0, 34.0
    ring = [(-HX + CH, -HZ), (HX - CH, -HZ), (HX, -HZ + CH), (HX, HZ - CH), (HX - CH, HZ), (-HX + CH, HZ), (-HX, HZ - CH), (-HX, -HZ + CH)]
    for k in range(8):                                                       # Achtkant-Rumpf (abgerundeter Kasten)
        (ax, az), (bx, bz) = ring[k], ring[(k + 1) % 8]
        q = [o + (ax, Y0, az), o + (bx, Y0, bz), o + (bx, Y1, bz), o + (ax, Y1, az)]
        u0, u1, v0, v1 = R_HULL
        m.quad(q, (u0 + (u1 - u0) * k / 8, u0 + (u1 - u0) * (k + 1) / 8, v0, v1), np.array(((ax + bx) / 2, 0, (az + bz) / 2)))
    for y, n in ((Y1, 1), (Y0, -1)):                                         # Deckel
        c = m.P(o + (0, y, 0))
        for k in range(8):
            (ax, az), (bx, bz) = ring[k], ring[(k + 1) % 8]
            uc = (R_HULL[0] + R_HULL[1]) / 2
            m.face([c, m.P(o + (ax, y, az)), m.P(o + (bx, y, bz))], [(uc, 0.25), (R_HULL[0], R_HULL[2]), (R_HULL[1], R_HULL[2])], np.array((0, n, 0.0)))
    for zf, n in ((-HZ - 0.4, -1), (HZ + 0.4, 1)):                           # Schild NASDA vorn und hinten
        xs = (-13, 13) if n < 0 else (13, -13)
        m.quad([o + (xs[0], -26, zf), o + (xs[1], -26, zf), o + (xs[1], -11, zf), o + (xs[0], -11, zf)], R_LABEL, np.array((0, 0, n * 1.0)))
    # LN2-Tanks = Oelfaesser (mioil.pie, aufrecht, halbe Groesse) mit orangefarbenem Band
    for x in (-8.5, 8.5):
        m.add_pie(os.path.join(B, "features/mioil.pie"), 0.5, o + (x, -4, -21), lambda u, v: (0.5 + u * 0.5, v * 0.5))
        m.cyl(o + (x, 0, -21), 7.3, -1.5, 1.5, R_BAND, n=10)
    # Sensorkuppel oben mit gruenem Licht
    m.cyl(o + (0, 0, 0), 4, Y1, Y1 + 5, R_TRUSS, n=8)
    m.sphere(o + (0, Y1 + 12, 0), 8, R_DOME)
    m.quad([o + (-4, Y1 + 8, -8.2), o + (4, Y1 + 8, -8.2), o + (4, Y1 + 14, -7.6), o + (-4, Y1 + 14, -7.6)], R_GREEN, np.array((0, 0, -1.0)))
    # Solarfluegel links/rechts (Zellen vorn und hinten, Rahmen aussen)
    for sx in (-1, 1):
        m.beam(o + (sx * HX, 0, 0), o + (sx * 25, 0, 0), 3, R_TRUSS)
        x0, x1 = sx * 25, sx * 66
        for z, n in ((-1.0, -1), (1.0, 1)):
            m.quad([o + (x0, -30, z), o + (x1, -30, z), o + (x1, 30, z), o + (x0, 30, z)], R_CELLS, np.array((0, 0, n * 1.0)))
        ox, oy, oz = o
        m.box(ox + min(x0, x1), oy - 31.5, oz - 1.2, ox + max(x0, x1), oy - 30, oz + 1.2, R_FRAME, top=False)
        m.box(ox + min(x0, x1), oy + 30, oz - 1.2, ox + max(x0, x1), oy + 31.5, oz + 1.2, R_FRAME, top=False)
        m.box(ox + min(x1, x1 - sx * 1.6), oy - 31.5, oz - 1.2, ox + max(x1, x1 - sx * 1.6), oy + 31.5, oz + 1.2, R_FRAME, top=False)
    # Gitterausleger hinten (schraeg nach oben) mit roter Laserlinse
    a0, a1 = o + (0, 4, HZ), o + (0, 32, 62)
    d = a1 - a0; L = np.linalg.norm(d); d /= L
    s_ = np.array([1.0, 0, 0]); up = np.cross(s_, d)
    cor = [s_ * sx * 4 + up * sy * 4 for sx, sy in ((-1, -1), (1, -1), (1, 1), (-1, 1))]
    for c in cor: m.beam(a0 + c, a1 + c, 1.4, R_TRUSS)
    nseg = 5
    for i in range(nseg):
        p0 = a0 + d * L * i / nseg; p1 = a0 + d * L * (i + 1) / nseg
        for k in range(4): m.beam(p0 + cor[k], p1 + cor[(k + 1) % 4], 0.9, R_TRUSS)
    m.cyl(a1 + (0, -6, 0), 6, 0, 8, R_TRUSS, n=10)
    m.cyl(a1 + (0, -6, 0), 4.5, 0, -1.2, R_LENS, n=10, cap=R_LENS)
    # (21:55, Bild "feuernder Lasersatellit von vorn") Laser-Emitterring unten: Scheibe mit 10 Linsen im Kreis + Mittellinse, zur Erde gerichtet
    m.cyl(o + (0, 0, 0), 24, Y0 - 4, Y0, R_TRUSS, n=16)
    m.cyl(o + (0, 0, 0), 24, Y0, Y0 - 4, R_HULL, n=16, cap=R_HULL)
    for k in range(10):
        a = 2 * math.pi * k / 10
        m.cyl(o + (16 * math.cos(a), 0, 16 * math.sin(a)), 3.6, Y0 - 4, Y0 - 5.2, R_LENS, n=8, cap=R_LENS)
    m.cyl(o + (0, 0, 0), 6, Y0 - 4, Y0 - 5.5, R_LENS, n=10, cap=R_LENS)
    # (22:42) rote Positionslichter (blinken in der Engine: modsat BLINK_PTS)
    for lx, ly, lz in ((-17, 30, -15.5), (17, 30, -15.5), (-17, 30, 15.5), (17, 30, 15.5), (-66, 31.5, 0), (66, 31.5, 0), (0, 26, 62)):
        m.box(o[0] + lx - 1.4, o[1] + ly - 1.4, o[2] + lz - 1.4, o[0] + lx + 1.4, o[1] + ly + 1.4, o[2] + lz + 1.4, R_LENS, top=False)

# Bauwerk: Satellit in der Montagewiege auf der Betonplatte
SY = 4 + 12 + 34
st = Mesh()
st.box(-60, 0, -60, 60, 4, 60, R_PAD)
for sx in (-1, 1):
    for sz in (-1, 1):
        st.beam((sx * 44, 4, sz * 36), (sx * 15, SY - 34, sz * 11), 3, R_TRUSS)
st.cyl((0, 0, 0), 16, SY - 36, SY - 33, R_TRUSS, n=10)
satellite(st, (0, SY, 0))
st.write(os.path.join(SD, "modsatellite.pie"))
# (Wunsch 18.11. 02:58) "Diese 3D-Betonplatte, auf der der Satellit steht, fuer spaetere Verwendung speichern" -> eigenes Modell
# structs/modconcreteplate.pie (120 x 120, 4 hoch, Textur R_PAD), wird mitgeliefert, aber noch nirgends benutzt (siehe PLAN-offen.md)
_plate = Mesh()
_plate.box(-60, 0, -60, 60, 4, 60, R_PAD)
_plate.write(os.path.join(SD, "modconcreteplate.pie"))
ef = Mesh()
satellite(ef, (0, 0, 0))
ef.write(os.path.join(EF, "modsatellite.pie"))
print("NASDA-Lasersatellit: structs/modsatellite.pie (%d Punkte, %d Dreiecke), effects/modsatellite.pie" % (len(st.pts), len(st.tris)))

# (Wunsch 22:13) "als Modul an die Rakete anhaengen": Satelliten-Modul auf dem Raketensilo - Gittermast an der Ecke des Silo-Deckels,
# oben der NASDA-Satellit (60 %). structs/modsatmodule.pie = nur das Modul (waehrend des Baus), modrocketsilo_sat.pie = Silo + Modul.
def sat_module(m):
    mx, mz = 36.0, 36.0
    for sx in (-1, 1):
        for sz in (-1, 1):
            m.beam((mx + sx * 7, 15, mz + sz * 7), (mx + sx * 4, 58, mz + sz * 4), 2.4, R_TRUSS)
    for y in (28, 44): m.box(mx - 7, y, mz - 7, mx + 7, y + 2, mz + 7, R_TRUSS)
    m.box(mx - 9, 58, mz - 9, mx + 9, 61, mz + 9, R_FRAME)
    sm = Mesh(); satellite(sm, (0, 0, 0))
    base = len(m.pts)
    for q in sm.pts: m.pts.append((q[0] * 0.6 + mx, q[1] * 0.6 + 61 + 34 * 0.6 + 4, q[2] * 0.6 + mz))
    for tri, uv in sm.tris: m.tris.append(([i + base for i in tri], uv))
def silo_pad(m):
    """Nexus-Silo (blmssilo.pie, PIE 2: UV in 256er-Pixeln) auf die untere Haelfte dieser Seite umgerechnet"""
    m.add_pie_px(os.path.join(B, "structs/blmssilo.pie"), lambda u, v: (u / 256.0, 0.5 + v / 256.0 * 0.5))
mo = Mesh(); sat_module(mo); mo.write(os.path.join(SD, "modsatmodule.pie"))
# (22:42) gruener Laserstrahl: senkrechter, offener Einheitszylinder (Radius 1, Hoehe 1); die Engine skaliert und zeichnet ihn additiv
lb = Mesh()
NB = 14
for kk in range(NB):
    a1, a2 = 2 * math.pi * kk / NB, 2 * math.pi * (kk + 1) / NB
    q = [(math.cos(a1), 0, math.sin(a1)), (math.cos(a2), 0, math.sin(a2)), (math.cos(a2), 1, math.sin(a2)), (math.cos(a1), 1, math.sin(a1))]
    lb.quad(q, R_GREEN, np.array((math.cos((a1 + a2) / 2), 0, math.sin((a1 + a2) / 2))), two=True)
lb.write(os.path.join(EF, "modlaserbeam.pie"))
ms = Mesh(); silo_pad(ms); sat_module(ms); ms.write(os.path.join(SD, "modrocketsilo_sat.pie"))
print("Satelliten-Modul: structs/modsatmodule.pie, structs/modrocketsilo_sat.pie (%d Punkte)" % len(ms.pts))

# ---------------------------------------------------------------- Daten: Bauwerk, Waffe der Uplink-Zentrale, Forschung, Kampagne
J = lambda n: json.load(open(os.path.join(ST, n + ".json"), encoding="utf-8"))
def Wj(n, d): json.dump(d, open(os.path.join(ST, n + ".json"), "w", encoding="utf-8"), indent="\t", sort_keys=True)
S, Wp, Rr = J("structure"), J("weapons"), J("research")
s = copy.deepcopy(S["A0PowerPole"])
s.update({"id": "A0LaserSatellite", "name": "Laser Satellite (NASDA)", "type": "GENERIC", "structureModel": ["modsatellite.pie"], "width": 1, "breadth": 1,
          "height": 2, "hitpoints": 900, "buildPoints": 2200, "buildPower": 600, "armour": 8, "thermal": 8, "strength": "MEDIUM"})
for k in ("requiresPower", "incomeProvide", "storageProvide"): s.pop(k, None)
S["A0LaserSatellite"] = s
mod = copy.deepcopy(s)
mod.update({"id": "A0SatelliteModule", "name": "Satellite Module (NASDA)", "structureModel": ["modsatmodule.pie"], "buildPoints": 2000, "buildPower": 600})
S["A0SatelliteModule"] = mod
if "A0RocketSilo" in S:
    S["A0RocketSilo"]["structureModel"] = ["modrocketsilo.pie", "modsatmodule.pie", "modrocketsilo_sat.pie"]   # Silo / nur Modul / Silo mit Modul
# (22:13) "Satellitenschaden/Radius allgemein verringern. Er ist zu hoch."
for wid in ("LasSat",):
    if wid in Wp:
        Wp[wid].update({"damage": 1500, "radius": 80, "radiusDamage": 900, "periodicalDamage": 120, "periodicalDamageRadius": 96})
w = copy.deepcopy(Wp["LasSat"])
w.update({"id": "LasSatUplink", "name": "Laser Satellite (Uplink)"})
w.pop("model", None); w.pop("mountModel", None)
Wp["LasSatUplink"] = w
up = S["A0Sat-linkCentre"]
# (Wunsch 18.11. 12:39 "Satellitenkontrollzentrum ist viel zu gross") - Original-Uplink (2 x 2, 226 breit, Schuessel 178 hoch) auf halbe
# Groesse und 1 x 1 Feld; Schuessel (Sensor-Modell) ebenso
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import wz_scale as _WS
for _src, _dst in (("miupbase.pie", "modsatlink.pie"), ("miupdish.pie", "modsatdish.pie")):
    _t = open(os.path.join(B, "structs", _src), encoding="latin-1", newline="").read()
    open(os.path.join(SD, _dst), "w", encoding="latin-1", newline="").write(_WS.scale_pie(_t, 0.5))
up["structureModel"] = ["modsatlink.pie"]
up["width"] = 1; up["breadth"] = 1
_SN0 = json.load(open(os.path.join(ST, "sensor.json"), encoding="utf-8"))
if up.get("sensorID") in _SN0:
    _SN0[up["sensorID"]]["sensorModel"] = "modsatdish.pie"
    json.dump(_SN0, open(os.path.join(ST, "sensor.json"), "w", encoding="utf-8"), indent="\t", sort_keys=True)
up["weapons"] = ["LasSatUplink"]              # Laserschuss ueber die Uplink-Zentrale (Engine modsat: nur mit Satelliten in der Umlaufbahn)
# (18.11. Log "Too many turret types for structure 'A0Sat-linkCentre'") Waffe + Sensor als Turm: der Uplink-Sensor zaehlt nicht als Turm
_SN = J("sensor") if os.path.exists(os.path.join(ST, "sensor.json")) else None
if _SN is not None and isinstance(_SN.get(up.get("sensorID", "")), dict):
    _SN[up["sensorID"]]["location"] = "DEFAULT"
    json.dump(_SN, open(os.path.join(ST, "sensor.json"), "w", encoding="utf-8"), indent="\t", sort_keys=True)
pre = [x for x in ("R-Sys-RocketSilo", "R-Sys-Engineering01") if x in Rr][:1]
Rr["R-Sys-LaserSatellite"] = {"iconID": "IMAGE_RES_SYSTEMTECH", "id": "R-Sys-LaserSatellite", "name": "Laser Satellite (NASDA)", "requiredResearch": pre,
                              "researchPoints": 5000, "researchPower": 450, "resultStructures": ["A0SatelliteModule", "A0LaserSatellite", "A0Sat-linkCentre"],
                              "statID": "A0LaserSatellite"}
Wj("structure", S); Wj("weapons", Wp); Wj("research", Rr)
M = os.path.join(OUT, "script", "modsetup.js")
js = open(M, encoding="utf-8").read()
js = js.replace("function modSetupPlayer(P)\n{\n", "function modSetupPlayer(P)\n{\n\ttry { enableResearch(\"R-Sys-LaserSatellite\", P); } catch (e) {}   // NASDA-Lasersatellit + Uplink-Zentrale (17.11.)\n", 1)
open(M, "w", encoding="utf-8").write(js)
print("Bauwerk A0LaserSatellite, Waffe LasSatUplink an A0Sat-linkCentre, Forschung R-Sys-LaserSatellite nach %s" % pre)
