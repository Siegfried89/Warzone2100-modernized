"""solarfix.py OUT - Wunsch 16.11. 21:25: "Die Solarpanele haben die Paneele unten auf dem Boden und nicht wie in MF on top.
Ausserdem schimmern und reflektieren sie nicht wie in MF."
Die MF-Solarmodelle (mfs_x24/mfs_y22/mfs_z13, alle gleich gebaut) haben beim Umwandeln die Lage des Paneel-Teils verloren: Mast
(0..81 hoch) + zwei Paneel-Fluegel auf Hoehe 0. Hier:
  - Paneele oben auf den Mast (als eine Flaeche leicht schraeg zur Sonne),
  - eigene kleine Texturseite (Ausschnitt der MF-Seite) mit Glanzkarte: die Paneele spiegeln (Specular), der Mast nicht,
  - die Paneelzellen bekommen einen feinen blau-weissen Schimmer in der Textur.
Laeuft nach energy.py / mfstruct.py.   solarfix.py OUT

(19.11. 17:11 "Das drehen soll dann automatisch per animation kommen. In MF machen die das. Durchsuche MF nach der drehanimation."):
In 3DStructuresX.tbd hat die Gruppe "SolarPanel" zwei Netze (Mast, Paneel) und einen Animations-Datensatz (Typ 78887060):
13,33 s Schleife, 5 Schluessel je (Zeit, Wurzel-Verschiebung, 2 gepackte Gelenk-Drehungen a 3 x 10 Bit wie bei den Combots).
Das Paneel (Gelenk 1) schwenkt: Neigung -21,8 Grad -> in 3,3 s um die Hochachse auf -132 Grad -> in 3,3 s auf +29,9 Grad kippen ->
in 3,3 s zurueckschwenken -> in 3,3 s zurueckkippen. Drehpunkt = erster Anschlusspunkt des Masts (0, -0,05, 11,5) - das Paneel-Netz
traegt dazu passend Huellpunkte bei z = -11,5 (= Boden).
Jetzt: Ebene 1 = Mast (+ kurzer Gelenkzapfen bis unter das Paneel), Ebene 2 = Paneel mit ANIMOBJECT (200 Bilder, die MF-Schluessel
linear verbunden, Drehung um den Drehpunkt). Das Paneel liegt in der Datei flach auf dem Mast (Bauvorschau/Knoepfe zeigen es so).
Ausrichten beim Bauen entfaellt (Engine: Solarpaneele werden wieder als Reihe gezogen)."""
import sys, os, math, json
import numpy as np
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from PIL import Image, ImageDraw

OUT = sys.argv[1]
ST = os.path.join(OUT, "structs")
TP = os.path.join(OUT, "texpages")
PAGE = "page-447-solar.png"
SPEC = "page-447-solar_sm.png"
NORM = "page-447-solar_nm.png"
MF_X = "/home/claude/w/mf_src/3DStructuresX.tbd"
ANIM_T = 78887060   # Typ-Kennung der MF-Animations-Datensaetze
FRAMES = 200
C = np.array([[1, 0, 0], [0, 0, 1], [0, -1, 0]], float)   # MF (x, y, z hoch) -> PIE (x, Hoehe, -y)


def _R(axis, deg):
    a = math.radians(deg); c, s_ = math.cos(a), math.sin(a)
    if axis == "x": return np.array([[1, 0, 0], [0, c, -s_], [0, s_, c]])
    if axis == "y": return np.array([[c, 0, s_], [0, 1, 0], [-s_, 0, c]])
    return np.array([[c, -s_, 0], [s_, c, 0], [0, 0, 1]])


def _unpack(w):
    out = []
    for ax in range(3):
        v = (w >> (10 * ax)) & 1023
        out.append((v - 1024 if v >= 512 else v) * 360.0 / 1024)
    return out


