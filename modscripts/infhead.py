"""infhead.py OUT - Infanterie-Koepfe (alle 3D-Infanteriemodelle exbloke3d*.pie und dieselbe Ebene in Lauf-, Schuss- und Ziel-Animation).
 - Wunsch 18.11. 20:24: "Die Scavenger-Koepfe (alle Infanteriemodell-Koepfe) sind sehr nach oben langgezogen. Bitte realistischer
   gestalten." -> alles oberhalb des Halsansatzes (Haare, Irokesen, Dreadlocks) auf 0,68 der Hoehe, 8 % breiter.
 - Wunsch 18.11. 21:05: "Die Stirn- und Nasengeometrie aller Koepfe ist falsch und klippt ausserdem durch." Das alte Kopfnetz war ein
   kantiger Klotz mit flacher Gesichtsplatte und Kante an der Stirn, die Nase nur gemalt, und fast die Haelfte seiner Dreiecke war
   verkehrt herum gedreht (von aussen unsichtbar -> man sah durch den Kopf auf die Innenseite). Es wird ganz ersetzt durch den neuen Kopf
   aus headshape.py: runde Schaedelkuppel, Stirn, Brauenwulst, Augenhoehlen, plastische Nase, Wangenknochen, Lippen, Kinn, Ohren, Hals;
   alle Dreiecke nach aussen.
   Textur: die gemalten Gesichter (Augen, Brauen, Nase, Mund, Bart, Haare, Balaklava, Brillen) bleiben. Jeder neue Punkt holt sich seinen
   Texturpunkt vom alten Kopf in derselben Richtung (von der Kopfmitte aus); dabei werden die Hoehen so verschoben, dass gemalte Brauen,
   Augen, Nasenloecher, Mund und Kinn genau auf Brauenwulst, Augenhoehlen, Nase, Lippen und Kinn des neuen Kopfes liegen.
   Was am Kopf haengt (Haare, Irokesen, Stacheln, Dreadlocks, Kappen) wandert mit: gleicher Abstand zur Kopfhaut wie vorher; was danach
   noch in der Luft steht, wird an die Kopfhaut gesetzt (20:46 "Die Punkfrisuren connecten nicht mit dem Kopf").
   Helme der NP-Soldaten macht npsoldier.py schon im Endmass passend zu diesem Kopf - die bleiben, wie sie sind.
Laeuft NACH allen Skripten, die 3D-Infanterie anlegen (npsoldier.py, infready.py), VOR infskin.py und impostors.py.
infhead.py OUT"""
import sys, os, glob, re, math
import numpy as np
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import animpose as ap
import headshape as hs

Y0 = 16.0        # Halsansatz (oberhalb der Schultern)
K_Y = 0.68       # Hoehe des Kopfes
W_X = 0.08       # Gesicht/Schaedel breiter
FAMILY = ("exbloke3d{}.pie", "runanim3d{}.pie", "fireknee3d{}.pie", "fireknee3d{}-aim.pie")
# gemalte Gesichtszuege in der alten Kopftextur (Pixel im 256er-Koerperbild; alle Infanterie-Texturen sind gleich aufgeteilt):
# Spalte der Gesichtsmitte, Augenmitten, und Zeilen (Oberkante der alten Gesichtsplatte = Haaransatz, Brauen, Augen, Nasenloecher, Mund,
# Kinn, Kinn-Unterkante) -> Hoehe am neuen Kopf
TEX_U_MID = 47.0
TEX_EYE_U = 40.0
TEX_ROWS = ((88.3, 18.90), (96.0, hs.F_BROW), (100.5, hs.F_EYE), (108.0, hs.F_NOSTRIL), (112.0, hs.F_MOUTH), (126.0, hs.F_CHIN), (132.0, 16.36))
# neue Aufteilung des Kopfes in der Textur (dort lag der alte Kopf; frei von allen anderen Flaechen - nachgemessen): ein Band rundherum
# (vorn in der Mitte, hinten die Naht), darunter der Hals, oben der Scheitel von oben gesehen. Jeder Texel gehoert genau einer Stelle
# des Kopfes -> infskin.py kann Licht und Schatten (Nase, Brauen, Kinn) sauber einbacken.
BAND_U0, BAND_U1, BAND_V0, BAND_V1 = 1.0, 83.0, 88.0, 130.0      # Kopf von Unterkiefer (unten) bis CAP_Y (oben)
NECK_V0, NECK_V1 = 131.0, 136.0                                  # sichtbarer Hals
CAP_U, CAP_V, CAP_K = 48.0, 72.0, (12.0, 9.6)                     # Scheitel: u = CAP_U - 12 x, v = CAP_V + 9,6 (z - ZC)
CAP_Y = 18.78


