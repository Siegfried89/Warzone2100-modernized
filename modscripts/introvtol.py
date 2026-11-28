"""introvtol.py OUT - Wunsch 17.11. 21:53: "Hat WZ auch diese High-Poly-Modelle fuer die Rendervideos gemacht? Falls nicht, kannst du anhand der
Bilder das nachbauen? Diesen VTOL." (Bilder aus dem WZ-Intro: Transport-VTOL von oben und im Staub schwebend.)
Nachbau mit deutlich mehr Einzelteilen als die Spielmodelle:
 - roter Rumpf mit abgeschraegten Kanten, zwei goldene Kuehlergitter oben (mit Mittelgrat und gelber Lampe)
 - graues Gestell links/rechts mit runden "Schultern" vorn, zwei Ansaugrohre nach unten, hintere Stossstange
 - hellbraune Bauchgondel (Laderaum), Landebeine
 - zwei runde Duesentriebwerke (rot/grau geschichtet, Einlass mit Verdichterschaufeln oben, Schubduese mit blauem Strahl unten - keine Rotoren) an kraeftigen Streben
 - herabhaengender Schlauch hinten rechts
Eigene Textur page-1331-introvtol.png (+ Glanzkarte). Rumpf "IntroVTOLBody" (wie TransporterBody), Vorlage "Intro Dropship" fuer alle Spieler
(die Transportschleife nimmt jeden eigenen Transporter). Laeuft NACH supcomtrans.py."""
import sys, os, json, copy, math
import numpy as np
from PIL import Image

OUT = sys.argv[1]
BD = os.path.join(OUT, "components", "bodies"); TP = os.path.join(OUT, "texpages"); ST = os.path.join(OUT, "stats")
PAGE = "page-1331-introvtol.png"
S = 512
rng = np.random.default_rng(1331)
tex = np.zeros((S, S, 3), np.float32); spec = np.zeros((S, S), np.float32)

def fill(x0, y0, x1, y1, col, noise=0.06, sp=0):
    tex[y0:y1, x0:x1] = np.array(col, np.float32) * (1 - noise + noise * 2 * rng.random((y1 - y0, x1 - x0, 1)))
    spec[y0:y1, x0:x1] = sp
def R(x0, y0, x1, y1):
    return ((x0 + 1.5) / S, (x1 - 1.5) / S, (y0 + 1.5) / S, (y1 - 1.5) / S)
def seams(x0, y0, x1, y1, step, k=0.6):
    for yy in range(y0, y1, step): tex[yy:yy + 2, x0:x1] *= k
    for xx in range(x0, x1, step): tex[y0:y1, xx:xx + 2] *= k

# rote Lackflaechen mit Plattenfugen und Abrieb
fill(0, 0, 192, 192, (172, 38, 32), 0.07, 90); seams(0, 0, 192, 192, 48)
wear = rng.random((192, 192)) > 0.985; tex[0:192, 0:192][wear] = (110, 104, 100)
R_RED = R(0, 0, 192, 192)
# graues Metall mit Nieten
fill(192, 0, 384, 192, (128, 130, 136), 0.06, 140); seams(192, 0, 384, 192, 64, 0.7)
for yy in range(10, 192, 32):
    for xx in range(202, 384, 32): tex[yy:yy + 3, xx:xx + 3] = (200, 200, 205)
R_GREY = R(192, 0, 384, 192)
# goldenes Kuehlergitter: Lamellen mit dunklen Spalten und Glanzkante
fill(384, 0, 512, 192, (30, 22, 10), 0.05, 40)
for xx in range(388, 512, 10):
    tex[4:188, xx:xx + 6] = (214, 170, 58); tex[4:188, xx:xx + 1] = (255, 228, 140); spec[4:188, xx:xx + 6] = 230
