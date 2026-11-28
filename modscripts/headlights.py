"""headlights.py OUT [sheet.png] - Wunsch 18.11. 17:09: "Alle Fahrzeuge bekommen nachts zwei Scheinwerfer. Ich glaube, dass der Art
Revolution Mod welche hat, weil der ziemlich nach den Original-Cutscenes gebaut hat. Guck da zuerst. Gruendlich!"

Durchsicht der Art-Revolution-Mod (ARmod 4.0.1, alle 25 Rumpf-Modelle von vorn gerendert): Scheinwerfer gibt es dort als Teil der
Textur (keine Lichtquellen, keine Effekte, keine Licht-Modelle) - deutlich an Cobra (zwei runde Lampen), Scorpion (zwei eckige),
Mantis (zwei weisse Leuchtbalken + rote Seitenlichter), Tiger (zwei kleine ovale), Bug (zwei runde Gehaeuse), Viper (zwei kleine
Lampen unten), Jeep und Feuerwehr (gelbe Lampen). Python, Buggy, Schulbus und Trike haben dort keine.

 - Lage der Scheinwerfer je Rumpf -> body.json "headlight": [x, y, z] (rechte Lampe im Modell, die linke gespiegelt; Engine modheadlights):
   1. AR-Vorbild vorhanden: Lampenmitte aus dem AR-Modell (von Hand am Raster abgelesen), auf unser Modell umgerechnet (Abmessungen),
      Tiefe = Vorderflaeche unseres Modells an dieser Stelle.
   2. sonst auf unserer eigenen Textur gemalte Lampen suchen (helle, kleine, spiegelbildliche Flecken unten an der Front - Scav-Autos,
      VW-Bus, Eiswagen, Pickup ...).
   3. sonst wie beim Ausfahren aus dem Tunnel im WZ-Intro: vorn am Rumpf, halbe Rumpfbreite, im oberen Drittel der Frontplatte.
 - effects/modheadlamp.pie + texpages/page-1362-headlamp.png: Lichthof an der Lampe (heller Kern, leicht kuehlweisser Hof, flacher
   Lichtstreif) - die Lichtkegel auf dem Boden macht die Engine (echte Kegel-Lichter).
headlights.py OUT"""
import sys, os, json, math
import numpy as np
from PIL import Image, ImageDraw

OUT = sys.argv[1]
SHEET = sys.argv[2] if len(sys.argv) > 2 else None
AR = "/tmp/claude-0/mods/x_ARmod_4_0_1.wz"
BASES = [OUT, "/home/claude/w/base", "/home/claude/w/mp", "/tmp/claude-0/cmp/base", "/tmp/claude-0/cmp/mp"]
TEXDIRS = [os.path.join(b, "texpages") for b in BASES]

# AR-Modell: Lampenmitte (x, y) im AR-Modell, abgelesen an der Frontansicht mit Raster (18.11.)
AR_LAMPS = {
    "drlbod01": (2.9, 8.2),      # Viper: zwei kleine Lampen unten an der Front
    "drlbod04": (7.1, 14.7),     # Bug: zwei runde Lampengehaeuse
    "drmbod05": (10.4, 21.9),    # Cobra: zwei runde Scheinwerfer
    "drmbod08": (6.8, 17.1),     # Scorpion: zwei eckige Lampen
    "drhbod09": (7.2, 12.9),     # Tiger: zwei kleine ovale Lampen unten
    "drhbod12": (4.5, 21.0),     # Mantis: zwei weisse Leuchtbalken
    "exjeep": (10.9, 11.4),      # Jeep: gelbe Scheinwerfer
    "exjeeprk": (10.9, 11.4),    # Raketen-Jeep: gleiche Karosserie
    "exfire": (10.25, 17.5),     # Feuerwehr: gelbe Scheinwerfer
}


# Scav-Autos: unsere eigene Textur hat die Lampen schon aufgemalt (Modell weicht vom AR-Modell ab) - zuerst dort suchen
TEX_FIRST = {"exjeep", "exjeeprk", "exfire"}


