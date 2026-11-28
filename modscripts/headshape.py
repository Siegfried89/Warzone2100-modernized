"""headshape.py - der gemeinsame neue Infanterie-Kopf (Wunsch 18.11. 21:05: "Die Stirn- und Nasengeometrie aller Koepfe ist falsch und
klippt ausserdem durch").
Endmass (so wie er im Spiel steht, nach der Stauchung durch infhead.py), Grundstellung von LEVEL 1: vorn = +z, oben = +y, Halsansatz
y 16. Genutzt von infhead.py (Kopf ersetzen) und npsoldier.py (Helm passend darueber).
Form: Schaedel mit runder Kuppel, Stirn leicht zurueck, Brauenwulst, Augenhoehlen, plastische Nase (Ruecken, Spitze, Nasenfluegel),
Wangenknochen, Lippen, Kinn, zum Kinn schmaler werdender Kiefer, Ohren, Hinterkopf; Hals als eigener Zylinder (steckt oben im Kopf und
unten im Rumpf, fuellt die Halsoeffnung des Rumpfes)."""
import math
import numpy as np

ZC = -0.42                      # Kopfmitte in der Tiefe
Y_BOT, Y_TOP = 16.17, 19.53     # Unterkiefer-Unterseite .. Scheitel
Y_DOME = 18.40                  # darueber runde Kuppel
# Merkmale vorn in der Mitte (Hoehe) - die gemalten Gesichter werden auf diese Hoehen gelegt (infhead.py)
F_BROW, F_EYE, F_NOSTRIL, F_MOUTH, F_CHIN = 18.12, 17.86, 17.18, 16.90, 16.55
EYE_X = 0.42
NECK_Z, NECK_RX, NECK_RZ, NECK_Y0, NECK_Y1 = -0.40, 0.84, 0.98, 15.90, 17.30

#               y      halbe Breite  vorn (ab ZC)  hinten (ab ZC)
_PROF = np.array([
    (16.17, 0.30, 0.50, 0.62),
    (16.30, 0.62, 1.10, 0.95),
    (16.50, 0.88, 1.40, 1.08),
    (16.70, 0.98, 1.47, 1.20),
    (16.90, 1.06, 1.51, 1.34),
    (17.20, 1.17, 1.53, 1.50),
    (17.50, 1.26, 1.53, 1.60),
    (17.85, 1.31, 1.52, 1.66),
    (18.10, 1.33, 1.56, 1.68),
    (18.40, 1.33, 1.55, 1.66),
])


def _smooth_interp(y, col):
    """glatte Kurve durch die Tabelle (Catmull-Rom), unterhalb der Kuppel"""
    ys = _PROF[:, 0]; vs = _PROF[:, col]
    y = min(max(y, ys[0]), ys[-1])
    k = min(int(np.searchsorted(ys, y, side="right")) - 1, len(ys) - 2)
    t = (y - ys[k]) / (ys[k + 1] - ys[k])
    p0 = vs[max(k - 1, 0)]; p1 = vs[k]; p2 = vs[k + 1]; p3 = vs[min(k + 2, len(vs) - 1)]
    return 0.5 * ((2 * p1) + (-p0 + p2) * t + (2 * p0 - 5 * p1 + 4 * p2 - p3) * t * t + (-p0 + 3 * p1 - 3 * p2 + p3) * t ** 3)


def profile(y):
    """(halbe Breite, vorn, hinten) auf Hoehe y"""
    if y <= Y_DOME:
        return tuple(_smooth_interp(y, c) for c in (1, 2, 3))
    s = math.sqrt(max(0.0, 1.0 - ((y - Y_DOME) / (Y_TOP - Y_DOME)) ** 2))
    w, f, b = (_PROF[-1, c] for c in (1, 2, 3))
    return w * s, f * s, b * s


def _bump(x, y, cx, cy, sx, sy):
    return math.exp(-(((x - cx) / sx) ** 2 + ((y - cy) / sy) ** 2))