for yy in range(4, 188, 23): tex[yy:yy + 3, 384:512] = (90, 60, 20)
R_GRILL = R(384, 0, 512, 192)
# hellbraune Bauchgondel
fill(0, 192, 192, 320, (186, 160, 116), 0.05, 60); seams(0, 192, 192, 320, 64, 0.8)
R_BELLY = R(0, 192, 192, 320)
# (22:13) "Der hat Duesenantrieb und keine Rotoren - keine Drohne": Triebwerks-Einlass mit vielen feinen Verdichterschaufeln,
# Nabenkegel in der Mitte, blau schimmernder Innenring (wie im Intro), roter Einlassring
yy, xx = np.mgrid[0:128, 0:128]; rr = np.hypot(xx - 64, yy - 64); aa = np.arctan2(yy - 64, xx - 64)
fan = np.zeros((128, 128, 3), np.float32); fan[:] = (22, 24, 30)
blades = (rr > 13) & (rr < 50) & (np.cos(28 * aa + rr / 9) > 0.15)
fan[blades] = (150, 156, 166)
fan[(rr > 44) & (rr < 50)] = (60, 150, 210)                       # blau schimmernder Ring
fan[rr < 13] = (175, 178, 186); fan[rr < 5] = (80, 82, 90)        # Nabenkegel
fan[(rr >= 50) & (rr < 60)] = (150, 40, 35); fan[rr >= 60] = (80, 82, 88)
tex[192:320, 192:320] = fan; spec[192:320, 192:320] = 120
R_FAN = R(192, 192, 320, 320)
# blauer Schubstrahl (hell in der Mitte)
glow = np.stack([150 + 100 * np.clip(1 - rr / 64, 0, 1), 200 + 55 * np.clip(1 - rr / 64, 0, 1), 255 * np.ones_like(rr)], -1)
tex[192:320, 320:448] = glow
R_GLOW = R(320, 192, 448, 320)
fill(448, 192, 512, 320, (16, 16, 20), 0.05, 0)       # dunkles Inneres (Ansaugrohre)
R_DARK = R(448, 192, 512, 320)
fill(0, 320, 128, 384, (60, 62, 66), 0.12, 60)        # Schlauch: dunkel, geriffelt
for yy in range(320, 384, 6): tex[yy:yy + 2, 0:128] *= 0.55
R_HOSE = R(0, 320, 128, 384)
fill(128, 320, 192, 384, (255, 214, 80), 0.02, 0)     # gelbe Lampe
R_LAMP = R(128, 320, 192, 384)
fill(192, 320, 512, 384, (96, 98, 104), 0.06, 100)   # dunkleres Grau (Streben, Beine)
R_STRUT = R(192, 320, 512, 384)
fill(0, 384, 64, 416, (255, 50, 45), 0.02, 0)        # leuchtend roter Streifen (Front)
R_REDLINE = R(0, 384, 64, 416)
# (Wunsch 18.11. 13:14 "Nimm dafuer passende WZ-Texturen, nicht eigens kreierte"): die Flaechen bekommen Ausschnitte der Original-WZ-
# Transporter-Textur (page-15-droid-hubs: rote/orange/graue Rumpfplatten, Turbinenrad, Warnstreifen) und der Python-Textur (page-14)
_WZ = "/tmp/claude-0/cmp/base/texpages"
_p15 = Image.open(os.path.join(_WZ, "page-15-droid-hubs.png")).convert("RGB")
_p14 = Image.open(os.path.join(_WZ, "page-14-droid-hubs.png")).convert("RGB")
def _put(img, box, x0, y0, x1, y1, tile_x=1):
    c = img.crop(box)
    if tile_x > 1:
        t = Image.new("RGB", (c.width * tile_x, c.height))
        for k in range(tile_x): t.paste(c, (k * c.width, 0))
        c = t
    tex[y0:y1, x0:x1] = np.asarray(c.resize((x1 - x0, y1 - y0), Image.LANCZOS), np.float32)
