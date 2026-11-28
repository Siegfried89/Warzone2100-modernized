"""mechwhite.py OUT - (Wunsch 19.11. 20:53) Battle Mechs wieder als NRS-Mech (mechs.py, Bild 2 des Nutzers), aber:
 - Farben der Mad Cat (Nebelparder): grauweisse Panzerung, rote Akzente, dunkelgraue Mechanik - auf Torso, Beinen und Laser-Gondeln
   (eigene Textur-Seiten, keine Teamfarbe mehr); die Schulter-Raketenwerfer bleiben wie sie sind ("die sind ok so")
 - vorn auf dem Torso ein Cockpit mit Scheiben (Frontscheiben, Seitenfenster, Rahmen)
 - Laser: tiefer, an zwei Armen, die von der Schulter erst wenig nach aussen und dann nach unten gehen; die Laser haengen an deren Ende
   (zwei Muendungen = zwei Anschluesse der Waffe; Platz 1 = Arme, Plaetze 2+3 = Schulter-Raketenwerfer - mehr als 3 Waffen kennt WZ nicht)
 - Gang nach Strecke (gaitStride) fuer den NRS-Laufzyklus (8 Bilder, ca. 50 Einheiten je Zyklus) -> Fuesse rutschen weniger
 - GDI Juggernaut behaelt die alten schwarzen Beine (eigener Rumpf MechBodyGDI)
Ersetzt battlemech.py (eigener Entwurf vom 19.11. 17:34, laut Nutzer nicht mehr benutzen). Laeuft NACH juggernaut.py."""
import sys, os, re, json, colorsys
import numpy as np
from PIL import Image, ImageDraw

OUT = sys.argv[1]
ST = os.path.join(OUT, "stats"); TP = os.path.join(OUT, "texpages")
BD = os.path.join(OUT, "components", "bodies"); WD = os.path.join(OUT, "components", "weapons")
BASE_TP = "/tmp/claude-0/cmp/base/texpages"
J = lambda n: json.load(open(os.path.join(ST, n + ".json"), encoding="utf-8"))
def W(n, d): json.dump(d, open(os.path.join(ST, n + ".json"), "w", encoding="utf-8"), indent="\t", sort_keys=True)

PG_LEGS, PG_TORSO, PG_LAS = "page-1421-bmechlegs.png", "page-1422-bmechtorso.png", "page-1423-bmechlas.png"
WHITE = np.array([206, 208, 204], float)
RED = np.array([168, 30, 28], float)


# ------------------------------------------------------------------ PIE 2 (Dreiecke) lesen / schreiben
def parse(text):
    """alle Ebenen: [(Punkte, Polygone[(flag, idx, uv)], Anschluesse, Rest-Zeilen)]; Kopf bis LEVELS"""
    t = text.replace("\r", "").split("\n")
    head, levels, cur, i = [], [], None, 0
    while i < len(t):
        w = t[i].split()
        if w and w[0] == "LEVEL":
            cur = {"pts": [], "polys": [], "conn": [], "rest": []}; levels.append(cur)
        elif cur is None:
            head.append(t[i])
        elif w and w[0] == "POINTS":
            n = int(w[1]); cur["pts"] = [[float(v) for v in t[i + 1 + k].split()[:3]] for k in range(n)]; i += n
        elif w and w[0] == "POLYGONS":
            n = int(w[1])
            for k in range(n):
                v = t[i + 1 + k].split(); nv = int(v[1])
                cur["polys"].append((v[0], [int(x) for x in v[2:2 + nv]], [float(x) for x in v[2 + nv:2 + 3 * nv]]))
            i += n
        elif w and w[0] == "CONNECTORS":
            n = int(w[1]); cur["conn"] = [[float(v) for v in t[i + 1 + k].split()[:3]] for k in range(n)]; i += n
        elif w:
            cur["rest"].append(t[i])
            if w[0] == "ANIMOBJECT":
                n = int(w[3]); cur["rest"] += t[i + 1:i + 1 + n]; i += n
        i += 1
    return head, levels


def fmt(v):
    s = ("%.2f" % v).rstrip("0").rstrip(".")
    return "0" if s in ("-0", "") else s


def write(path, head, levels):
    L = [h for h in head if h.strip()]
    for k, lv in enumerate(levels):
        L.append("LEVEL %d" % (k + 1))
        L.append("POINTS %d" % len(lv["pts"]))
        L += ["\t" + " ".join(fmt(c) for c in p) for p in lv["pts"]]
        L.append("POLYGONS %d" % len(lv["polys"]))
        for fl, idx, uv in lv["polys"]:
            L.append("\t%s %d %s %s" % (fl, len(idx), " ".join(map(str, idx)), " ".join(fmt(u) for u in uv)))
        if lv["conn"]:
            L.append("CONNECTORS %d" % len(lv["conn"]))
            L += ["\t" + " ".join(fmt(c) for c in p) for p in lv["conn"]]
        L += lv["rest"]
    open(path, "w", encoding="latin-1", newline="\n").write("\n".join(L) + "\n")


# ------------------------------------------------------------------ Textur: benutzte Flaechen finden, umfaerben, Felder anlegen
def used_mask(size, levels, unit=256.0):
    m = Image.new("L", size, 0); d = ImageDraw.Draw(m)
    sx, sy = size[0] / unit, size[1] / unit
    for lv in levels:
        for fl, idx, uv in lv["polys"]:
            q = [(uv[2 * k] * sx, uv[2 * k + 1] * sy) for k in range(len(idx))]
            d.polygon(q, fill=255, outline=255)
    a = np.array(m) > 0
    # 2 Pixel Rand (Filterung)
    b = a.copy()
    for dy in (-2, -1, 0, 1, 2):
        for dx in (-2, -1, 0, 1, 2):
            b |= np.roll(np.roll(a, dy, 0), dx, 1)
    return b


def recolor(img, mask, scheme):
    a = np.array(img.convert("RGBA")).astype(float)
    rgb = a[..., :3] / 255.0
    mx, mn = rgb.max(-1), rgb.min(-1)
    sat = np.where(mx > 1e-6, (mx - mn) / np.maximum(mx, 1e-6), 0)
    hue = np.zeros_like(mx)
    r, g, b = rgb[..., 0], rgb[..., 1], rgb[..., 2]
    d = np.maximum(mx - mn, 1e-6)
    hue = np.where(mx == r, ((g - b) / d) % 6, np.where(mx == g, (b - r) / d + 2, (r - g) / d + 4)) * 60.0
    lum = 0.3 * r + 0.59 * g + 0.11 * b
    out = scheme(rgb * 255.0, hue, sat, lum)
    a[..., :3] = np.where(mask[..., None], out, a[..., :3])
    a[..., 3] = np.where(mask, 255, a[..., 3])
    return Image.fromarray(np.clip(a, 0, 255).astype(np.uint8), "RGBA")


