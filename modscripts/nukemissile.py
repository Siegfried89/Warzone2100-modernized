"""nukemissile.py OUT - Wunsch 18.11. 00:41: "So sehen uebrigens die Atomraketen von WZ aus. Bitte eine danach modellieren." (Bild aus der
WZ-Zwischensequenz: weisse Rakete im Flug.)
Nachbau nach dem Bild (Laenge : Durchmesser etwa 10 : 1, senkrecht, Heck unten bei y = 0):
 - helle Schubduese (Glocke) am Heck, darueber ein geriffeltes graues Heckteil mit vier kleinen roten Flossen
 - weiss-grauer Rumpf mit feinen Plattenfugen, rosa Schriftzug "NASDA" (beidseitig), gelb-schwarzes Strahlenwarnzeichen,
   vier grosse rote Flossen etwas hinter der Mitte
 - dunkles Band vor dem Vorderteil, helles Vorderteil, spitze Nase mit dunkler Kappe
Ausgabe: effects/modnukemissile.pie (+ Texturseite page-1346-nuke.png mit Glanzkarte). Verwendung folgt (Atomraketen-Silo)."""
import sys, os, math
import numpy as np
from PIL import Image, ImageDraw, ImageFont

OUT = sys.argv[1]
TP = os.path.join(OUT, "texpages"); EF = os.path.join(OUT, "effects")
os.makedirs(EF, exist_ok=True)
PAGE_NO = 1346
PAGE = "page-%d-nuke.png" % PAGE_NO
S = 1024
rng = np.random.default_rng(PAGE_NO)
tex = np.zeros((S, S, 3), np.float32)
spec = np.zeros((S, S), np.float32)


def region(x0, y0, x1, y1, col, noise=0.03, shine=0.5):
    tex[y0:y1, x0:x1] = np.array(col, np.float32) * (1 - noise + noise * 2 * rng.random((y1 - y0, x1 - x0, 1)))
    spec[y0:y1, x0:x1] = shine
    return (x0 + 1.5) / S, (x1 - 1.5) / S, (y0 + 1.5) / S, (y1 - 1.5) / S


# Rumpf 1024 x 512: u = rundherum (Winkel 0..360), v = entlang der Achse (Zeile 0 = vorn bei y = BODY_Y1, Zeile 511 = hinten bei BODY_Y0)
BODY_Y0, BODY_Y1, RR = 64.0, 196.0, 12.0
PX_U = 1024 / (2 * math.pi * RR); PX_V = 512 / (BODY_Y1 - BODY_Y0)
R_BODY = region(0, 0, 1024, 512, (216, 214, 206), 0.02, 0.55)
for y in (100.0, 160.0):                                                       # Plattenfugen rundherum
    r = int((BODY_Y1 - y) * PX_V); tex[r:r + 2, :] *= 0.74
for u in range(0, 1024, 256): tex[0:512, u:u + 2] *= 0.82                     # Laengsfugen
grime = rng.random((512, 1024)) ** 8 * 26
tex[0:512] -= grime[..., None]


def put(img_rgba, ang_deg, y_mid, len_units, wid_units):
    """Bild (RGBA, liegend: links = Heck, rechts = Nase) auf den Rumpf legen, Mitte bei Winkel ang_deg und Hoehe y_mid"""
    rows, cols = max(2, int(len_units * PX_V)), max(2, int(wid_units * PX_U))
    im = img_rgba.rotate(90, expand=True).resize((cols, rows), Image.LANCZOS)          # links (Heck) -> unten
    a = np.asarray(im).astype(np.float32)
    al = a[..., 3:4] / 255.0
    r0 = int((BODY_Y1 - y_mid) * PX_V - rows / 2); c0 = int(ang_deg / 360.0 * 1024 - cols / 2)
    tex[r0:r0 + rows, c0:c0 + cols] = tex[r0:r0 + rows, c0:c0 + cols] * (1 - al) + a[..., :3] * al
    spec[r0:r0 + rows, c0:c0 + cols] = spec[r0:r0 + rows, c0:c0 + cols] * (1 - al[..., 0]) + 0.35 * al[..., 0]


f = ImageFont.truetype("/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf", 120)
txt = Image.new("RGBA", (500, 130), (0, 0, 0, 0))
ImageDraw.Draw(txt).text((8, -10), "NASDA", fill=(232, 88, 148, 255), font=f)
sticker = Image.new("RGBA", (256, 256), (0, 0, 0, 0))
d = ImageDraw.Draw(sticker)
d.rectangle((6, 6, 250, 250), fill=(238, 204, 40, 255))
for k in range(3):                                                              # Strahlenwarnzeichen
    a0 = -90 + 120 * k - 30
    d.pieslice((40, 40, 216, 216), a0, a0 + 60, fill=(26, 24, 22, 255))
d.ellipse((100, 100, 156, 156), fill=(238, 204, 40, 255)); d.ellipse((113, 113, 143, 143), fill=(26, 24, 22, 255))
for ang in (45.0, 225.0):                                                       # beide Seiten zwischen den Flossen
    put(txt, ang, 88.0, 30.0, 7.5)
    put(sticker, ang + 22.0, 150.0, 9.0, 8.0)