def mf_solar():
    """MF-Daten des Solarpaneels: Massstab/Nullpunkt wie mfstruct.py, Drehpunkt des Paneels, Schluessel (Zeit, [x, y, z] Grad)"""
    sys.path.insert(0, "/home/claude/w/mf_src")
    import tbd, mfmap, collections, struct
    data, T = tbd.load(MF_X); O = tbd.objects(data, T)
    for k in list(O):
        if O[k]["bpp"] != 8: del O[k]
    S = [o for h, o in T] + [len(data)]
    G = []; cur = None
    for k, (h, o) in enumerate(T):
        if h == 3642917960: cur = [k]; G.append(cur)
        elif cur is not None: cur.append(k)
    gm, _ = mfmap.groupmap(MF_X)
    grp = None
    for gi, g in enumerate(G):
        cn = collections.Counter(); end = G[gi + 1][0] if gi + 1 < len(G) else 10 ** 9
        for kk in range(g[0], end):
            if kk in gm: cn.update(gm[kk])
        if cn and cn.most_common(1)[0][0] == "SolarPanel": grp = g; break
    assert grp is not None, "SolarPanel-Gruppe fehlt"
    ks = [k for k in grp[1:] if k in O]
    V = np.array([v[:3] for k in ks for x in O[k]["meshes"] for v in x["V"]])
    mn, mx = V.min(0), V.max(0); ext = max(mx[0] - mn[0], mx[1] - mn[1]); sc = min(105.0 / ext, 60.0)
    origin = np.array([(mn[0] + mx[0]) / 2, (mn[1] + mx[1]) / 2, mn[2]])
    # Anschlusspunkte des Masts (Ende des Datensatzes: je x, y, z, Kennung)
    post = ks[0]; ob = O[post]
    tend = max(x["vptr"] + 32 * len(x["V"]) for x in ob["meshes"]) + ob["w"] * ob["h"] * ob["bpp"] // 8
    t = data[tend:S[post + 1]]; n = len(t) // 4
    w = struct.unpack("<%dI" % n, t[:n * 4]); f = struct.unpack("<%df" % n, t[:n * 4])
    sane = lambda i: w[i] == 0 or (1e-3 < abs(f[i]) < 200)
    i = n - 1
    while i >= 0 and w[i] < 0x200000: i -= 1
    q = []
    while i >= 3 and not sane(i) and sane(i - 1) and sane(i - 2) and sane(i - 3):
        q.append(np.array([f[i - 3], f[i - 2], f[i - 1]])); i -= 4
    q = q[::-1]
    pivot = q[0]                     # (0, -0.05, 11.5): mittig ueber dem Mast; das Paneel-Netz hat Huellpunkte bei -11.5
    # Animations-Datensatz der Gruppe
    ak = [k for k in range(grp[0], grp[-1] + 1) if T[k][0] == ANIM_T][0]
    b = data[T[ak][1]:S[ak + 1]]
    nb, ksz = struct.unpack("<HH", b[0x14:0x18]); nk = struct.unpack("<I", b[0x20:0x24])[0]
    kp = struct.unpack("<I", b[0x24:0x28])[0] - T[ak][1]
    keys = []
    for j in range(nk):
        rec = b[kp + ksz * j: kp + ksz * (j + 1)]
        tt = struct.unpack("<f", rec[:4])[0]
        rots = struct.unpack("<%dI" % nb, rec[16:16 + 4 * nb])
        keys.append((tt, _unpack(rots[1])))   # Gelenk 1 = Paneel (Gelenk 0 = Mast, immer 0)
    return sc, origin, pivot, keys


def pose_at(keys, t):
    """MF-Schluessel linear (je Achse, kuerzester Weg) -> Drehmatrix (MF: Rz * Rx * Ry, wie die Combots)"""
    T = keys[-1][0]; t = t % T
    for j in range(len(keys) - 1):
        t0, a0 = keys[j]; t1, a1 = keys[j + 1]
        if t0 <= t <= t1:
            u = (t - t0) / max(1e-6, t1 - t0)
            a = []
            for x0, x1 in zip(a0, a1):
                d = (x1 - x0 + 180) % 360 - 180
                a.append(x0 + d * u)
            return _R("z", a[2]) @ _R("x", a[0]) @ _R("y", a[1])
    return np.eye(3)


def solve(RE):
    """PIE-Drehung -> ANIMOBJECT-Werte (Datei rx, ry, rz in Grad) (Engine: Rx(pitch) Ry(direction) Rz(roll))"""
    b = math.asin(max(-1, min(1, RE[0, 2]))); cb = math.cos(b)
    if abs(cb) < 1e-4: a = 0.; c = math.atan2(RE[1, 0], RE[1, 1])
    else: a = math.atan2(-RE[1, 2], RE[2, 2]); c = math.atan2(-RE[0, 1], RE[0, 0])
    return -math.degrees(a), -math.degrees(c), -math.degrees(b)


def read(path):
    L = open(path, encoding="latin-1").read().replace("\r", "").split("\n")
    tex = None; pts = []; pol = []; i = 0
    while i < len(L):
        t = L[i].split()
        if t and t[0] == "TEXTURE":
            tex = t[2]
        elif t and t[0] == "POINTS":
            n = int(t[1])
            pts = [list(map(float, L[i + 1 + k].split()[:3])) for k in range(n)]
            i += n
        elif t and t[0] == "POLYGONS":
            n = int(t[1])
            for k in range(n):
                q = L[i + 1 + k].split()
                c = int(q[1]); idx = list(map(int, q[2:2 + c])); uv = list(map(float, q[2 + c:2 + 3 * c]))
                pol.append((idx, uv))
            i += n
        i += 1
    return tex, pts, pol