def scheme_torso(rgb, hue, sat, lum):
    out = rgb.copy()
    coloured = sat > 0.22
    teal = coloured & (hue > 90) & (hue < 260)              # Teamfarben-Platten (tuerkis/blau/gruen) -> grauweisse Panzerung
    gold = coloured & (hue >= 20) & (hue <= 90)              # gelb/gold -> rot
    red = coloured & ((hue < 20) | (hue >= 300))
    grey = ~coloured
    k = np.clip((lum - 0.15) / 0.6, 0, 1)[..., None]
    out = np.where(teal[..., None], WHITE * (0.70 + 0.32 * k), out)
    out = np.where(gold[..., None], RED * (0.65 + 0.55 * k), out)
    out = np.where(red[..., None], RED * (0.75 + 0.45 * np.clip(lum / 0.45, 0, 1))[..., None], out)
    # helle graue Flaechen -> grauweiss, dunkle bleiben dunkelgrau (Mechanik)
    light = grey & (lum > 0.16)
    out = np.where(light[..., None], WHITE * (0.66 + 0.36 * np.clip((lum - 0.16) / 0.55, 0, 1))[..., None], out)
    out = np.where((grey & ~light)[..., None], rgb * 0.9 + 22.0, out)
    return out


def scheme_legs(rgb, hue, sat, lum):
    # die Beine (WZ-Laufwerksseite, fast nur grau/schwarz): heller grauweiss, Gelenke/Schatten bleiben dunkler
    v = 92.0 + 0.78 * rgb.mean(-1)
    out = np.stack([v * 1.0, v * 1.005, v * 0.985], -1)
    coloured = sat > 0.35
    red = coloured & ((hue < 25) | (hue >= 300))
    out = np.where(red[..., None], RED * (0.8 + 0.4 * lum[..., None]), out)
    return out


def scheme_las(rgb, hue, sat, lum):
    v = 64.0 + 0.8 * rgb.mean(-1)
    out = np.stack([v, v * 1.005, v * 0.985], -1)
    coloured = sat > 0.3
    red = coloured & ((hue < 25) | (hue >= 300))
    out = np.where(red[..., None], RED * (0.8 + 0.4 * lum[..., None]), out)
    return out


def free_rect(mask, w, h, step=4):
    """freies Rechteck (ausserhalb der benutzten Flaechen) suchen; Pixel"""
    H, Wd = mask.shape
    integ = np.pad(mask.astype(np.int32).cumsum(0).cumsum(1), ((1, 0), (1, 0)))
    for y in range(4, H - h - 4, step):
        for x in range(4, Wd - w - 4, step):
            s = integ[y + h + 4, x + w + 4] - integ[y - 4, x + w + 4] - integ[y + h + 4, x - 4] + integ[y - 4, x - 4]
            if s == 0:
                return x, y
    raise RuntimeError("kein freier Platz %dx%d" % (w, h))


def paint_patches(img, mask, patches, unit):
    """patches: name -> (w, h, Malfunktion(arr w,h)); traegt sie in freie Stellen ein, gibt UV-Rechtecke (Einheiten) zurueck"""
    a = np.array(img).astype(float); m = mask.copy(); res = {}
    s = img.size[0] / unit
    for name, (w, h, fn) in patches.items():
        x, y = free_rect(m, w, h)
        a[y:y + h, x:x + w, :3] = fn(w, h); a[y:y + h, x:x + w, 3] = 255
        m[y - 2:y + h + 2, x - 2:x + w + 2] = True
        res[name] = ((x + 1.5) / s, (y + 1.5) / s, (x + w - 1.5) / s, (y + h - 1.5) / s)
    return Image.fromarray(np.clip(a, 0, 255).astype(np.uint8), "RGBA"), res


def flat(col, noise=4.0, seed=0):
    def f(w, h):
        rng = np.random.default_rng(seed)
        return np.clip(np.array(col, float)[None, None, :] + rng.normal(0, noise, (h, w, 1)), 0, 255)
    return f


def glass(w, h):
    """(21:25/22:04) dunkles, schimmerndes Dunkelgrau (leicht gruenstichig wie im Beispielbild); das ganze Fenster ist EIN Bild
    (Blick von vorn), die Unterteilung machen die hellen Streben - so liegt der Glanz wie eine Spiegelung quer ueber allen Scheiben"""
    yy, xx = np.mgrid[0:h, 0:w] / np.array([max(h - 1, 1), max(w - 1, 1)])[:, None, None]
    top = np.array([22, 26, 27], float); bot = np.array([50, 56, 55], float)
    c = top[None, None, :] * (1 - yy[..., None]) + bot[None, None, :] * yy[..., None]
    sheen = np.exp(-((xx - 0.18 - 0.55 * (1 - yy)) / 0.16) ** 2) * 0.55                  # breiter Glanz schraeg ueber das Fenster
    sheen2 = np.exp(-((xx - 0.62 - 0.40 * (1 - yy)) / 0.06) ** 2) * 0.35                 # zweiter, schmaler Streif
    cloud = np.exp(-(((xx - 0.72) / 0.18) ** 2 + ((yy - 0.75) / 0.20) ** 2)) * 0.25       # matter Fleck unten rechts
    c = c + (sheen + sheen2)[..., None] * np.array([132, 142, 138], float) + cloud[..., None] * np.array([80, 90, 86], float)
    rng = np.random.default_rng(11)
    c = c + rng.normal(0, 2.0, (h, w, 1))
    return np.clip(c, 0, 255)