_put(_p15, (112, 84, 140, 148), 0, 0, 192, 192, tile_x=2)       # rote Rumpfplatten (Transporter, rote Teamfarben-Fassung)
_put(_p15, (0, 84, 27, 148), 192, 0, 384, 192, tile_x=2)        # graue Platten
_put(_p15, (27, 84, 55, 148), 384, 0, 512, 192)                 # orange Lamellen -> Kuehlergitter
_put(_p14, (512, 400, 575, 465), 0, 192, 192, 320)              # hellbraune Bauchgondel (Python-Platten)
_put(_p15, (193, 0, 233, 40), 192, 192, 320, 320)               # Turbinenrad des WZ-Transporters
_put(_p15, (84, 84, 112, 148), 192, 320, 512, 384, tile_x=3)    # dunkle Streben/Beine
_put(_p15, (107, 42, 171, 48), 0, 384, 64, 416)                 # Warnstreifen vorn
# (18.11. 20:23, Promo-Bild von hinten: "Unserer muss noch viel naeher an das Original"): dunkler, leicht violetter Stahl statt roter
# Flaechen, rote Zierlinien, grosse Trommel-Triebwerke mit Lamellenband und gruenem Ring, vier Schubrohre hinten oben, Kuehlrippen hinten
_put(_p15, (55, 84, 84, 148), 0, 416, 256, 512, tile_x=4)       # graue Platten -> Stahl
tex[416:512, 0:256] *= np.array((0.78, 0.76, 0.96), np.float32)  # dunkler und leicht violett wie im Promo-Bild
_put(_p15, (0, 148, 27, 178), 128, 384, 256, 416, tile_x=4)     # graue Rippenplatten -> Lamellenband der Triebwerke
_put(_p15, (196, 88, 224, 100), 64, 384, 128, 416)               # tuerkis-gruene Platte -> Ring oben am Triebwerk
_put(_p15, (114, 88, 138, 100), 256, 384, 320, 416)              # rote Platte -> Zierlinien
_put(_p15, (55, 148, 84, 178), 320, 384, 512, 416, tile_x=6)    # Lueftungsschlitze -> Kuehlrippen hinten
_put(_p15, (0, 0, 40, 64), 256, 416, 384, 512, tile_x=2)        # genieteter Tank -> Trommel der Triebwerke
_put(_p15, (84, 120, 112, 148), 384, 416, 448, 512)             # dunkel -> Bohrung der Schubrohre
tex[416:512, 384:448] *= 0.35
_put(_p15, (48, 46, 80, 80), 448, 416, 512, 512)                 # helles Metall (Gestell) -> V-Platte hinten
R_STEEL, R_RIB, R_TEAL, R_RED2 = R(0, 416, 256, 512), R(128, 384, 256, 416), R(64, 384, 128, 416), R(256, 384, 320, 416)
R_FINS, R_DRUM, R_BORE, R_METAL = R(320, 384, 512, 416), R(256, 416, 384, 512), R(384, 416, 448, 512), R(448, 416, 512, 512)
Image.fromarray(np.clip(tex, 0, 255).astype(np.uint8), "RGB").save(os.path.join(TP, PAGE))
Image.fromarray(np.clip(spec, 0, 255).astype(np.uint8), "L").save(os.path.join(TP, PAGE.replace(".png", "_sm.png")))

# ---------------------------------------------------------------- Netz
pts, tris = [], []
def P(p): pts.append(tuple(float(v) for v in p)); return len(pts) - 1
def face(vs, uvs, outward=None):
    a, b, c = (np.array(pts[i]) for i in vs[:3])
    if outward is not None and np.dot(np.cross(b - a, c - a), outward) < 0: vs = vs[::-1]; uvs = uvs[::-1]
    for t in ((0, 1, 2), (0, 2, 3)) if len(vs) == 4 else ((0, 1, 2),):
        tris.append(([vs[k] for k in t], [uvs[k] for k in t]))
def quad(cs, r, outward=None):
    u0, u1, v0, v1 = r
    face([P(c) for c in cs], [(u0, v1), (u1, v1), (u1, v0), (u0, v0)], None if outward is None else np.array(outward, float))
def prism(profile, z0, z1, r, caps=True):
    """Prisma entlang z aus einem (x, y)-Profil (gegen den Uhrzeigersinn)"""
    n = len(profile); c = np.mean(profile, 0)
    for k in range(n):
        (ax, ay), (bx, by) = profile[k], profile[(k + 1) % n]
        u0, u1, v0, v1 = r
        uu0 = u0 + (u1 - u0) * k / n; uu1 = u0 + (u1 - u0) * (k + 1) / n
        quad([(ax, ay, z0), (bx, by, z0), (bx, by, z1), (ax, ay, z1)], (uu0, uu1, v0, v1), ((ax + bx) / 2 - c[0], (ay + by) / 2 - c[1], 0))
    if caps:
        for z, nz in ((z0, -1), (z1, 1)):
            cc = P((c[0], c[1], z)); uc = ((r[0] + r[1]) / 2, (r[2] + r[3]) / 2)
            for k in range(n):
                a_ = P((profile[k][0], profile[k][1], z)); b_ = P((profile[(k + 1) % n][0], profile[(k + 1) % n][1], z))
                face([cc, a_, b_], [uc, (r[0], r[2]), (r[1], r[2])], np.array((0, 0, nz), float))