def find_file(name, sub):
    for b in BASES:
        d = os.path.join(b, sub)
        if not os.path.isdir(d):
            continue
        p = os.path.join(d, name)
        if os.path.exists(p):
            return p
        low = name.lower()
        for f in os.listdir(d):
            if f.lower() == low:
                return os.path.join(d, f)
    return None


def find_tex(name):
    for d in TEXDIRS:
        p = os.path.join(d, name)
        if os.path.exists(p):
            return p
    return None


def load_pie(path, texdirs=None):
    t = open(path, encoding="latin-1").read().replace("\r", "").split("\n")
    ver = 3; tw = th = 1.0; page = None; P = None; F = []; lvl = 0; i = 0
    while i < len(t):
        w = t[i].split()
        if not w:
            i += 1; continue
        if w[0] == "PIE":
            ver = int(w[1])
        elif w[0] == "TEXTURE" and page is None:
            page = w[2]; tw, th = float(w[3]), float(w[4])
        elif w[0] == "LEVEL":
            lvl += 1
        elif w[0] == "POINTS" and lvl == 1:
            n = int(w[1]); P = np.array([[float(v) for v in t[i + 1 + k].split()[:3]] for k in range(n)]); i += n
        elif w[0] == "POLYGONS" and lvl == 1:
            n = int(w[1])
            for k in range(n):
                v = t[i + 1 + k].split()
                fl = int(v[0], 16); nv = int(v[1]); idx = [int(x) for x in v[2:2 + nv]]; rest = v[2 + nv:]
                if fl & 0x4000:
                    rest = rest[4:]
                uv = [(float(rest[2 * j]), float(rest[2 * j + 1])) for j in range(nv)] if len(rest) >= 2 * nv else [(0, 0)] * nv
                if ver < 3 and tw > 0 and th > 0:
                    uv = [(a / tw, b / th) for a, b in uv]
                for a in range(1, nv - 1):
                    F.append(([idx[0], idx[a], idx[a + 1]], [uv[0], uv[a], uv[a + 1]]))
            i += n
        i += 1
    tex = None
    if page:
        tp = None
        for d in (texdirs or TEXDIRS):
            if os.path.exists(os.path.join(d, page)):
                tp = os.path.join(d, page); break
        if tp:
            tex = np.array(Image.open(tp).convert("RGB")).astype(float)
    return P, F, tex


def raster_front(P, F, tex, size=420):
    """Frontansicht (Blick von -z): je Pixel Farbe, Tiefe (Modell-z), Modell-x/y"""
    mn = P[:, :2].min(0); mx = P[:, :2].max(0)
    sc = 0.92 * size / max(mx[0] - mn[0], mx[1] - mn[1], 1e-6); ctr = (mn + mx) / 2
    X = (P[:, 0] - ctr[0]) * sc + size / 2; Y = size / 2 - (P[:, 1] - ctr[1]) * sc
    col = np.zeros((size, size, 3)); zb = np.full((size, size), 1e9)
    for idx, uv in F:
        vx = X[idx]; vy = Y[idx]; vz = P[idx, 2]
        x0, x1 = int(max(0, math.floor(vx.min()))), int(min(size - 1, math.ceil(vx.max())))
        y0, y1 = int(max(0, math.floor(vy.min()))), int(min(size - 1, math.ceil(vy.max())))
        if x1 < x0 or y1 < y0:
            continue
        den = (vy[1] - vy[2]) * (vx[0] - vx[2]) + (vx[2] - vx[1]) * (vy[0] - vy[2])
        if abs(den) < 1e-9:
            continue
        gx, gy = np.meshgrid(np.arange(x0, x1 + 1) + 0.5, np.arange(y0, y1 + 1) + 0.5)
        w0 = ((vy[1] - vy[2]) * (gx - vx[2]) + (vx[2] - vx[1]) * (gy - vy[2])) / den
        w1 = ((vy[2] - vy[0]) * (gx - vx[2]) + (vx[0] - vx[2]) * (gy - vy[2])) / den
        w2 = 1 - w0 - w1
        m = (w0 >= -1e-4) & (w1 >= -1e-4) & (w2 >= -1e-4)
        if not m.any():
            continue
        z = w0 * vz[0] + w1 * vz[1] + w2 * vz[2]
        sub = zb[y0:y1 + 1, x0:x1 + 1]
        ok = m & (z < sub)
        if not ok.any():
            continue
        sub[ok] = z[ok]
        if tex is not None:
            u = w0 * uv[0][0] + w1 * uv[1][0] + w2 * uv[2][0]; v = w0 * uv[0][1] + w1 * uv[1][1] + w2 * uv[2][1]
            h, w = tex.shape[:2]
            tx = np.clip((u % 1.0 * w).astype(int), 0, w - 1); ty = np.clip((v % 1.0 * h).astype(int), 0, h - 1)
            c = tex[ty, tx]
        else:
            c = np.full(ok.shape + (3,), 150.0)
        cs = col[y0:y1 + 1, x0:x1 + 1]; cs[ok] = c[ok]
    return col, zb, sc, ctr


