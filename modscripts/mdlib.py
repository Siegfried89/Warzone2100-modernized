"""mdlib.py - gemeinsame Werkzeuge fuer die Mayday-Nachbauten (mdprops.py, mdbuild.py; mdwall.py hat seine eigenen):
Netz mit Normalen-Ausrichtung, Texturatlas, PIE-Ausgabe, Vorschau in der Mayday-Projektion (Sprite-Vergleich) und in WZ-Sicht,
kachelbares Rauschen. Plan-Koordinaten: x Osten, z Norden, h Hoehe (1 = eine Kachel); PIE: (x, h, z) * 128."""
import math, os, io, zipfile
import numpy as np
from PIL import Image

ART = "/tmp/claude-0/-home-claude/1c8660c5-3dac-580f-a12d-a5b3caf5a113/scratchpad/mayart/out/Einzelbilder.zip"   # nur Vorlage, nie im Paket


def pie(v):
    return (v[0], v[2], v[1])


class Atlas:
    def __init__(self, w, h, reg):
        self.w, self.h, self.reg = w, h, dict(reg)

    def uv(self, mat, u, v):
        x0, y0, w, h = self.reg[mat]
        u = min(max(u, 0.0), 1.0); v = min(max(v, 0.0), 1.0)
        return ((x0 + 1.5 + u * (w - 3)) / self.w, (y0 + 1.5 + v * (h - 3)) / self.h)

    def put(self, T, mat, img):
        x0, y0, w, h = self.reg[mat]
        T[y0:y0 + h, x0:x0 + w] = img


class Mesh:
    def __init__(self):
        self.tris = []

    def tri(self, a, b, c, ta, tb, tc, out=None):
        a, b, c = tuple(map(float, a)), tuple(map(float, b)), tuple(map(float, c))
        if out is not None:
            n = np.cross(np.subtract(pie(b), pie(a)), np.subtract(pie(c), pie(a)))
            if float(np.dot(n, pie(out))) < 0: b, c, tb, tc = c, b, tc, tb
        self.tris.append(((a, b, c), (ta, tb, tc)))

    def quad(self, a, b, c, d, ta, tb, tc, td, out=None):
        self.tri(a, b, c, ta, tb, tc, out); self.tri(a, c, d, ta, tc, td, out)

    def both(self, a, b, c, d, ta, tb, tc, td):
        self.tri(a, b, c, ta, tb, tc); self.tri(a, c, d, ta, tc, td)
        self.tri(a, c, b, ta, tc, tb); self.tri(a, d, c, ta, td, tc)

    def add(self, other):
        self.tris += other.tris

    def transformed(self, f):
        M = Mesh(); M.tris = [(tuple(f(v) for v in tr), t) for tr, t in self.tris]; return M


def rot_z(v, ang, c=(0.0, 0.0)):
    """um die Hochachse drehen (gegen den Uhrzeigersinn von oben, Norden oben)"""
    x, z, h = v; ca, sa = math.cos(ang), math.sin(ang)
    x, z = x - c[0], z - c[1]
    return (c[0] + x * ca - z * sa, c[1] + x * sa + z * ca, h)


def earclip(poly):
    idx = list(range(len(poly)))
    area = sum(poly[i][0] * poly[(i + 1) % len(poly)][1] - poly[(i + 1) % len(poly)][0] * poly[i][1] for i in range(len(poly)))
    ccw = area > 0
    out = []
    def cross(o, a, b): return (a[0] - o[0]) * (b[1] - o[1]) - (a[1] - o[1]) * (b[0] - o[0])
    guard = 0
    while len(idx) > 3 and guard < 5000:
        guard += 1; found = False
        for k in range(len(idx)):
            i0, i1, i2 = idx[k - 1], idx[k], idx[(k + 1) % len(idx)]
            a, b, c = poly[i0], poly[i1], poly[i2]
            cr = cross(a, b, c)
            if (cr <= 1e-12) if ccw else (cr >= -1e-12): continue
            inside = False
            for j in idx:
                if j in (i0, i1, i2): continue
                p = poly[j]
                d1, d2, d3 = cross(a, b, p), cross(b, c, p), cross(c, a, p)
                if ccw and d1 >= -1e-12 and d2 >= -1e-12 and d3 >= -1e-12: inside = True; break
                if not ccw and d1 <= 1e-12 and d2 <= 1e-12 and d3 <= 1e-12: inside = True; break
            if inside: continue
            out.append((i0, i1, i2)); idx.pop(k); found = True; break
        if not found: break
    if len(idx) == 3: out.append(tuple(idx))
    return out