def components(n, polys):
    par = list(range(n))
    def f(a):
        while par[a] != a:
            par[a] = par[par[a]]; a = par[a]
        return a
    for l in polys:
        idx = parse(l)[0]
        for x in idx[1:]:
            ra, rb = f(idx[0]), f(x)
            if ra != rb: par[ra] = rb
    return np.array([f(i) for i in range(n)])


def parse(l):
    q = l.split(); fl = int(q[0], 16); c = int(q[1]); idx = [int(x) for x in q[2:2 + c]]
    ta = 4 if fl & 0x4000 else 0
    uv = [float(x) for x in q[2 + c + ta:2 + c + ta + 2 * c]]
    return idx, uv


def classify(P, polys, TW=None):
    """Teile: Rumpf (mit dem alten Kopf), Schulterpanzer/-stacheln (bleiben), Helme (schon im Endmass, bleiben), Rest am Kopf.
    NP-Seiten (512 breit): alles, was npsoldier.py schon im Endmass baut (Helm, Band, Schutzbrille), hat seine Texturpunkte in der rechten
    Seitenhaelfte (u >= 0,5) - die Teile bleiben, wie sie sind."""
    comp = components(len(P), polys)
    torso = None
    keep = np.zeros(len(P), bool)
    if TW is not None and TW >= 512:
        right = {}
        for l in polys:
            idx, uv = parse(l)
            r = all(uv[2 * k] >= 0.5 for k in range(len(idx)))
            c0 = comp[idx[0]]
            right[c0] = right.get(c0, True) and r
        for c0, r in right.items():
            if r and P[comp == c0][:, 1].min() > Y0 - 3.0:
                keep |= comp == c0
    for cid in np.unique(comp):
        sel = comp == cid; Q = P[sel]
        if Q[:, 1].min() < Y0 - 3.0:
            torso = cid; continue
        if sel.sum() < 2:
            continue
        if abs(Q[:, 0].mean()) > 2.0 or np.abs(Q[:, 0]).max() > 2.6:     # Schulterteile seitlich neben dem Kopf
            keep |= sel; continue
        ext = Q.max(0) - Q.min(0)
        if sel.sum() >= 100 and ext[0] > 2.4 and ext[2] > 3.0 and Q[:, 1].max() > 19.0:    # Helm, Helmband (npsoldier.py)
            keep |= sel
    # kleine Teile auf dem Helm (Katzenaugen am Helmband) gehoeren dazu
    hel = keep & (P[:, 1] > Y0 + 1.0)
    if hel.any():
        lo, hi = P[hel].min(0) - 0.08, P[hel].max(0) + 0.08
        hc = (P[hel].min(0) + P[hel].max(0)) / 2; ha = (P[hel].max(0) - P[hel].min(0)) / 2
        for cid in np.unique(comp):
            sel = (comp == cid) & ~keep
            if cid == torso or not sel.any(): continue
            Q = P[sel]
            if (Q >= lo).all() and (Q <= hi).all() and (np.linalg.norm((Q[:, [0, 2]] - hc[[0, 2]]) / ha[[0, 2]], axis=1) > 0.8).all():
                keep |= sel
    return comp, torso, keep


def squash(P, keep):
    R = P.copy()
    up = ~keep & (P[:, 1] > Y0)
    y = P[up, 1]
    R[up, 1] = Y0 + (y - Y0) * K_Y
    s = np.clip((y - 16.6) / 0.8, 0.0, 1.0)
    R[up, 0] = P[up, 0] * (1.0 + W_X * s)
    return R