def box(x0, y0, z0, x1, y1, z1, r):
    prism([(x0, y0), (x1, y0), (x1, y1), (x0, y1)], z0, z1, r)
def cyl(c, rad, y0, y1, r, n=14, top=None, bottom=None, axis="y"):
    c = np.array(c, float)
    def pt(k, h):
        a = 2 * math.pi * k / n
        if axis == "y": return c + (rad * math.cos(a), h, rad * math.sin(a))
        return c + (h, rad * math.cos(a), rad * math.sin(a))      # entlang x
    u0, u1, v0, v1 = r
    for k in range(n):
        q = [pt(k, y0), pt(k + 1, y0), pt(k + 1, y1), pt(k, y1)]
        mid = (q[0] + q[2]) / 2; o = mid - (c + ((0, (y0 + y1) / 2, 0) if axis == "y" else ((y0 + y1) / 2, 0, 0)))
        quad(q, (u0 + (u1 - u0) * k / n, u0 + (u1 - u0) * (k + 1) / n, v0, v1), o)
    for h, rr_, sgn in ((y1, top, 1), (y0, bottom, -1)):
        if rr_ is None: continue
        cc = P(c + ((0, h, 0) if axis == "y" else (h, 0, 0)))
        uc, vc = (rr_[0] + rr_[1]) / 2, (rr_[2] + rr_[3]) / 2; ru, rv = (rr_[1] - rr_[0]) / 2, (rr_[3] - rr_[2]) / 2
        for k in range(n):
            a1, a2 = 2 * math.pi * k / n, 2 * math.pi * (k + 1) / n
            nrm = np.array((0, sgn, 0) if axis == "y" else (sgn, 0, 0), float)
            face([cc, P(pt(k, h)), P(pt(k + 1, h))], [(uc, vc), (uc + ru * math.cos(a1), vc + rv * math.sin(a1)), (uc + ru * math.cos(a2), vc + rv * math.sin(a2))], nrm)
def beam(p0, p1, w, r):
    p0, p1 = np.array(p0, float), np.array(p1, float); d = p1 - p0; d /= np.linalg.norm(d)
    up = np.array([0.0, 1.0, 0.0]) if abs(d[1]) < 0.9 else np.array([1.0, 0.0, 0.0])
    s_ = np.cross(d, up); s_ /= np.linalg.norm(s_); up = np.cross(s_, d)
    cs = [[e + s_ * a * w / 2 + up * b * w / 2 for a, b in ((-1, -1), (1, -1), (1, 1), (-1, 1))] for e in (p0, p1)]
    for k in range(4):
        q = [cs[0][k], cs[0][(k + 1) % 4], cs[1][(k + 1) % 4], cs[1][k]]
        quad(q, r, sum(q) / 4 - (p0 + p1) / 2)
def ellipsoid_half(c, rx, ry, rz, r, nlat=5, nlon=14):
    """untere Haelfte eines Ellipsoids (Bauchgondel)"""
    c = np.array(c, float); u0, u1, v0, v1 = r
    ring = lambda i: [c + (rx * math.sin(math.pi / 2 * (1 + i / nlat)) * math.cos(2 * math.pi * k / nlon), ry * math.cos(math.pi / 2 * (1 + i / nlat)),
                           rz * math.sin(math.pi / 2 * (1 + i / nlat)) * math.sin(2 * math.pi * k / nlon)) for k in range(nlon + 1)]
    for i in range(nlat):
        a_, b_ = ring(i), ring(i + 1)
        for k in range(nlon):
            q = [a_[k], a_[k + 1], b_[k + 1], b_[k]]
            uv = [(u0 + (u1 - u0) * k / nlon, v0 + (v1 - v0) * i / nlat), (u0 + (u1 - u0) * (k + 1) / nlon, v0 + (v1 - v0) * i / nlat),
                  (u0 + (u1 - u0) * (k + 1) / nlon, v0 + (v1 - v0) * (i + 1) / nlat), (u0 + (u1 - u0) * k / nlon, v0 + (v1 - v0) * (i + 1) / nlat)]
            idx = [P(p) for p in q]
            if i == nlat - 1: face([idx[0], idx[1], idx[2]], uv[:3], sum(q) / 4 - c)
            else: face(idx, uv, sum(q) / 4 - c)