def _nose(x, y):
    """Vorsprung der Nase vor dem Gesicht"""
    if not (17.10 < y < 17.98):
        return 0.0
    if y >= 17.30:                                     # Ruecken: vom Steg (zwischen den Augen) bis zur Spitze
        t = (17.98 - y) / (17.98 - 17.30)
        prof = 0.03 + 0.33 * t ** 1.3
        wid = 0.10 + 0.08 * t
    else:                                              # unter der Spitze zurueck zur Oberlippe, breite Nasenfluegel
        t = (y - 17.10) / (17.30 - 17.10)
        prof = 0.36 * math.sin(0.5 * math.pi * t) ** 0.8
        wid = 0.18 + 0.06 * (1 - t)
    return prof * math.exp(-(x / wid) ** 2)


def face_relief(x, y):
    d = 0.09 * _bump(x, y, 0.0, F_BROW, 0.85, 0.13)                                   # Brauenwulst
    d -= 0.08 * (_bump(x, y, -EYE_X, F_EYE, 0.22, 0.12) + _bump(x, y, EYE_X, F_EYE, 0.22, 0.12))    # Augenhoehlen
    d += _nose(x, y)
    d += 0.06 * (_bump(x, y, -0.85, 17.62, 0.30, 0.20) + _bump(x, y, 0.85, 17.62, 0.30, 0.20))      # Wangenknochen
    d += 0.06 * _bump(x, y, 0.0, F_MOUTH, 0.36, 0.09)                                 # Lippen
    d += 0.07 * _bump(x, y, 0.0, F_CHIN, 0.32, 0.14)                                  # Kinn
    return d


def head_point(y, phi):
    """Punkt auf dem Kopf in Hoehe y, Winkel phi um die Hochachse (0 = vorn +z, +pi/2 = +x)"""
    w, f, b = profile(y)
    s, c = math.sin(phi), math.cos(phi)
    if c >= 0:      # vorn etwas eckiger (flaecheres Gesicht)
        m = 2.4
        x = w * math.copysign(abs(s) ** (2.0 / m), s)
        z = ZC + f * abs(c) ** (2.0 / m)
        if y <= Y_DOME + 0.2:
            z += face_relief(x, y) * c ** 1.5
    else:
        x = w * s
        z = ZC - b * abs(c)
    # Ohren: flach anliegend, knapp hinter der Mitte
    if abs(x) > 0.5:
        x += math.copysign(0.13 * _bump(z, y, -0.55, 17.68, 0.30, 0.26), x) * min(1.0, abs(s) * 1.3)
    return np.array([x, y, z])


RING_Y = [16.17, 16.28, 16.40, 16.52, 16.64, 16.77, 16.90, 17.02, 17.12, 17.21, 17.30, 17.40, 17.52, 17.65, 17.78, 17.90, 18.02, 18.13,
          18.25, 18.40, 18.58, 18.78, 18.98, 19.17, 19.34, 19.47]


def head_mesh(NM=36):
    P, T, nh, _ = head_mesh_prm(NM)
    return P, T, nh


def head_mesh_prm(NM=36):
    """Kopf + Hals: Punkte (N,3), Dreiecke (Indizes, aussen = gegen den Uhrzeigersinn von aussen gesehen nicht geprueft -> siehe
    orient()). Naht hinten (phi = +-pi): eigene Punkte, damit jede Seite eigene Texturpunkte bekommen kann."""
    def phi_of(j):
        s_ = -1.0 + 2.0 * j / NM
        return math.pi * math.copysign(abs(s_) ** 1.4, s_)
    pts, tris, prm = [], [], []
    rows = []
    for y in RING_Y:
        row = []
        for j in range(NM + 1):
            row.append(len(pts)); pts.append(head_point(y, phi_of(j))); prm.append((y, phi_of(j)))
        rows.append(row)
    for r0, r1 in zip(rows[:-1], rows[1:]):
        for j in range(NM):
            tris.append((r0[j], r0[j + 1], r1[j + 1])); tris.append((r0[j], r1[j + 1], r1[j]))
    top = len(pts); pts.append(np.array([0.0, Y_TOP, ZC - 0.10])); prm.append((Y_TOP, None))
    for j in range(NM):
        tris.append((rows[-1][j], rows[-1][j + 1], top))
    bot = len(pts); pts.append(np.array([0.0, Y_BOT - 0.05, ZC + 0.05])); prm.append((Y_BOT - 0.05, None))
    for j in range(NM):
        tris.append((rows[0][j + 1], rows[0][j], bot))
    nhead = len(pts)
    # Hals
    nrows = []
    for y in (NECK_Y0, 16.25, 16.70, NECK_Y1):
        row = []
        for j in range(NM + 1):
            ph = phi_of(j)
            row.append(len(pts)); pts.append(np.array([NECK_RX * math.sin(ph), y, NECK_Z + NECK_RZ * math.cos(ph)])); prm.append((y, ph))
        nrows.append(row)
    for r0, r1 in zip(nrows[:-1], nrows[1:]):
        for j in range(NM):
            tris.append((r0[j], r0[j + 1], r1[j + 1])); tris.append((r0[j], r1[j + 1], r1[j]))
    P = np.array(pts)
    return P, orient(P, tris, nhead), nhead, prm