# ------------------------------------------------------------------ Geometrie-Helfer (Dreiecke, Winding nach aussen)
class Mesh:
    def __init__(self, lv):
        self.lv = lv

    def v(self, p):
        self.lv["pts"].append([float(c) for c in p]); return len(self.lv["pts"]) - 1

    def quad(self, P, rect, outward_from, flag="200"):
        """P: 4 Ecken (Reihenfolge rundum), rect = (u0, v0, u1, v1) in Einheiten"""
        u0, v0, u1, v1 = rect
        uv = [(u0, v1), (u1, v1), (u1, v0), (u0, v0)]
        P = [np.array(p, float) for p in P]
        n = np.cross(P[1] - P[0], P[2] - P[0])
        c = sum(P) / 4.0
        order = [0, 1, 2, 3]
        if np.dot(n, c - np.array(outward_from, float)) < 0:
            order = [0, 3, 2, 1]
        ids = [self.v(P[k]) for k in order]; uvs = [uv[k] for k in order]
        for a, b, cc in ((0, 1, 2), (0, 2, 3)):
            self.lv["polys"].append((flag, [ids[a], ids[b], ids[cc]], list(uvs[a]) + list(uvs[b]) + list(uvs[cc])))

    def tri(self, P, rect, outward_from, flag="200"):
        u0, v0, u1, v1 = rect
        uv = [(u0, v1), (u1, v1), ((u0 + u1) / 2, v0)]
        P = [np.array(p, float) for p in P]
        n = np.cross(P[1] - P[0], P[2] - P[0])
        order = [0, 1, 2] if np.dot(n, sum(P) / 3.0 - np.array(outward_from, float)) >= 0 else [0, 2, 1]
        ids = [self.v(P[k]) for k in order]
        self.lv["polys"].append((flag, ids, [c for k in order for c in uv[k]]))

    def tri_uv(self, P, UV, outward_from, flag="200"):
        P = [np.array(p, float) for p in P]
        n = np.cross(P[1] - P[0], P[2] - P[0])
        order = [0, 1, 2] if np.dot(n, sum(P) / 3.0 - np.array(outward_from, float)) >= 0 else [0, 2, 1]
        ids = [self.v(P[k]) for k in order]
        self.lv["polys"].append((flag, ids, [c for k in order for c in UV[k]]))

    def box(self, x0, x1, y0, y1, z0, z1, rects):
        """rects: dict front/back/side/top/bottom -> UV-Rechteck"""
        c = ((x0 + x1) / 2, (y0 + y1) / 2, (z0 + z1) / 2)
        self.quad([(x0, y0, z0), (x1, y0, z0), (x1, y1, z0), (x0, y1, z0)], rects["front"], c)     # vorn (-z)
        self.quad([(x0, y0, z1), (x1, y0, z1), (x1, y1, z1), (x0, y1, z1)], rects["back"], c)
        self.quad([(x0, y0, z0), (x0, y0, z1), (x0, y1, z1), (x0, y1, z0)], rects["side"], c)
        self.quad([(x1, y0, z0), (x1, y0, z1), (x1, y1, z1), (x1, y1, z0)], rects["side"], c)
        self.quad([(x0, y1, z0), (x1, y1, z0), (x1, y1, z1), (x0, y1, z1)], rects["top"], c)
        self.quad([(x0, y0, z0), (x1, y0, z0), (x1, y0, z1), (x0, y0, z1)], rects.get("bottom", rects["side"]), c)


# ------------------------------------------------------------------ Laufzyklus (Wunsch 19.11. 21:25): stolzierender Huehnergang
# "Der Fuss hebt sich, dann weich und zaghaft nach vorne (stolzierend, einem Huhn aehnlich), dann hebt er sich ausreichend"
# Die NRS-Laufbilder (8 Ebenen, jede mit anderer Punktzahl, Schwungbein springt in einem Bild nach vorn) werden ersetzt: aus der
# Stand-Ebene werden starre Teile (Becken, Hueftgelenk+Oberschenkel, Unterschenkel, Fuss) und mit zwei Gelenken (Ruecknie wie beim Vogel)
# je Bild neu gestellt. Standphase: Fuss flach am Boden, wandert genau mit dem Kilometerzaehler (gaitStride) nach hinten.
# Schwungphase: Ferse hebt zuerst ab (Zehen haengen nach unten), dann weich nach vorn und hoch, vor dem Aufsetzen Zehen leicht hoch.
# (22:33) "viel fluessiger, Traegheit, Rennanimation mit weichem Uebergang; beim Rennen schweben die Beine viel laenger ueber dem Boden,
# der Oberkoerper geduckter und leicht vorgebeugt, die Beine holen viel weiter nach hinten und vorne aus": 4 Stufen Gehen -> Rennen mit je
# 32 Bildern (statt 16) hintereinander in einer Datei; die Engine waehlt die Stufe nach der Geschwindigkeit (body.json gaitBlends).
# Werte je Stufe s (0 = Gehen, 1 = Rennen) linear dazwischen.
GAIT_N = 32                  # Bilder je Zyklus und Stufe
GAIT_LEVELS = 4              # Stufen Gehen -> Rennen
GAIT_STRIDE = 40             # body.json gaitStride: Weg je Zyklus beim Gehen
GAIT_RUN_STRIDE = 60         # body.json gaitRunStride: Weg je Zyklus beim Rennen
GAIT_BETA = (0.60, 0.36)     # Anteil Standphase je Bein (Gehen: 2 x 10 % beide Fuesse am Boden; Rennen: 2 x 14 % beide in der Luft)
GAIT_CROUCH = (5.0, 8.0)     # Becken tiefer (Rennen: geduckt)
GAIT_ZC = (0.0, -1.5)        # Mitte der Standphase (Knoechel, z; vorn = -z)
GAIT_LIFT = (8.0, 13.0)      # Knoechelhub in der Schwungphase
GAIT_KICK = (0.0, 9.0)       # Rennen: Fuss schwingt nach dem Abstossen weit nach hinten oben aus
GAIT_REACH = (0.0, 7.0)      # Rennen: Bein greift vor dem Aufsetzen weit nach vorn
GAIT_PHI = (26.0, 40.0)      # Zehen haengen in der Schwungphase (Grad)
GAIT_BOB = (0.9, 2.0)        # Beckenwippen: Gehen oben in der Standphase; Rennen oben in der Flugphase, unten beim Auftreten
J_HIP, J_KNEE, J_ANKLE = np.array([5.25, 35.0]), np.array([8.75, 23.0]), np.array([0.25, 8.25])   # (z, y)


def _components(P, polys):
    n = len(P); par = list(range(n))
    def f(a):
        while par[a] != a:
            par[a] = par[par[a]]; a = par[a]
        return a
    seen = {}
    for i, p in enumerate(P):
        k = tuple(np.round(p, 2))
        if k in seen: par[f(i)] = f(seen[k])
        else: seen[k] = i
    for _, ids, _ in polys:
        for a in ids[1:]: par[f(a)] = f(ids[0])
    comp = {}
    for i in range(n): comp.setdefault(f(i), []).append(i)
    return list(comp.values())