def tube(p0, p1, rad, r, bore, n=14):
    """Schubrohr von p0 nach p1: Mantel, drei Ringe, Stirnring und dunkle Bohrung"""
    p0, p1 = np.asarray(p0, float), np.asarray(p1, float); d = p1 - p0; L = np.linalg.norm(d); d /= L
    up = np.array([0.0, 1.0, 0.0]) if abs(d[1]) < 0.9 else np.array([1.0, 0.0, 0.0])
    e1 = np.cross(d, up); e1 /= np.linalg.norm(e1); e2 = np.cross(e1, d)
    def ring(t, rr_):
        c = p0 + d * t
        return [c + rr_ * (math.cos(2 * math.pi * k / n) * e1 + math.sin(2 * math.pi * k / n) * e2) for k in range(n)]
    def band(t0, t1, r0, r1, rg, inward=False):
        a_, b_ = ring(t0, r0), ring(t1, r1)
        for k in range(n):
            q = [a_[k], a_[(k + 1) % n], b_[(k + 1) % n], b_[k]]
            o = (sum(q) / 4) - (p0 + d * (t0 + t1) / 2)
            quad(q, (rg[0] + (rg[1] - rg[0]) * k / n, rg[0] + (rg[1] - rg[0]) * (k + 1) / n, rg[2], rg[3]), -o if inward else o)
    band(0, L, rad, rad, r)
    for t in (L * 0.22, L * 0.55, L - 2.2):                    # Ringe
        band(t, t + 1.6, rad + 1.0, rad + 1.0, R_STRUT)
        band(t, t, rad, rad + 1.0, R_STRUT); band(t + 1.6, t + 1.6, rad + 1.0, rad, R_STRUT)
    band(L, L, rad, rad * 0.62, R_STRUT)                       # Stirnring
    band(L, L - 5.0, rad * 0.62, rad * 0.62, bore, inward=True)   # Bohrung
    c = p1 - d * 5.0; cc = P(c)
    rg = ring(L - 5.0, rad * 0.62)
    for k in range(n):
        face([cc, P(rg[k]), P(rg[(k + 1) % n])], [((bore[0] + bore[1]) / 2, (bore[2] + bore[3]) / 2), (bore[0], bore[2]), (bore[1], bore[2])], d)


# Masse (Endgroesse wie der Mod-Transporter: ~170 breit mit Turbinen, ~200 lang); vorn = -z
Y0 = 22.0                                                   # Unterkante Rumpf
# roter Rumpf: Achtkant-Profil (abgeschraegte Kanten)
prism([(-34, Y0), (34, Y0), (38, Y0 + 8), (38, 50), (32, 58), (-32, 58), (-38, 50), (-38, Y0 + 8)], -62, 68, R_STEEL)
for sx in (-1, 1):                                          # rote Zierlinien an den Oberkanten (Promo-Bild)
    box(sx * 38.2 - (1.2 if sx > 0 else 0), 48.5, -62, sx * 38.2 + (0 if sx > 0 else 1.2), 50.2, 68, R_RED2)
    box(min(sx * 38.2, sx * 38.6), Y0 + 7.5, -62, max(sx * 38.2, sx * 38.6), Y0 + 9, 68, R_RED2)
# Kuehlergitter oben (zwei Felder) + Mittelgrat mit Lampe
for x0, x1 in ((-29, -5), (5, 29)):
    quad([(x0, 58.4, -54), (x1, 58.4, -54), (x1, 58.4, 8), (x0, 58.4, 8)], R_GRILL, (0, 1, 0))
    box(x0 - 2, 58, -56, x0, 61, 10, R_GREY); box(x1, 58, -56, x1 + 2, 61, 10, R_GREY)