def orient(P, tris, nhead):
    out = []
    for a, b, c in tris:
        nrm = np.cross(P[b] - P[a], P[c] - P[a])
        ctr = (P[a] + P[b] + P[c]) / 3
        ref = ctr - (np.array([0.0, 17.85, ZC]) if a < nhead else np.array([0.0, ctr[1], NECK_Z]))
        out.append((a, b, c) if np.dot(nrm, ref) >= 0 else (a, c, b))
    return out


def front_point(y):
    return head_point(y, 0.0)


# ---------------------------------------------------------------- Helm (New-Paradigm-Soldaten, npsoldier.py)
def _helmet_geom():
    P, T, nh = head_mesh()
    H = P[:nh]
    up = H[:, 1] >= 18.0                                 # Schaedel (ohne Nase und Ohren)
    cz = (H[up, 2].max() + H[up, 2].min()) / 2.0 - 0.04      # sitzt etwas nach hinten
    rx = np.abs(H[up, 0]).max() + 0.36
    rz = (H[up, 2].max() - H[up, 2].min()) / 2.0 + 0.33
    cy = 17.95
    top = Y_TOP + 0.40
    ry = top - cy
    PEX = 3.0
    def y_rim(phi):     # Unterkante: vorn 18.55, Seiten 17.70, hinten 17.45 (fast waagerecht wie beim ACH)
        return 17.85 + 0.55 * math.cos(phi) + 0.15 * math.cos(2 * phi)
    def radius(y):      # waagerechter Radius-Faktor: senkrechte Wand, oben weiche Kante in die Kuppel
        u = (y - cy) / ry
        if u >= 0:
            return max(0.0, 1.0 - abs(u) ** PEX) ** (1 / PEX)
        return 1.0 + 0.03 * min(1.0, (-u / 0.35))
    def surf(phi, y, off=0.0):
        k = radius(y)
        x, z = rx * k * math.sin(phi), rz * k * math.cos(phi)
        if off:
            d = math.hypot(x, z); f = (d + off) / max(d, 1e-6); x, z = x * f, z * f
        return (x, y, cz + z)
    def radius_v(y):
        u = (np.asarray(y, float) - cy) / ry
        r_up = np.clip(1.0 - np.abs(np.maximum(u, 0)) ** PEX, 0, None) ** (1 / PEX)
        return np.where(u >= 0, r_up, 1.0 + 0.03 * np.minimum(1.0, -u / 0.35))
    return dict(surf=surf, y_rim=y_rim, top=top, cy=cy, cz=cz, rx=rx, rz=rz, radius_v=radius_v)


_HG = None
def helmet_point(phi, s, G=None):
    """Punkt auf der Helmhuelle: phi 0 = vorn, s 0 = Scheitel .. 1 = Unterkante (oben dichter: weiche Kante und Kuppel)"""
    global _HG
    if G is None:
        if _HG is None: _HG = _helmet_geom()
        G = _HG
    # s gleichmaessig ueber die Bogenlaenge des Profils (Scheitel -> Kuppel -> weiche Kante -> Wand -> Rand): gleich dichte Ringe und
    # unverzerrter Bezug (der Texturradius ist s)
    ys = np.linspace(G["top"], G["y_rim"](phi), 241)
    hr = G["radius_v"](ys) * math.hypot(G["rx"] * math.sin(phi), G["rz"] * math.cos(phi))
    arc = np.concatenate([[0.0], np.cumsum(np.hypot(np.diff(hr), np.diff(ys)))])
    y = float(np.interp(min(max(s, 0.0), 1.0) * arc[-1], arc, ys))
    return G["surf"](phi, y)