def _classify(Q):
    y0, y1, z0, z1 = Q[:, 1].min(), Q[:, 1].max(), Q[:, 2].min(), Q[:, 2].max()
    ax = np.abs(Q[:, 0])
    if y0 >= 40: return "pelvis"
    if y0 >= 30 and ax.min() >= 4 and ax.max() <= 10: return "pelvis"
    if y0 >= 27 and z1 <= 13: return "thigh"          # Hueftgelenk dreht mit dem Oberschenkel
    if y0 >= 20: return "thigh"
    if y0 >= 6 and y1 >= 20: return "shin"
    if y0 >= 4 and y1 <= 12.5 and z0 >= -5: return "shin"   # Knoechelgehaeuse
    return "foot"


def _rot(a):
    c, s = np.cos(a), np.sin(a)
    return np.array([[c, -s], [s, c]])


def _ang(v):
    return np.arctan2(v[1], v[0])


def gait_legs(lv, std_name="bmech_std.pie", run_name="bmech_run.pie", xform=None, hip=(0.0, 3.0, 54.0)):
    """(29.11.) xform(P, part, side) -> P: Geometrie nach dem Einteilen in starre Teile aendern (schlanke/kleine Beine, mechslim.py);
    die Gelenke/Gangwerte (J_*, GAIT_*) setzt der Aufrufer dann passend als Modul-Werte. hip = Anschluss (Huefte) im Stand."""
    P = np.array(lv["pts"], float)
    comps = _components(P, lv["polys"])
    part = np.empty(len(P), object); side = np.zeros(len(P))
    count = {}
    for c in comps:
        Q = P[c]; k = _classify(Q); part[c] = k; count[k] = count.get(k, 0) + 1
        side[c] = 1.0 if Q[:, 0].mean() >= 0 else -1.0
    assert count == {"pelvis": 3, "thigh": 6, "shin": 4, "foot": 5}, count
    if xform is not None:
        P = np.asarray(xform(P.copy(), part, side), float)
    l1, l2 = np.linalg.norm(J_KNEE - J_HIP), np.linalg.norm(J_ANKLE - J_KNEE)
    u0 = (J_ANKLE - J_HIP) / np.linalg.norm(J_ANKLE - J_HIP); perp0 = np.array([-u0[1], u0[0]])
    ksign = 1.0 if np.dot(J_KNEE - J_HIP, perp0) >= 0 else -1.0
    foot_rel = [P[(part == "foot") & (side == s)][:, [2, 1]] - J_ANKLE for s in (1.0, -1.0)]
    worst = [0.0]

    def ik(H, A):
        d = A - H; L = np.linalg.norm(d)
        worst[0] = max(worst[0], L / (l1 + l2))
        L = min(max(L, abs(l1 - l2) + 1e-3), l1 + l2 - 1e-3)
        u = d / np.linalg.norm(d); a = (l1 * l1 - l2 * l2 + L * L) / (2 * L); h = np.sqrt(max(l1 * l1 - a * a, 0.0))
        return H + u * a + np.array([-u[1], u[0]]) * h * ksign

    def foot_need(rel, phi):
        return -(rel @ _rot(phi).T)[:, 1].min()

    def smooth(x):
        x = min(max(x, 0.0), 1.0); return x * x * (3 - 2 * x)

    def clamp01(x):
        return min(max(x, 0.0), 1.0)

    def lerp(pair, sv):
        return pair[0] + (pair[1] - pair[0]) * sv

    def seg(t, keys):
        """weiche Kurve durch (t, Wert)-Stuetzpunkte (Smoothstep je Abschnitt)"""
        for (t0, v0), (t1, v1) in zip(keys[:-1], keys[1:]):
            if t <= t1:
                return v0 + (v1 - v0) * smooth((t - t0) / max(t1 - t0, 1e-6))
        return keys[-1][1]

    def leg_target(q, rel, sv):
        """q = Phase dieses Beins (0 = Fuss setzt vorn auf), sv = Stufe 0..1 -> Knoechel (z, y), Fusswinkel"""
        beta = lerp(GAIT_BETA, sv); D = beta * lerp((GAIT_STRIDE, GAIT_RUN_STRIDE), sv); zc = lerp(GAIT_ZC, sv)
        z_back, z_front = zc + D / 2, zc - D / 2
        if q < beta:
            return np.array([z_front + D * q / beta, J_ANKLE[1]]), 0.0
        t = (q - beta) / (1.0 - beta)
        ta, tb = 0.10 + 0.15 * sv, 0.92 - 0.14 * sv
        z = seg(t, [(0.0, z_back), (ta, z_back + lerp(GAIT_KICK, sv)), (tb, z_front - lerp(GAIT_REACH, sv)), (1.0, z_front)])
        lift = lerp(GAIT_LIFT, sv)
        # Gehen (Huehnergang): erst wenig (Ferse hebt ab, Zehen haengen), dann beim Vorschwingen ausreichend hoch, weich aufsetzen
        h_walk = 2.5 * np.sin(np.pi * t) ** 0.6 + (lift - 2.5) * np.sin(np.pi * clamp01((t - 0.28) / 0.64)) ** 2
        # Rennen: Fuss frueh hoch (hinten oben ausholen), lange in der Luft
        h_run = lift * np.sin(np.pi * clamp01(t / 0.95)) ** 0.7
        h = (1 - sv) * h_walk + sv * h_run
        phm = np.radians(lerp(GAIT_PHI, sv))
        phi = phm * np.sin(np.pi * clamp01(t / (0.70 - 0.05 * sv))) - np.radians(7 + 3 * sv) * np.sin(np.pi * clamp01((t - 0.64) / 0.36))
        y = max(J_ANKLE[1] + h, foot_need(rel, phi))                    # Ferse hebt zuerst ab (Fuss kippt ueber die Zehen)
        return np.array([z, y]), phi

    def pose(p, sv, idle=False):
        beta = lerp(GAIT_BETA, sv)
        if idle:
            bob = 0.0
        else:
            c = np.cos(4 * np.pi * (p - beta / 2))                      # +1 in der Mitte der Standphase
            bob = (1 - sv) * GAIT_BOB[0] * c - sv * GAIT_BOB[1] * c
        dy = -lerp(GAIT_CROUCH, sv) + bob
        H = J_HIP + np.array([0.0, dy])
        out = P.copy()
        out[part == "pelvis", 1] += dy
        for si, s in enumerate((1.0, -1.0)):
            if idle:
                A, phi = J_ANKLE.copy(), 0.0
            else:
                A, phi = leg_target((p - (0.0 if s > 0 else 0.5)) % 1.0, foot_rel[si], sv)
            K = ik(H, A)
            th1 = _ang(K - H) - _ang(J_KNEE - J_HIP)
            th2 = _ang(A - K) - _ang(J_ANKLE - J_KNEE)
            for nm, piv, dst, th in (("thigh", J_HIP, H, th1), ("shin", J_KNEE, K, th2), ("foot", J_ANKLE, A, phi)):
                m = (part == nm) & (side == s)
                zy = out[m][:, [2, 1]]
                zy = (zy - piv) @ _rot(th).T + dst
                out[np.where(m)[0], 2] = zy[:, 0]; out[np.where(m)[0], 1] = zy[:, 1]
        return out, [[hip[0], hip[1], hip[2] + dy]] * 3

    ani_t = 30
    std_pts, std_conn = pose(0.0, 0.0, idle=True)
    std = {"pts": std_pts.tolist(), "polys": lv["polys"], "conn": std_conn, "rest": []}
    runs = []
    total = GAIT_N * GAIT_LEVELS
    for li in range(GAIT_LEVELS):
        sv = li / max(1, GAIT_LEVELS - 1)
        beta = lerp(GAIT_BETA, sv)
        yaw_off = (beta + 0.7 * (1 - beta)) - 0.25      # Engine-Phase 0,25 (Drehung am groessten) = spaete Schwungphase des rechten Beins
        for k in range(GAIT_N):
            p = ((k + 0.5) / GAIT_N + yaw_off) % 1.0
            pts, conn = pose(p, sv)
            g = li * GAIT_N + k
            rest = ["ANIMOBJECT %d 0 %d" % (ani_t, total)]
            rest += ["          %d 0 0 0 0 0 0 %s" % (i, "1 1 1" if i == g else "-1 -1 -1") for i in range(total)]
            runs.append({"pts": pts.tolist(), "polys": lv["polys"], "conn": conn, "rest": rest})
    tex = "TEXTURE 0 %s 256 256" % PG_LEGS
    write(os.path.join(BD, std_name), ["PIE 2", "TYPE 200", tex, "EVENT 1 %s" % run_name, "LEVELS 1"], [std])
    write(os.path.join(BD, run_name), ["PIE 2", "TYPE 200", tex, "LEVELS %d" % total], runs)
    print("  Laufzyklus: %d Stufen x %d Bilder, Schrittweg %d..%d, groesste Beinstreckung %.0f %%" % (GAIT_LEVELS, GAIT_N, GAIT_STRIDE, GAIT_RUN_STRIDE, 100 * worst[0]))