box(-4, 58, -60, 4, 65, 44, R_RED)
box(-2, 65, -50, 2, 67.5, -44, R_LAMP)
# hinterer Aufbau: rote Kaesten mit grauen Rippen
box(-30, 58, 14, 30, 64, 60, R_STEEL)
for z in (20, 32, 44): box(-31, 58, z, 31, 66, z + 3, R_GREY)
# graues Gestell links/rechts mit runden Schultern vorn und hinten
for sx in (-1, 1):
    x0, x1 = sx * 38, sx * 54
    box(min(x0, x1), Y0 + 4, -56, max(x0, x1), 56, 46, R_GREY)
    cyl((sx * 46, 52, -56), 13, -8, 8, R_GREY, n=12, top=R_GREY, bottom=R_GREY, axis="x")         # Schulter vorn (Rohrbogen)
    cyl((sx * 46, 52, -56), 13.5, -2, 2, R_RED, n=12, axis="x")
    # (Promo von hinten) je Seite ein schraeger Block mit zwei dicken Schubrohren nach hinten oben, beringt, dunkle Bohrung
    prism([(sx * 20, 54), (sx * 58, 54), (sx * 58, 64), (sx * 40, 74), (sx * 20, 74)][::(1 if sx > 0 else -1)], 38, 66, R_STEEL)
    box(min(sx * 20, sx * 58), 73.5, 40, max(sx * 20, sx * 58), 75, 64, R_RED2)
    for (nx, ny, rr_) in ((sx * 29, 76, 9.0), (sx * 48, 68, 9.5)):
        base_ = np.array((nx, ny - 4, 50.0)); tip = np.array((nx, ny + 12, 90.0))
        tube(base_, tip, rr_, R_GREY, R_BORE)
    # Ansaugrohre nach unten (dunkel innen)
    cyl((sx * 46, 0, -36), 9, 6, Y0 + 6, R_GREY, n=12, bottom=R_DARK)
    cyl((sx * 46, 0, -14), 9, 6, Y0 + 6, R_GREY, n=12, bottom=R_DARK)
    # Landebeine
    beam((sx * 42, Y0 + 6, -44), (sx * 47, 0, -46), 8, R_STRUT); beam((sx * 42, Y0 + 6, 52), (sx * 47, 0, 54), 8, R_STRUT)   # kurze, kraeftige Landebeine
    box(sx * 47 - 8, 0, -53, sx * 47 + 8, 2.5, -39, R_STRUT); box(sx * 47 - 8, 0, 47, sx * 47 + 8, 2.5, 61, R_STRUT)
    # (Promo von hinten) grosse Trommel-Triebwerke dicht am Rumpf an einer dicken Achse: unten schwerer Ring, rote Linie,
    # Lamellenband mit aufgesetzten Rippen, rote Linie, gruener Ring, oberer Rand mit tiefem Einlass und Verdichterrad
    tx, tz, TR = sx * 95, 8, 37.0                              # (Promo) Trommeln gross und dicht am Rumpf
    yb, yd0, yd1, yt = 12.0, 20.0, 44.0, 56.0                  # Ring unten, Trommel von/bis, Oberkante
    beam((sx * 54, 38, tz), (sx * (95 - TR + 3), 38, tz), 16, R_GREY)                  # dicke Achse
    beam((sx * 54, 26, tz + 18), (sx * (95 - TR + 5), 28, tz + 10), 8, R_STRUT)         # Strebe unten hinten
    for (y0_, r0_), (y1_, r1_) in (((yb, TR - 2), (yb - 4, TR - 9)), ((yb - 4, TR - 9), (yb - 7, TR - 15))):   # Schubduese unten
        n_ = 22
        for k in range(n_):
            a1, a2 = 2 * math.pi * k / n_, 2 * math.pi * (k + 1) / n_
            q = [(tx + r0_ * math.cos(a1), y0_, tz + r0_ * math.sin(a1)), (tx + r0_ * math.cos(a2), y0_, tz + r0_ * math.sin(a2)),
                 (tx + r1_ * math.cos(a2), y1_, tz + r1_ * math.sin(a2)), (tx + r1_ * math.cos(a1), y1_, tz + r1_ * math.sin(a1))]
            quad(q, R_STRUT, (math.cos((a1 + a2) / 2), -0.4, math.sin((a1 + a2) / 2)))
    cyl((tx, 0, tz), TR - 16, yb - 8.5, yb - 7, R_GLOW, n=22, bottom=R_GLOW)
    cyl((tx, 0, tz), TR + 1.2, yb, yd0 - 1.6, R_STRUT, n=22)                    # schwerer Ring unten
    cyl((tx, 0, tz), TR + 1.5, yd0 - 1.6, yd0, R_RED2, n=22)                    # rote Linie
    cyl((tx, 0, tz), TR, yd0, yd1, R_DRUM, n=22)                                # Trommel
    for k in range(22):                                                          # aufgesetzte Lamellen
        a = 2 * math.pi * (k + 0.5) / 22
        c_ = np.array((tx + (TR + 0.9) * math.cos(a), 0, tz + (TR + 0.9) * math.sin(a)))
        t_ = np.array((-math.sin(a), 0, math.cos(a))); n_ = np.array((math.cos(a), 0, math.sin(a)))
        cs = [c_ + t_ * 2.4 + n_ * 1.1, c_ - t_ * 2.4 + n_ * 1.1, c_ - t_ * 2.4 - n_ * 1.1, c_ + t_ * 2.4 - n_ * 1.1]
        for j in range(4):
            a_, b_ = cs[j], cs[(j + 1) % 4]
            quad([(a_[0], yd0 + 1.5, a_[2]), (b_[0], yd0 + 1.5, b_[2]), (b_[0], yd1 - 1.5, b_[2]), (a_[0], yd1 - 1.5, a_[2])], R_RIB,
                 ((a_[0] + b_[0]) / 2 - c_[0] + n_[0] * 0.5, 0, (a_[2] + b_[2]) / 2 - c_[2] + n_[2] * 0.5))
    cyl((tx, 0, tz), TR + 1.5, yd1, yd1 + 1.6, R_RED2, n=22)                    # rote Linie
    cyl((tx, 0, tz), TR + 0.7, yd1 + 1.6, yt - 5.5, R_TEAL, n=22)               # gruener Ring
    cyl((tx, 0, tz), TR + 1.8, yt - 5.5, yt, R_STRUT, n=22)                     # oberer Rand
    n_ = 22; ri = TR - 4.0
    for k in range(n_):                                                          # Einlass: Rand und Innenwand
        a1, a2 = 2 * math.pi * k / n_, 2 * math.pi * (k + 1) / n_
        q = [(tx + (TR + 1.8) * math.cos(a1), yt, tz + (TR + 1.8) * math.sin(a1)), (tx + (TR + 1.8) * math.cos(a2), yt, tz + (TR + 1.8) * math.sin(a2)),
             (tx + ri * math.cos(a2), yt, tz + ri * math.sin(a2)), (tx + ri * math.cos(a1), yt, tz + ri * math.sin(a1))]
        quad(q, R_STRUT, (0, 1, 0))
        q = [(tx + ri * math.cos(a1), yt, tz + ri * math.sin(a1)), (tx + ri * math.cos(a2), yt, tz + ri * math.sin(a2)),
             (tx + ri * math.cos(a2), yt - 9, tz + ri * math.sin(a2)), (tx + ri * math.cos(a1), yt - 9, tz + ri * math.sin(a1))]
        quad(q, R_DARK, (-math.cos((a1 + a2) / 2), 0, -math.sin((a1 + a2) / 2)))
    cyl((tx, 0, tz), ri, yt - 10, yt - 9, R_GREY, n=22, top=R_FAN)
    for k in range(10):                                                   # Bolzen am oberen Rand
        a = 2 * math.pi * k / 10
        box(tx + (TR + 1.8) * math.cos(a) - 1.9, yt, tz + (TR + 1.8) * math.sin(a) - 1.9, tx + (TR + 1.8) * math.cos(a) + 1.9, yt + 2, tz + (TR + 1.8) * math.sin(a) + 1.9, R_STRUT)