def solar_maps(rgb, pm):
    """rgb: fertige Paneel-Seite (0..1), pm: Maske der Paneel-Flaechen (0..1). Schreibt SPEC und NORM."""
    import cv2
    import glanzlib as G
    S_ = rgb.shape[0]
    f = G.scale_of(rgb.shape)
    lum = G.luminance(rgb)
    panel = pm > 0.5
    ys, xs = np.nonzero(panel)
    # Zellraster aus den Helligkeits-Profilen: die Stege sind die dunklen Minima (Abstand mindestens 1/10 der Seite)
    def minima(profile, lo):
        pr = cv2.GaussianBlur(profile.astype(np.float32).reshape(-1, 1), (1, 0), 2.0).ravel()
        cand = [i for i in range(2, len(pr) - 2) if pr[i] <= pr[max(0, i - 4):i + 5].min() + 1e-6 and pr[i] < np.median(pr) * 0.93]
        out = []
        for i in sorted(cand, key=lambda i: pr[i]):
            if all(abs(i - j) >= S_ // 10 for j in out):
                out.append(i)
        return sorted(o + lo for o in out)
    x0, x1, y0, y1 = xs.min(), xs.max(), ys.min(), ys.max()
    sub = np.where(panel, lum, np.nan)
    colp = np.nanmean(sub[y0:y1 + 1, x0:x1 + 1], axis=0)
    rowp = np.nanmean(sub[y0:y1 + 1, x0:x1 + 1], axis=1)
    vx = minima(np.nan_to_num(colp, nan=np.nanmean(colp)), x0)
    vy = minima(np.nan_to_num(rowp, nan=np.nanmean(rowp)), y0)
    yy, xx = np.mgrid[0:S_, 0:S_]
    gx_ = np.array(sorted(set([x0 - 1] + vx + [x1 + 1])), float)
    gy_ = np.array(sorted(set([y0 - 1] + vy + [y1 + 1])), float)
    cx = np.clip(np.searchsorted(gx_, xx) - 1, 0, len(gx_) - 2)
    cy = np.clip(np.searchsorted(gy_, yy) - 1, 0, len(gy_) - 2)
    # Abstand zum naechsten Steg (Bildpunkte) -> Rille mit Fase (Breite ~1,6 Original-Bildpunkte)
    dx = np.min(np.abs(xx[..., None] - np.array(vx, float)[None, None, :]), axis=-1) if vx else np.full(xx.shape, 99.0)
    dy = np.min(np.abs(yy[..., None] - np.array(vy, float)[None, None, :]), axis=-1) if vy else np.full(yy.shape, 99.0)
    d = np.minimum(dx, dy)
    w = 1.6 * f
    hp = np.clip(d / w, 0.0, 1.0) ** 0.7                       # 0 im Steg, 1 auf der Zelle
    # Neigung je Zelle (fester Zufall aus der Zellnummer)
    cid = (cx * 31 + cy * 17 + 7).astype(np.int64)
    rnd = lambda k: ((cid * 2654435761 + k * 40503) % 1000003) / 1000003.0
    tx = (rnd(1) - 0.5) * 0.36
    ty = (rnd(2) - 0.5) * 0.36
    # Mast/Rahmen: Relief aus der Textur (wie Metallruempfe)
    hm = G.height_from_lum(lum, f, fine=0.6)
    h = np.where(panel, hp * 1.2, hm)
    gxs = cv2.Sobel(h.astype(np.float32), cv2.CV_32F, 1, 0, ksize=3) / 8.0
    gys = cv2.Sobel(h.astype(np.float32), cv2.CV_32F, 0, 1, ksize=3) / 8.0
    k = np.where(panel, 3.2, 2.2) * f
    nx = -gxs * k + np.where(panel & (hp > 0.95), tx, 0.0)
    ny = gys * k + np.where(panel & (hp > 0.95), ty, 0.0)
    n = np.stack([nx, ny, np.ones_like(nx)], -1)
    n /= np.linalg.norm(n, axis=-1, keepdims=True)
    G.save_rgb(os.path.join(TP, NORM), np.clip(n * 127.5 + 127.5, 0, 255).astype(np.uint8))
    # Glanz: Zellen 0,93..1,0 (Spiegel), Stege 0,5, Mast metallisch 0,30..0,70
    metal = G.metal_spec(rgb, f, lo=0.30, hi=0.70, paint_lo=0.15, paint_hi=0.35, rough_cut=0.3)
    cell = 0.93 + 0.07 * rnd(3)
    spec = np.where(panel, 0.5 + (cell - 0.5) * hp, metal)
    G.save_gray(os.path.join(TP, SPEC), spec)
    print("Solarpaneele: Glanz-/Normalenkarte - %d x %d Zellen, Zellen spiegelnd (Glanz %.2f..%.2f)" % (len(gx_) - 1, len(gy_) - 1, float(spec[panel].min()), float(spec[panel].max())))


def main():
    src = os.path.join(ST, "mfs_x24.pie")
    if not os.path.exists(src):
        print("solarfix: mfs_x24.pie fehlt - nichts zu tun"); return
    tex, pts, pol = read(src)
    page = Image.open(os.path.join(TP, tex)).convert("RGBA")
    W, H = page.size
    # Paneel-Punkte: genau auf Hoehe 0 (der Mastfuss liegt auf 0.04)
    panel = [abs(p[1]) < 0.001 for p in pts]
    # UV-Ausschnitt aller Flaechen
    us = [u for _, uv in pol for u in uv[0::2]]; vs = [v for _, uv in pol for v in uv[1::2]]
    x0, x1 = int(min(us) * W) - 2, int(math.ceil(max(us) * W)) + 2
    y0, y1 = int(min(vs) * H) - 2, int(math.ceil(max(vs) * H)) + 2
    x0, y0 = max(0, x0), max(0, y0); x1, y1 = min(W, x1), min(H, y1)
    crop = page.crop((x0, y0, x1, y1))
    S = 256
    img = np.asarray(crop.resize((S, S), Image.BICUBIC)).astype(float)
    remap = lambda u, v: ((u * W - x0) / (x1 - x0), (v * H - y0) / (y1 - y0))
    # Maske der Paneel-Flaechen im neuen Bild
    mask = Image.new("L", (S, S), 0); dm = ImageDraw.Draw(mask)
    newpol = []
    for idx, uv in pol:
        nuv = []
        for j in range(len(idx)):
            u, v = remap(uv[2 * j], uv[2 * j + 1]); nuv += [u, v]
        newpol.append((idx, nuv))
        if all(panel[i] for i in idx):
            dm.polygon([(nuv[2 * j] * S, nuv[2 * j + 1] * S) for j in range(len(idx))], fill=255)
    m = np.asarray(mask).astype(float)[..., None] / 255.0
    # Schimmer: feine diagonale Glanzstreifen + leicht blauer Ton auf den Zellen
    yy, xx = np.mgrid[0:S, 0:S]
    sheen = (0.5 + 0.5 * np.sin((xx + yy) * 0.35))[..., None]
    cell = img[..., :3] * (0.85 + 0.25 * sheen) + np.array((18, 28, 60), float) * 0.6
    img[..., :3] = img[..., :3] * (1 - m) + np.clip(cell, 0, 255) * m
    Image.fromarray(np.clip(img, 0, 255).astype(np.uint8), "RGBA").save(os.path.join(TP, PAGE))
    # Glanzkarte + Normalenkarte (Wunsch 20.11. "Die Specularmaps der Solarpanele deutlich kraeftiger machen (die Normalmaps auch), dass
    # man deutliche Sonnenreflexionen sehen kann"): die Zellen sind Spiegelflaechen (Glanzkarte ~1,0 -> scharfer Sonnenreflex der Engine),
    # jede Zelle leicht anders geneigt (bis ~10 Grad, fester Zufall) - beim Schwenken blitzen die Zellen nacheinander auf; die Stege
    # zwischen den Zellen sind Rillen mit Fase. Der Mast glaenzt metallisch (ohne Spiegelreflex), Relief aus der Textur.
    solar_maps(np.asarray(Image.open(os.path.join(TP, PAGE)).convert("RGB")).astype(np.float32) / 255.0, m[..., 0])
    # MF-Drehpunkt und Animation; Paneel-Punkte (flach, Hoehe 0 = Paneel-eigene Koordinaten) auf den Drehpunkt setzen
    sc, origin, pivot, keys = mf_solar()
    piv = np.array([(pivot[0] - origin[0]) * sc, (pivot[2] - origin[2]) * sc, -(pivot[1] - origin[1]) * sc])
    shift = np.array([pivot[0] * sc, pivot[2] * sc, -pivot[1] * sc])   # Paneel-Netz liegt relativ zum Gelenk
    post_idx = [i for i, isp in enumerate(panel) if not isp]
    pan_idx = [i for i, isp in enumerate(panel) if isp]
    def level(idx_list, pts_of, polys_of, extra_pts=(), extra_polys=()):
        remap_i = {o: n_ for n_, o in enumerate(idx_list)}
        P = [pts_of(o) for o in idx_list] + list(extra_pts)
        F = [([remap_i[i] for i in idx], uv) for idx, uv in polys_of if all(i in remap_i for i in idx)] + list(extra_polys)
        return P, F
    # Gelenkzapfen: kurzer, schmaler Vierkant von der Mastspitze bis knapp unter das Paneel (Farbe = Mittel der Mastspitze)
    top_y = max(pts[i][1] for i in post_idx)
    tops = [i for i in post_idx if pts[i][1] > top_y - 0.5]
    uvs_top = [(uv[2 * j], uv[2 * j + 1]) for idx, uv in newpol for j, i in enumerate(idx) if i in tops]
    tu = sum(u for u, v in uvs_top) / len(uvs_top); tv = sum(v for u, v in uvs_top) / len(uvs_top)
    cx_ = sum(pts[i][0] for i in tops) / len(tops); cz_ = sum(pts[i][2] for i in tops) / len(tops)
    hw = 0.3 * sc; y0_, y1_ = top_y - 1.0, piv[1] - 0.6
    base_n = len(post_idx)
    stub_pts = [(cx_ + dx, yy, cz_ + dz) for yy in (y0_, y1_) for dx, dz in ((-hw, -hw), (hw, -hw), (hw, hw), (-hw, hw))]
    stub_polys = []
    for a_ in range(4):
        b_ = (a_ + 1) % 4
        quad = [base_n + a_, base_n + b_, base_n + 4 + b_, base_n + 4 + a_]
        stub_polys.append((quad, [tu, tv] * 4))
        stub_polys.append((quad[::-1], [tu, tv] * 4))
    P1, F1 = level(post_idx, lambda i: tuple(pts[i]), newpol, stub_pts, stub_polys)
    P2, F2 = level(pan_idx, lambda i: (pts[i][0] + shift[0], pts[i][1] + shift[1], pts[i][2] + shift[2]), newpol)
    # Bilder: Drehung um den Drehpunkt (Punkte liegen absolut) -> Verschiebung = Drehpunkt - R * Drehpunkt
    T_loop = keys[-1][0]
    ms = max(1, int(round(T_loop * 1000.0 / FRAMES)))
    anim = ["ANIMOBJECT %d 0 %d" % (ms, FRAMES)]
    for fr in range(FRAMES):
        RE = C @ pose_at(keys, fr * T_loop / FRAMES) @ C.T
        pos = piv - RE @ piv
        rx, ry, rz = solve(RE)
        anim.append("\t%d %d %d %d %d %d %d 1 1 1" % (fr, round(pos[0] * 1000), round(pos[2] * 1000), round(pos[1] * 1000),
                                                       round(rx * 1000), round(ry * 1000), round(rz * 1000)))
    def lvl_txt(no, P, F):
        o = ["LEVEL %d" % no, "POINTS %d" % len(P)] + ["\t%.3f %.3f %.3f" % tuple(q) for q in P]
        # Das Spiel laedt nur Dreiecke: Vielecke als Faecher zerlegen
        T = []
        for idx, uv in F:
            for k in range(1, len(idx) - 1):
                T.append(([idx[0], idx[k], idx[k + 1]], list(uv[0:2]) + list(uv[2 * k:2 * k + 2]) + list(uv[2 * k + 2:2 * k + 4])))
        o.append("POLYGONS %d" % len(T))
        for idx, uv in T:
            o.append("\t200 3 %s %s" % (" ".join(map(str, idx)), " ".join("%.6f" % u for u in uv)))
        return o
    out = ["PIE 3", "TYPE 200", "TEXTURE 0 %s 0 0" % PAGE, "NORMALMAP 0 %s" % NORM, "SPECULARMAP 0 %s" % SPEC, "LEVELS 2"]
    out += lvl_txt(1, P1, F1)
    out += lvl_txt(2, P2, F2) + anim
    out.append("")
    txt = "\n".join(out)
    n = 0
    for name in ("mfs_x24.pie", "mfs_y22.pie", "mfs_z13.pie"):
        p = os.path.join(ST, name)
        if os.path.exists(p):
            open(p, "w", encoding="latin-1", newline="").write(txt); n += 1
    print("Solarpaneele: Mast + Paneel mit MF-Schwenkanimation (%.2f s, %d Bilder), eigene Seite %s mit Glanzkarte (%d Modelle)" % (T_loop, FRAMES, PAGE, n))


main()