def main():
    # ---------------------------------------------------------- Beine
    std_t = open(os.path.join(BD, "mech_std.pie"), encoding="latin-1").read()
    run_t = open(os.path.join(BD, "mech_run.pie"), encoding="latin-1").read()
    _, lv_std = parse(std_t); _, lv_run = parse(run_t)
    legs_src = Image.open(os.path.join(TP, "page-477-mechlegs.png")).convert("RGBA")
    lm = used_mask(legs_src.size, lv_std + lv_run)
    recolor(legs_src, lm, scheme_legs).save(os.path.join(TP, PG_LEGS))
    gait_legs(lv_std[0])

    # ---------------------------------------------------------- Torso + Cockpit
    th, tl = parse(open(os.path.join(WD, "mech_torso.pie"), encoding="latin-1").read())
    torso_src = Image.open(os.path.join(TP, "page-478-mechtorso.png")).convert("RGBA")
    tm = used_mask(torso_src.size, tl)
    timg = recolor(torso_src, tm, scheme_torso)
    lv = tl[0]
    # (22:04 "seltsame Textur auf dem Dach ganz oben"): die oben liegenden Flaechen des hinteren Blocks bekommen eine saubere
    # weisse Panzerplatte (Fugen, roter Mittelstreifen, Lueftungsgitter hinten) statt der umgefaerbten NRS-Rippen
    P0 = np.array(lv["pts"], float)
    roof = []
    for pi, (fl, idx, uv) in enumerate(lv["polys"]):
        Q = P0[idx]
        n = np.cross(Q[1] - Q[0], Q[2] - Q[0]); ln = np.linalg.norm(n)
        if ln > 1e-6 and abs(n[1]) / ln > 0.6 and Q[:, 1].min() >= 14.0:
            roof.append(pi)
    RZ0 = min(P0[lv["polys"][pi][1]][:, 2].min() for pi in roof); RZ1 = max(P0[lv["polys"][pi][1]][:, 2].max() for pi in roof)
    RX0 = min(P0[lv["polys"][pi][1]][:, 0].min() for pi in roof); RX1 = max(P0[lv["polys"][pi][1]][:, 0].max() for pi in roof)
    def roof_tex(w, h):
        rng = np.random.default_rng(7)
        yy, xx = np.mgrid[0:h, 0:w] / np.array([max(h - 1, 1), max(w - 1, 1)])[:, None, None]
        c = np.ones((h, w, 3)) * WHITE[None, None, :] + rng.normal(0, 3.0, (h, w, 1))
        c = c - 10.0 * (yy[..., None] - 0.5)                                         # leichter Verlauf
        seam = np.zeros((h, w))
        for v in (0.30, 0.62):                                                       # Querfugen
            seam = np.maximum(seam, np.clip(1.0 - np.abs(yy - v) * h / 0.8, 0, 1))
        for u in (0.18, 0.82):                                                       # Laengsfugen
            seam = np.maximum(seam, np.clip(1.0 - np.abs(xx - u) * w / 0.8, 0, 1))
        c = c * (1 - 0.45 * seam[..., None])
        stripe = (np.abs(xx - 0.5) < 0.07)                                           # roter Mittelstreifen
        c[stripe] = RED + rng.normal(0, 4.0, (int(stripe.sum()), 1))
        grille = ((yy > 0.74) & (yy < 0.92) & (((xx > 0.24) & (xx < 0.40)) | ((xx > 0.60) & (xx < 0.76))))
        slat = (np.floor(yy * h) % 3 == 0)
        c[grille & slat] = (48, 50, 54); c[grille & ~slat] = (92, 95, 99)
        return np.clip(c, 0, 255)
    back = []
    for pi, (fl, idx, uv) in enumerate(lv["polys"]):
        Q = P0[idx]
        n = np.cross(Q[1] - Q[0], Q[2] - Q[0]); ln = np.linalg.norm(n)
        if ln > 1e-6 and abs(n[2]) / ln > 0.9 and Q[:, 2].min() >= 20.0:
            back.append(pi)
    BX0 = min(P0[lv["polys"][pi][1]][:, 0].min() for pi in back); BX1 = max(P0[lv["polys"][pi][1]][:, 0].max() for pi in back)
    BY0 = min(P0[lv["polys"][pi][1]][:, 1].min() for pi in back); BY1 = max(P0[lv["polys"][pi][1]][:, 1].max() for pi in back)
    def back_tex(w, h):
        """(22:21) Ruecken wie das Dach, aber zu rund 70 % graue Technik: Lueftungsgitter, Rohre, Schellen; oben weiss mit rotem Streifen"""
        rng = np.random.default_rng(8)
        yy, xx = np.mgrid[0:h, 0:w] / np.array([max(h - 1, 1), max(w - 1, 1)])[:, None, None]
        c = np.ones((h, w, 3)) * WHITE[None, None, :] + rng.normal(0, 3.0, (h, w, 1))
        tech = (yy > 0.20) & (xx > 0.08) & (xx < 0.92)                                 # graue Technik-Flaeche (~70 %)
        c[tech] = np.array([92, 95, 100], float) + rng.normal(0, 3.0, (int(tech.sum()), 1))
        edge = tech & ((np.abs(yy - 0.20) * h < 1.2) | (np.abs(xx - 0.08) * w < 1.2) | (np.abs(xx - 0.92) * w < 1.2))
        c[edge] = (54, 56, 60)
        stripe = (yy <= 0.20) & (np.abs(xx - 0.5) < 0.07)                              # roter Streifen vom Dach herunter
        c[stripe] = RED
        for x0, x1 in ((0.14, 0.42), (0.58, 0.86)):                                    # zwei Gitter oben
            g = tech & (yy > 0.26) & (yy < 0.46) & (xx > x0) & (xx < x1)
            sl = (np.floor(yy * h) % 3 == 0)
            c[g & sl] = (40, 42, 46); c[g & ~sl] = (120, 124, 128)
        g = tech & (yy > 0.84) & (yy < 0.95) & (xx > 0.36) & (xx < 0.64)               # kleines Gitter unten
        sl = (np.floor(xx * w) % 3 == 0)
        c[g & sl] = (40, 42, 46); c[g & ~sl] = (120, 124, 128)
        for xc in (0.22, 0.5, 0.78):                                                   # senkrechte Rohre (aufgemalt)
            d = np.abs(xx - xc) * w
            pipe = tech & (d < 2.2) & (yy > 0.50) & (yy < 0.82)
            shade = (1.0 - (d / 2.2) ** 2)[..., None]
            c = np.where(pipe[..., None], np.array([70, 73, 78]) + shade * 80, c)
        hp = tech & (np.abs(yy - 0.52) * h < 1.6)                                      # waagrechtes Sammelrohr
        c[hp] = (128, 132, 136)
        for yc in (0.60, 0.74):                                                        # Schellen
            cl = tech & (np.abs(yy - yc) * h < 0.8) & (np.minimum.reduce([np.abs(xx - q) for q in (0.22, 0.5, 0.78)]) * w < 2.6)
            c[cl] = (46, 48, 52)
        return np.clip(c, 0, 255)
    timg, R = paint_patches(timg, tm, {
        "back": (40, 56, back_tex),
        "pipe": (16, 16, flat((112, 116, 122), 3.0, 9)),
        "clamp": (12, 12, flat((50, 52, 56), 3.0, 10)),
        "glass": (60, 48, glass),
        "frame": (24, 24, flat((158, 161, 158), 4.0, 1)),
        "white": (32, 32, flat(WHITE, 5.0, 2)),
        "red": (24, 24, flat(RED, 5.0, 3)),
        "roof": (40, 72, roof_tex),
    }, 256.0)
    timg.save(os.path.join(TP, PG_TORSO))
    u0, v0, u1, v1 = R["roof"]
    for pi in roof:
        fl, idx, _ = lv["polys"][pi]
        uv = []
        for k in idx:
            x, y, z = P0[k]
            uv += [u0 + (x - RX0) / max(RX1 - RX0, 1e-6) * (u1 - u0), v0 + (z - RZ0) / max(RZ1 - RZ0, 1e-6) * (v1 - v0)]
        lv["polys"][pi] = (fl, idx, uv)
    print("  Dach: %d Flaechen neu (x %.1f..%.1f, z %.1f..%.1f)" % (len(roof), RX0, RX1, RZ0, RZ1))
    u0, v0, u1, v1 = R["back"]
    for pi in back:
        fl, idx, _ = lv["polys"][pi]
        uv = []
        for k in idx:
            x, y, z = P0[k]
            uv += [u0 + (x - BX0) / max(BX1 - BX0, 1e-6) * (u1 - u0), v0 + (BY1 - y) / max(BY1 - BY0, 1e-6) * (v1 - v0)]
        lv["polys"][pi] = (fl, idx, uv)
    print("  Ruecken: %d Flaechen neu (x %.1f..%.1f, y %.1f..%.1f)" % (len(back), BX0, BX1, BY0, BY1))
    M = Mesh(lv)
    # (22:21) technische Rohre am Ruecken als Koerper: zwei senkrechte Rohre (Sechskant), ein Sammelrohr quer, Schellen
    def pipe(p0, p1, r, rect, cap=True):
        p0, p1 = np.array(p0, float), np.array(p1, float)
        ax = p1 - p0; ax = ax / np.linalg.norm(ax)
        e1 = np.cross(ax, [0.0, 0.0, 1.0]) if abs(ax[2]) < 0.9 else np.cross(ax, [1.0, 0.0, 0.0])
        e1 = e1 / np.linalg.norm(e1); e2 = np.cross(ax, e1)
        ring = [r * (np.cos(a) * e1 + np.sin(a) * e2) for a in np.radians(np.arange(0, 360, 60))]
        mid = (p0 + p1) / 2
        for i in range(6):
            j = (i + 1) % 6
            M.quad([p0 + ring[i], p0 + ring[j], p1 + ring[j], p1 + ring[i]], rect, mid)
        if cap:
            for i in range(6):
                j = (i + 1) % 6
                M.tri([p1 + ring[i], p1 + ring[j], p1], rect, mid)
    PIPE, FRb = R["pipe"], R["clamp"]
    for x in (-4.4, 4.4):
        pipe((x, 2.5, 24.5), (x, 16.0, 26.1), 0.65, PIPE)
        for y, z in ((6.0, 25.0), (12.0, 25.7)):                                   # Schellen
            M.box(x - 0.9, x + 0.9, y - 0.35, y + 0.35, z - 0.9, z + 0.9, {"front": FRb, "back": FRb, "side": FRb, "top": FRb})
    pipe((-5.6, 9.0, 25.6), (5.6, 9.0, 25.6), 0.55, PIPE, cap=False)
    G, FR, WH, RD = R["glass"], R["frame"], R["white"], R["red"]
    # (22:04, Beispielbild: halbrundes Fenster mit Speichen) Kanzel als nach vorn gerichtete Halbkuppel: von vorn gesehen ein Halbkreis,
    # Speichen laufen strahlenfoermig von der Mitte unten nach aussen, dazu ein kleiner Innenbogen, ein Mittelbogen und ein kraeftiger
    # Aussenrahmen (helle Streben); dunkles, schimmerndes Glas in den Feldern; dahinter weiss geschlossen; unten roter Streifen.
    YB, RY, RX, ZC, RZF, RZR = 9.0, 7.0, 5.8, -14.0, 10.5, 6.5
    ctr = (0.0, YB + 0.5, ZC)
    SPOKES = 8                                            # Felder im Halbkreis (22,5 Grad)
    PANES = [(0.0, 14.0, [0.0, 14.0]), (14.0, 38.0, [14.0, 26.0, 38.0]), (38.0, 90.0, [38.0, 56.0, 73.0, 90.0])]
    def dome(al, be):
        a, b = np.radians(al), np.radians(be)
        rz = RZF if al <= 90.0 else RZR
        return (RX * np.sin(a) * np.cos(b), YB + RY * np.sin(a) * np.sin(b), ZC - rz * np.cos(a))
    gu0, gv0, gu1, gv1 = G
    def guv(p):                                           # Blick von vorn: x -> u, y -> v (oben = v0)
        return (gu0 + (p[0] + RX) / (2 * RX) * (gu1 - gu0), gv0 + (1.0 - (p[1] - YB) / RY) * (gv1 - gv0))
    for k in range(SPOKES):
        b0, b1 = 180.0 * k / SPOKES, 180.0 * (k + 1) / SPOKES
        for A, B, steps in PANES:
            for s0, s1 in zip(steps[:-1], steps[1:]):
                if s0 == 0.0:
                    T = [dome(s1, b0), dome(s1, b1), dome(0.0, 0.0)]
                    M.tri_uv(T, [guv(q) for q in T], ctr)
                    continue
                Q = [dome(s0, b0), dome(s0, b1), dome(s1, b1), dome(s1, b0)]
                for tri in ((0, 1, 2), (0, 2, 3)):
                    T = [Q[i] for i in tri]
                    M.tri_uv(T, [guv(q) for q in T], ctr)
        for s0, s1 in ((90.0, 118.0), (118.0, 148.0), (148.0, 180.0)):    # hinterer, weisser Teil
            M.quad([dome(s0, b0), dome(s0, b1), dome(s1, b1), dome(s1, b0)], WH, ctr)
    def bar(p0, p1, wdt, rect, lift=0.3):
        p0, p1 = np.array(p0, float), np.array(p1, float)
        mid = (p0 + p1) / 2
        n = mid - np.array(ctr); n = n / max(np.linalg.norm(n), 1e-6)
        d = p1 - p0
        side = np.cross(d, n); side = side / max(np.linalg.norm(side), 1e-6) * wdt / 2
        o = n * lift
        M.quad([p0 - side + o, p1 - side + o, p1 + side + o, p0 + side + o], rect, ctr)
    AL = [0.0, 14.0, 26.0, 38.0, 56.0, 73.0, 90.0]
    for k in range(1, SPOKES):                                           # Speichen innen: von der Mitte bis zum Mittelbogen
        be = 180.0 * k / SPOKES
        for s0, s1 in zip(AL[:-1], AL[1:]):
            if s1 <= 38.0:
                bar(dome(max(s0, 3.0), be), dome(s1, be), 0.5, FR)
    for be in (40.0, 140.0):                                             # (22:21) aussen nur zwei Streben, links und rechts
        for s0, s1 in zip(AL[:-1], AL[1:]):
            if s0 >= 38.0:
                bar(dome(s0, be), dome(s1, be), 0.6, FR)
    for al, wdt in ((14.0, 0.45), (38.0, 0.55), (90.0, 1.2)):           # Innenbogen, Mittelbogen, Aussenrahmen
        for j in range(SPOKES * 2):
            b0, b1 = 90.0 * j / SPOKES, 90.0 * (j + 1) / SPOKES
            bar(dome(al, b0), dome(al, b1), wdt, FR, 0.35 if al == 90.0 else 0.3)
    for s0, s1 in zip(AL[:-1], AL[1:]):                                  # Fensterbank unten (rot), links und rechts
        for be in (0.0, 180.0):
            bar(dome(s0, be), dome(s1, be), 1.0, RD, 0.35)
    # Unterbau unter der Kuppel (sonst Luecke ueber der Senke des Torsos)
    M.box(-4.8, 4.8, 3.0, YB + 0.2, -15.0, -8.0, {"front": WH, "back": WH, "side": WH, "top": WH})
    # Hals zwischen Kanzel und hinterem Block (die Senke z -8..0 auffuellen), weiss mit rotem Streifen
    M.box(-5.0, 5.0, 3.0, 13.5, -8.5, 1.0, {"front": WH, "back": WH, "side": WH, "top": WH})
    M.box(-5.2, 5.2, 9.5, 11.0, -8.6, 1.1, {"front": RD, "back": RD, "side": RD, "top": RD})
    th = [h.replace("TYPE 10200", "TYPE 200").replace("page-478-mechtorso.png", PG_TORSO) for h in th]
    write(os.path.join(WD, "bmech_torso.pie"), th, tl)

    # ---------------------------------------------------------- Laser an Armen
    lh, ll = parse(open(os.path.join(WD, "mech_las.pie"), encoding="latin-1").read())
    las_src = Image.open(os.path.join(BASE_TP, "page-17-droid-weapons.png")).convert("RGBA")
    lmask = used_mask(las_src.size, ll)
    limg = recolor(las_src, lmask, scheme_las)
    limg, RL = paint_patches(limg, lmask, {
        "dark": (48, 48, flat((52, 54, 58), 4.0, 4)),
        "white": (48, 48, flat(WHITE, 5.0, 5)),
        "red": (32, 32, flat(RED, 5.0, 6)),
    }, 256.0)
    limg.save(os.path.join(TP, PG_LAS))
    lv = ll[0]
    P = np.array(lv["pts"])
    # (21:17) Arme nach hinten in die Raketenkaesten (nur der nach unten zeigende Teil schaut unten heraus); die Laser kleiner (0,65)
    # und tiefer, so dass der Arm oben in der Mitte ihrer dicksten Stelle (hinterer Block) ansetzt.
    # Original-Gondel: dickster Teil z -10..11 (Mitte 0,5), x 8,5..23 (Mitte 15,75), Oberkante y 10
    # (21:25) Arme samt Lasern nach aussen und unten: der waagrechte Oberarm schaut gut 30 % unter den Raketenkaesten heraus
    # (Kasten-Unterkante = Waffen-Raum y -0,9; Oberarm 3,7 hoch -> Unterkante -2,0), die Gondeln stehen leicht ueber die
    # Kasten-Aussenkante (Torso x 23,8) hinaus; innen bleiben sie neben den Oberschenkeln (|x| > 16).
    S = 0.65
    AZ = 3.0                                          # Arme: Waffen-Raum z -14,5..-7,5 = Torso z 1,5..8,5 (im Kasten: Torso z -1,1..17,1)
    DX, DY = 7.0, -6.3                                # Verschiebung nach aussen / unten (21:25; 22:21 weiter aussen, minimal tiefer)
    ARM_ZC = (-17.5 + AZ + -10.5 + AZ) / 2            # Mitte der Arme in z
    ARM_XC = (15.6 + 18.9) / 2 + DX                   # Mitte des Unterarms in x
    YTOP = -5.5 + DY                                  # Oberkante der Gondel
    INNER = ARM_XC - (15.75 - 8.5) * S
    def tf(x, y, z):
        sx = 1.0 if x >= 0 else -1.0
        return [sx * (INNER + (abs(x) - 8.5) * S), (y - 10.0) * S + YTOP, (z - 0.5) * S + ARM_ZC]
    lv["pts"] = [tf(*p) for p in lv["pts"]]
    old = lv["conn"][0] if lv["conn"] else [16.0, -37.0, 2.0]
    mx, my, mz = tf(old[0], old[2], old[1])
    lv["conn"] = [[mx, mz, my], [-mx, mz, my]]       # Anschluss-Format: x, Tiefe, Hoehe
    Pl = np.array(lv["pts"]); print("  Laser-Gondel x %.1f..%.1f  y %.1f..%.1f (Torso-y %.1f..%.1f)" % (np.abs(Pl[:, 0]).min(), np.abs(Pl[:, 0]).max(), Pl[:, 1].min(), Pl[:, 1].max(), Pl[:, 1].min() + 10, Pl[:, 1].max() + 10))
    M = Mesh(lv)
    D_, WT, RDl = RL["dark"], RL["white"], RL["red"]
    for sx in (-1.0, 1.0):
        def bx(a, b, y0, y1, z0, z1, rects):
            x0, x1 = sorted((sx * a, sx * b)); M.box(x0, x1, y0 + DY, y1 + DY, z0, z1, rects)
        dark = {"front": D_, "back": D_, "side": D_, "top": D_}
        white = {"front": WT, "back": WT, "side": WT, "top": WT}
        red = {"front": RDl, "back": RDl, "side": RDl, "top": RDl}
        bx(5.0, 10.5, 2.0, 8.0, -17.5 + AZ, -10.5 + AZ, dark)                    # Schultergelenk am Torso
        bx(9.5, 17.0 + DX, 3.5, 7.2, -16.5 + AZ, -11.5 + AZ, white)              # Oberarm waagrecht nach aussen
        bx(15.0 + DX, 19.5 + DX, 2.0, 7.8, -17.0 + AZ, -11.0 + AZ, red)          # Ellbogen
        bx(15.6 + DX, 18.9 + DX, YTOP - 0.5 - DY, 2.5, -16.2 + AZ, -11.8 + AZ, dark)   # Unterarm nach unten
        bx(14.8 + DX, 19.7 + DX, YTOP - 1.0 - DY, YTOP + 0.8 - DY, -17.3 + AZ, -10.7 + AZ, white)   # Manschette oben auf der Gondel
    lh = [h.replace("page-17-droid-weapons.png", PG_LAS) for h in lh]
    write(os.path.join(WD, "bmech_las.pie"), lh, ll)

    # ---------------------------------------------------------- Werte
    B, Wp, Tp = J("body"), J("weapons"), J("templates")
    if "MechBody" in B:
        if "MechBodyGDI" not in B:
            g = json.loads(json.dumps(B["MechBody"])); g.pop("gaitStride", None)
            g.update({"id": "MechBodyGDI", "model": "mech_std.pie", "name": "GDI Juggernaut"})
            B["MechBodyGDI"] = g
        B["MechBody"]["model"] = "bmech_std.pie"
        B["MechBody"]["gaitStride"] = GAIT_STRIDE
        B["MechBody"]["gaitRunStride"] = GAIT_RUN_STRIDE
        B["MechBody"]["gaitBlends"] = GAIT_LEVELS
        B["MechBody"]["powerOutput"] = 750      # (22:33 "Maximalgeschwindigkeit etwas erhoehen"): +50 % (Gehen beim Anlaufen, dann Rennen)
    for tid in ("Mech_GDIArtillery", "Mech_GDIHowitzer"):
        if tid in Tp:
            Tp[tid]["body"] = "MechBodyGDI"
    n = 0
    for wid in ("MechCannon", "MechGatling", "MechFlamer", "MechRockets", "MechMissile", "MechRail", "MechLaser"):
        if wid in Wp and Wp[wid].get("mountModel") == "mech_torso.pie":
            Wp[wid]["mountModel"] = "bmech_torso.pie"; n += 1
    if "MechLaser" in Wp:
        Wp["MechLaser"]["model"] = "bmech_las.pie"
    # (22:04) Steilfeuer der Mech-Waffen: seit 22:33 allgemein in arty.py (laeuft nach diesem Skript)
    W("body", B); W("weapons", Wp); W("templates", Tp)
    M_ = os.path.join(OUT, "script", "modsetup.js")
    if os.path.exists(M_):
        js = open(M_, encoding="utf-8").read()
        line = '\ttry { makeComponentAvailable("MechBodyGDI", P); } catch (e) {}   // GDI Juggernaut: alte Mech-Beine (19.11.)\n'
        if "MechBodyGDI" not in js:
            js = js.replace("function modSetupPlayer(P)\n{\n", "function modSetupPlayer(P)\n{\n" + line, 1)
            open(M_, "w", encoding="utf-8").write(js)
    print("Battle Mechs (NRS) weiss/rot: Torso mit Cockpit (%d Waffen), Laser an Armen, Seiten %s/%s/%s, Schrittweg %d" % (n, PG_LEGS, PG_TORSO, PG_LAS, GAIT_STRIDE))


if __name__ == "__main__":
    main()
