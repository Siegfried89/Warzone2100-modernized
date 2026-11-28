"""forgeicons.py OUT [VORSCHAU.png] - Wunsch 23.11. 17:55: "jeden Button [der Hull Forge] mit einem WZ-Stil schnell und einfach
verstaendlichen Symbol/Icon versehen. In dem STIL wie die Turmplaetze im vanilla WZ Unit Designer zum Beispiel. Kindlich, gross, aber vor
allem gut und einfach verstaendlich."
Sinnbilder wie die des WZ-Einheiteneditors (image_des_*): gefuellte, blass-lavendelfarbene Silhouetten mit dunklen Detail-Linien und
dunklem Schlagschatten; Farbe nur als Signal (gelber Waffenplatz wie der WZ-Platzhalter, gruenes Plus, rotes Kreuz, cyanfarbene Pfeile).
Ausgabe: images/modforge.img + images/modforge/*.png (je 64 x 64, durchsichtig). Reihenfolge = enum ForgeIcon in modhullforge.cpp."""
import sys, os, math
import numpy as np
from PIL import Image, ImageDraw, ImageFilter

OUT = sys.argv[1]
D = os.path.join(OUT, "images", "modforge")
os.makedirs(D, exist_ok=True)
S = 64
K = 4
PAL = (212, 216, 244, 255)      # Silhouette (wie die WZ-Designer-Sinnbilder)
PAL2 = (168, 174, 220, 255)     # dunklere Seite / zweite Ebene
DET = (58, 64, 122, 255)        # Detail-Linien
GHOST = (150, 156, 210, 120)    # Geisterbild (gespiegelt, kopiert)
CY = (120, 226, 255, 255)       # Bewegung
YEL = (255, 212, 60, 255)       # WZ-Waffenplatz-Platzhalter
YEL2 = (205, 150, 20, 255)
RED = (255, 90, 76, 255)
GRN = (110, 236, 110, 255)


def P(v):
    return v * K


def tr(pts, ang=0.0, cx=0.0, cy=0.0, sc=1.0, flip=False):
    c, s = math.cos(math.radians(ang)), math.sin(math.radians(ang))
    out = []
    for x, y in pts:
        if flip:
            x = -x
        x, y = x * sc, y * sc
        out.append((P(cx + x * c - y * s), P(cy + x * s + y * c)))
    return out


def poly(d, pts, col, **kw):
    d.polygon(tr(pts, **kw), fill=col)


def rect(d, x0, y0, x1, y1, col, **kw):
    poly(d, [(x0, y0), (x1, y0), (x1, y1), (x0, y1)], col, **kw)


def circle(d, x, y, r, col, **kw):
    pts = [(x + r * math.cos(a * math.pi / 16), y + r * math.sin(a * math.pi / 16)) for a in range(32)]
    poly(d, pts, col, **kw)


def line(d, pts, col, w, **kw):
    d.line(tr(pts, **kw), fill=col, width=int(P(w)), joint="curve")


def capsule(x0, y0, x1, y1):
    r = (y1 - y0) / 2.0
    cy = (y0 + y1) / 2.0
    pts = []
    for a in range(9):
        t = math.pi / 2 + math.pi * a / 8
        pts.append((x0 + r + r * math.cos(t), cy + r * math.sin(t)))
    for a in range(9):
        t = -math.pi / 2 + math.pi * a / 8
        pts.append((x1 - r + r * math.cos(t), cy + r * math.sin(t)))
    return pts