def write_pie(M, path, page, extra_maps=()):
    pts = []; idx = {}; polys = []; norms = []
    def vid(v):
        key = tuple(round(c * 128, 3) for c in v)
        if key not in idx: idx[key] = len(pts); pts.append(key)
        return idx[key]
    for (a, b, c), (ta, tb, tc) in M.tris:
        A_, B_, C_ = pie(a), pie(b), pie(c)
        n = np.cross(np.subtract(B_, A_), np.subtract(C_, A_)); ln = np.linalg.norm(n)
        if ln < 1e-12: continue
        i, j, k = vid(A_), vid(B_), vid(C_)
        if len({i, j, k}) < 3: continue
        polys.append((i, j, k, ta, tb, tc)); norms.append(n / ln)
    L = ["PIE 3", "TYPE 200", "TEXTURE 0 %s 0 0" % page] + list(extra_maps) + ["LEVELS 1", "LEVEL 1", "POINTS %d" % len(pts)]
    L += ["\t%s %s %s" % tuple(("%.3f" % c).rstrip("0").rstrip(".") for c in p) for p in pts]
    L.append("NORMALS %d" % len(polys))
    L += ["\t" + " ".join("%.4f %.4f %.4f" % tuple(n) for _ in range(3)) for n in norms]
    L.append("POLYGONS %d" % len(polys))
    for (i, j, k, ta, tb, tc) in polys:
        L.append("\t200 3 %d %d %d %.5f %.5f %.5f %.5f %.5f %.5f" % (i, j, k, ta[0], ta[1], tb[0], tb[1], tc[0], tc[1]))
    open(path, "w", encoding="latin-1", newline="\n").write("\n".join(L) + "\n")
    return len(pts), len(polys)


# ---------------------------------------------------------------- Rauschen
def pnoise(h, w, cy, cx, seed):
    r = np.random.RandomState(seed); g = r.rand(max(cy, 1), max(cx, 1)); cy, cx = g.shape
    ys = np.arange(h) * cy / h; xs = np.arange(w) * cx / w
    y0 = np.floor(ys).astype(int); x0 = np.floor(xs).astype(int)
    fy = (ys - y0)[:, None]; fx = (xs - x0)[None, :]
    fy = fy * fy * (3 - 2 * fy); fx = fx * fx * (3 - 2 * fx)
    y1 = (y0 + 1) % cy; x1 = (x0 + 1) % cx; y0 = y0 % cy; x0 = x0 % cx
    a = g[np.ix_(y0, x0)]; b = g[np.ix_(y0, x1)]; c = g[np.ix_(y1, x0)]; d = g[np.ix_(y1, x1)]
    return (a * (1 - fx) + b * fx) * (1 - fy) + (c * (1 - fx) + d * fx) * fy


def pfbm(h, w, seed, cells=(3, 8, 20, 48, 110), amps=(0.42, 0.28, 0.16, 0.09, 0.05)):
    return sum(a * (pnoise(h, w, int(round(c * h / w)) or 1, c, seed + i) - 0.5) for i, (c, a) in enumerate(zip(cells, amps)))


def surface(h, w, base, seed, mott=0.18, grain=0.14):
    """allgemeine koernige Oberflaeche (Beton, Plane, Blech), Pixelgroesse wie im Sprite"""
    base = np.array(base, float)[None, None, :]
    n = pfbm(h, w, seed, cells=(3, 8, 16, 32, 64, 128), amps=(0.30, 0.22, 0.18, 0.26, 0.14, 0.06))
    img = base * (1.0 + mott / 0.22 * n)[..., None]
    img *= (1.0 + grain * 1.6 * (np.random.RandomState(seed + 3).rand(h, w) - 0.5))[..., None]
    return img