# (Promo von hinten) Kuehlrippen auf der Rueckseite zwischen den Schubrohr-Bloecken, darueber die helle V-Platte
for k in range(9):
    x = -20 + k * 5
    box(x - 1.1, 30, 68, x + 1.1, 52, 74, R_FINS)
box(-22, 29, 68, 22, 31, 74, R_GREY); box(-22, 52, 68, 22, 54, 74, R_GREY)
# helle V-Platte (Keil) oben mittig zwischen den Schubrohr-Bloecken
for sx in (-1, 1):
    quad([(0, 56, 70), (sx * 19, 66, 64), (sx * 19, 66, 50), (0, 58, 50)], R_METAL, (sx * -0.45, 1, 0.2))
    quad([(0, 56, 70), (sx * 19, 66, 64), (sx * 16, 60, 70.5), (0, 54, 74)], R_METAL, (0, 0.3, 1))
# (22:42, Bild aus dem Hangar von vorn) Antennenmast mit Querholm oben vorn, roter Streifen quer ueber die Front
box(-1.6, 65, -40, 1.6, 98, -36.8, R_STRUT)
box(-12, 90, -39.6, 12, 92.5, -37.2, R_STRUT)
for sx in (-1, 1): box(sx * 12 - 1.5, 84, -40, sx * 12 + 1.5, 94, -36.8, R_GREY)
cyl((0, 0, -38.4), 4.5, 98, 101, R_GREY, n=10, top=R_LAMP)
box(-36, 44, -62.6, 36, 46.5, -62.0, R_REDLINE)
# hellbraune Bauchgondel und Stossstange hinten
ellipsoid_half((0, Y0 + 2, 6), 30, 20, 56, R_BELLY)
box(-42, Y0 + 2, 68, 42, Y0 + 9, 76, R_GREY)
box(-8, Y0 + 2, 76, 8, Y0 + 7, 82, R_RED)
# herabhaengender Schlauch hinten rechts (Glieder)
for k in range(3):
    y = Y0 - 2 - k * 6.5; x = 30 + 1.5 * math.sin(k * 0.9); z = 62 + k * 0.8
    box(x - 2.6, y - 6, z - 2.6, x + 2.6, y, z + 2.6, R_HOSE)

