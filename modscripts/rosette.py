"""rosette.py OUT - Wunsch 17.11. 14:14: "ALLE neuen Befehlsbuttons in unserem Mod sollen im WZ Stil sein. Auch die Sensorbuttons links
unten ueber der Rosette. Am besten eine neue Rosette im WZ Stil ... rechts ueber der Map ... Und bitte so schoen wie die originale WZ."
(Wunsch 27.11.) "unsere Kommandorosette auf der rechten Seite noch etwas mehr in den farbig schoenen WZ Stil bringen (wie links). Das
schoene gruen, gelb, braun, blau usw ... Und die Symbole auch eher so. Aber immer noch gut und einfach erkennbar was es sein soll."
-> Sechsecke wie die WZ-Rosette: eine kraeftige, fast flache Farbe je Knopf (grau, dunkelblau, WZ-blau, gruen, dunkelrot mit Raster wie die
   WZ-Weltkarte ...), grosses schlichtes Sinnbild mit hellem Saum oben links und dunklem unten rechts (wie Hammer und Stern), gedrueckt
   heller mit dem hellen Rand von image_build_down.png.
Bilder fuer die Mod-Rosette (Engine modrosette.cpp): images/modrosette.img + images/modrosette/*.png
  - 7 Sechseck-Knoepfe 76x60, je normal/gedrueckt
  - Unterleisten-Knoepfe 44x32 (nur noch Rueckfall - die Engine zeichnet seit 27.11. die WZ-Pixel-Fassungen "wz_o_*" aus wzhd.py)
Reihenfolge der Bilder = Aufzaehlung in modrosette.cpp (IMG_*).   rosette.py OUT"""
import sys, os, math
import numpy as np
from PIL import Image, ImageDraw, ImageFilter
from scipy import ndimage as ndi

OUT = sys.argv[1]
SRC = "/tmp/claude-0/cmp/base/images/intfac"
D = os.path.join(OUT, "images", "modrosette")
os.makedirs(D, exist_ok=True)
SS = 4   # Uebersampling fuer weiche Kanten

# ---------------------------------------------------------------- Sechsecke im Farbstil der WZ-Rosette (27.11.)
ref = Image.open(os.path.join(SRC, "image_build_up.png")).convert("RGBA")
refd = Image.open(os.path.join(SRC, "image_build_down.png")).convert("RGBA")
RW, RH = ref.size
ra = np.array(ref).astype(np.float64)
rd = np.array(refd).astype(np.float64)
hexmask = ra[..., 3] > 8
inner = ndi.binary_erosion(hexmask, iterations=4)
border = hexmask & ~inner
hexmask_d = rd[..., 3] > 8
inner_d = ndi.binary_erosion(hexmask_d, iterations=5)
border_d = hexmask_d & ~inner_d


def bevel_layer(mask_im, fill, light=1.28, dark=0.62, outline=None):
    """mask_im: L-Bild (gross); flache Farbe mit hellem Saum oben links und dunklem unten rechts (wie Hammer/Stern der WZ-Rosette)"""
    m = np.asarray(mask_im).astype(np.float64) / 255.0
    off = 2 * SS
    sh_dr = np.zeros_like(m); sh_dr[off:, off:] = m[:-off, :-off]     # nach rechts unten verschoben
    sh_ul = np.zeros_like(m); sh_ul[:-off, :-off] = m[off:, off:]     # nach links oben verschoben
    lit = np.clip(m - sh_dr, 0, 1)       # Kante oben links
    shd = np.clip(m - sh_ul, 0, 1)       # Kante unten rechts
    f = np.array(fill, np.float64)
    rgb = np.zeros(m.shape + (3,)) + f
    rgb = rgb * (1 - lit[..., None]) + np.minimum(255, f * light + 20) * lit[..., None]
    rgb = rgb * (1 - shd[..., None]) + (f * dark) * shd[..., None]
    out = np.dstack([rgb, m * 255])
    im = Image.fromarray(np.clip(out, 0, 255).astype(np.uint8), "RGBA")
    if outline is not None:
        e = Image.fromarray((ndi.binary_dilation(m > 0.5, iterations=SS) & ~(m > 0.5)).astype(np.uint8) * 255, "L")
        ol = Image.new("RGBA", im.size, outline + (255,))
        base = Image.new("RGBA", im.size, (0, 0, 0, 0))
        base.paste(ol, (0, 0), e)
        base.alpha_composite(im)
        im = base
    return im