# ---------------------------------------------------------------- Panzer-Silhouetten (lokal um 0,0; Laenge ~44)
def tank_side(d, ang=0.0, cx=32.0, cy=34.0, sc=1.0, flip=False, col=PAL, det=DET, turret=True):
    kw = dict(ang=ang, cx=cx, cy=cy, sc=sc, flip=flip)
    poly(d, capsule(-21, 3, 21, 13), PAL2 if col == PAL else col, **kw)                       # Kette
    for x in (-14, -7, 0, 7, 14):
        circle(d, x, 8, 2.2, det, **kw)
    poly(d, [(-21, 4), (19, 4), (24, -1), (16, -6), (-18, -6), (-22, -1)], col, **kw)          # Wanne
    line(d, [(-19, 1), (21, 1)], det, 1.2, **kw)
    if turret:
        poly(d, [(-9, -6), (8, -6), (6, -13), (-7, -13)], col, **kw)                          # Turm
        rect(d, 6, -11.5, 27, -8.5, col, **kw)                                                  # Rohr
        line(d, [(-5, -9.5), (3, -9.5)], det, 1.2, **kw)


def tank_top(d, ang=0.0, cx=32.0, cy=32.0, sc=1.0, col=PAL, det=DET):
    kw = dict(ang=ang, cx=cx, cy=cy, sc=sc)
    rect(d, -15, -18, -10, 18, PAL2 if col == PAL else col, **kw)                              # Ketten
    rect(d, 10, -18, 15, 18, PAL2 if col == PAL else col, **kw)
    for y in range(-15, 18, 5):
        line(d, [(-15, y), (-10, y)], det, 0.9, **kw)
        line(d, [(10, y), (15, y)], det, 0.9, **kw)
    poly(d, [(-11, -14), (-7, -19), (7, -19), (11, -14), (11, 17), (-11, 17)], col, **kw)      # Wanne (vorn = oben)
    circle(d, 0, 3, 7.5, det, **kw)
    circle(d, 0, 3, 6.2, col, **kw)                                                             # Turm
    rect(d, -1.8, -25, 1.8, -3, col, **kw)                                                      # Rohr
    line(d, [(-1.8, -25), (-1.8, -3)], det, 0.8, **kw)


def tank_front(d, ang=0.0, cx=32.0, cy=34.0, sc=1.0, col=PAL, det=DET):
    kw = dict(ang=ang, cx=cx, cy=cy, sc=sc)
    rect(d, -19, 0, -11, 14, PAL2, **kw)                                                        # Ketten
    rect(d, 11, 0, 19, 14, PAL2, **kw)
    poly(d, [(-17, -4), (17, -4), (15, 8), (-15, 8)], col, **kw)                                # Wanne
    poly(d, [(-8, -4), (8, -4), (6, -13), (-6, -13)], col, **kw)                                # Turm
    circle(d, 0, -8.5, 3.0, det, **kw)                                                          # Rohr von vorn
    circle(d, 0, -8.5, 1.4, (20, 24, 60, 255), **kw)
    line(d, [(-15, 3), (15, 3)], det, 1.0, **kw)


def arrow(d, x0, y0, x1, y1, col=CY, w=7.0, head=15.0, hl=12.0):
    dx, dy = x1 - x0, y1 - y0
    L = math.hypot(dx, dy)
    ux, uy = dx / L, dy / L
    nx, ny = -uy, ux
    bx, by = x1 - ux * hl, y1 - uy * hl
    pts = [(x0 + nx * w / 2, y0 + ny * w / 2), (bx + nx * w / 2, by + ny * w / 2), (bx + nx * head / 2, by + ny * head / 2), (x1, y1),
           (bx - nx * head / 2, by - ny * head / 2), (bx - nx * w / 2, by - ny * w / 2), (x0 - nx * w / 2, y0 - ny * w / 2)]
    poly(d, pts, col)