# ---------------------------------------------------------------- Strahlen
def raycast(O, D, V, chunk=96):
    """O (3,), D (M,3) Richtungen (Laenge 1), V (T,3,3) Dreiecke -> Abstand zum aeussersten Treffer (nan = keiner), Dreieck"""
    e1 = V[:, 1] - V[:, 0]; e2 = V[:, 2] - V[:, 0]
    tvec = O[None, :] - V[:, 0]
    qvec = np.cross(tvec, e1)
    tt = np.full(len(D), np.nan); kk = np.zeros(len(D), int)
    for s0 in range(0, len(D), chunk):
        Dc = D[s0:s0 + chunk]
        pvec = np.cross(Dc[:, None, :], e2[None, :, :])
        det = (e1[None] * pvec).sum(-1)
        with np.errstate(divide="ignore", invalid="ignore"):
            inv = np.where(np.abs(det) < 1e-12, np.nan, 1.0 / det)
            u = (tvec[None] * pvec).sum(-1) * inv
            v = (Dc[:, None, :] * qvec[None]).sum(-1) * inv
            t = (e2[None] * qvec[None]).sum(-1) * inv
            ok = (u >= -1e-6) & (v >= -1e-6) & (u + v <= 1 + 1e-6) & (t > 1e-6)
        t = np.where(ok, t, -np.inf)
        k = t.argmax(1); best = t[np.arange(len(Dc)), k]
        tt[s0:s0 + chunk] = np.where(np.isfinite(best), best, np.nan); kk[s0:s0 + chunk] = k
    return tt, kk


def to_ae(Q, C, A):
    n = (Q - C) / A
    return np.arctan2(n[:, 0], n[:, 2]), np.arctan2(n[:, 1], np.hypot(n[:, 0], n[:, 2]))


def from_ae(a, e, A):
    d = np.c_[np.cos(e) * np.sin(a), np.sin(e), np.cos(e) * np.cos(a)] * A
    return d / np.linalg.norm(d, axis=1, keepdims=True)


def ell_r(D, A):
    """Abstand Mitte -> Ellipsoid (Halbachsen A) laengs D (Ersatz, wenn ein Strahl das Netz verfehlt)"""
    return 1.0 / np.linalg.norm(D / A, axis=1)


class Warp:
    """Richtungen am neuen Kopf <-> am alten Kopf (Hoehenwinkel und Seitenwinkel stueckweise linear, durch die Gesichtszuege)"""
    def __init__(self, e_pairs, a_pair):
        pairs = sorted(e_pairs)
        en, eo = [-math.pi / 2], [-math.pi / 2]
        for a, b in pairs:
            if a > en[-1] + 1e-3 and b > eo[-1] + 1e-3 and a < math.pi / 2 - 1e-3 and b < math.pi / 2 - 1e-3:
                en.append(a); eo.append(b)
        en.append(math.pi / 2); eo.append(math.pi / 2)
        self.en, self.eo = np.array(en), np.array(eo)
        an, ao = a_pair
        if not (0.05 < an < 1.3 and 0.05 < ao < 1.3):
            an = ao = 0.4
        self.an = np.array([0.0, an, math.pi / 2, math.pi]); self.ao = np.array([0.0, ao, math.pi / 2, math.pi])
    def fwd(self, a, e):
        return np.sign(a) * np.interp(np.abs(a), self.an, self.ao), np.interp(e, self.en, self.eo)
    def inv(self, a, e):
        return np.sign(a) * np.interp(np.abs(a), self.ao, self.an), np.interp(e, self.eo, self.en)


# ---------------------------------------------------------------- Textur-Aufteilung des neuen Kopfes
def _u_of(ph):
    s = math.copysign((abs(ph) / math.pi) ** (1 / 1.3), ph)          # vorn mehr Texel (Gesicht), hinten weniger
    c = (BAND_U0 + BAND_U1) / 2.0
    return c - (c - BAND_U0) * s


def layout_px(HP, HT, nh, prm):
    """Texturpunkte (Pixel im 256er-Koerperbild) je Dreiecksecke"""
    UVP = np.zeros((len(HT), 3, 2))
    for f, tri in enumerate(HT):
        if max(tri) >= nh:                                           # Hals
            for k, v in enumerate(tri):
                y, ph = prm[v]
                UVP[f, k] = (_u_of(ph), NECK_V1 - (NECK_V1 - NECK_V0) * min(1.0, max(0.0, (y - hs.NECK_Y0) / (16.40 - hs.NECK_Y0))))
        elif all(HP[v, 1] >= CAP_Y - 1e-6 for v in tri):             # Scheitel von oben
            for k, v in enumerate(tri):
                UVP[f, k] = (CAP_U - CAP_K[0] * HP[v, 0], CAP_V + CAP_K[1] * (HP[v, 2] - hs.ZC))
        else:                                                         # Band
            us = [_u_of(prm[v][1]) if prm[v][1] is not None else None for v in tri]
            for k, v in enumerate(tri):
                y = prm[v][0]
                u = us[k] if us[k] is not None else np.mean([x for x in us if x is not None])
                vv = BAND_V1 - (BAND_V1 - BAND_V0) * (y - hs.Y_BOT) / (CAP_Y - hs.Y_BOT)
                UVP[f, k] = (u, min(vv, BAND_V1 + 0.5))
    return UVP