def hex_button(bg, layers, pressed=False, pattern=None, glow_layers=None):
    big = Image.new("RGBA", (RW * SS, RH * SS), tuple(int(c) for c in bg) + (255,))
    if pattern is not None:
        pattern(ImageDraw.Draw(big), RW * SS, RH * SS, SS)
    for L in layers:
        big.alpha_composite(L)
    img = np.array(big.resize((RW, RH), Image.LANCZOS)).astype(np.float64)
    # leichtes Licht von oben (die WZ-Knoepfe sind fast flach)
    t = np.linspace(1.06, 0.92, RH)[:, None, None]
    img[..., :3] *= t
    if pressed:
        img[..., :3] = np.minimum(255, img[..., :3] * 1.22 + 22)
        img[border_d] = rd[border_d]
        img[~hexmask_d] = 0
    else:
        img[border] = ra[border]
        img[~hexmask] = 0
    img[..., 3] = np.where(hexmask_d if pressed else hexmask, 255, 0)
    return Image.fromarray(np.clip(img, 0, 255).astype(np.uint8), "RGBA")


def L():
    im = Image.new("L", (RW * SS, RH * SS), 0)
    return im, ImageDraw.Draw(im)


W, H = RW * SS, RH * SS


def gl_gear(col=(232, 232, 228)):
    im, d = L()
    cx, cy, R = W / 2, H / 2, H * 0.30
    pts = []
    for k in range(32):
        a = 2 * math.pi * k / 32
        rr = R * (1.0 if (k // 2) % 4 in (0, 1) else 0.80)
        pts.append((cx + rr * math.cos(a), cy + rr * math.sin(a)))
    pts = []
    n = 10
    for k in range(n):
        a0 = 2 * math.pi * k / n
        for (da, rr) in ((-0.17, 0.80), (-0.12, 1.0), (0.12, 1.0), (0.17, 0.80)):
            pts.append((cx + R * rr * math.cos(a0 + da), cy + R * rr * math.sin(a0 + da)))
    d.polygon(pts, fill=255)
    d.ellipse([cx - R * 0.80, cy - R * 0.80, cx + R * 0.80, cy + R * 0.80], fill=255)
    d.ellipse([cx - R * 0.34, cy - R * 0.34, cx + R * 0.34, cy + R * 0.34], fill=0)
    return [bevel_layer(im, col)]


def gl_star():
    # Generalsstern (Wunsch 23.11.: golden, leuchtend an den Raendern) - groesser, facettiert
    cx, cy, R = W / 2, H * 0.52, H * 0.40
    big = Image.new("RGBA", (W, H), (0, 0, 0, 0))
    d = ImageDraw.Draw(big)

    def star(scale):
        pts = []
        for k in range(10):
            a = -math.pi / 2 + k * math.pi / 5
            rr = R * scale * (1.0 if k % 2 == 0 else 0.42)
            pts.append((cx + rr * math.cos(a), cy + rr * math.sin(a)))
        return pts
    for k in range(7, 0, -1):
        d.polygon(star(1.0 + 0.05 * k), fill=(255, 226, 120, int(22 + 11 * (7 - k))))
    outer = star(1.0)
    d.polygon(outer, fill=(232, 168, 40, 255))
    for k in range(5):
        tip = outer[2 * k]; left = outer[(2 * k - 1) % 10]; right = outer[2 * k + 1]
        d.polygon([(cx, cy), left, tip], fill=(255, 226, 112, 255))
        d.polygon([(cx, cy), tip, right], fill=(206, 134, 22, 255))
    d.line(outer + [outer[0]], fill=(255, 244, 190, 255), width=SS)
    return [big]


def tank_outline(d, x, y, s, col=255, wdt=None):
    """Panzer als Strichzeichnung (wie das blaue WZ-Fertigungssymbol): Kette, Wanne, Turm, Rohr"""
    w = wdt or max(1, int(1.6 * SS))
    k = s
    d.rounded_rectangle([x - 9 * k, y + 1 * k, x + 9 * k, y + 5 * k], radius=2 * k, outline=col, width=w)    # Kette
    for i in range(4):
        cx = x - 6.0 * k + i * 4.0 * k
        d.ellipse([cx - 1.3 * k, y + 1.7 * k, cx + 1.3 * k, y + 4.3 * k], outline=col, width=max(1, w - SS // 2))
    d.polygon([(x - 8 * k, y + 1 * k), (x - 6 * k, y - 2 * k), (x + 7 * k, y - 2 * k), (x + 8.5 * k, y + 1 * k)], outline=col, fill=None)
    d.line([(x - 8 * k, y + 1 * k), (x - 6 * k, y - 2 * k), (x + 7 * k, y - 2 * k), (x + 8.5 * k, y + 1 * k)], fill=col, width=w)
    d.rounded_rectangle([x - 4 * k, y - 5 * k, x + 3 * k, y - 2 * k], radius=k, outline=col, width=w)        # Turm
    d.line([(x + 3 * k, y - 3.8 * k), (x + 10 * k, y - 3.8 * k)], fill=col, width=w)                         # Rohr


def gl_formation():
    im, d = L()
    k = SS * 1.32
    tank_outline(d, W * 0.50, H * 0.31, k)
    tank_outline(d, W * 0.29, H * 0.68, k)
    tank_outline(d, W * 0.71, H * 0.68, k)
    col = Image.new("RGBA", (W, H), (236, 244, 255, 255))
    out = Image.new("RGBA", (W, H), (0, 0, 0, 0))
    out.paste(col, (0, 0), im)
    return [out]


def gl_rings():
    # Reichweitenringe: hellgruene Ringe wie die Bahnen des WZ-Atoms, Mitte ein Punkt
    big = Image.new("RGBA", (W, H), (0, 0, 0, 0))
    d = ImageDraw.Draw(big)
    cx, cy = W / 2, H / 2
    for rf, a in ((0.42, 255), (0.30, 255), (0.18, 255)):
        R = H * rf
        for g in range(3, 0, -1):
            d.ellipse([cx - R * 1.25, cy - R * 0.85, cx + R * 1.25, cy + R * 0.85], outline=(140, 255, 150, 40 * g), width=SS * (1 + 2 * g))
        d.ellipse([cx - R * 1.25, cy - R * 0.85, cx + R * 1.25, cy + R * 0.85], outline=(150, 250, 150, a), width=int(1.6 * SS))
    d.ellipse([cx - 3.4 * SS, cy - 3.4 * SS, cx + 3.4 * SS, cy + 3.4 * SS], fill=(60, 220, 90, 255), outline=(200, 255, 200, 255), width=SS)
    return [big]


def gl_fire():
    im, d = L()
    cx, cy, R = W / 2, H / 2, H * 0.27
    d.ellipse([cx - R, cy - R, cx + R, cy + R], outline=255, width=3 * SS)
    for ax, ay in ((1, 0), (-1, 0), (0, 1), (0, -1)):
        d.line([(cx + ax * R * 0.35, cy + ay * R * 0.35), (cx + ax * R * 1.45, cy + ay * R * 1.45)], fill=255, width=3 * SS)
    return [bevel_layer(im, (250, 214, 90))]


def gl_helmet():
    im, d = L()
    cx, cy, R = W / 2, H * 0.50, H * 0.26
    d.pieslice([cx - R, cy - R, cx + R, cy + R], 180, 360, fill=255)
    d.rectangle([cx - R * 1.3, cy - SS, cx + R * 1.3, cy + 3 * SS], fill=255)
    for k in range(4):
        x = cx - R * 1.3 + k * R * 0.66
        d.rounded_rectangle([x, cy + 6 * SS, x + R * 0.60, cy + 12 * SS], 2 * SS, fill=255)
    return [bevel_layer(im, (226, 206, 130))]


def gl_layers():
    # Ebenen: drei gelbe Platten uebereinander (Farben wie die WZ-Weltkarte: gelb auf dunkelrot)
    out = []
    cx = W / 2
    for yf in (0.70, 0.50, 0.30):
        im, d = L()
        cy = H * yf; R = W * 0.25
        d.polygon([(cx - R, cy), (cx, cy - R * 0.34), (cx + R, cy), (cx, cy + R * 0.34)], fill=255)
        out.append(bevel_layer(im, (250, 222, 92), outline=(70, 0, 0)))
    return out


def pat_grid(d, w, h, s):
    for x in range(0, w, 7 * s):
        d.line([(x, 0), (x, h)], fill=(150, 30, 20, 255), width=s)
    for y in range(0, h, 7 * s):
        d.line([(0, y), (w, y)], fill=(150, 30, 20, 255), width=s)


def pat_noise(seed, amp):
    def f(d, w, h, s):
        rng = np.random.RandomState(seed)
        for _ in range(500):
            x = rng.randint(0, w); y = rng.randint(0, h)
            c = int(rng.randint(-amp, amp))
            d.rectangle([x, y, x + 2 * s, y + 2 * s], fill=(104 + c, 104 + c, 108 + c, 255))
    return f


ROSETTE = [   # (Name, Flaeche, Sinnbild, Muster)
    ("center", (104, 104, 108), gl_gear, pat_noise(3, 22)),
    ("plan", (36, 42, 96), gl_star, None),
    ("formation", (0, 84, 168), gl_formation, None),
    ("fire", (160, 52, 8), gl_fire, None),
    ("rings", (0, 96, 30), gl_rings, None),
    ("infantry", (96, 90, 28), gl_helmet, None),
    ("layers", (112, 8, 0), gl_layers, pat_grid),
]


# ---------------------------------------------------------------- Befehlsknopf (wie WZ image_ord_*)
BW, BH = 44, 32


def cmd_button(glyph, pressed=False):
    s = SS
    im = Image.new("RGBA", (BW * s, BH * s), (0, 0, 0, 0))
    d = ImageDraw.Draw(im)
    rad = 6 * s
    d.rounded_rectangle([0, 0, BW * s - 1, BH * s - 1], rad, fill=(140, 148, 200, 255))
    d.rounded_rectangle([2 * s, 2 * s, BW * s - 1 - 2 * s, BH * s - 1 - 2 * s], rad - 2 * s, fill=(30, 36, 86, 255) if not pressed else (62, 74, 150, 255))
    # leichter Glanz oben
    d.rounded_rectangle([3 * s, 3 * s, BW * s - 1 - 3 * s, BH * s // 2], rad - 3 * s, fill=(46, 54, 116, 255) if not pressed else (84, 98, 176, 255))
    glyph(d, BW * s, BH * s, s)
    return im.resize((BW, BH), Image.LANCZOS)


# ---------------------------------------------------------------- Sinnbilder
W_ = (255, 255, 255, 255)   # weiss (alte Befehlsbilder)
CY_ = (150, 230, 255, 255)


def g_gear(d, w, h, s):
    cx, cy = w / 2, h / 2; R = min(w, h) * 0.30
    pts = []
    for k in range(24):
        a = 2 * math.pi * k / 24
        rr = R * (1.0 if (k // 2) % 2 == 0 else 0.78)
        pts.append((cx + rr * math.cos(a), cy + rr * math.sin(a)))
    d.polygon(pts, fill=(255, 176, 60, 255))
    d.ellipse([cx - R * 0.42, cy - R * 0.42, cx + R * 0.42, cy + R * 0.42], fill=(70, 40, 20, 255))
    d.ellipse([cx - R * 0.2, cy - R * 0.2, cx + R * 0.2, cy + R * 0.2], fill=(255, 210, 120, 255))


def g_plan(d, w, h, s):
    # (Wunsch 23.11. 18:00 "Ein goldener Generalsstern, leuchtend an den Raendern"): der Schlachtplan liegt hinter diesem Knopf -
    # fuenfzackiger goldener Stern mit hellen und dunklen Facetten (wie ein Rangabzeichen) und warmem Lichtkranz
    cx, cy = w / 2, h * 0.51
    R = min(w, h) * 0.34

    def star(scale):
        pts = []
        for k in range(10):
            a = -math.pi / 2 + k * math.pi / 5
            rr = R * scale * (1.0 if k % 2 == 0 else 0.42)
            pts.append((cx + rr * math.cos(a), cy + rr * math.sin(a)))
        return pts
    for k in range(7, 0, -1):   # Lichtkranz: nach aussen immer schwaecher
        d.polygon(star(1.0 + 0.055 * k), fill=(255, 226, 120, int(26 + 12 * (7 - k))))
    outer = star(1.0)
    d.polygon(outer, fill=(232, 168, 40, 255))
    # Facetten: jede Zacke links hell, rechts dunkler
    for k in range(5):
        tip = outer[2 * k]
        left = outer[(2 * k - 1) % 10]
        right = outer[2 * k + 1]
        d.polygon([(cx, cy), left, tip], fill=(255, 224, 110, 255))
        d.polygon([(cx, cy), tip, right], fill=(214, 140, 24, 255))
    d.line(outer + [outer[0]], fill=(255, 244, 190, 255), width=max(1, s))


g_plan.glow = True


def dots(d, pts, w, h, s, r=2.6, col=W_, lead=None):
    for i, (px, py) in enumerate(pts):
        rr = r * s * (1.35 if (lead is not None and i == lead) else 1.0)
        c = (255, 200, 80, 255) if (lead is not None and i == lead) else col
        d.ellipse([w / 2 + px * w - rr, h / 2 + py * h - rr, w / 2 + px * w + rr, h / 2 + py * h + rr], fill=c)


def g_formation(d, w, h, s):
    dots(d, [(0, -0.22), (-0.12, -0.05), (0.12, -0.05), (-0.24, 0.12), (0.24, 0.12)], w, h, s, r=3.2, lead=0)


def g_fire(d, w, h, s):
    cx, cy = w / 2, h / 2; R = min(w, h) * 0.26
    d.ellipse([cx - R, cy - R, cx + R, cy + R], outline=(255, 235, 220, 255), width=2 * s)
    for (ax, ay) in ((1, 0), (-1, 0), (0, 1), (0, -1)):
        d.line([(cx + ax * R * 0.45, cy + ay * R * 0.45), (cx + ax * R * 1.35, cy + ay * R * 1.35)], fill=(255, 235, 220, 255), width=2 * s)
    d.ellipse([cx - 2.2 * s, cy - 2.2 * s, cx + 2.2 * s, cy + 2.2 * s], fill=(255, 70, 50, 255))


def g_rings(d, w, h, s):
    cx, cy = w / 2, h / 2
    for k, (rf, col) in enumerate(((0.30, (90, 170, 255, 255)), (0.21, (255, 90, 70, 255)), (0.12, (255, 200, 80, 255)))):
        R = min(w, h) * rf
        d.ellipse([cx - R, cy - R * 0.8, cx + R, cy + R * 0.8], outline=col, width=2 * s)
    d.ellipse([cx - 2 * s, cy - 2 * s, cx + 2 * s, cy + 2 * s], fill=W_)


def g_helmet(d, w, h, s):
    cx, cy = w / 2, h * 0.52
    R = min(w, h) * 0.26
    d.pieslice([cx - R, cy - R, cx + R, cy + R], 180, 360, fill=(170, 176, 110, 255))
    d.rectangle([cx - R * 1.25, cy - 1 * s, cx + R * 1.25, cy + 2.5 * s], fill=(130, 136, 80, 255))
    # Sandsaecke darunter
    for k in range(4):
        x = cx - R * 1.2 + k * R * 0.62
        d.rounded_rectangle([x, cy + 5 * s, x + R * 0.56, cy + 10 * s], 2 * s, fill=(196, 168, 110, 255))


def g_layers(d, w, h, s):
    cx = w / 2
    for k, (yf, col) in enumerate(((0.30, (190, 160, 255, 255)), (0.48, (130, 220, 140, 255)), (0.66, (200, 150, 90, 255)))):
        cy = h * yf; R = w * 0.20
        d.polygon([(cx - R, cy), (cx, cy - R * 0.32), (cx + R, cy), (cx, cy + R * 0.32)], fill=col, outline=(30, 20, 50, 255))


# Befehls-Sinnbilder (weiss auf dunkelblau)
def c_dots(pts, lead=0):
    return lambda d, w, h, s: dots(d, pts, w, h, s, r=2.4, lead=lead)


c_ring = c_dots([(0.30 * math.cos(a) * 0.62, 0.30 * math.sin(a)) for a in [2 * math.pi * k / 7 for k in range(7)]] + [(0, 0)], lead=7)
c_line = c_dots([(-0.30, 0), (-0.15, 0), (0, 0), (0.15, 0), (0.30, 0)], lead=2)
c_wedge = c_dots([(0, -0.26), (-0.11, -0.06), (0.11, -0.06), (-0.22, 0.14), (0.22, 0.14)], lead=0)
c_column = c_dots([(0, -0.32), (0, -0.16), (0, 0), (0, 0.16), (0, 0.32)], lead=0)
c_arty = c_dots([(0.16, 0.18), (0.06, 0.28), (0.26, 0.08), (-0.14, -0.14), (-0.24, -0.04), (-0.04, -0.24)], lead=0)


def c_cover(d, w, h, s):
    g_helmet(d, w, h, s)


def c_spread(d, w, h, s):
    cx, cy = w / 2, h / 2
    for a in range(0, 360, 60):
        r = math.radians(a)
        x1, y1 = cx + math.cos(r) * w * 0.10, cy + math.sin(r) * h * 0.14
        x2, y2 = cx + math.cos(r) * w * 0.30, cy + math.sin(r) * h * 0.40
        d.line([(x1, y1), (x2, y2)], fill=W_, width=2 * s)
        L = 4 * s
        d.polygon([(x2, y2), (x2 - L * math.cos(r - 0.6), y2 - L * math.sin(r - 0.6)), (x2 - L * math.cos(r + 0.6), y2 - L * math.sin(r + 0.6))], fill=W_)
    d.ellipse([cx - 2 * s, cy - 2 * s, cx + 2 * s, cy + 2 * s], fill=(255, 200, 80, 255))


def c_salvage(d, w, h, s):
    # Kranhaken ueber einem Wrack
    cx = w / 2
    d.line([(cx, h * 0.12), (cx, h * 0.45)], fill=W_, width=2 * s)
    d.arc([cx - 6 * s, h * 0.40, cx + 6 * s, h * 0.40 + 12 * s], 0, 200, fill=(255, 200, 80, 255), width=2 * s)
    d.rounded_rectangle([w * 0.24, h * 0.70, w * 0.76, h * 0.86], 2 * s, fill=(160, 160, 170, 255))


def c_recover(d, w, h, s):
    # Schraubenschluessel
    cx, cy = w / 2, h / 2
    d.line([(cx - w * 0.18, cy + h * 0.24), (cx + w * 0.12, cy - h * 0.14)], fill=W_, width=4 * s)
    d.ellipse([cx + w * 0.06, cy - h * 0.34, cx + w * 0.26, cy - h * 0.04], outline=W_, width=3 * s)


def c_spade(d, w, h, s):
    cx, cy = w / 2, h / 2
    d.line([(cx, h * 0.12), (cx, h * 0.56)], fill=(200, 160, 100, 255), width=3 * s)
    d.polygon([(cx - 7 * s, h * 0.56), (cx + 7 * s, h * 0.56), (cx + 5 * s, h * 0.84), (cx, h * 0.92), (cx - 5 * s, h * 0.84)], fill=(200, 205, 215, 255))
    d.line([(cx - 5 * s, h * 0.14), (cx + 5 * s, h * 0.14)], fill=(200, 160, 100, 255), width=3 * s)


def c_arty_mode(d, w, h, s):
    # steil erhobenes Rohr auf Fahrwerk
    d.rounded_rectangle([w * 0.22, h * 0.62, w * 0.78, h * 0.82], 3 * s, fill=(170, 176, 190, 255))
    d.line([(w * 0.46, h * 0.62), (w * 0.70, h * 0.16)], fill=W_, width=4 * s)
    d.ellipse([w * 0.40, h * 0.52, w * 0.54, h * 0.68], fill=(220, 220, 230, 255))


def c_layer(k):
    def f(d, w, h, s):
        cols = ((190, 160, 255, 255), (130, 220, 140, 255), (200, 150, 90, 255))
        cx = w / 2
        for i, yf in enumerate((0.28, 0.50, 0.72)):
            cy = h * yf; R = w * 0.26
            col = cols[i] if i == k else (90, 96, 130, 255)
            d.polygon([(cx - R, cy), (cx, cy - R * 0.30), (cx + R, cy), (cx, cy + R * 0.30)], fill=col)
    return f


def c_leave(d, w, h, s):
    # Helm mit Pfeil nach hinten oben (raus aus der Stellung)
    cx, cy = w * 0.40, h * 0.60
    R = min(w, h) * 0.20
    d.pieslice([cx - R, cy - R, cx + R, cy + R], 180, 360, fill=(170, 176, 110, 255))
    d.rectangle([cx - R * 1.25, cy - 1 * s, cx + R * 1.25, cy + 2 * s], fill=(130, 136, 80, 255))
    x0, y0, x1, y1 = w * 0.56, h * 0.62, w * 0.80, h * 0.20
    d.line([(x0, y0), (x1, y1)], fill=W_, width=2 * s)
    a = math.atan2(y1 - y0, x1 - x0); L = 5 * s
    d.polygon([(x1, y1), (x1 - L * math.cos(a - 0.55), y1 - L * math.sin(a - 0.55)), (x1 - L * math.cos(a + 0.55), y1 - L * math.sin(a + 0.55))], fill=W_)


def c_auto(d, w, h, s):
    # (17.11. 15:46) "Fully autonomous": Zielkreis mit Pfeil im Kreislauf (die Einheit sucht sich selbst ihr Ziel)
    cx, cy = w / 2, h / 2
    R = min(w, h) * 0.30
    d.arc([cx - R, cy - R, cx + R, cy + R], 200, 520, fill=W_, width=2 * s)
    a = math.radians(520 - 360)
    ex, ey = cx + R * math.cos(a), cy + R * math.sin(a)
    L = 5 * s
    d.polygon([(ex + L * 0.9, ey - L * 0.1), (ex - L * 0.4, ey - L * 0.9), (ex - L * 0.3, ey + L * 0.8)], fill=W_)
    r2 = R * 0.38
    d.ellipse([cx - r2, cy - r2, cx + r2, cy + r2], outline=CY_, width=2 * s)
    d.ellipse([cx - 1.6 * s, cy - 1.6 * s, cx + 1.6 * s, cy + 1.6 * s], fill=CY_)


def c_mines(d, w, h, s):
    # (17.11. 20:06) Minen raeumen: Walze mit Ketten ueber einer Mine
    cx = w / 2
    d.rounded_rectangle([w * 0.18, h * 0.16, w * 0.82, h * 0.32], 3 * s, fill=(150, 156, 166, 255))
    d.ellipse([w * 0.12, h * 0.12, w * 0.24, h * 0.36], fill=(240, 190, 30, 255))
    d.ellipse([w * 0.76, h * 0.12, w * 0.88, h * 0.36], fill=(240, 190, 30, 255))
    for k in range(5):
        x = w * (0.26 + 0.12 * k)
        d.line([(x, h * 0.32), (x + (3 if k % 2 else -3) * s, h * 0.54)], fill=(200, 200, 205, 255), width=max(1, int(1.5 * s)))
    R = w * 0.20
    d.pieslice([cx - R, h * 0.60, cx + R, h * 0.60 + 2 * R * 0.8], 180, 360, fill=(240, 200, 40, 255))
    d.rectangle([cx - R * 1.1, h * 0.60 + R * 0.78, cx + R * 1.1, h * 0.60 + R * 0.92], fill=(90, 80, 40, 255))


def c_unload(d, w, h, s):
    # (17.11. 21:01) Absitzen: Halbkettenwagen von der Seite, drei Maennchen springen nach hinten heraus
    d.rectangle([w * 0.16, h * 0.42, w * 0.62, h * 0.62], fill=(200, 160, 40, 255))
    d.rectangle([w * 0.10, h * 0.48, w * 0.20, h * 0.62], fill=(200, 160, 40, 255))
    d.ellipse([w * 0.10, h * 0.58, w * 0.22, h * 0.70], fill=(30, 30, 30, 255))
    d.rounded_rectangle([w * 0.30, h * 0.60, w * 0.64, h * 0.70], 3 * s, fill=(60, 60, 60, 255))
    for k in range(3):
        x = w * (0.70 + 0.09 * k); y = h * (0.40 + 0.08 * k)
        d.ellipse([x - 3 * s, y - 9 * s, x + 3 * s, y - 3 * s], fill=W_)
        d.line([(x, y - 3 * s), (x, y + 5 * s)], fill=W_, width=2 * s)
        d.line([(x, y + 5 * s), (x - 3 * s, y + 10 * s)], fill=W_, width=2 * s)
        d.line([(x, y + 5 * s), (x + 3 * s, y + 10 * s)], fill=W_, width=2 * s)


CMDS = [
    ("f_ring", c_ring), ("f_line", c_line), ("f_wedge", c_wedge), ("f_column", c_column), ("f_arty", c_arty),
    ("i_cover", c_cover), ("i_spread", c_spread), ("i_salvage", c_salvage), ("i_recover", c_recover), ("i_spade", c_spade), ("i_arty", c_arty_mode),
    ("l_orbit", c_layer(0)), ("l_surface", c_layer(1)), ("l_under", c_layer(2)),
    ("i_leave", c_leave),
    ("i_auto", c_auto),
    ("i_mines", c_mines),
    ("i_unload", c_unload),
]

names = []
for (n, bg, gl, pat) in ROSETTE:
    layers = gl()
    for pressed in (False, True):
        fn = "mr_%s_%s.png" % (n, "down" if pressed else "up")
        hex_button(bg, layers, pressed, pat).save(os.path.join(D, fn), optimize=True)
        names.append(fn)
for (n, gl) in CMDS:
    for pressed in (False, True):
        fn = "mr_%s_%s.png" % (n, "down" if pressed else "up")
        cmd_button(gl, pressed).save(os.path.join(D, fn), optimize=True)
        names.append(fn)
open(os.path.join(OUT, "images", "modrosette.img"), "w", newline="\n").write("".join("0,0,%s\n" % n for n in names))
print("Mod-Rosette: %d Bilder (images/modrosette.img)" % len(names))

if len(sys.argv) > 2:   # Vorschau
    ims = [Image.open(os.path.join(D, n)) for n in names]
    W_ = 8 * 80; rows = (len(ims) + 7) // 8
    sheet = Image.new("RGBA", (W_, rows * 64), (24, 24, 30, 255))
    for i, im in enumerate(ims):
        sheet.alpha_composite(im, ((i % 8) * 80, (i // 8) * 64))
    sheet.resize((sheet.width * 2, sheet.height * 2), Image.NEAREST).save(sys.argv[2])