def arc_arrow(d, cx, cy, r, a0, a1, col=CY, w=5.5, head=13.0, ry=None):
    """Bogenpfeil von a0 nach a1 (Grad, Bildschirm: 0 = rechts, 90 = unten); Spitze bei a1"""
    ry = r if ry is None else ry
    n = 28
    sgn = 1 if a1 > a0 else -1
    end = a1 - sgn * 14
    outer, inner = [], []
    for k in range(n + 1):
        a = math.radians(a0 + (end - a0) * k / n)
        outer.append((cx + (r + w / 2) * math.cos(a), cy + (ry + w / 2) * math.sin(a)))
        inner.append((cx + (r - w / 2) * math.cos(a), cy + (ry - w / 2) * math.sin(a)))
    poly(d, outer + inner[::-1], col)
    ae, at = math.radians(end), math.radians(a1)
    tip = (cx + r * math.cos(at), cy + ry * math.sin(at))
    p1 = (cx + (r + head / 2) * math.cos(ae), cy + (ry + head / 2) * math.sin(ae))
    p2 = (cx + (r - head / 2) * math.cos(ae), cy + (ry - head / 2) * math.sin(ae))
    poly(d, [p1, tip, p2], col)


def plus(d, cx, cy, r, col=GRN, w=5.5):
    rect(d, cx - r, cy - w / 2, cx + r, cy + w / 2, col)
    rect(d, cx - w / 2, cy - r, cx + w / 2, cy + r, col)


def minus(d, cx, cy, r, col=RED, w=5.5):
    rect(d, cx - r, cy - w / 2, cx + r, cy + w / 2, col)


def cross(d, cx, cy, r, col=RED, w=7.0):
    line(d, [(cx - r, cy - r), (cx + r, cy + r)], col, w)
    line(d, [(cx + r, cy - r), (cx - r, cy + r)], col, w)


def null_turret(d, cx, cy, sc=1.0):
    """der gelbe WZ-Platzhalter (znullturret + znullgun) von der Seite"""
    kw = dict(cx=cx, cy=cy, sc=sc)
    poly(d, [(-12, 6), (12, 6), (9, -6), (-9, -6)], YEL, **kw)
    poly(d, [(-12, 6), (12, 6), (11, 2), (-11, 2)], YEL2, **kw)
    rect(d, 6, -4, 26, 1, YEL, **kw)
    rect(d, -14, 6, 14, 10, YEL2, **kw)


def bin_(d, cx=32, cy=34, sc=1.0):
    kw = dict(cx=cx, cy=cy, sc=sc)
    poly(d, [(-15, -12), (15, -12), (12, 22), (-12, 22)], PAL, **kw)
    rect(d, -19, -18, 19, -13, PAL, **kw)
    rect(d, -5, -23, 5, -18, PAL, **kw)
    for x in (-7, 0, 7):
        line(d, [(x, -7), (x * 0.85, 17)], DET, 2.0, **kw)


def floppy(d, cx=30, cy=32, sc=1.0):
    kw = dict(cx=cx, cy=cy, sc=sc)
    poly(d, [(-20, -22), (14, -22), (20, -16), (20, 22), (-20, 22)], PAL, **kw)
    rect(d, -12, -22, 10, -8, DET, **kw)
    rect(d, 3, -19, 7, -11, PAL2, **kw)
    rect(d, -14, 2, 14, 22, (236, 238, 252, 255), **kw)
    for y in (8, 13, 18):
        line(d, [(-10, y), (10, y)], PAL2, 1.4, **kw)


def folder(d, cx=32, cy=36, sc=1.0):
    kw = dict(cx=cx, cy=cy, sc=sc)
    poly(d, [(-22, -16), (-8, -16), (-4, -11), (22, -11), (22, 18), (-22, 18)], PAL2, **kw)
    poly(d, [(-22, -5), (24, -5), (20, 18), (-22, 18)], PAL, **kw)


def sheet(d, cx=28, cy=32, sc=1.0):
    kw = dict(cx=cx, cy=cy, sc=sc)
    poly(d, [(-16, -24), (8, -24), (17, -15), (17, 24), (-16, 24)], PAL, **kw)
    poly(d, [(8, -24), (8, -15), (17, -15)], PAL2, **kw)
    for y in (-6, 2, 10):
        line(d, [(-10, y), (10, y)], PAL2, 1.6, **kw)