def raster(UVP, P3, HT):
    """alle Texel (Mitte) in den Dreiecken -> (ys, xs, 3D-Punkte, Dreieck)"""
    ys, xs, X, F = [], [], [], []
    for f, tri in enumerate(HT):
        uv = UVP[f]; u, v = uv[:, 0], uv[:, 1]
        x0, x1 = int(math.floor(u.min())), int(math.ceil(u.max())); y0, y1 = int(math.floor(v.min())), int(math.ceil(v.max()))
        den = (v[1] - v[2]) * (u[0] - u[2]) + (u[2] - u[1]) * (v[0] - v[2])
        if abs(den) < 1e-9: continue
        gx, gy = np.meshgrid(np.arange(x0, x1 + 1) + 0.5, np.arange(y0, y1 + 1) + 0.5)
        w0 = ((v[1] - v[2]) * (gx - u[2]) + (u[2] - u[1]) * (gy - v[2])) / den
        w1 = ((v[2] - v[0]) * (gx - u[2]) + (u[0] - u[2]) * (gy - v[2])) / den
        w2 = 1 - w0 - w1
        ok = (w0 >= -1e-3) & (w1 >= -1e-3) & (w2 >= -1e-3)
        if not ok.any(): continue
        W3 = np.stack([w0[ok], w1[ok], w2[ok]], -1)
        X.append(W3 @ P3[list(tri)]); ys.append((gy[ok] - 0.5).astype(int)); xs.append((gx[ok] - 0.5).astype(int)); F.append(np.full(ok.sum(), f))
    return np.concatenate(ys), np.concatenate(xs), np.vstack(X), np.concatenate(F)


def bilinear(img, u, v):
    H, W = img.shape[:2]
    x = np.clip(u - 0.5, 0, W - 1.001); y = np.clip(v - 0.5, 0, H - 1.001)
    x0 = np.floor(x).astype(int); y0 = np.floor(y).astype(int); fx = (x - x0)[:, None]; fy = (y - y0)[:, None]
    return (img[y0, x0] * (1 - fx) * (1 - fy) + img[y0, x0 + 1] * fx * (1 - fy) + img[y0 + 1, x0] * (1 - fx) * fy + img[y0 + 1, x0 + 1] * fx * fy)


