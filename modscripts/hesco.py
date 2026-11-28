"""hesco.py OUT - (Wunsch 23.11. 00:58) Hesco-Barrieren (die Drahtkorb-Erdwaelle der US-Armee) aus dem Gegengewicht des Vanilla-Baukrans:
 "Nimm einfach die Box, mach auf die schon vorhandene Textur (die bleiben soll) noch ein paar von diesen Hesco-Gittern drauf, vielleicht mit
  Normalmap, damit es plastisch aussieht. Stack davon 2 aufeinander. Die Oberseite mit Erde zu 95 % fuellen (Erdtextur wie bei den Erdhaufen)."
 Auswahl 00:58: ziehbare Mauer.
 - Zelle = die Gegengewicht-Box des Krans (features/micrane.pie, fast ein Wuerfel 39 x 38 x 35) in Mod-Groesse (halb: ca. 19 x 19 x 18)
   mit ihrer Textur (page-7-barbarians-arizona: Seite 152,451-208,509, Seite 2 499,229-560,296, Deckel 96,451-153,509), weich vergroessert.
 - Darauf das Hesco-Drahtgitter: verzinkte Draehte (6 x 6 Felder je Flaeche) mit Schlagschatten, an den Zellkanten die senkrechten
   Spiral-Scharniere. Normalenkarte: Draehte erhaben, das Vlies dazwischen leicht gewoelbt (Kissen je Feld); Glanzkarte: Draht glaenzt.
 - Zwei Lagen uebereinander; die obere Lage ist zu 95 % mit Erde gefuellt: die Erde (Erdhaufen-Textur aus trenchtex.earth) liegt 5 %
   unter der Oberkante, ein duenner Rand der Korbwand steht darueber, die Erde ist in der Mitte leicht aufgewoelbt.
 - Mauer "A0HescoWall" (Typ WALL wie die Sandsack-Mauer, Modelle gerade/Kreuz/T/L: hesco_h/x/t/l.pie), je Feld 7 Zellen in Reihe
   (Mittelzelle + 3 je Arm). Werte: robuster als die Sandsack-Mauer; freigeschaltet wie die Sandsack-Mauer (R-Sys-Spade1Mk1).
 Neue Texturseite page-1412-hesco.png (+ _nm, _sm). NACH sandbag.py.   hesco.py OUT"""
import sys, os, json
import numpy as np
from PIL import Image, ImageFilter
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import trenchtex as TX
import glanzlib as G

OUT = sys.argv[1]
TP = os.path.join(OUT, "texpages"); SD = os.path.join(OUT, "structs")
os.makedirs(TP, exist_ok=True); os.makedirs(SD, exist_ok=True)
PAGE = "page-1412-hesco.png"
SRC7 = "/tmp/claude-0/cmp/base/texpages/page-7-barbarians-arizona.png"
TILES = {"side": (152, 451, 208, 509), "side2": (499, 229, 560, 296), "top": (96, 451, 153, 509)}
N = 1024; T = 512
GRID = 6                                     # Felder je Flaeche
WIRE = np.array([176, 178, 172], float)      # verzinkter Draht

# ------------------------------------------------------------------ Texturseite
src = Image.open(SRC7).convert("RGB")
page = np.zeros((N, N, 3), float); height = np.zeros((N, N), float); spec = np.full((N, N), 0.07)


_frng = np.random.RandomState(5)