def helmet_mesh(uvf, NL=18, NM=32, band_uv=None, eye_uv=None, goggles=None, gog_uv=None, frame_uv=None, strap_uv=None):
    """US-Kampfhelm (ACH/MICH, wie der PASGT/LWH der Marines ohne Schirmlippe) passend ueber diesen Kopf.
    21:49 (Bilder ACH mit Helmband): "die hoehere Stirnsektion flacht nicht langsam zu den Seiten ab, sondern geht fast direkt nach unten
    (trotzdem noch annaehernd weiche Ecke)" -> Wand fast senkrecht, oben eine runde Kuppel mit weicher Kante (Superellipse, Exponent 3).
    Masse wie echt (Groesse L etwa 28 x 24 cm, Kopf hier ~20 x 15,5 cm): rundum gut 2,5 cm Luft (Polster), oben knapp 3 cm.
    Unterkante wie beim ACH fast waagerecht: vorn gut 2 cm ueber den Brauen (Stirn ueber der Brille frei), an den Seiten ueber der oberen
    Ohrhaelfte, hinten am Hinterkopf.
    Helmband (elastisch, olivgruen, ~2 cm) rundum etwas ueber der Mitte, hinten zwei leuchtende "Katzenaugen" (Nachtmarsch-Kennung).
    uvf(phi, s) -> Texturpunkt der Huelle (s 0 Scheitel .. 1 Rand, siehe helmet_point); band_uv/eye_uv: Texturpunkt fuer Band und Katzenaugen (oder None).
    goggles: None, "eyes" (Schutzbrille auf den Augen, Band ums Gesicht unter dem Helm) oder "helmet" (Brille vorn auf dem Helm, ihr Band
    rundum statt des Helmbands); gog_uv = (u0, v0, u1, v1) Vorderseite, frame_uv/strap_uv Texturpunkte fuer Rahmenwand und Band.
    -> Punkte, Texturpunkte, Dreiecke (aussen), Mitte"""
    G = _helmet_geom()
    surf, y_rim, top, cy, cz = G["surf"], G["y_rim"], G["top"], G["cy"], G["cz"]
    c = np.array([0.0, cy, cz])
    pts = [(0.0, top, cz)]
    uvs = [uvf(0, 0)]
    for i in range(1, NL + 1):
        for j in range(NM):
            phi = 2 * math.pi * j / NM                    # 0 = vorn (+z)
            pts.append(helmet_point(phi, i / NL, G)); uvs.append(uvf(phi, i / NL))
    tris = []
    def idx(i, j): return 0 if i == 0 else 1 + (i - 1) * NM + (j % NM)
    for j in range(NM):
        tris.append((0, idx(1, j), idx(1, j + 1)))
    for i in range(1, NL):
        for j in range(NM):
            a, b2, c2, d2 = idx(i, j), idx(i, j + 1), idx(i + 1, j + 1), idx(i + 1, j)
            tris.append((a, d2, c2)); tris.append((a, c2, b2))
    if goggles is not None:
        n_shell = len(pts)
        gp, guv, gt = goggles_mesh(goggles, gog_uv, frame_uv, strap_uv)
        pts.extend(map(tuple, gp)); uvs.extend(guv); tris.extend((a + n_shell, b + n_shell, c_ + n_shell) for a, b, c_ in gt)
    if band_uv is not None and goggles != "helmet":
        # Helmband: Unterkante, Aussenseite, Oberkante (0,03 dick), leicht schraeg (vorn hoeher, wie es um den Helm gespannt sitzt)
        BH, OFF, NB = 0.30, 0.035, 48
        rows = []
        for (dy, off) in ((-BH / 2, 0.0), (-BH / 2, OFF), (BH / 2, OFF), (BH / 2, 0.0)):
            row = []
            for j in range(NB):
                phi = 2 * math.pi * j / NB
                yb = 19.00 + 0.12 * math.cos(phi) + dy
                row.append(len(pts)); pts.append(surf(phi, yb, off)); uvs.append(band_uv)
            rows.append(row)
        for r0, r1 in zip(rows[:-1], rows[1:]):
            for j in range(NB):
                a, b2, c2, d2 = r0[j], r0[(j + 1) % NB], r1[(j + 1) % NB], r1[j]
                tris.append((a, b2, c2)); tris.append((a, c2, d2))
        if eye_uv is not None:          # zwei Katzenaugen hinten auf dem Band (je ~2,5 x 1 cm, 4 cm auseinander)
            for ph0 in (math.pi - 0.17, math.pi + 0.17):
                q = []
                for dphi, dy in ((-0.09, -0.07), (0.09, -0.07), (0.09, 0.07), (-0.09, 0.07)):
                    phi = ph0 + dphi
                    q.append(len(pts)); pts.append(surf(phi, 19.00 + 0.12 * math.cos(phi) + dy, OFF + 0.012)); uvs.append(eye_uv)
                tris.append((q[0], q[1], q[2])); tris.append((q[0], q[2], q[3]))
    hp = np.array(pts)
    out = []
    for a, b2, c2 in tris:
        nrm = np.cross(hp[b2] - hp[a], hp[c2] - hp[a])
        cen = (hp[a] + hp[b2] + hp[c2]) / 3
        ref = cen - c
        ref[1] = 0.0 if a > 1 + NL * NM - 1 else ref[1]   # Band/Katzenaugen/Brille: waagerecht nach aussen
        out.append((a, b2, c2) if nrm @ ref >= 0 else (a, c2, b2))       # (npsoldier zeichnet alles beidseitig)
    return hp, uvs, out, c