# ---------------------------------------------------------------- Kopf ersetzen
def rebuild(P, polys, TW, TH, img=None):
    comp, torso, keep = classify(P, polys, TW)
    if torso is None:
        return None
    R = squash(P, keep)
    old_v, old_uv, rest = [], [], []
    for l in polys:
        idx, uv = parse(l)
        if all(comp[i] == torso for i in idx) and any(P[i, 1] > 16.55 for i in idx):
            for k in range(1, len(idx) - 1):
                tri = (0, k, k + 1)
                old_v.append([R[idx[j]] for j in tri]); old_uv.append([uv[2 * j:2 * j + 2] for j in tri])
            continue
        rest.append(l.strip())
    OV = np.array(old_v); OUV = np.array(old_uv)                # (T,3,3), (T,3,2) normiert
    ov = OV.reshape(-1, 3)
    C_old = (ov.min(0) + ov.max(0)) / 2.0; A_old = (ov.max(0) - ov.min(0)) / 2.0

    HP, HT, nh = hs.head_mesh()
    HT = np.array(HT)
    hv = HP[:nh]
    C_new = (hv.min(0) + hv.max(0)) / 2.0; A_new = (hv.max(0) - hv.min(0)) / 2.0
    headT = HT[(HT < nh).all(1)]
    NV = HP[headT]

    # Gesichtszuege: alte Lage aus der gemalten Textur, neue aus headshape
    px = OUV * np.array([TW, TH])
    def tex3d(u, v):
        for k in range(len(OV)):
            a, b, c = px[k]
            den = (b[1] - c[1]) * (a[0] - c[0]) + (c[0] - b[0]) * (a[1] - c[1])
            if abs(den) < 1e-9: continue
            w0 = ((b[1] - c[1]) * (u - c[0]) + (c[0] - b[0]) * (v - c[1])) / den
            w1 = ((c[1] - a[1]) * (u - c[0]) + (a[0] - c[0]) * (v - c[1])) / den
            w2 = 1 - w0 - w1
            if min(w0, w1, w2) >= -1e-6:
                return w0 * OV[k, 0] + w1 * OV[k, 1] + w2 * OV[k, 2]
        return None
    e_pairs = []
    for vrow, ynew in TEX_ROWS:
        po = tex3d(TEX_U_MID, vrow)
        if po is None: continue
        _, eo = to_ae(po[None], C_old, A_old)
        _, en = to_ae(hs.front_point(ynew)[None], C_new, A_new)
        e_pairs.append((float(en[0]), float(eo[0])))
    po = tex3d(TEX_EYE_U, 100.5)
    phis = np.linspace(0, 1.2, 600)
    xs = np.array([hs.head_point(hs.F_EYE, f)[0] for f in phis])
    pn = hs.head_point(hs.F_EYE, phis[np.argmin(np.abs(np.abs(xs) - hs.EYE_X))])
    a_pair = (abs(float(to_ae(pn[None], C_new, A_new)[0][0])), abs(float(to_ae(po[None], C_old, A_old)[0][0])) if po is not None else 0.4)
    W = Warp(e_pairs, a_pair)

    # neue Texturpunkte (eigene Aufteilung) und die Textur dazu: jeder Texel holt seine Farbe vom alten Kopf in derselben Richtung
    HP2, HT2, nh2, prm = hs.head_mesh_prm()
    assert len(HP2) == len(HP) and nh2 == nh
    UVP = layout_px(HP, HT, nh, prm)
    lines = []
    n0 = len(R)
    for f, (a, b, c) in enumerate(HT):
        uvs = " ".join("%.6f %.6f" % (UVP[f, k, 0] / TW, UVP[f, k, 1] / TH) for k in range(3))
        lines.append("200 3 %d %d %d %s" % (a + n0, b + n0, c + n0, uvs))
    new_img = None
    if img is not None:
        ys, xs, X, F = raster(UVP, HP, HT)
        a_, e_ = W.fwd(*to_ae(X, C_new, A_new))
        lift = np.zeros(len(X))
        D = from_ae(a_, e_, A_old)
        tt, kk = raycast(C_old, D, OV)
        for _ in range(20):                                     # unten offen (Hals): Strahl anheben, bis er den alten Kopf trifft
            miss = np.isnan(tt)
            if not miss.any(): break
            lift[miss] += 0.06
            D[miss] = from_ae(a_[miss], np.minimum(e_[miss] + lift[miss], 1.5), A_old)
            t2, k2 = raycast(C_old, D[miss], OV); tt[miss] = t2; kk[miss] = k2
        ok = ~np.isnan(tt)
        Xo = C_old + D * np.nan_to_num(tt)[:, None]
        T0 = OV[kk]; e1 = T0[:, 1] - T0[:, 0]; e2 = T0[:, 2] - T0[:, 0]; q = Xo - T0[:, 0]
        d11 = (e1 * e1).sum(1); d12 = (e1 * e2).sum(1); d22 = (e2 * e2).sum(1); den = d11 * d22 - d12 * d12
        w1 = (d22 * (q * e1).sum(1) - d12 * (q * e2).sum(1)) / den; w2 = (d11 * (q * e2).sum(1) - d12 * (q * e1).sum(1)) / den
        UVo = (1 - w1 - w2)[:, None] * OUV[kk, 0] + w1[:, None] * OUV[kk, 1] + w2[:, None] * OUV[kk, 2]
        col = bilinear(img, UVo[:, 0] * TW, UVo[:, 1] * TH)
        new_img = img.copy()
        new_img[ys[ok], xs[ok]] = col[ok]
        # Raender der neuen Flaechen um 2 Texel auffuellen (Filterung), nur innerhalb der freien Bereiche
        filled = np.zeros(img.shape[:2], bool); filled[ys[ok], xs[ok]] = True
        free = np.zeros(img.shape[:2], bool)
        free[int(BAND_V0) - 1:int(NECK_V1) + 1, int(BAND_U0) - 1:int(BAND_U1) + 1] = True
        free[int(CAP_V - 15) - 1:int(BAND_V0) - 1, 32:64] = True
        from scipy import ndimage as ndi
        _, (iy, ix) = ndi.distance_transform_edt(~filled, return_indices=True)
        dist = ndi.distance_transform_edt(~filled)
        pad = free & ~filled & (dist <= 2.5)
        new_img[pad] = new_img[iy[pad], ix[pad]]

    # Teile am Kopf mitnehmen (gleicher Abstand zur Kopfhaut), danach freistehende an die Kopfhaut setzen
    R = follow(R, comp, torso, keep, OV, C_old, A_old, NV, C_new, A_new, W, P)
    RR = np.vstack([R, HP]); PL = rest + lines
    nr = len(rest)
    g_head = [nr + f for f, t3 in enumerate(HT) if (t3 < nh).all()]
    g_neck = [nr + f for f, t3 in enumerate(HT) if not (t3 < nh).all()]
    groups = [g_head, g_neck]
    # Helm(e): je Seite (aussen/innen, beidseitig gezeichnet) glatt
    hel = keep & (R[:, 1] > Y0 + 1.0)
    for cid in np.unique(comp[hel]):
        sel = comp == cid
        if sel.sum() < 40: continue
        cc = np.array([0.0, 17.9, -0.45]); ga, gb = [], []      # Seite = von der Kopfmitte aus (auch fuer duenne Teile wie die Brille)
        for p, l in enumerate(rest):
            i3 = parse(l)[0]
            if not all(comp[i] == cid for i in i3): continue
            f = np.cross(R[i3[2]] - R[i3[0]], R[i3[1]] - R[i3[0]])
            (ga if f @ (R[i3].mean(0) - cc) >= 0 else gb).append(p)
        groups += [ga, gb]
    return RR, PL, corner_normals(RR, PL, groups), new_img