def to_px(x, y, sc, ctr, size=420):
    return (x - ctr[0]) * sc + size / 2, size / 2 - (y - ctr[1]) * sc


def front_z(zb, sc, ctr, x, y, size=420):
    px, py = to_px(x, y, sc, ctr, size)
    ix, iy = int(round(px)), int(round(py))
    best = None
    for r in range(0, 6):
        for dy in range(-r, r + 1):
            for dx in range(-r, r + 1):
                a, b = ix + dx, iy + dy
                if 0 <= a < size and 0 <= b < size and zb[b, a] < 1e8:
                    if best is None or zb[b, a] < best:
                        best = zb[b, a]
        if best is not None:
            return best
    return None


def detect(col, zb, P, sc, ctr, size=420):
    """gemalte Lampen: helle, kleine, spiegelbildliche Flecken unten an der Front"""
    mn, mx = P.min(0), P.max(0)
    halfw = max(-mn[0], mx[0]); h = mx[1] - mn[1]; L = mx[2] - mn[2]
    lum = col @ np.array([0.299, 0.587, 0.114])
    sat = col.max(2) - col.min(2)
    yy, xx = np.mgrid[0:size, 0:size]
    mxs = (xx + 0.5 - size / 2) / sc + ctr[0]; mys = (size / 2 - (yy + 0.5)) / sc + ctr[1]
    blue_glass = (col[..., 2] > col[..., 0] + 25) & (col[..., 2] > 150)
    cand = (lum > 185) & (zb < mn[2] + 0.22 * L) & (mys < mn[1] + 0.62 * h) & (mys > mn[1] + 0.06 * h) & \
           (np.abs(mxs) > 0.22 * halfw) & (np.abs(mxs) < 0.98 * halfw) & ~blue_glass
    # zusammenhaengende Flecken
    lab = np.zeros((size, size), int); blobs = []
    for y0 in range(size):
        for x0 in range(size):
            if cand[y0, x0] and not lab[y0, x0]:
                st = [(y0, x0)]; lab[y0, x0] = len(blobs) + 1; pts = []
                while st:
                    a, b = st.pop(); pts.append((a, b))
                    for da, db in ((1, 0), (-1, 0), (0, 1), (0, -1)):
                        c, d = a + da, b + db
                        if 0 <= c < size and 0 <= d < size and cand[c, d] and not lab[c, d]:
                            lab[c, d] = len(blobs) + 1; st.append((c, d))
                pts = np.array(pts)
                area = len(pts) / sc ** 2
                bx, by = mxs[pts[:, 0], pts[:, 1]].mean(), mys[pts[:, 0], pts[:, 1]].mean()
                ext = (np.ptp(mxs[pts[:, 0], pts[:, 1]]) + 1 / sc, np.ptp(mys[pts[:, 0], pts[:, 1]]) + 1 / sc)
                blobs.append((bx, by, area, lum[pts[:, 0], pts[:, 1]].mean(), ext))
    best = None
    for i, a in enumerate(blobs):
        for b in blobs[i + 1:]:
            if a[0] * b[0] >= 0:
                continue
            if abs(a[0] + b[0]) > 0.18 * halfw or abs(a[1] - b[1]) > 0.08 * h + 0.6:
                continue
            for bl in (a, b):
                pass
            if not (0.25 <= a[2] <= 0.05 * halfw * h * 4 and 0.25 <= b[2] <= 0.05 * halfw * h * 4):
                continue
            if max(a[4][0], b[4][0]) > 0.6 * halfw:     # breite Streifen (Stossstange) sind keine Lampen
                continue
            score = (a[2] + b[2]) * (a[3] + b[3])
            if best is None or score > best[0]:
                best = (score, (abs(a[0]) + abs(b[0])) / 2, (a[1] + b[1]) / 2)
    return None if best is None else (best[1], best[2])


