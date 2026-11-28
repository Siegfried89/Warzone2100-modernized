"""Munitionskisten (Scav): sanftes Kupfergruen lackiertes Blech, zwei Varianten:
  A0BaBaAmmoBox      geschlossen (Deckel zu, Metallwinkel, Griffe)
  A0BaBaAmmoBoxOpen  offen: Deckel aufgeklappt, innen stehende goldene Patronen, vorn haengt ein goldener Patronengurt heraus
Die Engine (modammo.cpp) fuellt Munition von Einheiten in der Naehe auf, wenn die Struktur-ID "AmmoBox" enthaelt (Kisten fuellen schneller).
Textur: page-432-ammo.png (128 x 128).  ammobox.py OUT"""
import sys, os, json, math
import numpy as np
from PIL import Image, ImageFilter

OUT = sys.argv[1]
PAGE = "page-432-ammo.png"
SZ = 128.0
# Texturbereiche (Pixel x0,y0,x1,y1)
R_GREEN = (1, 1, 63, 63)
R_DARK = (65, 1, 127, 63)
R_GOLD = (1, 65, 31, 95)
R_COPPER = (33, 65, 63, 95)
R_INNER = (65, 65, 127, 127)
R_STEEL = (1, 97, 63, 127)


def texture():
    rng = np.random.RandomState(432)
    img = np.zeros((128, 128, 3), float)
    def noise(h, w, k):
        n = rng.rand(max(2, h // k), max(2, w // k))
        return np.array(Image.fromarray((n * 255).astype(np.uint8)).resize((w, h), Image.BICUBIC)).astype(float) / 255.0
    def fill(r, base, var=0.10, scratch=True, edge=True):
        x0, y0, x1, y1 = r; h = y1 - y0 + 1; w = x1 - x0 + 1
        n = noise(h, w, 4); n2 = noise(h, w, 16)
        a = np.array(base, float)[None, None, :] * (1 - var + 2 * var * (0.6 * n + 0.4 * n2))[..., None]
        if scratch:
            for _ in range(int(w * h / 90)):
                yy = rng.randint(0, h); xx = rng.randint(0, w); L = rng.randint(3, 10)
                a[yy, xx:xx + L] *= 1.12
        if edge:
            yy, xx = np.mgrid[0:h, 0:w]
            d = np.minimum(np.minimum(xx, w - 1 - xx), np.minimum(yy, h - 1 - yy)).astype(float)
            a *= (0.58 + 0.42 * np.clip(d / 4.0, 0, 1))[..., None]   # (22:50) dunklere Kanten = klarere Umrisse
        img[y0:y1 + 1, x0:x1 + 1] = a
    fill(R_GREEN, (112, 158, 136))
    fill(R_DARK, (84, 124, 106))
    # Metallstreifen/Nieten in der gruenen Flaeche
    for xx in range(6, 58, 12):
        img[6:58, xx:xx + 2] *= 0.88
    for (x, y) in ((8, 8), (54, 8), (8, 54), (54, 54)):
        img[y - 1:y + 2, x - 1:x + 2] = np.array([66, 96, 82])
    # Gold: senkrechter Glanzverlauf (Messinghuelse)
    x0, y0, x1, y1 = R_GOLD
    for xx in range(x0, x1 + 1):
        t = (xx - x0) / (x1 - x0)
        g = 0.72 + 0.50 * math.exp(-((t - 0.32) / 0.16) ** 2) + 0.08 * math.sin(t * 9)
        img[y0:y1 + 1, xx] = np.array([232, 188, 62]) * g
    x0, y0, x1, y1 = R_COPPER
    for xx in range(x0, x1 + 1):
        t = (xx - x0) / (x1 - x0)
        g = 0.70 + 0.45 * math.exp(-((t - 0.35) / 0.18) ** 2)
        img[y0:y1 + 1, xx] = np.array([186, 112, 72]) * g
    fill(R_INNER, (46, 54, 48), 0.18, False, False)
    fill(R_STEEL, (132, 134, 128), 0.12, True, True)
    # (16.11. 22:50) "etwas kraeftiger im Kontrast, damit man sie von Weitem gut sieht, aber nicht staerker in der Farbe":
    # nur die Helligkeit spreizen (Abstand der Farbe zur Helligkeit bleibt gleich = gleiche Farbstaerke), Kanten dunkler
    L = img @ np.array([0.299, 0.587, 0.114])
    chroma = img - L[..., None]
    L2 = 118.0 + (L - 118.0) * 1.55
    img = L2[..., None] + chroma
    Image.fromarray(np.clip(img, 0, 255).astype(np.uint8), "RGB").save(os.path.join(OUT, "texpages", PAGE))


class Model:
    def __init__(self): self.pts = []; self.pol = []
    def p(self, v): self.pts.append(tuple(float(a) for a in v)); return len(self.pts) - 1
    def tri(self, a, b, c, ua, ub, uc, centre):
        A, B, C = (np.array(self.pts[i]) for i in (a, b, c))
        n = np.cross(B - A, C - A)
        if n @ ((A + B + C) / 3.0 - centre) < 0: b, c, ub, uc = c, b, uc, ub
        self.pol.append((a, b, c, ua, ub, uc))
    def quad(self, v, region, centre, flip_uv=False):
        x0, y0, x1, y1 = region
        uvs = [(x0, y1), (x1, y1), (x1, y0), (x0, y0)]
        ids = [self.p(q) for q in v]
        uv = [(u / SZ, w / SZ) for (u, w) in uvs]
        self.tri(ids[0], ids[1], ids[2], uv[0], uv[1], uv[2], centre)
        self.tri(ids[0], ids[2], ids[3], uv[0], uv[2], uv[3], centre)
    def tri_uv(self, v3, uv3, centre):
        ids = [self.p(q) for q in v3]; uv = [(u / SZ, w / SZ) for (u, w) in uv3]
        self.tri(ids[0], ids[1], ids[2], uv[0], uv[1], uv[2], centre)
    def text(self, conn=(0, 0, 0), scale=1.0):
        o = ["PIE 3", "TYPE 200", "TEXTURE 0 %s 0 0" % PAGE, "LEVELS 1", "LEVEL 1", "POINTS %d" % len(self.pts)]
        o += ["\t%.3f %.3f %.3f" % tuple(c * scale for c in p) for p in self.pts]
        o.append("POLYGONS %d" % len(self.pol))
        for a, b, c, ua, ub, uc in self.pol:
            o.append("\t200 3 %d %d %d %.6f %.6f %.6f %.6f %.6f %.6f" % (a, b, c, ua[0], ua[1], ub[0], ub[1], uc[0], uc[1]))
        o += ["CONNECTORS 1", "\t%d %d %d" % conn, ""]
        return "\n".join(o)


def rot_x(v, pivot, ang):
    """Drehung um die x-Achse durch pivot (y,z)"""
    c, s = math.cos(ang), math.sin(ang)
    y, z = v[1] - pivot[0], v[2] - pivot[1]
    return (v[0], pivot[0] + y * c - z * s, pivot[1] + y * s + z * c)


def box(m, cx, cy, cz, sx, sy, sz, region, tf=None, top_region=None):
    hx, hy, hz = sx / 2, sy / 2, sz / 2
    P = lambda x, y, z: (cx + x, cy + y, cz + z)
    f = [
        ([P(-hx, -hy, hz), P(hx, -hy, hz), P(hx, hy, hz), P(-hx, hy, hz)], region),
        ([P(hx, -hy, -hz), P(-hx, -hy, -hz), P(-hx, hy, -hz), P(hx, hy, -hz)], region),
        ([P(hx, -hy, hz), P(hx, -hy, -hz), P(hx, hy, -hz), P(hx, hy, hz)], region),
        ([P(-hx, -hy, -hz), P(-hx, -hy, hz), P(-hx, hy, hz), P(-hx, hy, -hz)], region),
        ([P(-hx, hy, hz), P(hx, hy, hz), P(hx, hy, -hz), P(-hx, hy, -hz)], top_region or region),
        ([P(-hx, -hy, -hz), P(hx, -hy, -hz), P(hx, -hy, hz), P(-hx, -hy, hz)], region),
    ]
    cen = np.array(tf((cx, cy, cz)) if tf else (cx, cy, cz))
    for verts, reg in f:
        if tf: verts = [tf(v) for v in verts]
        m.quad(verts, reg, cen)


def cylinder(m, p0, p1, r, region, n=6, cap=None):
    """Zylinder von p0 nach p1; cap = Region der Stirnflaeche (sonst gleich)"""
    p0 = np.array(p0, float); p1 = np.array(p1, float)
    ax = p1 - p0; L = np.linalg.norm(ax); ax /= L
    t = np.array([1.0, 0, 0]) if abs(ax[0]) < 0.9 else np.array([0, 0, 1.0])
    u = np.cross(ax, t); u /= np.linalg.norm(u); w = np.cross(ax, u)
    cen = (p0 + p1) / 2
    x0, y0, x1, y1 = region
    for k in range(n):
        a0 = 2 * math.pi * k / n; a1 = 2 * math.pi * (k + 1) / n
        q0 = u * math.cos(a0) * r + w * math.sin(a0) * r; q1 = u * math.cos(a1) * r + w * math.sin(a1) * r
        v = [p0 + q0, p0 + q1, p1 + q1, p1 + q0]
        m.quad(v, region, cen)
    cx0, cy0, cx1, cy1 = cap or region
    for (pc, sg) in ((p1, 1), (p0, -1)):
        for k in range(n):
            a0 = 2 * math.pi * k / n; a1 = 2 * math.pi * (k + 1) / n
            q0 = u * math.cos(a0) * r + w * math.sin(a0) * r; q1 = u * math.cos(a1) * r + w * math.sin(a1) * r
            mid = ((cx0 + cx1) / 2, (cy0 + cy1) / 2)
            m.tri_uv([pc, pc + q0, pc + q1], [mid, (cx0, cy0 + 2), (cx1, cy0 + 2)], cen)


def cartridge(m, base, direction, scale=1.0):
    """Patrone: Huelse (Messing) + Spitze (Kupfer); base = Fussmitte, direction = Einheitsvektor"""
    d = np.array(direction, float); d /= np.linalg.norm(d)
    b = np.array(base, float)
    cylinder(m, b, b + d * 9.0 * scale, 2.3 * scale, R_GOLD, 6, R_GOLD)
    cylinder(m, b + d * 9.0 * scale, b + d * 13.0 * scale, 1.6 * scale, R_COPPER, 6, R_COPPER)


W, D, H = 56.0, 34.0, 22.0
# (Wunsch 16.11. 22:50) "Die Munitionskisten muessen viermal kleiner sein" - Modell auf ein Viertel (Kniehoehe eines Soldaten)
MODEL_SCALE = 0.25


def body(m, tf=None):
    box(m, 0, H / 2, 0, W, H, D, R_GREEN, tf, R_DARK)
    # Eckwinkel und Quergurte (dunkelgruen, leicht erhaben)
    for x in (-W / 2 + 6, W / 2 - 6):
        box(m, x, H / 2, 0, 3.0, H + 1.0, D + 1.4, R_DARK, tf)
    box(m, 0, 1.2, 0, W + 1.6, 2.4, D + 1.6, R_STEEL, tf)           # Sockel/Fuss
    for x in (-W / 2 - 2.5, W / 2 + 2.5):                            # Tragegriffe an den Stirnseiten
        box(m, x, H * 0.62, 0, 3.0, 3.0, 12.0, R_STEEL, tf)


def closed():
    m = Model()
    body(m)
    box(m, 0, H + 2.2, 0, W + 2.0, 4.4, D + 2.0, R_GREEN, None, R_DARK)   # Deckel
    box(m, 0, H + 4.6, 0, W - 8.0, 1.6, D - 10.0, R_DARK)                 # Prägung auf dem Deckel
    for x in (-10, 10): box(m, x, H + 2.0, D / 2 + 1.4, 5.0, 3.0, 2.4, R_STEEL)   # Verschluesse
    return m


def opened():
    m = Model()
    body(m)
    # Innenraum: dunkle Platte knapp unter der Oberkante, darauf stehende Patronen
    box(m, 0, H - 0.4, 0, W - 5.0, 1.2, D - 5.0, R_INNER)
    rows = 4; cols = 8
    for i in range(cols):
        for j in range(rows):
            x = -W / 2 + 9 + i * (W - 18) / (cols - 1); z = -D / 2 + 7.5 + j * (D - 15) / (rows - 1)
            cartridge(m, (x, H - 0.2, z), (0, 1, 0), 1.0)
    # Deckel aufgeklappt (hinten angelenkt, ca. 112 Grad)
    pivot = (H + 2.0, -D / 2 - 1.0)
    tf = lambda v: rot_x(v, pivot, math.radians(-112))
    box(m, 0, H + 2.2, 0, W + 2.0, 4.4, D + 2.0, R_GREEN, tf, R_DARK)
    box(m, 0, H + 4.6, 0, W - 8.0, 1.6, D - 10.0, R_DARK, tf)
    # Patronengurt: haengt vorn aus der Kiste (Kette aus Patronen, abwaerts in einem Bogen), Glieder aus Stahl
    pts = []
    for k in range(9):
        t = k / 8.0
        pts.append((-6.0 + 3.0 * math.sin(t * 2.2), H - 3.0 - t * (H - 5.0) + 0.0, D / 2 + 2.0 + 11.0 * math.sin(t * math.pi / 2)))
    for k in range(8):
        a = np.array(pts[k]); b = np.array(pts[k + 1])
        d = b - a
        cartridge(m, a, np.cross(d, (1, 0, 0)) + 0.0001 * np.array([0, 1, 0]), 0.9)    # Patrone quer zur Gurtrichtung
        mid = (a + b) / 2
        box(m, mid[0], mid[1], mid[2], 2.0, 1.4, 2.0, R_STEEL)
    return m


if __name__ == "__main__":
    os.makedirs(os.path.join(OUT, "structs"), exist_ok=True); os.makedirs(os.path.join(OUT, "texpages"), exist_ok=True)
    texture()
    for fn, m in (("ammobox_c.pie", closed()), ("ammobox_o.pie", opened())):
        open(os.path.join(OUT, "structs", fn), "w", encoding="latin-1", newline="").write(m.text((0, 0, 0), MODEL_SCALE))
    sp = os.path.join(OUT, "stats", "structure.json"); st = json.load(open(sp, encoding="utf-8"))
    pit = st["A0BaBaPitSquare"]; ids = []
    for (sid, nm, mdl) in (("A0BaBaAmmoBox", "Ammo Crate", "ammobox_c.pie"), ("A0BaBaAmmoBoxOpen", "Open Ammo Crate", "ammobox_o.pie")):
        e = dict(pit); e.update({"id": sid, "name": nm, "structureModel": [mdl], "hitpoints": 120, "armour": 6, "thermal": 4, "buildPower": 25, "buildPoints": 18,
                                 "strength": "MEDIUM", "type": "DEFENSE", "width": 1, "breadth": 1, "height": 1, "infantryPassable": False})
        st[sid] = e; ids.append(sid)
    json.dump(st, open(sp, "w", encoding="utf-8"), indent="\t", sort_keys=True)
    rp = os.path.join(OUT, "stats", "research.json"); rs = json.load(open(rp, encoding="utf-8"))
    # (Wunsch 18.11. 12:24) "Munitionskisten koennen nicht gebaut werden, sondern kommen ausschliesslich aus der Fabrik":
    # nicht mehr im Baumenue (keine Freischaltung; auch die Stellungs-Komplexe stellen keine mehr hin) - nur modcrates (Fabrik) erzeugt sie
    for r in rs.values():
        if isinstance(r, dict) and isinstance(r.get("resultStructures"), list):
            r["resultStructures"] = [x for x in r["resultStructures"] if x not in ids]
    json.dump(rs, open(rp, "w", encoding="utf-8"), indent="\t", sort_keys=True)
    print("Munitionskisten:", ", ".join(ids))