def follow(R, comp, torso, keep, OV, C_old, A_old, NV, C_new, A_new, W, P0=None):
    out = R.copy()
    for cid in np.unique(comp):
        sel = (comp == cid) & ~keep
        if cid == torso or sel.sum() < 3:
            continue
        Q = R[sel]
        if Q[:, 1].mean() < Y0 + 0.3 or np.abs(Q[:, 0]).max() > 2.6:
            continue
        ao, eo = to_ae(Q, C_old, A_old)
        Do = from_ae(ao, eo, A_old)
        ro, _ = raycast(C_old, Do, OV); ro = np.where(np.isnan(ro), ell_r(Do, A_old), ro)
        delta = np.linalg.norm(Q - C_old, axis=1) - ro
        an, en = W.inv(ao, eo)
        Dn = from_ae(an, en, A_new)
        rn, _ = raycast(C_new, Dn, NV); rn = np.where(np.isnan(rn), ell_r(Dn, A_new), rn)
        Qn = C_new + Dn * (rn + delta)[:, None]
        disp = Qn - Q
        root = int(np.argmin(delta))
        w = np.clip((delta - delta[root] - 0.35) / 0.45, 0.0, 1.0)[:, None]      # weit Abstehendes (Stachelspitzen) starr mit dem Ansatz
        Qn = Q + (1 - w) * disp + w * disp[root]
        if P0 is not None:
            # (Wunsch 21.11. 12:44 "diese seltsame Texturveraenderung an den Punk-Frisuren ... das Rot sieht jetzt viel dunkler aus als
            # das leuchtende vorher ... diese kleinen Aenderungen waren nicht noetig und gewollt"): die Haare wurden mit dem Kopf auf 0,68
            # gestaucht - kurze Stacheln, viel weniger leuchtendes Rot/Petrol. Was von der Kopfhaut absteht, behaelt jetzt seine
            # urspruengliche Form und Groesse (nur der Ansatz sitzt auf dem neuen Kopf)
            Q0 = P0[sel]
            Qn = (1 - w) * Qn + w * (Qn[root] + (Q0 - Q0[root]))
        # haengt es jetzt in der Luft? -> an die Kopfhaut
        Dd = Qn - C_new; dist = np.linalg.norm(Dd, axis=1); Dd /= dist[:, None]
        rs, _ = raycast(C_new, Dd, NV); rs = np.where(np.isnan(rs), ell_r(Dd, A_new), rs)
        gap = dist - rs
        ext = Qn.max(0) - Qn.min(0)
        if gap.min() > -0.04 and not (ext[0] > 1.6 * A_new[0] and ext[2] > 1.6 * A_new[2]):
            r2 = int(np.argmin(gap))
            Qn = Qn - Dd[r2] * (gap[r2] + 0.10)
        out[sel] = Qn
    return out