def tri(d, pts, col):
    poly(d, pts, col)


def dashed(d, x0, y0, x1, y1, col=YEL, w=2.6, dash=5.0):
    L = math.hypot(x1 - x0, y1 - y0)
    n = int(L // (dash * 2)) + 1
    for k in range(n):
        t0 = k * 2 * dash / L
        t1 = min(1.0, (k * 2 + 1) * dash / L)
        line(d, [(x0 + (x1 - x0) * t0, y0 + (y1 - y0) * t0), (x0 + (x1 - x0) * t1, y0 + (y1 - y0) * t1)], col, w)


# ---------------------------------------------------------------- Sinnbilder
def i_left(d):
    tank_top(d, cx=44, cy=32, sc=0.8)
    arrow(d, 30, 32, 4, 32)


def i_right(d):
    tank_top(d, cx=20, cy=32, sc=0.8)
    arrow(d, 34, 32, 60, 32)


def i_down(d):
    tank_side(d, cx=24, cy=24, sc=0.78)
    rect(d, 4, 56, 60, 60, PAL2)
    arrow(d, 52, 10, 52, 54)


def i_up(d):
    tank_side(d, cx=24, cy=38, sc=0.78)
    rect(d, 4, 56, 60, 60, PAL2)
    arrow(d, 52, 52, 52, 6)


def i_fwd(d):
    tank_top(d, cx=32, cy=44, sc=0.72)
    arrow(d, 32, 22, 32, 2)


def i_back(d):
    tank_top(d, cx=32, cy=22, sc=0.72)
    arrow(d, 32, 42, 32, 62)


def i_yaw_l(d):
    tank_top(d, cx=32, cy=32, sc=0.62)
    arc_arrow(d, 32, 32, 25, 60, -200)


def i_yaw_r(d):
    tank_top(d, cx=32, cy=32, sc=0.62)
    arc_arrow(d, 32, 32, 25, 120, 380)


def i_pitch_down(d):
    tank_side(d, ang=22, cx=28, cy=38, sc=0.78)
    arc_arrow(d, 30, 36, 26, -95, -10)


def i_pitch_up(d):
    tank_side(d, ang=-22, cx=28, cy=40, sc=0.78)
    arc_arrow(d, 30, 40, 26, -10, -95)


def i_roll_l(d):
    tank_front(d, ang=-20, cx=32, cy=38, sc=0.9)
    arc_arrow(d, 32, 36, 26, -40, -150)


def i_roll_r(d):
    tank_front(d, ang=20, cx=32, cy=38, sc=0.9)
    arc_arrow(d, 32, 36, 26, -140, -30)


def i_copy(d):
    tank_side(d, cx=26, cy=26, sc=0.8, col=PAL2)
    tank_side(d, cx=36, cy=42, sc=0.8)
    plus(d, 54, 12, 7, w=4.5)


def i_mirror(d):
    tank_top(d, cx=15, cy=32, sc=0.62, col=GHOST, det=(60, 66, 120, 120))
    tank_top(d, cx=49, cy=32, sc=0.62)
    dashed(d, 32, 4, 32, 60)


def i_remove(d):
    bin_(d, cx=30, cy=35, sc=0.95)
    minus(d, 52, 12, 8)


def i_reset(d):
    tank_side(d, cx=32, cy=36, sc=0.6)
    arc_arrow(d, 32, 34, 25, 20, -250, col=PAL2)


def i_flip_x(d):
    tri(d, [(28, 14), (28, 50), (6, 32)], PAL)
    tri(d, [(36, 14), (36, 50), (58, 32)], PAL2)
    dashed(d, 32, 4, 32, 60)


def i_flip_y(d):
    tri(d, [(12, 28), (52, 28), (32, 6)], PAL)
    tri(d, [(12, 36), (52, 36), (32, 58)], PAL2)
    dashed(d, 4, 32, 60, 32)


def i_flip_z(d):
    tank_side(d, cx=32, cy=24, sc=0.7)
    tank_side(d, cx=32, cy=48, sc=0.7, flip=True, col=PAL2)
    arc_arrow(d, 32, 36, 26, -30, 30, w=4.5, head=11)


def i_new(d):
    sheet(d)
    plus(d, 48, 46, 10)


def i_load_prev(d):
    folder(d, cx=36, cy=38)
    arrow(d, 30, 12, 4, 12)


def i_load_next(d):
    folder(d, cx=28, cy=38)
    arrow(d, 34, 12, 60, 12)


def i_save(d):
    floppy(d, cx=28, cy=34)
    arrow(d, 52, 4, 52, 34, col=GRN, w=6, head=14, hl=11)


def i_delete(d):
    bin_(d, cx=28, cy=34, sc=0.9)
    cross(d, 48, 44, 10)


def i_view_front(d):
    tank_front(d, cx=32, cy=36, sc=1.35)


def i_view_side(d):
    tank_side(d, cx=30, cy=34, sc=1.15)


def i_view_top(d):
    tank_top(d, cx=32, cy=34, sc=1.05)


def i_auto(d):
    d.ellipse([P(6), P(44), P(58), P(60)], fill=PAL2)
    tank_side(d, cx=30, cy=34, sc=0.72)
    arc_arrow(d, 32, 50, 27, 200, -20, ry=11, w=4.5, head=11)


def i_view_reset(d):
    for r, w in ((24, 4.0), (13, 4.0)):
        pts = [(32 + r * math.cos(a * math.pi / 24), 32 + r * math.sin(a * math.pi / 24)) for a in range(49)]
        line(d, pts, PAL, w)
    for a, b in (((32, 2), (32, 16)), ((32, 48), (32, 62)), ((2, 32), (16, 32)), ((48, 32), (62, 32))):
        line(d, [a, b], PAL, 4.0)
    circle(d, 32, 32, 4.5, CY)


def i_close(d):
    cross(d, 32, 32, 20, w=10)


def i_slot_add(d):
    null_turret(d, 26, 38, 1.1)
    plus(d, 50, 14, 10)


def i_slot_remove(d):
    null_turret(d, 26, 38, 1.1)
    minus(d, 50, 14, 10)


def i_parts(d):
    tank_side(d, cx=32, cy=34, sc=1.15, turret=False)


def i_scroll_up(d):
    tri(d, [(8, 46), (56, 46), (32, 14)], PAL)


def i_scroll_down(d):
    tri(d, [(8, 18), (56, 18), (32, 50)], PAL)


def step(n):
    def g(d):
        L = (10, 20, 28)[n]
        arrow(d, 32 - L, 34, 32 + L, 34, col=PAL, w=6, head=14, hl=10)
        line(d, [(32 - L, 20), (32 - L, 48)], CY, 3.5)
        line(d, [(32 + L, 20), (32 + L, 48)], CY, 3.5)
    return g


def angle(n):
    def g(d):
        a = (14, 34, 90)[n]
        pts = [(12, 52)] + [(12 + 44 * math.cos(math.radians(-t)), 52 + 44 * math.sin(math.radians(-t))) for t in np.linspace(0, a, 16)]
        poly(d, pts, CY)
        line(d, [(12, 52), (58, 52)], PAL, 4.0)
        line(d, [(12, 52), (12 + 46 * math.cos(math.radians(-a)), 52 + 46 * math.sin(math.radians(-a)))], PAL, 4.0)
    return g


def i_lock(d):
    pts = [(32 + 12 * math.cos(math.radians(t)), 28 + 14 * math.sin(math.radians(t))) for t in np.linspace(180, 360, 20)]
    line(d, pts + [(44, 34)], PAL, 6.0)
    line(d, [(20, 28), (20, 34)], PAL, 6.0)
    rect(d, 12, 32, 52, 58, YEL)
    circle(d, 32, 42, 4, YEL2)
    rect(d, 30, 42, 34, 52, YEL2)


ICONS = [
    ("left", i_left), ("right", i_right), ("down", i_down), ("up", i_up), ("fwd", i_fwd), ("back", i_back),
    ("yaw_l", i_yaw_l), ("yaw_r", i_yaw_r), ("pitch_down", i_pitch_down), ("pitch_up", i_pitch_up), ("roll_l", i_roll_l), ("roll_r", i_roll_r),
    ("copy", i_copy), ("mirror", i_mirror), ("remove", i_remove), ("reset", i_reset), ("flip_x", i_flip_x), ("flip_y", i_flip_y), ("flip_z", i_flip_z),
    ("new", i_new), ("load_prev", i_load_prev), ("load_next", i_load_next), ("save", i_save), ("delete", i_delete),
    ("view_front", i_view_front), ("view_side", i_view_side), ("view_top", i_view_top), ("auto", i_auto), ("view_reset", i_view_reset), ("close", i_close),
    ("slot_add", i_slot_add), ("slot_remove", i_slot_remove), ("parts", i_parts), ("scroll_up", i_scroll_up), ("scroll_down", i_scroll_down),
    ("step_s", step(0)), ("step_m", step(1)), ("step_l", step(2)), ("ang_s", angle(0)), ("ang_m", angle(1)), ("ang_l", angle(2)),
    ("lock", i_lock),
]


def render(fn):
    big = Image.new("RGBA", (S * K, S * K), (0, 0, 0, 0))
    fn(ImageDraw.Draw(big))
    gl = big.resize((S, S), Image.LANCZOS)
    a = np.asarray(gl).astype(np.float64)
    # dunkler Schlagschatten unten rechts (wie die WZ-Designer-Sinnbilder)
    sh = Image.fromarray(a[..., 3].astype(np.uint8), "L").filter(ImageFilter.GaussianBlur(1.1))
    sa = np.zeros_like(a[..., 3])
    sa[2:, 2:] = np.asarray(sh).astype(np.float64)[:-2, :-2]
    out = np.zeros_like(a)
    out[..., :3] = np.array([16, 18, 46])
    out[..., 3] = sa * 0.85
    al = a[..., 3:4] / 255.0
    out[..., :3] = out[..., :3] * (1 - al) + a[..., :3] * al
    out[..., 3] = np.maximum(out[..., 3], a[..., 3])
    return Image.fromarray(np.clip(out, 0, 255).astype(np.uint8), "RGBA")


names = []
for n, fn in ICONS:
    f = "fi_%s.png" % n
    render(fn).save(os.path.join(D, f), optimize=True)
    names.append(f)
open(os.path.join(OUT, "images", "modforge.img"), "w", newline="\n").write("".join("0,0,%s\n" % n for n in names))
print("Hull-Forge-Sinnbilder: %d (images/modforge.img)" % len(names))

if len(sys.argv) > 2:
    ims = [Image.open(os.path.join(D, n)) for n in names]
    cols = 9
    rows = (len(ims) + cols - 1) // cols
    sheet_ = Image.new("RGBA", (cols * 76, rows * 76), (24, 24, 30, 255))
    dd = ImageDraw.Draw(sheet_)
    for i, im in enumerate(ims):
        x, y = (i % cols) * 76, (i // cols) * 76
        dd.rounded_rectangle([x + 2, y + 2, x + 73, y + 73], 6, fill=(140, 148, 200, 255))
        dd.rounded_rectangle([x + 4, y + 4, x + 71, y + 71], 5, fill=(36, 40, 92, 255))
        sheet_.alpha_composite(im, (x + 6, y + 6))
    sheet_.resize((sheet_.width * 2, sheet_.height * 2), Image.LANCZOS).save(sys.argv[2])