R_RIB = region(0, 512, 512, 640, (112, 112, 116), 0.04, 0.45)                  # Heckteil (dunkler, mechanisch)
for x in range(0, 512, 32): tex[512:640, x:x + 3] *= 0.6
R_RED = region(512, 512, 768, 640, (180, 26, 30), 0.03, 0.5)                   # rote Flossen
R_DARK = region(768, 512, 1024, 640, (46, 46, 48), 0.04, 0.6)                  # dunkles Band
R_NOZ = region(0, 640, 512, 768, (204, 198, 188), 0.04, 0.75)                  # Duese (hell)
tex[640:768, 0:512] *= np.linspace(0.80, 1.0, 128)[None, :, None].transpose(1, 0, 2) if False else np.linspace(0.80, 1.0, 128)[:, None, None]   # oben (Ansatz) dunkler, unten (Austritt) heller
R_NOZIN = region(512, 640, 768, 768, (70, 52, 40), 0.06, 0.3)                  # Duesen-Inneres
R_TIP = region(768, 640, 1024, 768, (62, 54, 48), 0.05, 0.6)                   # Nasenkappe
R_FRONT = region(0, 768, 1024, 896, (226, 225, 220), 0.02, 0.6)                # Vorderteil
Image.fromarray(np.clip(tex, 0, 255).astype(np.uint8), "RGB").save(os.path.join(TP, PAGE))
Image.fromarray(np.clip(spec * 255, 0, 255).astype(np.uint8), "L").convert("RGB").save(os.path.join(TP, "page-%d-nuke_sm.png" % PAGE_NO))


class Mesh:
    def __init__(self): self.pts, self.polys = [], []
    def P(self, p):
        self.pts.append(tuple(float(v) for v in p)); return len(self.pts) - 1
    def face(self, vs, uvs, outward=None, twosided=False):
        if outward is not None:
            a, b, c = (np.array(self.pts[i]) for i in vs[:3])
            if np.dot(np.cross(b - a, c - a), outward) < 0:   # wie die anderen Mod-Modelle (rocketsilo.py): Normale zeigt nach aussen
                vs = vs[::-1]; uvs = uvs[::-1]
        for v_, u_ in [(vs, uvs)] + ([(vs[::-1], uvs[::-1])] if twosided else []):
            for k in range(1, len(v_) - 1):
                self.polys.append(([v_[0], v_[k], v_[k + 1]], [u_[0], u_[k], u_[k + 1]], False))
    def ring(self, y0, r0, y1, r1, reg, n=20, v_from=None, v_to=None):
        """Kegelstumpf um die y-Achse; u laeuft einmal rundherum ueber die ganze Breite der Region"""
        u0, u1, v0, v1 = reg
        va = v1 if v_from is None else v_from; vb = v0 if v_to is None else v_to
        for k in range(n):
            a0, a1 = 2 * math.pi * k / n, 2 * math.pi * (k + 1) / n
            p = [self.P((r0 * math.cos(a0), y0, r0 * math.sin(a0))), self.P((r0 * math.cos(a1), y0, r0 * math.sin(a1))),
                 self.P((r1 * math.cos(a1), y1, r1 * math.sin(a1))), self.P((r1 * math.cos(a0), y1, r1 * math.sin(a0)))]
            ua, ub = u0 + (u1 - u0) * k / n, u0 + (u1 - u0) * (k + 1) / n
            am = (a0 + a1) / 2
            self.face(p, [(ua, va), (ub, va), (ub, vb), (ua, vb)], outward=np.array((math.cos(am), (r0 - r1) / max(1e-3, y1 - y0) * 0.5, math.sin(am))))
    def fin(self, ang, y0, y1, span, tip, reg, r, th=1.2):
        """flache Flosse (Trapez) am Rumpf, Richtung ang"""
        ca, sa = math.cos(ang), math.sin(ang); tx, tz = -sa, ca
        root0 = np.array((ca * r, y0, sa * r)); root1 = np.array((ca * r, y1, sa * r))
        out = np.array((ca * (r + span), 0, sa * (r + span)))
        tip0 = np.array((out[0], y1 - tip - (y1 - y0 - tip) * 0.25, out[2])); tip1 = np.array((out[0], y1 - (y1 - y0 - tip) * 0.25, out[2]))
        u0, u1, v0, v1 = reg
        uv = [(u0, v1), (u0, v0), (u1, v0), (u1, v1)]
        for s in (-1, 1):
            o = np.array((tx, 0, tz)) * th * s
            q = [self.P(root0 + o), self.P(root1 + o), self.P(tip1 + o), self.P(tip0 + o)]
            self.face(q, uv, outward=o)
        # Rand der Flosse
        e = [self.P(tip0 + np.array((tx, 0, tz)) * th), self.P(tip1 + np.array((tx, 0, tz)) * th),
             self.P(tip1 - np.array((tx, 0, tz)) * th), self.P(tip0 - np.array((tx, 0, tz)) * th)]
        self.face(e, uv, outward=np.array((ca, 0, sa)))
    def write(self, path):
        out = ["PIE 3", "TYPE 10200", "TEXTURE 0 %s 0 0" % PAGE, "SPECULARMAP 0 page-%d-nuke_sm.png" % PAGE_NO, "LEVELS 1", "LEVEL 1",
               "POINTS %d" % len(self.pts)] + ["\t%.3f %.3f %.3f" % p for p in self.pts]
        tris = []
        for vs, uvs, two in self.polys:
            fl = "2200" if two else "200"
            tris.append("\t%s 3 %d %d %d %s" % (fl, vs[0], vs[1], vs[2], " ".join("%.5f %.5f" % uv for uv in uvs)))
        out += ["POLYGONS %d" % len(tris)] + tris
        open(path, "w", encoding="latin-1", newline="\n").write("\n".join(out) + "\n")
        return len(self.pts), len(tris)