# ---------------------------------------------------------------- Vorschau
def raster(img, zb, tris, proj, tex, shade):
    Hh, Ww = zb.shape
    tx = np.asarray(tex).astype(float); th, tw = tx.shape[:2]
    for (a, b, c), (ta, tb, tc) in tris:
        A_, B_, C_ = proj(a), proj(b), proj(c)
        pa, pb, pc = pie(a), pie(b), pie(c)
        n = np.cross(np.subtract(pb, pa), np.subtract(pc, pa)); nl = np.linalg.norm(n)
        if nl < 1e-12: continue
        n = n / nl
        sh = shade(n)
        if sh is None: continue
        xs = [A_[0], B_[0], C_[0]]; ys = [A_[1], B_[1], C_[1]]
        x0, x1 = int(max(0, math.floor(min(xs)))), int(min(Ww - 1, math.ceil(max(xs))))
        y0, y1 = int(max(0, math.floor(min(ys)))), int(min(Hh - 1, math.ceil(max(ys))))
        if x1 < x0 or y1 < y0: continue
        den = (B_[1] - C_[1]) * (A_[0] - C_[0]) + (C_[0] - B_[0]) * (A_[1] - C_[1])
        if abs(den) < 1e-12: continue
        gx, gy = np.meshgrid(np.arange(x0, x1 + 1) + 0.5, np.arange(y0, y1 + 1) + 0.5)
        w0 = ((B_[1] - C_[1]) * (gx - C_[0]) + (C_[0] - B_[0]) * (gy - C_[1])) / den
        w1 = ((C_[1] - A_[1]) * (gx - C_[0]) + (A_[0] - C_[0]) * (gy - C_[1])) / den
        w2 = 1 - w0 - w1
        m = (w0 >= -1e-4) & (w1 >= -1e-4) & (w2 >= -1e-4)
        if not m.any(): continue
        z = w0 * A_[2] + w1 * B_[2] + w2 * C_[2]
        u = w0 * ta[0] + w1 * tb[0] + w2 * tc[0]; v = w0 * ta[1] + w1 * tb[1] + w2 * tc[1]
        col = tx[np.clip((v * th).astype(int), 0, th - 1), np.clip((u * tw).astype(int), 0, tw - 1)][..., :3] * sh
        sub = zb[y0:y1 + 1, x0:x1 + 1]; ok = m & (z > sub)
        sub[ok] = z[ok]; img[y0:y1 + 1, x0:x1 + 1][ok] = col[ok]


def rotate(tris, quarter, off=(0.0, 0.0)):
    out = []
    for (a, b, c), t in tris:
        def tr(v):
            x, z, h = v
            for _ in range(quarter): x, z = -z, x
            return (x + off[0], z + off[1], h)
        out.append(((tr(a), tr(b), tr(c)), t))
    return out


MD_LIGHT = np.array([-0.40, -0.70, 0.60])


def mayday(tris, tex, quarter=0, S=8, size=64, cx=32.1, cy=44.1, Hz=39.2, bg=(70, 80, 100), mask=False):
    """Mayday-Projektion (abgemessen an der Betonmauer): X (32,16), Y (-32,16), Hoehe Hz px je Kachel; Blick von +X +Y"""
    img = np.zeros((size * S, size * S, 3)); img[:] = bg; zb = np.full((size * S, size * S), -1e9)
    L = MD_LIGHT / np.linalg.norm(MD_LIGHT); Lp = np.array(pie(L))
    view = np.array(pie((0.612, -0.612, 0.5)))
    def shade(n):
        if float(np.dot(n, view)) < -1e-6: return None
        return 0.24 + 0.76 * max(0.0, float(np.dot(n, Lp)))
    def proj(v):
        x, z, h = v; X, Y = x, -z
        return ((cx + 32 * X - 32 * Y) * S, (cy + 16 * X + 16 * Y - Hz * h) * S, X + Y + 0.816 * h)
    raster(img, zb, rotate(tris, quarter), proj, tex, shade)
    im = Image.fromarray(img.clip(0, 255).astype(np.uint8))
    return (im, zb > -1e8) if mask else im


_Z = None


def sprite_rgba(group, i):
    global _Z
    if _Z is None: _Z = zipfile.ZipFile(ART)
    names = sorted(n for n in _Z.namelist() if n.startswith(group + "_") and n.endswith(".png"))
    return np.asarray(Image.open(io.BytesIO(_Z.read(names[i]))).convert("RGBA"))


