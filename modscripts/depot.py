"""Munitionsdepot (Scav): Sandsack-Quadrat (2 x 2 Felder) mit Eingang an der Suedseite, darin viele Munitionskisten (gestapelt, einige offen).
Die Engine (modammo.cpp) fuellt Einheiten im Umkreis von 6 Feldern am schnellsten auf (Struktur-ID "AmmoDepot") und schickt leere Einheiten
von selbst hierher. Textur: page-435-depot.png (256 x 256: links oben die Kistentextur, daneben Sandsackstoff/Erde/Holz). depot.py OUT"""
import sys, os, json, math, random
import numpy as np
from PIL import Image

OUT = sys.argv[1]
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import ammobox as A      # Model, box, cylinder, cartridge, body (Kistenmasse); Seite/Massstab werden hier ueberschrieben

PAGE = "page-435-depot.png"
A.PAGE = PAGE
A.SZ = 256.0
R_BAG1 = (129, 1, 191, 63)
R_BAG2 = (193, 1, 255, 63)
R_DIRT = (129, 65, 191, 127)
R_WOOD = (193, 65, 255, 127)


def texture():
    rng = np.random.RandomState(435)
    img = np.zeros((256, 256, 3), float)
    # Kistentextur aus der Munitionskisten-Seite (128 x 128) nach links oben
    ammo = np.array(Image.open(os.path.join(OUT, "texpages", "page-432-ammo.png")).convert("RGB")).astype(float)
    img[0:128, 0:128] = ammo
    def noise(h, w, k):
        n = rng.rand(max(2, h // k), max(2, w // k))
        return np.array(Image.fromarray((n * 255).astype(np.uint8)).resize((w, h), Image.BICUBIC)).astype(float) / 255.0
    def region(r, base, var, weave=False, planks=False, seam=False):
        x0, y0, x1, y1 = r; h = y1 - y0 + 1; w = x1 - x0 + 1
        a = np.array(base, float)[None, None, :] * (1 - var + 2 * var * (0.55 * noise(h, w, 4) + 0.45 * noise(h, w, 16)))[..., None]
        yy, xx = np.mgrid[0:h, 0:w]
        if weave:        # Jutegewebe: feine Kreuzfaeden
            a *= (0.90 + 0.10 * ((xx // 2 + yy // 2) % 2))[..., None]
            a *= (0.94 + 0.06 * np.sin(xx * 1.7))[..., None] * (0.94 + 0.06 * np.sin(yy * 1.9))[..., None]
        if planks:       # Bretter mit dunklen Fugen
            a *= (0.80 + 0.20 * (np.abs(((yy % 16) - 8)) / 8.0))[..., None]
            for k in range(0, h, 16):
                a[k:k + 1, :] *= 0.55
        if seam:         # genaehte Naht am Rand
            a[3:5, :] *= 0.72
            a[:, ::6] *= 0.93
        d = np.minimum(np.minimum(xx, w - 1 - xx), np.minimum(yy, h - 1 - yy)).astype(float)
        a *= (0.80 + 0.20 * np.clip(d / 4.0, 0, 1))[..., None]
        img[y0:y1 + 1, x0:x1 + 1] = a
    region(R_BAG1, (184, 158, 108), 0.12, weave=True, seam=True)
    region(R_BAG2, (164, 140, 94), 0.16, weave=True, seam=True)
    region(R_DIRT, (122, 100, 72), 0.22)
    region(R_WOOD, (140, 104, 66), 0.16, planks=True)
    Image.fromarray(np.clip(img, 0, 255).astype(np.uint8), "RGB").save(os.path.join(OUT, "texpages", PAGE))


def mk_tf(x, y, z, yaw):
    c, s = math.cos(yaw), math.sin(yaw)
    return lambda v: (x + v[0] * c + v[2] * s, y + v[1], z - v[0] * s + v[2] * c)


def bag(m, x, z, y0, length, yaw, rnd):
    """Sandsack: unten breit, oben schmaler (Kissenform), leicht verdreht"""
    h = 11.0; t = 20.0
    tf = mk_tf(x + rnd.uniform(-1.2, 1.2), y0 + rnd.uniform(0, 0.5), z + rnd.uniform(-1.2, 1.2), yaw + math.radians(rnd.uniform(-4, 4)))
    reg = R_BAG1 if rnd.rand() < 0.5 else R_BAG2
    A.box(m, 0, h * 0.32, 0, length, h * 0.64, t, reg, tf)
    A.box(m, 0, h * 0.64 + h * 0.18, 0, length - 5.0, h * 0.36, t - 5.0, reg, tf)


def wall(m, rnd):
    L = 40.0
    COURSES = 3; H = 11.0; OUTER = 120.0; T = 20.0
    mid = OUTER - T / 2.0          # Mittellinie der Mauer
    for c in range(COURSES):
        y0 = c * H
        for side in range(4):      # 0 = Nord (-z), 1 = Sued (+z, Eingang), 2 = Ost (+x), 3 = West (-x)
            ns = side in (0, 1)
            full = (c % 2 == 0) == ns          # in geraden Lagen laufen Nord/Sued bis in die Ecken, in ungeraden Ost/West
            span0 = -OUTER if full else -(OUTER - T)
            span1 = -span0
            n = max(1, int(round((span1 - span0) / L)))
            real = (span1 - span0) / n
            for i in range(n):
                a = span0 + (i + 0.5) * real
                if side == 1 and abs(a) < 38.0:
                    continue                    # Eingang an der Suedseite
                if ns:
                    x, z, yaw = a, (-mid if side == 0 else mid), 0.0
                else:
                    x, z, yaw = (mid if side == 2 else -mid), a, math.pi / 2
                bag(m, x, z, y0, real - 1.0, yaw, rnd)
    # Eingangspfosten: zwei zusaetzliche Saecke quer an den Eingangsenden (4. Lage), damit der Eingang gefasst wirkt
    for sx in (-1, 1):
        bag(m, sx * 44.0, mid, COURSES * H, 26.0, math.pi / 2 * 0, rnd)


def crate(m, x, z, yaw_deg, y0, kind, rnd):
    yaw = math.radians(yaw_deg)
    tf = mk_tf(x, y0, z, yaw)
    W, D, H = A.W, A.D, A.H
    A.body(m, tf)
    if kind == "closed":
        A.box(m, 0, H + 2.2, 0, W + 2.0, 4.4, D + 2.0, A.R_GREEN, tf, A.R_DARK)
        A.box(m, 0, H + 4.6, 0, W - 8.0, 1.6, D - 10.0, A.R_DARK, tf)
        for xx in (-10, 10):
            A.box(m, xx, H + 2.0, D / 2 + 1.4, 5.0, 3.0, 2.4, A.R_STEEL, tf)
    else:
        A.box(m, 0, H - 0.4, 0, W - 5.0, 1.2, D - 5.0, A.R_INNER, tf)
        cols, rows = 4, 2
        for i in range(cols):
            for j in range(rows):
                cx = -W / 2 + 9 + i * (W - 18) / (cols - 1); cz = -D / 2 + 7.5 + j * (D - 15) / (rows - 1)
                A.cartridge(m, tf((cx, H - 0.2, cz)), (0, 1, 0), 1.0)
        pivot = (H + 2.0, -D / 2 - 1.0)
        tf2 = lambda v: tf(A.rot_x(v, pivot, math.radians(-112)))
        A.box(m, 0, H + 2.2, 0, W + 2.0, 4.4, D + 2.0, A.R_GREEN, tf2, A.R_DARK)
        A.box(m, 0, H + 4.6, 0, W - 8.0, 1.6, D - 10.0, A.R_DARK, tf2)


def pallet(m, x, z, yaw_deg):
    tf = mk_tf(x, 0, z, math.radians(yaw_deg))
    A.box(m, 0, 2.0, 0, A.W + 6.0, 4.0, A.D + 6.0, R_WOOD, tf)


def build():
    rnd = np.random.RandomState(4350)
    m = A.Model()
    A.box(m, 0, 0.4, 0, 236.0, 0.8, 236.0, R_DIRT)           # festgetretener Boden im Inneren
    wall(m, rnd)
    CL = 26.5
    layout = [
        # (x, z, Drehung, y0, Art)    hintere Reihe (Nord)
        (-62, -80, 3, 0, "closed"), (0, -82, -2, 0, "closed"), (62, -80, 5, 0, "closed"),
        (-58, -80, -2, CL, "closed"), (6, -82, 4, CL, "closed"), (64, -80, -3, CL, "closed"),
        # linke Seite (West)
        (-76, -22, 92, 0, "closed"), (-76, 28, 88, 0, "closed"), (-76, 3, 90, CL, "closed"),
        # rechte Seite (Ost)
        (76, -14, 90, 0, "open"), (76, 36, 94, 0, "closed"), (74, 36, 91, CL, "closed"),
        # Mitte und Vorderreihe
        (-4, 14, 14, 0, "open"), (-68, 78, 2, 0, "closed"), (-68, 78, -3, CL, "closed"), (70, 78, -2, 0, "closed"),
    ]
    for (x, z, yaw, y0, kind) in layout:
        if y0 == 0:
            pallet(m, x, z, yaw)
        crate(m, x, z, yaw, y0 + (4.0 if y0 == 0 else 4.0), kind, rnd)
    return m


if __name__ == "__main__":
    os.makedirs(os.path.join(OUT, "structs"), exist_ok=True); os.makedirs(os.path.join(OUT, "texpages"), exist_ok=True)
    texture()
    m = build()
    open(os.path.join(OUT, "structs", "ammodepot.pie"), "w", encoding="latin-1", newline="").write(m.text((0, 0, 0)))
    sp = os.path.join(OUT, "stats", "structure.json"); st = json.load(open(sp, encoding="utf-8"))
    e = dict(st["A0BaBaAmmoBox"])
    e.update({"id": "A0BaBaAmmoDepot", "name": "Ammo Depot", "structureModel": ["ammodepot.pie"], "hitpoints": 650, "armour": 14, "thermal": 10, "buildPower": 150, "buildPoints": 140,
              "strength": "MEDIUM", "type": "DEFENSE", "width": 2, "breadth": 2, "height": 1, "infantryPassable": True})
    st["A0BaBaAmmoDepot"] = e
    json.dump(st, open(sp, "w", encoding="utf-8"), indent="\t", sort_keys=True)
    rp = os.path.join(OUT, "stats", "research.json"); rs = json.load(open(rp, encoding="utf-8"))
    res = rs["R-Sys-Spade1Mk1"]["resultStructures"]
    if "A0BaBaAmmoDepot" not in res: res.append("A0BaBaAmmoDepot")
    json.dump(rs, open(rp, "w", encoding="utf-8"), indent="\t", sort_keys=True)
    print("Munitionsdepot: A0BaBaAmmoDepot,", len(m.pol), "Dreiecke")
