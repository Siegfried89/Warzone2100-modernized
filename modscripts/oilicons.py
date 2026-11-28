"""oilicons.py OUT - (Wunsch 21.11. 18:31 "die Oel-Uebersicht einfacher gestalten mit Icons im WZ-Stil und kuerzerer, aber immer noch
informativer Beschreibung, die Probleme schnell erkennen laesst ... generell mehr mit leicht verstaendlichen Bildern arbeiten").
Kleine Bilder der echten Spielmodelle (Oelturm, Pickup, Raffinerie, Oeltanker, Oellager, Kraftwerk, Umspannwerk, Solarpaneel,
Tankstelle) - schraeg von oben, beleuchtet, freigestellt mit dunklem Rand - als images/modoil.img (Reihenfolge = modoilui.cpp OI_*).
Laeuft NACH allen Modell-Skripten.   oilicons.py OUT"""
import sys, os, math
sys.path.insert(0, "/home/claude/w")
import numpy as np
from PIL import Image, ImageFilter
import pieview

OUT = sys.argv[1]
D = os.path.join(OUT, "images", "modoil")
os.makedirs(D, exist_ok=True)
pieview.TEAM = (0.55, 0.55, 0.58)   # neutrale Spielerfarbe (rot ist in der Anzeige fuer Probleme reserviert)
MODELS = [("derrick", "structs/blderik.pie"), ("pickup", "components/bodies/scavpick.pie"), ("refinery", "structs/scavrefinery.pie"),
          ("tanker", "components/bodies/scavtanker.pie"), ("store", "structs/oilstore.pie"), ("powergen", "structs/sc_blbrbgen_blpower0.pie"),
          ("substation", "structs/modsubstation.pie"), ("solar", "structs/mfs_x24.pie"), ("station", "structs/repair.pie")]
S = 224        # Rechengroesse (4x)
OUTS = 56      # Bildgroesse


def find(rel):
    p = os.path.join(OUT, rel)
    if os.path.exists(p):
        return p
    d, n = os.path.split(p)
    for f in os.listdir(d):
        if f.lower() == n.lower():
            return os.path.join(d, f)
    return None