# ---------------------------------------------------------------- Schutzbrille (22:42: "Diese Art von Brille" - US-Marines Irak 2003)
# Ballistische Schutzbrille (ESS/Sun-Goggle-Art): ein breiter, gebogener Rahmen (schwarz) mit zwei grossen dunklen Glaesern, Nasenausschnitt
# unten in der Mitte, breites Gummiband. Masse wie echt: ~19 cm breit (um das Gesicht herum), ~5,5 cm hoch, ~1,5 cm tief.
# Entweder auf den Augen (oben ueber den Brauen, unten auf den Wangenknochen, Seiten unter dem Helm) oder vorn auf dem Helm ueber dem Rand.
_RCACHE = {}
def surface_radius(kind, az, y):
    """waagerechter Abstand Achse -> Kopf ("head", Achse x=0, z=ZC) bzw. Helm ("helmet", Achse x=0, z=cz) in Richtung az (0 = vorn)"""
    key = (kind, round(y, 3))
    if key not in _RCACHE:
        phis = np.linspace(-math.pi, math.pi, 361)
        if kind == "head":
            P = np.array([head_point(y, f) for f in phis]); zc = ZC
        else:
            G = _HG or _helmet_geom(); P = np.array([G["surf"](f, y) for f in phis]); zc = G["cz"]
        a = np.arctan2(P[:, 0], P[:, 2] - zc); r = np.hypot(P[:, 0], P[:, 2] - zc)
        o = np.argsort(a); _RCACHE[key] = (a[o], r[o])
    a, r = _RCACHE[key]
    return float(np.interp(az, a, r, period=2 * math.pi))