# (Wunsch 19.11. 19:54 "er ist viel zu gross"): halbe Groesse (gut 1 Feld breit statt 2)
KS = 0.5
pts = [(p[0] * KS, p[1] * KS, p[2] * KS) for p in pts]
out = ["PIE 3", "TYPE 10200", "TEXTURE 0 %s 0 0" % PAGE, "SPECULARMAP 0 %s" % PAGE.replace(".png", "_sm.png"), "LEVELS 1", "LEVEL 1", "POINTS %d" % len(pts)]
out += ["\t%.3f %.3f %.3f" % p for p in pts]
out.append("POLYGONS %d" % len(tris))
for tri, uv in tris:
    out.append("\t200 3 %d %d %d %s" % (tri[0], tri[1], tri[2], " ".join("%.5f %.5f" % u for u in uv)))
out += ["CONNECTORS 1", "\t0 0 %d" % round(30 * KS)]
open(os.path.join(BD, "introvtol.pie"), "w", encoding="latin-1", newline="\n").write("\n".join(out) + "\n")
A = np.array(pts)
print("Intro-VTOL: components/bodies/introvtol.pie (%d Punkte, %d Dreiecke), Ausdehnung %s .. %s" % (len(pts), len(tris), A.min(0).round(), A.max(0).round()))

if os.path.exists(os.path.join(ST, "body.json")):
    J = lambda n: json.load(open(os.path.join(ST, n + ".json"), encoding="utf-8"))
    def W(n, d): json.dump(d, open(os.path.join(ST, n + ".json"), "w", encoding="utf-8"), indent="\t", sort_keys=True)
    B, Tp = J("body"), J("templates")
    if "TransporterBody" in B and "Transporter" in Tp:
        v = copy.deepcopy(B["TransporterBody"]); v.update({"id": "IntroVTOLBody", "model": "introvtol.pie", "name": "Intro Dropship"}); B["IntroVTOLBody"] = v
        t = copy.deepcopy(Tp["Transporter"]); t.update({"id": "IntroDropship", "name": "Intro Dropship", "body": "IntroVTOLBody", "available": True}); Tp["IntroDropship"] = t
        W("body", B); W("templates", Tp)
        M = os.path.join(OUT, "script", "modsetup.js")
        js = open(M, encoding="utf-8").read()
        add = "".join('\ttry { makeComponentAvailable("%s", P); } catch (e) {}   // Intro-VTOL (17.11.)\n' % x for x in ("IntroVTOLBody", t["propulsion"]))
        js = js.replace("function modSetupPlayer(P)\n{\n", "function modSetupPlayer(P)\n{\n" + add, 1)
        open(M, "w", encoding="utf-8").write(js)
        print("Rumpf IntroVTOLBody, Vorlage IntroDropship")