def sprite(group, i, S=8, bg=(70, 80, 100)):
    a = sprite_rgba(group, i); h, w = a.shape[:2]
    big = Image.new("RGBA", (w * S, h * S), bg + (255,)); big.alpha_composite(Image.fromarray(a).resize((w * S, h * S), Image.NEAREST))
    return big.convert("RGB")


def sprite_mask(group, i):
    """Objekt-Pixel ohne den gerasterten Schlagschatten (dunkle Pixel mit mindestens zwei durchsichtigen Nachbarn; die Schattenfarbe
    ist je Sprite verschieden)"""
    a = sprite_rgba(group, i)
    op = a[..., 3] > 0
    tr = (~op).astype(int)
    pad = np.pad(tr, 1, constant_values=1)
    nt = pad[:-2, 1:-1] + pad[2:, 1:-1] + pad[1:-1, :-2] + pad[1:-1, 2:]
    dark = a[..., :3].astype(int).sum(-1) < 60
    return op & ~(dark & (nt >= 2))


def wz_view(tris, tex, yaw=20, pitch=45, size=420, scale=300, cyf=0.6, bg=(58, 64, 82)):
    img = np.zeros((size, size, 3)); img[:] = bg; zb = np.full((size, size), -1e9)
    cy_, sy_ = math.cos(math.radians(yaw)), math.sin(math.radians(yaw)); cp, sp = math.cos(math.radians(pitch)), math.sin(math.radians(pitch))
    L = np.array(pie((-0.45, -0.55, 0.70))); L /= np.linalg.norm(L)
    view = np.array(pie((-cp * sy_, -cp * cy_, sp)))
    def shade(n):
        if float(np.dot(n, view)) < -1e-6: return None
        return 0.35 + 0.65 * max(0.0, float(np.dot(n, L)))
    def proj(v):
        x, z, h = v
        X = x * cy_ - z * sy_; Zd = x * sy_ + z * cy_
        Y = h * cp + Zd * sp; Dp = h * sp - Zd * cp
        return (size / 2 + X * scale, size * cyf - Y * scale, Dp)
    raster(img, zb, tris, proj, tex, shade)
    return Image.fromarray(img.clip(0, 255).astype(np.uint8))


def iou(model_mask, group, i, S):
    sm = np.kron(sprite_mask(group, i), np.ones((S, S), bool))
    return (model_mask & sm).sum() / max(1, (model_mask | sm).sum())


# ---------------------------------------------------------------- Ruinen (Truemmer-Bilder der Sprites: Gebaeude eingestuerzt)
def clip_below(M, h0, ax=0.0, az=0.0, noise=None):
    """alles oberhalb der (schraegen) Bruchkante h0 + ax*x + az*z weg; noise(x, z) verbeult die Kante"""
    def f(v): return v[2] - (h0 + ax * v[0] + az * v[1] + (noise(v[0], v[1]) if noise else 0.0))
    out = Mesh()
    for tr, tt in M.tris:
        poly = [(np.array(v, float), np.array(t, float)) for v, t in zip(tr, tt)]
        res = []
        for i in range(len(poly)):
            (pa, ta), (pb, tb) = poly[i], poly[(i + 1) % len(poly)]
            fa, fb = f(pa), f(pb)
            if fa <= 0: res.append((pa, ta))
            if (fa <= 0) != (fb <= 0):
                t = fa / (fa - fb); res.append((pa + (pb - pa) * t, ta + (tb - ta) * t))
        for i in range(1, len(res) - 1):
            out.tris.append(((tuple(res[0][0]), tuple(res[i][0]), tuple(res[i + 1][0])), (tuple(res[0][1]), tuple(res[i][1]), tuple(res[i + 1][1]))))
    return out


def double_sided(M):
    out = Mesh(); out.tris = list(M.tris) + [((a, c, b), (ta, tc, tb)) for (a, b, c), (ta, tb, tc) in M.tris]
    return out