def corner_normals(R, polylines, groups):
    """je Polygon drei Eckennormalen wie die Engine sie rechnet (Flaechennormale = cross(p3-p1, p2-p1)); in den Gruppen (Mengen von
    Polygon-Nummern) geglaettet: Mittel aller Flaechen der Gruppe am selben Ort (Naht hinten am Kopf eingeschlossen)"""
    idx = [parse(l)[0] for l in polylines]
    F = np.array([np.cross(R[i[2]] - R[i[0]], R[i[1]] - R[i[0]]) for i in idx])          # Flaeche-gewichtet
    out = [[f / max(np.linalg.norm(f), 1e-12)] * 3 for f in F]
    for g in groups:
        acc = {}
        for p in g:
            for v in idx[p]:
                k = tuple(np.round(R[v], 3)); acc[k] = acc.get(k, 0) + F[p]
        for p in g:
            fn = out[p][0]
            ns = []
            for v in idx[p]:
                n = acc[tuple(np.round(R[v], 3))]; n = n / max(np.linalg.norm(n), 1e-12)
                ns.append(n if n @ fn > 0.25 else fn)      # scharfe Kante (z. B. Helmrand): flach
            out[p] = ns
    return out


def write_level0(text, R, polylines, normals=None):
    L = text.split("\n")
    i = next(k for k, l in enumerate(L) if l.startswith("LEVEL 1"))
    j = next(k for k in range(i, len(L)) if L[k].startswith("POINTS"))
    n = int(L[j].split()[1])
    L[j:j + 1 + n] = ["POINTS %d" % len(R)] + ["\t%.4f %.4f %.4f" % tuple(p) for p in R]
    k = next(x for x in range(j, len(L)) if L[x].startswith("POLYGONS"))
    m = int(L[k].split()[1])
    nl = []
    if normals is not None:
        if L[k - 1].strip() and L[k - 1].split()[0] == "NORMALS":
            raise SystemExit("schon NORMALS in LEVEL 1")
        nl = ["NORMALS %d" % len(polylines)] + ["\t" + " ".join("%.4f %.4f %.4f" % tuple(n) for n in ns) for ns in normals]
    L[k:k + 1 + m] = nl + ["POLYGONS %d" % len(polylines)] + ["\t" + pl for pl in polylines]
    return "\n".join(L)


if __name__ == "__main__":
    OUT = sys.argv[1]
    BD = os.path.join(OUT, "components", "bodies")
    from PIL import Image
    nf = 0; nm = 0; pages_done = set()
    for stand in sorted(glob.glob(os.path.join(BD, "exbloke3d*.pie"))):
        suf = os.path.basename(stand)[len("exbloke3d"):-4]
        if suf.endswith("-aim"):
            continue
        t = open(stand, encoding="latin-1").read()
        lv = ap.levels(t)[0]
        page = re.search(r"^TEXTURE \d+ (\S+)", t, re.M).group(1)
        tpath = os.path.join(OUT, "texpages", page)
        im = Image.open(tpath).convert("RGBA")
        TW, TH = im.size
        res = rebuild(lv["points"], lv["polys"], TW, TH, None if page in pages_done else np.asarray(im).astype(float))
        if res is None:
            print("  ohne Rumpf:", os.path.basename(stand)); continue
        R, PL, NL, new_img = res
        if new_img is not None:
            Image.fromarray(np.clip(new_img + 0.5, 0, 255).astype(np.uint8), "RGBA").save(tpath)
            pages_done.add(page)
        nm += 1
        for pat in FAMILY:
            path = os.path.join(BD, pat.format(suf))
            if not os.path.exists(path):
                continue
            tx = open(path, encoding="latin-1").read()
            P2 = ap.levels(tx)[0]["points"]
            if P2.shape != lv["points"].shape or np.abs(P2 - lv["points"]).max() > 1e-3:
                print("  uebersprungen (andere Punkte):", os.path.basename(path)); continue
            open(path, "w", encoding="latin-1", newline="").write(write_level0(tx, R, PL, NL))
            nf += 1
    print("Infanterie-Koepfe neu (runder Schaedel, Stirn, Nase, Kinn, Ohren; Gesichter wie gemalt): %d Modelle, %d Dateien, %d Texturen" % (nm, nf, len(pages_done)))