def goggles_mesh(mode, gog_uv, frame_uv, strap_uv, NU=26, NV=7):
    global _HG
    if _HG is None: _HG = _helmet_geom()
    on_helmet = mode == "helmet"
    kind = "helmet" if on_helmet else "head"
    zc = _HG["cz"] if on_helmet else ZC
    YC = 18.98 if on_helmet else 17.94          # Mitte: auf dem Helm knapp ueber dem Rand / auf den Augen (Oberkante ueber den Brauen)
    TH, HG, DEP, CL = 1.05, 0.82, 0.22, 0.025   # halber Bogen (60 Grad), Hoehe, Tiefe, Abstand zur Flaeche
    def outline(u):                             # -> (unten, oben) als Anteil der Hoehe; Nasenausschnitt, runde Ecken, leicht gewoelbte Oberkante
        e = max(0.0, (abs(u) - 0.70) / 0.30)
        vt = 1.0 - 0.24 * e ** 2 - 0.05 * u * u
        vb = 0.32 * max(0.0, 1.0 - (u / 0.21) ** 2) ** 0.7 + 0.24 * e ** 2
        return vb, vt
    us = np.linspace(-1, 1, NU + 1)
    # Abstand je Spalte: auf dem Gesicht senkrecht vor der hoechsten Stelle (Brauen, Nasenruecken), auf dem Helm der Wand folgend
    base = []
    for u in us:
        vb, vt = outline(u); az = u * TH
        ys = YC + (np.linspace(vb, vt, 9) - 0.5) * HG
        base.append([surface_radius(kind, az, y) + CL for y in ys])
    base = np.array(base)
    colmax = base.max(1)
    for _ in range(2):                          # glaetten (keine Zacken laengs des Bogens)
        colmax[1:-1] = (colmax[:-2] + 2 * colmax[1:-1] + colmax[2:]) / 4
    def R(iu, v):                               # Innenradius an Spalte iu, Hoehenanteil v
        if not on_helmet:
            return colmax[iu]
        vb, vt = outline(us[iu]); t = (v - vb) / max(vt - vb, 1e-6)
        return float(np.interp(t, np.linspace(0, 1, base.shape[1]), base[iu])) * 0.5 + colmax[iu] * 0.5   # halb der Kuppel folgend (lehnt an)
    def P3(iu, v, d):
        az = us[iu] * TH; y = YC + (v - 0.5) * HG; r = R(iu, v) + d
        return (r * math.sin(az), y, zc + r * math.cos(az))
    u0, v0, u1, v1 = gog_uv
    def tuv(iu, v): return (u0 + (us[iu] + 1) / 2 * (u1 - u0), v1 - v * (v1 - v0))
    pts, uvs, tris = [], [], []
    grid = []
    for iu in range(NU + 1):
        vb, vt = outline(us[iu]); col = []
        for k in range(NV + 1):
            v = vb + (vt - vb) * k / NV
            col.append(len(pts)); pts.append(P3(iu, v, DEP)); uvs.append(tuv(iu, v))
        grid.append(col)
    for iu in range(NU):                        # Vorderseite (nach aussen)
        for k in range(NV):
            a, b, c, d = grid[iu][k], grid[iu + 1][k], grid[iu + 1][k + 1], grid[iu][k + 1]
            tris.append((a, c, b)); tris.append((a, d, c))
    # Rahmenwand rundum (Vorderkante -> Hinterkante an der Flaeche)
    edge = [grid[iu][0] for iu in range(NU + 1)] + [grid[NU][k] for k in range(1, NV + 1)] + \
           [grid[iu][NV] for iu in range(NU - 1, -1, -1)] + [grid[0][k] for k in range(NV - 1, 0, -1)]
    def back_of(i):
        x, y, z = pts[i]
        az = math.atan2(x, z - zc); r = math.hypot(x, z - zc) - DEP
        return (r * math.sin(az), y, zc + r * math.cos(az))
    bk = []
    for i in edge:
        bk.append(len(pts)); pts.append(back_of(i)); uvs.append(frame_uv)
    fr = []
    for i in edge:
        fr.append(len(pts)); pts.append(pts[i]); uvs.append(frame_uv)
    n = len(edge)
    for j in range(n):
        a, b, c, d = fr[j], fr[(j + 1) % n], bk[(j + 1) % n], bk[j]
        tris.append((a, b, c)); tris.append((a, c, d))
    # Band: ab den Brillenenden rundherum (auf dem Helm sichtbar, auf dem Kopf unter dem Helm)
    SH, SO, NS = 0.30, (0.035 if on_helmet else 0.03), 40
    rows = []
    for dy in (-SH / 2, SH / 2):
        row = []
        for j in range(NS + 1):
            az = TH * 0.97 + (2 * math.pi - 2 * TH * 0.97) * j / NS
            y = YC + dy * (1.0 if on_helmet else 0.8)
            r = surface_radius(kind, az, y) + SO
            row.append(len(pts)); pts.append((r * math.sin(az), y, zc + r * math.cos(az))); uvs.append(strap_uv)
        rows.append(row)
    for j in range(NS):
        a, b, c, d = rows[0][j], rows[0][j + 1], rows[1][j + 1], rows[1][j]
        tris.append((a, b, c)); tris.append((a, c, d))
    return np.array(pts, float), uvs, tris