def rubble(M, uv, mats, hx, hz, n, seed, hmax=0.12, cx=0.0, cz=0.0):
    """Schuttbrocken (gekippte Quader) in der Grundflaeche"""
    r = np.random.RandomState(seed)
    for _ in range(n):
        x, z = cx + r.uniform(-hx, hx), cz + r.uniform(-hz, hz)
        w, d, h = r.uniform(0.04, 0.16), r.uniform(0.04, 0.14), r.uniform(0.02, hmax)
        ang = r.uniform(0, math.pi); tilt = r.uniform(-0.35, 0.35)
        mat = mats[r.randint(len(mats))]
        c = [(-w, -d), (w, -d), (w, d), (-w, d)]
        def T(px, pz, ph):
            px, pz, ph = px, pz * math.cos(tilt) - ph * math.sin(tilt), pz * math.sin(tilt) + ph * math.cos(tilt)
            ca, sa = math.cos(ang), math.sin(ang)
            return (x + px * ca - pz * sa, z + px * sa + pz * ca, max(0.0, ph + h * 0.4))
        for k in range(4):
            a, b = c[k], c[(k + 1) % 4]
            M.quad(T(a[0], a[1], -h), T(b[0], b[1], -h), T(b[0], b[1], h), T(a[0], a[1], h), uv(mat, 0, 1), uv(mat, 1, 1), uv(mat, 1, 0), uv(mat, 0, 0),
                   out=tuple(np.subtract(T((a[0] + b[0]) / 2, (a[1] + b[1]) / 2, 0), T(0, 0, 0))))
        M.quad(T(-w, -d, h), T(w, -d, h), T(w, d, h), T(-w, d, h), uv(mat, 0, 0), uv(mat, 1, 0), uv(mat, 1, 1), uv(mat, 0, 1),
               out=tuple(np.subtract(T(0, 0, h + 1), T(0, 0, h))))


def ruin_feature(F, rid, pie_name, w, b):
    """Merkmal ModRuin_M_<Bauwerk> (Engine modruin nimmt es statt der allgemeinen Ruine)"""
    base = dict(F.get("ModRuin_%dx%d" % (min(max(w, 1), 3), min(max(b, 1), 3))) or F.get("ModRuin_1x1") or {})
    if not base:
        base = {"armour": 10, "damageable": 0, "hitpoints": 500, "infantryPassable": True, "lineOfSight": 0, "name": "Ruin", "startVisible": 0,
                "tileDraw": 1, "type": "BUILDING"}
    q = dict(base); q["id"] = "ModRuin_M_" + rid; q["model"] = pie_name; q["width"] = w; q["breadth"] = b
    F[q["id"]] = q


def mound(M, uv, mat, hx, hz, hm, seed, cx=0.0, cz=0.0, n=8):
    """Schutthaufen ueber der Grundflaeche (unregelmaessig, Rand am Boden)"""
    r = np.random.RandomState(seed)
    nzv = r.rand(n + 1, n + 1)
    def H(i, j):
        u, v = i / n * 2 - 1, j / n * 2 - 1
        e = max(0.0, 1.0 - (u * u + v * v) ** 1.2)
        return hm * e * (0.55 + 0.45 * nzv[i, j]) if 0 < i < n and 0 < j < n else 0.0
    P = lambda i, j: (cx + (i / n * 2 - 1) * hx, cz + (j / n * 2 - 1) * hz, H(i, j))
    for i in range(n):
        for j in range(n):
            a, b, c, d = P(i, j), P(i + 1, j), P(i + 1, j + 1), P(i, j + 1)
            M.quad(a, b, c, d, uv(mat, i / n, j / n), uv(mat, (i + 1) / n, j / n), uv(mat, (i + 1) / n, (j + 1) / n), uv(mat, i / n, (j + 1) / n), out=(0, 0, 1))


def soot(h, w, seed):
    """verkohlter Schutt: dunkel grau-braun, fleckig, vereinzelt Glut"""
    img = surface(h, w, (60, 52, 46), seed, mott=0.35, grain=0.35)
    r = np.random.RandomState(seed + 9)
    m = r.rand(h, w)
    img[m < 0.004] = (220, 110, 40); img[(m >= 0.004) & (m < 0.006)] = (255, 170, 60)
    img[(m > 0.97)] *= 1.8
    return img