R = RR            # Rumpfradius
N = 24
def build(M):
    # Duese: glatte Glocke, am Ende fast so weit wie der Rumpf (wie im Bild)
    prof = [(28.0 * t, 8.4 + 3.1 * (1 - t) ** 1.7) for t in (0, 0.12, 0.25, 0.4, 0.55, 0.7, 0.85, 1.0)]
    prof = list(reversed([(28.0 - y, r) for y, r in prof]))          # y = 0 Austritt (weit) .. 28 Ansatz (eng)
    prof = sorted(prof)
    nu0, nu1, nv0, nv1 = R_NOZ
    for (y0, r0), (y1, r1) in zip(prof[:-1], prof[1:]):          # Verlauf ueber die ganze Duese (kein Streifen je Ring)
        M.ring(y0, r0, y1, r1, R_NOZ, N, v_from=nv1 - (nv1 - nv0) * y0 / 28.0, v_to=nv1 - (nv1 - nv0) * y1 / 28.0)
    M.ring(6.0, 10.0, 0.3, 11.2, R_NOZIN, N)                                         # Innenwand (von unten sichtbar)
    u0, u1, v0, v1 = R_NOZIN
    c = M.P((0, 7.0, 0))
    for k in range(N):                                                               # Brennkammer-Boden
        a0, a1 = 2 * math.pi * k / N, 2 * math.pi * (k + 1) / N
        M.face([c, M.P((10.0 * math.cos(a0), 6.0, 10.0 * math.sin(a0))), M.P((10.0 * math.cos(a1), 6.0, 10.0 * math.sin(a1)))],
               [((u0 + u1) / 2, (v0 + v1) / 2), (u0, v1), (u1, v1)], outward=np.array((0, -1.0, 0)))
    # Heckabschluss und dunkleres Heckteil mit Ringen
    M.ring(28.0, 8.4, 32.0, R, R_RIB, N)
    M.ring(32.0, R, 64.0, R, R_RIB, N)
    for y in (36.0, 42.0, 48.0, 54.0, 60.0):
        M.ring(y, R + 0.45, y + 1.6, R + 0.45, R_RIB, N)
    # Rumpf, dunkles Band, Vorderteil, Nase
    M.ring(BODY_Y0, R, BODY_Y1, R, R_BODY, N)
    M.ring(BODY_Y1, R + 0.35, BODY_Y1 + 5.0, R + 0.35, R_DARK, N)
    M.ring(BODY_Y1 + 5.0, R, 224.0, R, R_FRONT, N)
    nose = [(224 + 16 * t, R * math.sqrt(max(0.0, 1 - t ** 1.6))) for t in (0, 0.2, 0.38, 0.52, 0.64, 0.74)]
    for (y0, r0), (y1, r1) in zip(nose[:-1], nose[1:]):
        M.ring(y0, r0, y1, r1, R_FRONT, N)
    cap = [nose[-1], (237.0, 5.2), (238.8, 3.4), (239.7, 1.4)]
    for (y0, r0), (y1, r1) in zip(cap[:-1], cap[1:]):
        M.ring(y0, r0, y1, r1, R_TIP, N)
    u0, u1, v0, v1 = R_TIP
    c = M.P((0, 240.0, 0))
    for k in range(N):
        a0, a1 = 2 * math.pi * k / N, 2 * math.pi * (k + 1) / N
        M.face([c, M.P((1.4 * math.cos(a1), 239.7, 1.4 * math.sin(a1))), M.P((1.4 * math.cos(a0), 239.7, 1.4 * math.sin(a0)))],
               [((u0 + u1) / 2, v0), (u1, v1), (u0, v1)], outward=np.array((0, 1.0, 0)))
    # Flossen (Kreuz): vier kleine am Heckteil, vier grosse hinter der Mitte
    for k in range(4):
        a = math.pi / 2 * k
        M.fin(a, 44.0, 62.0, 8.0, 12.0, R_RED, R + 0.4)
        M.fin(a, 112.0, 138.0, 12.5, 15.0, R_RED, R)


M = Mesh(); build(M)
n = M.write(os.path.join(EF, "modnukemissile.pie"))
print("Atomrakete (WZ-Zwischensequenz): effects/modnukemissile.pie %s (Punkte, Dreiecke), Textur %s" % (n, PAGE))