def main():
    B = json.load(open(os.path.join(OUT, "stats", "body.json"), encoding="utf-8"))
    stats = {"ar": [], "tex": [], "std": [], "skip": []}
    sheet = []
    cache = {}
    for bid, b in sorted(B.items()):
        model = b.get("model")
        cls = (b.get("class") or "")
        if not model or bid.startswith("Z") or "yborg" in cls or "CyborgLight" in bid or model.lower().startswith(("exbloke", "cyb", "scbd")):
            continue
        key = model.lower()
        if key in cache:
            if cache[key]:
                b["headlight"] = cache[key][0]
                stats[cache[key][1]].append(bid)
            continue
        path = find_file(model, os.path.join("components", "bodies"))
        if path is None:
            cache[key] = None; stats["skip"].append(bid); continue
        P, F, tex = load_pie(path)
        if P is None or len(P) < 4 or not F:
            cache[key] = None; stats["skip"].append(bid); continue
        mn, mx = P.min(0), P.max(0)
        if mx[0] - mn[0] < 2 or mx[2] - mn[2] < 2:
            cache[key] = None; stats["skip"].append(bid); continue
        col, zb, sc, ctr = raster_front(P, F, tex)
        halfw = max(-mn[0], mx[0]); h = mx[1] - mn[1]
        how = "std"; lamp = None
        base = os.path.splitext(os.path.basename(model))[0].lower()
        if base in TEX_FIRST:
            d = detect(col, zb, P, sc, ctr)
            if d is not None:
                lamp = d; how = "tex"
        if lamp is None and base in AR_LAMPS:
            arp = find_ar(base)
            if arp is not None:
                Pa, _, _ = load_pie(arp, [os.path.join(AR, "texpages")])
                amn, amx = Pa.min(0), Pa.max(0)
                ax, ay = AR_LAMPS[base]
                x = ax * halfw / max(-amn[0], amx[0])
                y = mn[1] + (ay - amn[1]) * h / max(amx[1] - amn[1], 1e-6)
                lamp = (x, y); how = "ar"
        if lamp is None:
            d = detect(col, zb, P, sc, ctr)
            if d is not None:
                lamp = d; how = "tex"
        if lamp is None:
            # (18.11. 17:53 "als sie aus dem Tunnel herausfahren - da sieht man ganz exakt, wo die Scheinwerfer sitzen", WZ-Intro 96-98 s):
            # an der Front des Rumpfs (innerhalb der Raeder/Ketten), bei gut der halben Rumpfbreite, im oberen Teil der Frontplatte
            lamp = (0.5 * halfw, mn[1] + 0.66 * h)
        x, y = lamp
        z = None
        for shrink in (1.0, 0.9, 0.8, 0.7, 0.6, 0.5):
            z = front_z(zb, sc, ctr, x * shrink, y)
            if z is not None:
                x = x * shrink
                break
        if z is None:
            z = mn[2]
        # liegt die Stelle unter einem vorstehenden Bug versteckt, die Lampe ein wenig hoeher/tiefer an die vorderste Flaeche setzen
        best = (z, y)
        for dy in np.linspace(-0.15 * h, 0.15 * h, 13):
            zz = front_z(zb, sc, ctr, x, y + dy)
            if zz is not None and zz < best[0] - 3.0 and abs(dy) < 0.16 * h:
                best = (zz, y + dy)
        z, y = best
        hl = [round(float(x), 2), round(float(y), 2), round(float(z), 2)]
        b["headlight"] = hl
        cache[key] = (hl, how)
        stats[how].append(bid)
        if SHEET:
            im = Image.fromarray(np.clip(col, 0, 255).astype(np.uint8))
            dr = ImageDraw.Draw(im)
            for s in (1, -1):
                px, py = to_px(s * hl[0], hl[1], sc, ctr)
                dr.ellipse([px - 6, py - 6, px + 6, py + 6], outline=(255, 0, 0), width=2)
            dr.text((4, 4), "%s %s" % (base, how), fill=(255, 255, 0))
            sheet.append(im.resize((240, 240)))
    json.dump(B, open(os.path.join(OUT, "stats", "body.json"), "w", encoding="utf-8"), indent="\t", sort_keys=True)
    make_sprite()
    if SHEET and sheet:
        cols = 10
        W = Image.new("RGB", (240 * cols, 240 * ((len(sheet) + cols - 1) // cols)), (40, 44, 70))
        for k, im in enumerate(sheet):
            W.paste(im, (240 * (k % cols), 240 * (k // cols)))
        W.save(SHEET)
    print("Scheinwerfer: %d Rumpfe nach Art-Revolution-Vorbild, %d nach gemalten Lampen, %d Standardlage, %d ohne Modell; Lichthof/Ruecklicht page-1362, Lichtkegel page-1363"
          % (len(stats["ar"]), len(stats["tex"]), len(stats["std"]), len(stats["skip"])))


def find_ar(base):
    d = os.path.join(AR, "components", "bodies")
    for f in os.listdir(d) if os.path.isdir(d) else []:
        if f.lower() == base + ".pie":
            return os.path.join(d, f)
    return None


def billboard(path, page, u0, u1, R=16.0):
    pts = [(-R, -R, 0.0), (R, -R, 0.0), (R, R, 0.0), (-R, R, 0.0)]
    uv = [(u0, 1.0), (u1, 1.0), (u1, 0.0), (u0, 0.0)]
    o = ["PIE 3", "TYPE 202", "TEXTURE 0 %s 0 0" % page, "LEVELS 1", "LEVEL 1", "POINTS 4"] + ["\t%.3f %.3f %.3f" % p for p in pts] + ["POLYGONS 4"]
    for a, b, c in ((0, 1, 2), (0, 2, 3), (0, 2, 1), (0, 3, 2)):
        o.append("\t200 3 %d %d %d %.5f %.5f %.5f %.5f %.5f %.5f" % (a, b, c, uv[a][0], uv[a][1], uv[b][0], uv[b][1], uv[c][0], uv[c][1]))
    open(path, "w", encoding="latin-1", newline="\n").write("\n".join(o) + "\n")


def make_sprite():
    """(18.11. 17:30 "schau dir unbedingt das Video an - die weissen Lichtkegel sind da gut zu sehen": WZ-Intro, Fahrzeuge im Schnee und
    beim Ausfahren aus dem Bunker) - grell weisse Lampen mit grossem Lichthof, davor ein sichtbarer weisser Lichtkegel in der Luft, der zum
    Ende hin verblasst; hinten zwei rote Ruecklichter wie am Lkw im Intro.
    page-1362-headlamp.png: links weisser Lichthof (Scheinwerfer), rechts roter (Ruecklicht); page-1363-headbeam.png: Lichtkegel"""
    S = 128
    yy, xx = np.mgrid[0:S, 0:S].astype(float)
    dx = (xx + 0.5 - S / 2) / (S / 2); dy = (yy + 0.5 - S / 2) / (S / 2)
    r = np.hypot(dx, dy)
    halo = np.clip(1 - r, 0, 1) ** 2.6
    core = np.clip(1 - r / 0.22, 0, 1) ** 1.1
    streak = np.exp(-(dy / 0.04) ** 2) * np.clip(1 - np.abs(dx), 0, 1) ** 2.0 * 0.5
    white = np.array([225.0, 235.0, 255.0]) * np.clip(halo * 0.9 + streak, 0, 1)[..., None] + np.array([255.0, 253.0, 245.0]) * core[..., None]
    red = np.array([255.0, 30.0, 22.0]) * np.clip(halo * 0.85 + streak * 0.6, 0, 1)[..., None] + np.array([255.0, 170.0, 150.0]) * (core ** 1.5)[..., None]
    img = np.concatenate([white, red], axis=1)
    os.makedirs(os.path.join(OUT, "texpages"), exist_ok=True)
    Image.fromarray(np.clip(img, 0, 255).astype(np.uint8), "RGB").save(os.path.join(OUT, "texpages", "page-1362-headlamp.png"))
    # Lichtkegel: u quer (Mitte 0.5), v laengs (0 an der Lampe, 1 am Ende); hell an der Lampe, weich zu den Raendern, verblasst nach vorn
    W_, H_ = 128, 256
    u = (np.arange(W_) + 0.5) / W_; v = (np.arange(H_) + 0.5) / H_
    U, V = np.meshgrid(u, v)
    across = np.exp(-((U - 0.5) / 0.26) ** 2)
    along = (1 - V) ** 1.5 * np.clip(V / 0.04, 0, 1)
    rng = np.random.default_rng(1363)
    dust = 0.88 + 0.12 * rng.random((H_, W_))       # etwas Staub/Schnee im Licht (Intro)
    beam = across * along * dust
    rgb = np.array([235.0, 240.0, 255.0])[None, None, :] * beam[..., None]
    Image.fromarray(np.clip(rgb, 0, 255).astype(np.uint8), "RGB").save(os.path.join(OUT, "texpages", "page-1363-headbeam.png"))
    os.makedirs(os.path.join(OUT, "effects"), exist_ok=True)
    billboard(os.path.join(OUT, "effects", "modheadlamp.pie"), "page-1362-headlamp.png", 0.0, 0.5)
    billboard(os.path.join(OUT, "effects", "modtaillamp.pie"), "page-1362-headlamp.png", 0.5, 1.0)
    # Kegel-Modell: Lampe im Ursprung, Laenge 1 nach vorn (-z), am Ende halbe Breite 0.38; waagerechter + senkrechter Faecher (beidseitig)
    # (Intro: der Lichtkegel ist breit - beim Ausfahren aus dem Tunnel fuellt er fast die ganze Ausfahrt) - halber Oeffnungswinkel ca. 29 Grad
    P = [(-0.03, 0.0, 0.0), (0.03, 0.0, 0.0), (0.55, 0.0, -1.0), (-0.55, 0.0, -1.0),
         (0.0, -0.02, 0.0), (0.0, 0.02, 0.0), (0.0, 0.25, -1.0), (0.0, -0.25, -1.0)]
    UV = [(0.47, 0.0), (0.53, 0.0), (1.0, 1.0), (0.0, 1.0), (0.47, 0.0), (0.53, 0.0), (1.0, 1.0), (0.0, 1.0)]
    o = ["PIE 3", "TYPE 202", "TEXTURE 0 page-1363-headbeam.png 0 0", "LEVELS 1", "LEVEL 1", "POINTS %d" % len(P)] + ["\t%.3f %.3f %.3f" % p for p in P]
    tris = [(0, 1, 2), (0, 2, 3), (4, 5, 6), (4, 6, 7)]
    tris += [(a, c, b) for a, b, c in tris]
    o.append("POLYGONS %d" % len(tris))
    for a, b, c in tris:
        o.append("\t200 3 %d %d %d %.5f %.5f %.5f %.5f %.5f %.5f" % (a, b, c, UV[a][0], UV[a][1], UV[b][0], UV[b][1], UV[c][0], UV[c][1]))
    open(os.path.join(OUT, "effects", "modheadbeam.pie"), "w", encoding="latin-1", newline="\n").write("\n".join(o) + "\n")


if __name__ == "__main__":
    main()