def render(pts, polys, tex, yaw=-35.0, pitch=28.0):
    cy, sy = math.cos(math.radians(yaw)), math.sin(math.radians(yaw))
    cp, sp = math.cos(math.radians(pitch)), math.sin(math.radians(pitch))
    Ry = np.array([[cy, 0, sy], [0, 1, 0], [-sy, 0, cy]])
    Rx = np.array([[1, 0, 0], [0, cp, -sp], [0, sp, cp]])
    P = (Rx @ Ry @ pts.T).T
    mn = P[:, :2].min(0); mx = P[:, :2].max(0)
    sc = 0.86 * S / max(mx[0] - mn[0], mx[1] - mn[1], 1e-6)
    ctr = (mn + mx) / 2
    X = (P[:, 0] - ctr[0]) * sc + S / 2; Y = S / 2 - (P[:, 1] - ctr[1]) * sc; Z = P[:, 2]
    img = np.zeros((S, S, 4), np.float32)
    zb = np.full((S, S), 1e9)
    L = np.array([-0.45, 0.75, -0.5]); L /= np.linalg.norm(L)
    for idx, uv in polys:
        for a in range(1, len(idx) - 1):
            tri = [0, a, a + 1]
            ii = [idx[j] for j in tri]
            vx = X[ii]; vy = Y[ii]; vz = Z[ii]
            A, B, C = P[ii[0]], P[ii[1]], P[ii[2]]
            n = np.cross(B - A, C - A); nl = np.linalg.norm(n)
            if nl < 1e-9: continue
            n /= nl
            if n[2] > 0: n = -n
            shade = 0.5 + 0.6 * max(0.0, float(np.dot(n, L)))
            u = np.array([uv[j][0] for j in tri]); v = np.array([uv[j][1] for j in tri])
            x0, x1 = int(max(0, math.floor(vx.min()))), int(min(S - 1, math.ceil(vx.max())))
            y0, y1 = int(max(0, math.floor(vy.min()))), int(min(S - 1, math.ceil(vy.max())))
            if x1 < x0 or y1 < y0: continue
            den = (vy[1] - vy[2]) * (vx[0] - vx[2]) + (vx[2] - vx[1]) * (vy[0] - vy[2])
            if abs(den) < 1e-9: continue
            gx, gy = np.meshgrid(np.arange(x0, x1 + 1) + 0.5, np.arange(y0, y1 + 1) + 0.5)
            w0 = ((vy[1] - vy[2]) * (gx - vx[2]) + (vx[2] - vx[1]) * (gy - vy[2])) / den
            w1 = ((vy[2] - vy[0]) * (gx - vx[2]) + (vx[0] - vx[2]) * (gy - vy[2])) / den
            w2 = 1 - w0 - w1
            m = (w0 >= -1e-4) & (w1 >= -1e-4) & (w2 >= -1e-4)
            if not m.any(): continue
            z = w0 * vz[0] + w1 * vz[1] + w2 * vz[2]
            uu = w0 * u[0] + w1 * u[1] + w2 * u[2]; vv = w0 * v[0] + w1 * v[1] + w2 * v[2]
            if tex is not None:
                h, w = tex.shape[:2]
                col = tex[np.clip((vv * h).astype(int), 0, h - 1), np.clip((uu * w).astype(int), 0, w - 1)].astype(np.float32)
            else:
                col = np.zeros(uu.shape + (4,), np.float32); col[..., :3] = 170; col[..., 3] = 255
            sub = zb[y0:y1 + 1, x0:x1 + 1]
            ok = m & (z < sub) & (col[..., 3] > 40)
            sub[ok] = z[ok]
            im = img[y0:y1 + 1, x0:x1 + 1]
            c = col[..., :3] * shade
            im[ok, :3] = c[ok]; im[ok, 3] = 255
    return img


names = []
for key, rel in MODELS:
    p = find(rel)
    if p is None:
        print("FEHLT Modell", rel); continue
    pieview.LVL = 0 if key == "derrick" else 1   # Oelturm: Sockel + Turm + Pumpe sind eigene Ebenen
    pts, polys, tex, page = pieview.load_pie(OUT, p)
    if tex is None and page:
        for d in (os.path.join(OUT, "texpages"), "/home/claude/w/tex/texpages", "/tmp/claude-0/cmp/base/texpages", "/tmp/claude-0/cmp/mp/texpages"):
            f = os.path.join(d, page)
            if os.path.exists(f):
                tex = np.array(Image.open(f).convert("RGBA")); break
        if tex is None: print("Textur fehlt:", page)
    img = render(pts, polys, tex)
    # etwas kraeftiger und heller (kleine Bilder wirken sonst matt)
    rgb = np.clip(img[..., :3] * 1.12 + 6, 0, 255)
    l = rgb.mean(axis=2, keepdims=True); rgb = np.clip(l + (rgb - l) * 1.2, 0, 255)
    im = Image.fromarray(np.dstack([rgb, img[..., 3]]).astype(np.uint8), "RGBA")
    # dunkler Rand fuer die Lesbarkeit auf jedem Hintergrund
    a = im.getchannel("A")
    halo = a.filter(ImageFilter.MaxFilter(9)).filter(ImageFilter.GaussianBlur(2))
    base = Image.new("RGBA", im.size, (4, 6, 12, 0)); base.putalpha(halo.point(lambda v: min(255, int(v * 0.9))))
    base.alpha_composite(im)
    base = base.resize((OUTS, OUTS), Image.LANCZOS)
    base.save(os.path.join(D, "oi_%s.png" % key)); names.append("oi_%s.png" % key)
open(os.path.join(OUT, "images", "modoil.img"), "w", newline="\n").write("".join("0,0,%s\n" % n for n in names))
print("Oel-Symbole: %d Bilder" % len(names))