def tile_img(box):
    """Gegengewicht-Kachel weich auf 512 vergroessern: die Vorlage ist 4-fach grob vergroessert (echte Aufloesung ~14 x 14) -> auf die
    echte Aufloesung zurueck, weich hochrechnen; dazu feine Vlies-Struktur (Fasern), damit es nicht verwaschen aussieht"""
    c = src.crop(box)
    w, h = c.size
    c = c.resize((max(2, w // 4), max(2, h // 4)), Image.BOX).resize((T, T), Image.BICUBIC).filter(ImageFilter.GaussianBlur(3.0))
    a = np.array(c).astype(float)
    n = _frng.rand(T // 2, T // 2)
    n = np.array(Image.fromarray((n * 255).astype(np.uint8)).resize((T, T), Image.BILINEAR)).astype(float) / 255.0
    fib = np.array(Image.fromarray((_frng.rand(T, T) * 255).astype(np.uint8)).filter(ImageFilter.GaussianBlur(0.7))).astype(float) / 255.0
    return a * (0.90 + 0.10 * n + 0.10 * (fib - 0.5))[..., None]


def mesh(a, x0, y0, seed):
    """Hesco-Gitter auf eine Flaeche (512 x 512 ab x0, y0) malen + Hoehe/Glanz dazu"""
    yy, xx = np.mgrid[0:T, 0:T].astype(float)
    per = T / GRID
    # Kissen: das Vlies woelbt sich zwischen den Draehten etwas nach aussen
    cx = (xx % per) / per - 0.5; cy = (yy % per) / per - 0.5
    pillow = (np.cos(cx * np.pi) * np.cos(cy * np.pi)) ** 0.8
    a *= (0.90 + 0.14 * pillow)[..., None]                                   # Mitte etwas heller, an den Draehten dunkler
    h = 0.45 * pillow
    dx = np.minimum(xx % per, per - xx % per); dy = np.minimum(yy % per, per - yy % per)
    w = 3.2                                                                 # Drahtstaerke (Texel)
    wire = np.clip(1.0 - np.minimum(dx, dy) / w, 0, 1) ** 0.7
    # Schlagschatten rechts unter den Draehten
    sx = np.minimum((xx - 4) % per, per - (xx - 4) % per); sy = np.minimum((yy - 4) % per, per - (yy - 4) % per)
    shadow = np.clip(1.0 - np.minimum(sx, sy) / (w + 2.5), 0, 1) * (1 - wire)
    a *= (1.0 - 0.38 * shadow)[..., None]
    # Spiral-Scharniere an der linken/rechten Kante (Zellverbindung)
    edge = np.minimum(xx, T - 1 - xx)
    coil = (edge < 10) & (((yy + seed * 7) % 18) < 10)
    a[coil] = a[coil] * 0.35 + WIRE * 0.65 * 0.85
    h = np.where(coil, 1.2, h)
    shine = 0.85 + 0.15 * np.sin(xx * 0.9 + yy * 1.3 + seed)
    a = a * (1 - wire[..., None]) + (WIRE * shine[..., None]) * wire[..., None]
    h = np.maximum(h, 1.6 * wire)
    page[y0:y0 + T, x0:x0 + T] = a
    height[y0:y0 + T, x0:x0 + T] = h
    spec[y0:y0 + T, x0:x0 + T] = np.maximum(0.07 + 0.05 * pillow, 0.62 * wire + 0.5 * coil)


mesh(tile_img(TILES["side"]), 0, 0, 1)                 # Seite A
mesh(tile_img(TILES["side2"]), T, 0, 2)                # Seite B
# Erde (Erdhaufen-Textur) - nahtlos 2 x 2 auf 512
e = np.array(TX.earth().convert("RGB")).astype(float)
e2 = np.tile(e, (2, 2, 1))
page[T:N, 0:T] = np.array(Image.fromarray(np.clip(e2, 0, 255).astype(np.uint8)).resize((T, T), Image.BICUBIC)).astype(float)
el = page[T:N, 0:T].mean(2)
height[T:N, 0:T] = (el - el.mean()) / (el.std() + 1e-6) * 0.35             # Kluten leicht plastisch
# Innenwand (Vlies ohne Gitter, nur Rand-Draht) und Rand (Draht-Grau)
inner = tile_img(TILES["top"]) * 0.82
page[T:N, T:N] = inner
page[N - 40:N, N - 40:N] = WIRE * 0.9; spec[N - 40:N, N - 40:N] = 0.6
Image.fromarray(np.clip(page, 0, 255).astype(np.uint8), "RGB").save(os.path.join(TP, PAGE))
f = 1.0
nrm = G.normal_from_height(G.blur(height, 0.8), 2.2, f)
G.save_rgb(os.path.join(TP, PAGE[:-4] + "_nm.png"), nrm)
G.save_gray(os.path.join(TP, PAGE[:-4] + "_sm.png"), spec)


def uvr(x0, y0, x1, y1):
    """Texel-Rechteck -> (u0, v0, u1, v1)"""
    return ((x0 + 1.5) / N, (y0 + 1.5) / N, (x1 - 1.5) / N, (y1 - 1.5) / N)


SIDE = [uvr(0, 0, T, T), uvr(T, 0, N, T)]
EARTH = uvr(0, T, T, N)
INNER = uvr(T, T, N - 40, N - 40)
RIM = uvr(N - 36, N - 36, N - 4, N - 4)


# ------------------------------------------------------------------ Modelle
class Model:
    def __init__(self):
        self.pts = []; self.pol = []

    def p(self, v):
        self.pts.append(tuple(float(c) for c in v)); return len(self.pts) - 1

    def quad(self, A, B, C, D, uv, out, flip=False):
        """Viereck A-B-C-D (gegen den Uhrzeigersinn von aussen), uv = (u0, v0, u1, v1): A unten links ... D oben links"""
        u0, v0, u1, v1 = uv
        if flip: u0, u1 = u1, u0
        ids = [self.p(A), self.p(B), self.p(C), self.p(D)]
        tex = [(u0, v1), (u1, v1), (u1, v0), (u0, v0)]
        for (i, j, k) in ((0, 1, 2), (0, 2, 3)):
            P0, P1, P2 = (np.array(self.pts[ids[q]]) for q in (i, j, k))
            if np.dot(np.cross(P1 - P0, P2 - P0), out) < 0: j, k = k, j
            self.pol.append((ids[i], ids[j], ids[k], tex[i], tex[j], tex[k]))

    def text(self):
        o = ["PIE 3", "TYPE 200", "TEXTURE 0 %s 0 0" % PAGE, "NORMALMAP 0 %s" % (PAGE[:-4] + "_nm.png"),
             "SPECULARMAP 0 %s" % (PAGE[:-4] + "_sm.png"), "LEVELS 1", "LEVEL 1", "POINTS %d" % len(self.pts)]
        o += ["\t%.3f %.3f %.3f" % p for p in self.pts]
        o.append("POLYGONS %d" % len(self.pol))
        for (a, b, c, ta, tb, tc) in self.pol:
            o.append("\t200 3 %d %d %d %.6f %.6f %.6f %.6f %.6f %.6f" % (a, b, c, ta[0], ta[1], tb[0], tb[1], tc[0], tc[1]))
        return "\n".join(o) + "\n"


H1 = 19.0                    # Hoehe je Lage
HALF = 9.0                   # halbe Tiefe (18)
C = 9.5                      # halbe Breite der Mittelzelle
LEN = 64.0                   # halbes Feld
RIM_W = 0.8                  # Korbwand oben
FILL = 0.95                  # Erde bis 95 % der Hoehe


def cell(m, x0, x1, z0, z1, layer, hidden, rng):
    """eine Zelle (Quader); hidden = Seiten, die an eine Nachbarzelle stossen ('+x','-x','+z','-z')"""
    y0, y1 = layer * H1, (layer + 1) * H1
    sv = SIDE[rng.randint(2)]; fl = bool(rng.randint(2))
    if "-z" not in hidden: m.quad((x1, y0, z0), (x0, y0, z0), (x0, y1, z0), (x1, y1, z0), sv, (0, 0, -1), fl)
    if "+z" not in hidden: m.quad((x0, y0, z1), (x1, y0, z1), (x1, y1, z1), (x0, y1, z1), sv, (0, 0, 1), not fl)
    if "-x" not in hidden: m.quad((x0, y0, z0), (x0, y0, z1), (x0, y1, z1), (x0, y1, z0), sv, (-1, 0, 0), fl)
    if "+x" not in hidden: m.quad((x1, y0, z1), (x1, y0, z0), (x1, y1, z0), (x1, y1, z1), sv, (1, 0, 0), not fl)
    if layer == 0: return
    # obere Lage: duenner Rand, Innenwaende bis zur Erde, Erde 95 % hoch, Mitte leicht aufgewoelbt
    r = RIM_W; ye = y0 + FILL * H1
    ix0, ix1, iz0, iz1 = x0 + r, x1 - r, z0 + r, z1 - r
    up = (0, 1, 0)
    m.quad((x0, y1, z0), (x1, y1, z0), (ix1, y1, iz0), (ix0, y1, iz0), RIM, up)
    m.quad((x1, y1, z0), (x1, y1, z1), (ix1, y1, iz1), (ix1, y1, iz0), RIM, up)
    m.quad((x1, y1, z1), (x0, y1, z1), (ix0, y1, iz1), (ix1, y1, iz1), RIM, up)
    m.quad((x0, y1, z1), (x0, y1, z0), (ix0, y1, iz0), (ix0, y1, iz1), RIM, up)
    m.quad((ix0, ye, iz0), (ix1, ye, iz0), (ix1, y1, iz0), (ix0, y1, iz0), INNER, (0, 0, 1))
    m.quad((ix1, ye, iz1), (ix0, ye, iz1), (ix0, y1, iz1), (ix1, y1, iz1), INNER, (0, 0, -1))
    m.quad((ix0, ye, iz1), (ix0, ye, iz0), (ix0, y1, iz0), (ix0, y1, iz1), INNER, (1, 0, 0))
    m.quad((ix1, ye, iz0), (ix1, ye, iz1), (ix1, y1, iz1), (ix1, y1, iz0), INNER, (-1, 0, 0))
    # Erde: vier Dreiecke zur leicht erhoehten Mitte
    u0, v0, u1, v1 = EARTH
    cxm, czm = (ix0 + ix1) / 2, (iz0 + iz1) / 2
    top = ye + 0.55 + 0.25 * rng.rand()
    corners = [(ix0, iz0), (ix1, iz0), (ix1, iz1), (ix0, iz1)]
    sx = (u1 - u0) / 40.0; sz = (v1 - v0) / 40.0                       # Erde in Weltgroesse (40 Einheiten je Kachel)
    ou, ov = u0 + (u1 - u0 - 20 * sx) * rng.rand(), v0 + (v1 - v0 - 20 * sz) * rng.rand()
    tuv = lambda x, z: (ou + (x - ix0) * sx, ov + (z - iz0) * sz)
    cid = m.p((cxm, top, czm))
    for k in range(4):
        (xa, za), (xb, zb) = corners[k], corners[(k + 1) % 4]
        a, b = m.p((xa, ye, za)), m.p((xb, ye, zb))
        P0, P1, P2 = np.array(m.pts[a]), np.array(m.pts[b]), np.array(m.pts[cid])
        tri = (a, b, cid) if np.cross(P1 - P0, P2 - P0)[1] > 0 else (a, cid, b)
        m.pol.append((tri[0], tri[1], tri[2], tuv(*m.pts[tri[0]][::2]), tuv(*m.pts[tri[1]][::2]), tuv(*m.pts[tri[2]][::2])))


def build(arms, seed):
    m = Model(); rng = np.random.RandomState(seed)
    ncell = 3; step = (LEN - C) / ncell
    for layer in (0, 1):
        hid = set(arms)
        cell(m, -C, C, -HALF, HALF, layer, {a.replace("x", "x") for a in hid}, rng)
        for arm in arms:
            for i in range(ncell):
                a0, a1 = C + i * step, C + (i + 1) * step
                inner_side = {"+x": "-x", "-x": "+x", "+z": "-z", "-z": "+z"}[arm]
                hidden = {inner_side} | ({arm} if i < ncell - 1 else set())
                if arm == "+x": cell(m, a0, a1, -HALF, HALF, layer, hidden, rng)
                if arm == "-x": cell(m, -a1, -a0, -HALF, HALF, layer, hidden, rng)
                if arm == "+z": cell(m, -HALF, HALF, a0, a1, layer, hidden, rng)
                if arm == "-z": cell(m, -HALF, HALF, -a1, -a0, layer, hidden, rng)
    return m


MODELS = {"hesco_h.pie": ("-x", "+x"), "hesco_x.pie": ("-x", "+x", "+z", "-z"), "hesco_t.pie": ("-x", "+x", "+z"), "hesco_l.pie": ("-x", "+z")}
for k, (name, arms) in enumerate(MODELS.items()):
    m = build(arms, 31 + k)
    open(os.path.join(SD, name), "w", encoding="latin-1", newline="").write(m.text())

# ------------------------------------------------------------------ Werte
sp = os.path.join(OUT, "stats", "structure.json"); st = json.load(open(sp, encoding="utf-8"))
e = dict(st.get("A0BaBaSandbagWall") or st["A0BaBaHorizontalWall"])
e.update({"id": "A0HescoWall", "name": "Hesco Barrier", "structureModel": list(MODELS),
          "hitpoints": 360, "armour": 13, "thermal": 12, "buildPower": 18, "buildPoints": 30, "strength": "MEDIUM", "height": 2})
st["A0HescoWall"] = e
json.dump(st, open(sp, "w", encoding="utf-8"), indent="\t", sort_keys=True)
rp = os.path.join(OUT, "stats", "research.json"); rs = json.load(open(rp, encoding="utf-8"))
res = rs["R-Sys-Spade1Mk1"]["resultStructures"]
if "A0HescoWall" not in res: res.append("A0HescoWall")
json.dump(rs, open(rp, "w", encoding="utf-8"), indent="\t", sort_keys=True)
print("Hesco-Barriere: 4 Modelle (2 Lagen Kran-Gegengewicht-Zellen mit Drahtgitter, Erde 95 %%), Struktur A0HescoWall, Seite %s (+_nm/_sm)" % PAGE)
