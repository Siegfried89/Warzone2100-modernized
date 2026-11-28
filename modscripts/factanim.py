"""Animierte Fraktionssymbole (Wunsch 16.11. Punkt 8) aus den Zwischensequenzen, in 3 Groessen + Auswahl-Klang.
  0 Normal (Scavengers)  eigenes Zeichen (kein Video) -> Glanz-Lichtstreif + leichtes Pulsieren (Schleife)
  1 Nexus                cam1/sub1_4bn   Scheibe dreht sich ein, dann steht sie
  2 Kollektiv            cam2/cam2acol   Faeuste-Kreuz wiegt sich, Auge glueht (Schleife, vor/zurueck)
  3 New Paradigm         cam1/sub13np1   Sonne geht auf, Strahlen faechern auf, dann steht es
Groessen: S = 44 px (Hauptmenue-Knopf), L = 96 px (gross), X = 224 px ("Originalgroesse", 2,3-fach hochgerechnet + geschaerft;
die Videos sind nur 320 x 240, das Logo darin etwa 100 px gross).
Ausgabe: OUT/images/factanim/*.png, OUT/images/factanim.img (Ladeliste), OUT/images/factanim.txt (Bilder/Takt je Fraktion),
         OUT/audio/mf/faction_<n>.ogg (Klang beim Anklicken, aus dem Anfang der jeweiligen Sequenz) + audio.json-Eintrag.
Aufruf: factanim.py OUT   (VOR mfwrf.py, wegen audio/mf)"""
import os, sys, json, subprocess, math
import numpy as np
from PIL import Image, ImageFilter
from scipy import ndimage as ndi

OUT = sys.argv[1]
sys.argv = sys.argv[:1]   # faction_logos liest sonst OUT aus argv
HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import faction_logos as FL
import fmvhd as HD
SRC = os.path.join(HERE, "fmv_src")    # (17.11. 22:56) scharfe Standbilder der Original-Renderings (Wzpedia "Hi-res FMV Screenshots")

V = FL.V
AUD = "/home/claude/warzone2100/wz-sequences/stage_a/audio/eng"
IMGD = os.path.join(OUT, "images", "factanim")
os.makedirs(IMGD, exist_ok=True)
SIZES = (("S", 44), ("L", 96), ("X", 224))
FRAME_MS = 80


def matte2(rgb, center_holes=0.0, **kw):
    """wie FL.matte, dazu (16.11. 19:54): (1) Durchbrueche in der Mitte bleiben durchsichtig (Nexus: die Luecken zwischen den
    Armen des X sind Loecher in der Scheibe, nicht schwarz) - Loecher, deren Mitte naeher als center_holes * Logoradius an der
    Logomitte liegt; (2) Rausch-Krümel abseits des Logos (Artefakte) werden entfernt."""
    out = FL.matte(rgb, **kw)
    a = out[..., 3].astype(np.float32) / 255.0
    solid = a > 0.12
    lab, n = ndi.label(solid)
    if n > 1:
        areas = ndi.sum(solid, lab, range(1, n + 1))
        big = areas.max()
        for i, ar in enumerate(areas, 1):
            if ar < 0.02 * big:
                out[..., 3][lab == i] = 0
    if center_holes > 0:
        lo, hi = kw.get("lo", 7.0), kw.get("hi", 64.0)
        mx = rgb.max(axis=2)
        soft = np.clip((mx - lo) / (hi - lo), 0, 1)
        dark = soft < 0.5
        ys, xs = np.nonzero(out[..., 3] > 30)
        if len(ys):
            cy, cx = ys.mean(), xs.mean()
            R = 0.5 * max(ys.max() - ys.min(), xs.max() - xs.min())
            dl, dn = ndi.label(dark)
            for i in range(1, dn + 1):
                m = dl == i
                yy, xx = np.nonzero(m)
                if len(yy) == 0 or len(yy) > 0.08 * R * R * 3.14:
                    continue
                if np.hypot(yy.mean() - cy, xx.mean() - cx) < center_holes * R:
                    out[..., 3][m] = (soft[m] * 255).astype(np.uint8)
    return out


def video_frames(path, first, last, matte_kw, center_holes=0.0):
    """Bilder first..last (jedes 2.; je zwei Nachbarbilder gemittelt = weniger Rauschen) -> Liste RGBA"""
    raw = FL.grab(path, first, last - first + 1, 1)
    out = []
    for i in range(0, len(raw) - 1, 2):
        out.append(matte2((raw[i] + raw[i + 1]) / 2.0, center_holes=center_holes, **matte_kw))
    return out


def union_crop(frames, pad=6):
    a = np.zeros(frames[0].shape[:2], bool)
    for f in frames:
        a |= f[..., 3] > 10
    ys, xs = np.nonzero(a)
    y0, y1, x0, x1 = ys.min(), ys.max() + 1, xs.min(), xs.max() + 1
    cy, cx = (y0 + y1) // 2, (x0 + x1) // 2
    half = max(y1 - y0, x1 - x0) // 2 + pad
    res = []
    for f in frames:
        cv = np.zeros((2 * half, 2 * half, 4), np.uint8)
        sy0, sx0 = cy - half, cx - half
        ys0, xs0 = max(sy0, 0), max(sx0, 0)
        ys1, xs1 = min(cy + half, f.shape[0]), min(cx + half, f.shape[1])
        cv[ys0 - sy0:ys1 - sy0, xs0 - sx0:xs1 - sx0] = f[ys0:ys1, xs0:xs1]
        res.append(cv)
    return res


def scav_frames(n=24):
    """Scavengers (Wunsch 16.11.): das vom Spieler gelieferte Wappen; ein Metallschimmer gleitet schraeg darueber
    (staerker auf grauem Blech, schwaecher auf Farbe/Rost), danach steht es kurz still (Halten in factanim.txt)."""
    src = os.path.join(FL.MASTER, "master_scav_user.png")
    m = Image.open(src if os.path.exists(src) else os.path.join(FL.MASTER, "master_scav.png")).convert("RGBA")
    m = FL.premul_resize(m, (480, 480))
    base = np.asarray(m).astype(np.float32)
    S = base.shape[0]
    yy, xx = np.mgrid[0:S, 0:S].astype(np.float32)
    rgb = base[..., :3]
    mx, mn = rgb.max(axis=2), rgb.min(axis=2)
    sat = (mx - mn) / np.maximum(mx, 1)
    metal = np.clip(1.15 - sat * 1.6, 0.25, 1.0) * np.clip(mx / 180.0, 0.35, 1.0)
    res = []
    for k in range(n):
        t = k / (n - 1)
        f = base.copy()
        pos = -0.55 * S + 2.1 * S * t                     # Band laeuft von links oben nach rechts unten ueber das Wappen
        d = (xx + yy * 0.55 - pos) / (0.085 * S)
        band = np.exp(-d * d) + 0.35 * np.exp(-((d + 1.6) ** 2) * 2.5)   # Hauptglanz + schwacher Nachglanz
        add = (band * metal * 120.0)[..., None]
        f[..., :3] = f[..., :3] + add * np.array([1.0, 0.98, 0.92])[None, None, :]
        f[..., :3] *= (f[..., 3:4] > 0)
        res.append(np.clip(f, 0, 255).astype(np.uint8))
    return res


def project_frames():
    """Project: Hauptsymbol der Briefings (brfcom4s.mkv, 4 s Schleife), gruenes Atom mit kreisenden Bahnen"""
    raw = FL.grab(os.path.join(V, "brfcom4s.mkv"), 0, 100, 1)
    out = []
    for i in range(0, len(raw) - 1, 2):
        out.append(FL.matte((raw[i] + raw[i + 1]) / 2.0, lo=10, hi=90, fill_area=0))
    return union_crop(out)


def matte_fill(rgb, lo, hi, U=1, small_holes=None):
    """Freisteller fuer ein Logo auf schwarzem Grund: weicher Leuchtkraft-Schluessel, alle (oder nur kleine) eingeschlossenen
    dunklen Stellen deckend (das Innere eines Logos ist nicht durchsichtig)"""
    mx = rgb.max(axis=2)
    soft = np.clip((mx - lo) / (hi - lo), 0, 1)
    core = ndi.binary_closing(soft > 0.5, iterations=max(1, U))
    filled = ndi.binary_fill_holes(core)
    if small_holes is not None:
        holes = filled & ~core
        lab, n = ndi.label(holes)
        if n:
            areas = ndi.sum(holes, lab, range(1, n + 1))
            keep = np.zeros(n + 1, bool); keep[1:] = areas <= small_holes
            filled = core | keep[lab]
    solid = ndi.gaussian_filter(filled.astype(np.float32), 0.7 * U)
    return np.maximum(soft, solid * filled)


def matte_holes(rgb, lo, hi, U, center, R, center_r, big_area):
    """(18.11. 00:57 "Beim Nexus sind immer noch schwarze Stellen") Freisteller mit Einteilung der eingeschlossenen dunklen Stellen:
    die Nexus-Scheibe hat echte Durchbrueche - zwischen den X-Armen und, waehrend sie sich dreht, die grossen Spalten zwischen Aussenring und
    innerer Scheibe (im Video sieht man dort den schwarzen Hintergrund). Diese bleiben durchsichtig; nur kleine dunkle Stellen abseits der Mitte
    (die schwarzen Buchstaben N-E-X-U-S, Nietenschatten) werden deckend gefuellt."""
    mx = rgb.max(axis=2)
    soft = np.clip((mx - lo) / (hi - lo), 0, 1)
    core = ndi.binary_closing(soft > 0.5, iterations=max(1, U))
    filled = ndi.binary_fill_holes(core)
    holes = filled & ~core
    lab, n = ndi.label(holes)
    keep = core.copy()
    if n:
        idx = np.arange(1, n + 1)
        areas = ndi.sum(holes, lab, idx)
        cms = ndi.center_of_mass(holes, lab, idx)
        for i, (ar, cm) in enumerate(zip(areas, cms), 1):
            d = math.hypot(cm[0] - center[1], cm[1] - center[0])
            if ar <= big_area and d > center_r * R:
                keep |= lab == i
    solid = ndi.gaussian_filter(keep.astype(np.float32), 0.7 * U)
    return np.maximum(soft, solid * keep)


def hd_video(still, vid, first, last, ref_rng, lo, hi, holes_r=0.0, U=2, pad=10, thr=26.0, big_area=0):
    """(17.11. 22:56) Animation aus dem Video, ruhende Teile scharf aus dem Standbild (fmvhd.guided). Beginnt beim ersten Bild der
    Sequenz (Bildrauschen = 'Einschalten', nur innerhalb der Logo-Form), damit Bild und Ton gleich laufen wie in der Zwischensequenz.
    holes_r > 0: dunkle Durchbrueche nahe der Logomitte (Nexus: zwischen den X-Armen) werden durchsichtig, sonst ist das Innere deckend
    (keine schwarzen Flecken mehr)."""
    fr = HD.grab(os.path.join(V, vid), 0, max(last + 2, ref_rng[1]))
    M = 80                                                    # schwarzer Rand, damit der quadratische Ausschnitt nie aus dem Bild faellt
    fr = np.pad(fr, ((0, 0), (M, M), (M, M), (0, 0)))
    ref = fr[ref_rng[0]:ref_rng[1]].mean(axis=0)
    st = HD.load_still(os.path.join(SRC, still))
    reg = HD.register(st, ref[M:-M, M:-M])
    assert reg["score"] > 0.95, (still, reg)
    reg["ox"] += M; reg["oy"] += M
    ys, xs = np.nonzero(ref.max(axis=2) > 25)
    cy, cx = (ys.min() + ys.max() + 1) // 2, (xs.min() + xs.max() + 1) // 2
    half = max(ys.max() - ys.min(), xs.max() - xs.min()) // 2 + pad
    box = (cx - half, cy - half, cx + half, cy + half)
    pairs = [(fr[i] + fr[i + 1]) / 2.0 for i in range(first, last, 2)]
    masks = []
    comps = HD.guided(pairs, ref, st, reg, box, U=U, thr=thr, masks=masks)
    hs = HD.warp_still(st, reg, box, U)
    sil = matte_fill(hs, lo, hi, U) > 0.3
    sil_soft = ndi.gaussian_filter(ndi.binary_dilation(sil, iterations=2 * U).astype(np.float32), U)
    if big_area > 0:   # (18.11.) Nexus: echte Durchbrueche bleiben durchsichtig (siehe matte_holes)
        ys3, xs3 = np.nonzero(sil)
        ctr = ((xs3.min() + xs3.max()) / 2.0, (ys3.min() + ys3.max()) / 2.0)
        Rs = 0.5 * max(ys3.max() - ys3.min(), xs3.max() - xs3.min())
        alphas = [matte_holes(c, lo, hi, U, ctr, Rs, holes_r, big_area * U * U) for c in comps]
    else:
        alphas = [matte_fill(c, lo, hi, U) for c in comps]
    far = ~ndi.binary_dilation(sil, iterations=8 * U)
    noisy = [float(c.max(axis=2)[far].mean()) > 6.0 for c in comps]
    union = np.zeros(sil.shape, bool)
    for a, nz in zip(alphas, noisy):
        if not nz: union |= a > 0.1
    union_soft = ndi.gaussian_filter(ndi.binary_dilation(union, iterations=3 * U).astype(np.float32), U)
    holes_soft = np.zeros(sil.shape, np.float32)
    if holes_r > 0:
        ys2, xs2 = np.nonzero(sil)
        hy, hx = ys2.mean(), xs2.mean()
        R = 0.5 * max(ys2.max() - ys2.min(), xs2.max() - xs2.min())
        dark = (hs.max(axis=2) < 48) & sil
        lab, n = ndi.label(dark)
        hm = np.zeros(sil.shape, bool)
        for i in range(1, n + 1):
            yy, xx = np.nonzero(lab == i)
            if len(yy) < 6 * U * U or len(yy) > 0.05 * np.pi * R * R:
                continue
            if np.hypot(yy.mean() - hy, xx.mean() - hx) < holes_r * R:
                hm |= lab == i
        holes_soft = ndi.gaussian_filter(hm.astype(np.float32), 0.6 * U)
        print("   Durchbrueche in der Mitte:", int(hm.sum()), "Pixel")
    out = []
    for c, a, mk, nz in zip(comps, alphas, masks, noisy):
        a = a * (sil_soft if nz else union_soft) * (1.0 if big_area > 0 else (1.0 - mk * holes_soft))
        out.append(np.dstack([np.clip(c, 0, 255), np.clip(a * 255, 0, 255)]).astype(np.uint8))
    print("   %s: Ausrichtung %.3f, %d Bilder (davon %d Rauschen), Arbeitsflaeche %d px" % (still, reg["score"], len(out), sum(noisy), out[0].shape[0]))
    return out


def persp_coeffs(dst, src):
    """Pillow PERSPECTIVE: Koeffizienten, die Ausgabepunkte dst auf Quellpunkte src abbilden"""
    A, b = [], []
    for (x, y), (u, v) in zip(dst, src):
        A.append([x, y, 1, 0, 0, 0, -u * x, -u * y]); b.append(u)
        A.append([0, 0, 0, x, y, 1, -v * x, -v * y]); b.append(v)
    return np.linalg.solve(np.array(A, float), np.array(b, float))


def col_frames(n=72, S=480):
    """(17.11. 22:56) Kollektiv neu aus dem scharfen Standbild (720 x 576) statt aus dem verrauschten Video: das Faeuste-Kreuz wiegt und
    dreht sich leicht im Raum (wie in der Zwischensequenz), das Auge glueht einmal je Durchlauf rot auf. Nahtlose Schleife."""
    im = Image.open(os.path.join(SRC, "collective.png")).convert("RGB")
    im = im.resize((im.width, im.width * 3 // 4), Image.LANCZOS)          # Video-Seitenverhaeltnis 4:3 (wie im Spiel)
    rgb = np.asarray(im).astype(np.float32)
    a = matte_fill(rgb, 9.0, 42.0, 1, small_holes=2500)
    ys, xs = np.nonzero(a > 0.05)
    cy, cx = (ys.min() + ys.max() + 1) // 2, (xs.min() + xs.max() + 1) // 2
    half = max(ys.max() - ys.min(), xs.max() - xs.min()) // 2 + 14
    pad = ((half, half), (half, half))
    rgb = np.pad(rgb, pad + ((0, 0),))[cy:cy + 2 * half, cx:cx + 2 * half]
    a = np.pad(a, pad)[cy:cy + 2 * half, cx:cx + 2 * half]
    # Auge: hellster Fleck
    lum = ndi.gaussian_filter(rgb.mean(axis=2), 6)
    ey, ex = np.unravel_index(np.argmax(lum), lum.shape)
    yy, xx = np.mgrid[0:rgb.shape[0], 0:rgb.shape[1]].astype(np.float32)
    rr = np.hypot(yy - ey, xx - ex) / (2 * half)
    G = np.clip(0.88 * np.exp(-(rr / 0.055) ** 2) + 0.45 * np.exp(-(rr / 0.12) ** 2), 0, 0.92)[..., None]
    ember = np.array([70, 22, 12], np.float32)
    dim = rgb * (1 - G) + G * ember
    base = np.dstack([rgb, a * 255])
    dimA = np.dstack([dim, a * 255])
    res = []
    for k in range(n):
        t = 2 * np.pi * k / n
        g = 0.18 + 0.82 * (0.5 - 0.5 * np.cos(t)) ** 1.6              # Gluehen: Hoehepunkt in der Mitte des Durchlaufs
        f = dimA + g * (base - dimA)
        th = np.radians(11) * np.sin(t)                              # Wiegen in der Ebene
        ph = np.radians(24) * np.sin(t + 0.7)                        # Drehen um die Hochachse
        ps = np.radians(12) * np.sin(2 * t + 0.3)                    # Kippen um die Querachse
        Rz = np.array([[np.cos(th), -np.sin(th), 0], [np.sin(th), np.cos(th), 0], [0, 0, 1]])
        Ry = np.array([[np.cos(ph), 0, np.sin(ph)], [0, 1, 0], [-np.sin(ph), 0, np.cos(ph)]])
        Rx = np.array([[1, 0, 0], [0, np.cos(ps), -np.sin(ps)], [0, np.sin(ps), np.cos(ps)]])
        R = Ry @ Rx @ Rz
        Dc, m = 4.5, 0.96
        src, dst = [], []
        for u, v in ((-1, -1), (1, -1), (1, 1), (-1, 1)):
            P = R @ np.array([u, v, 0.0])
            s_ = Dc / (Dc - P[2])
            dst.append(((P[0] * s_ * m + 1) * S / 2, (P[1] * s_ * m + 1) * S / 2))
            src.append(((u + 1) * half, (v + 1) * half))
        nrm = R @ np.array([0, 0, 1.0])
        shade = 0.84 + 0.16 * float(np.dot(nrm, np.array([0.35, -0.45, 0.82]) / np.linalg.norm([0.35, -0.45, 0.82])))
        pm = f.copy(); pm[..., :3] *= pm[..., 3:4] / 255.0 * shade
        chans = [Image.fromarray(pm[..., c].astype(np.float32), "F").transform((S, S), Image.PERSPECTIVE, tuple(persp_coeffs(dst, src)), Image.BICUBIC)
                 for c in range(4)]
        o = np.dstack([np.asarray(c) for c in chans])
        al = np.clip(o[..., 3], 0, 255)
        col = o[..., :3] / np.maximum(al[..., None] / 255.0, 1e-3)
        res.append(np.dstack([np.clip(col, 0, 255), al]).astype(np.uint8))
    print("   Kollektiv aus dem Standbild: %d Bilder, Auge bei (%d, %d)" % (n, ex, ey))
    return res


def col_track(fr, still_small, cache):
    """(17.11. 00:57) Bewegung des Kollektiv-Symbols im Video: je Bild eine Homographie (Standbild in Videogroesse -> Videobild), ECC,
    Startwinkel durch Suche, danach vom Vorbild weiter. Das Auge (veraendert sich) wird in der Vorlage neutralisiert."""
    import cv2
    if os.path.exists(cache):
        J = json.load(open(cache))
        return {int(k): np.array(v) for k, v in J["H"].items()}, tuple(J["eye"])
    g = lambda a: cv2.GaussianBlur(cv2.cvtColor(np.clip(a, 0, 255).astype(np.uint8), cv2.COLOR_RGB2GRAY).astype(np.float32), (0, 0), 1.2)
    Tg = g(still_small)
    ey, ex = np.unravel_index(np.argmax(cv2.GaussianBlur(Tg, (0, 0), 3)), Tg.shape)
    yy, xx = np.mgrid[0:Tg.shape[0], 0:Tg.shape[1]]
    Tn = Tg.copy(); Tn[np.hypot(yy - ey, xx - ex) < 14] = np.median(Tg[Tg > 30])
    crit = (cv2.TERM_CRITERIA_EPS | cv2.TERM_CRITERIA_COUNT, 200, 1e-6)
    Hs, H = {}, None
    for t in range(10, len(fr) - 6):
        I = g(fr[t])
        if H is None:
            best = (-2, None)
            for ang in range(0, 90, 3):
                M = cv2.getRotationMatrix2D((160, 120), ang, 1.0)
                try:
                    cc, Hh = cv2.findTransformECC(Tn, I, np.vstack([M, [0, 0, 1]]).astype(np.float32), cv2.MOTION_HOMOGRAPHY, crit, None, 1)
                except cv2.error:
                    continue
                if cc > best[0]: best = (cc, Hh)
            H = best[1]
        else:
            try:
                _, H = cv2.findTransformECC(Tn, I, H.copy(), cv2.MOTION_HOMOGRAPHY, crit, None, 1)
            except cv2.error:
                pass
        Hs[t] = H.astype(np.float64)
    json.dump({"eye": [int(ex), int(ey)], "H": {str(k): v.tolist() for k, v in Hs.items()}}, open(cache, "w"))
    return Hs, (int(ex), int(ey))


COL_IRIS = (362.0, 285.75, 20.0)   # rote Iris im Standbild collective.png (720 x 576): Mitte x, y und Halbmesser (Kreis gemessen)


def col_frames_video(first=13, last=113, U=2.2):
    """(18.11. 00:57) "Kollektiv dreht sich nicht 2D wie in den Videos - die Videos ganz genau nehmen": das scharfe Standbild wird Bild fuer
    Bild genau so gedreht und geneigt wie das Symbol in cam2acol (gemessene Homographie, Schleife Bild 13..112 = 8 s, das Video wiederholt
    die Drehung genau nach 100 Bildern). Das Auge glueht wie im Video (Helligkeit der Augenmitte je Bild), sonst dunkle Iris."""
    import cv2
    fr = HD.grab(os.path.join(V, "cam2/cam2acol.mkv"), 0, 201)
    st = np.asarray(Image.open(os.path.join(SRC, "collective.png")).convert("RGB")).astype(np.float32)
    small = cv2.resize(st, (320, 240), interpolation=cv2.INTER_AREA)
    Hs, (ex, ey) = col_track(fr, small, os.path.join(SRC, "coltrack_cache.json"))
    sx, sy = st.shape[1] / 320.0, st.shape[0] / 240.0
    D = np.diag([1 / sx, 1 / sy, 1.0])
    # Freisteller und dunkle Iris im Standbild
    a = matte_fill(st, 9.0, 42.0, 1, small_holes=2500)
    # (18.11. 19:36 "Auge sieht komisch aus zum Schluss mit heraushaengender Iris"): der hellste Fleck (ex, ey) ist der Glanz auf dem
    # Augenweiss, nicht die Iris - die dunkle Iris sass 27 px daneben. Jetzt genau auf der roten Iris des Standbilds (Kreis gemessen:
    # Mitte 362/285,75, Halbmesser 20), so gross wie dort; Iris braunrot mit dunklerem Rand wie im Video ohne Leuchten.
    EX, EY = COL_IRIS[0], COL_IRIS[1]
    IR = COL_IRIS[2]
    yy, xx = np.mgrid[0:st.shape[0], 0:st.shape[1]].astype(np.float32)
    r = np.hypot(xx - EX, yy - EY)
    dim = st.copy()
    iris = np.clip((IR - r) / 1.5, 0, 1)[..., None]
    q = np.clip(r / IR, 0, 1)[..., None]
    iris_col = np.array((104, 50, 30), np.float32) * (1 - q) + np.array((158, 66, 38), np.float32) * q
    limbus = np.clip(1.0 - np.abs(r - (IR - 1.2)) / 1.6, 0, 1)[..., None]
    iris_col = iris_col * (1 - 0.55 * limbus)
    dim = dim * (1 - iris) + iris * iris_col
    pupil = np.clip((7.5 - r) / 1.5, 0, 1)[..., None]
    dim = dim * (1 - pupil) + pupil * np.array((26, 13, 10), np.float32)
    glint = np.clip((2.6 - np.hypot(xx - EX + 5, yy - EY + 5)) / 1.2, 0, 1)[..., None]
    dim = dim * (1 - glint) + glint * 235
    ring = ((r > IR) & (r < 95))[..., None]
    reddish = (st[..., 0] > st[..., 1] * 1.35)[..., None]
    dim = np.where(ring & reddish, dim * 0.45, dim)                        # rote Strahlen weg
    halo = np.clip((60.0 - r) / 36.0, 0, 1)[..., None] * ((r > IR)[..., None])
    dim = dim * (1 - 0.35 * halo)                                        # weisses Leuchten um die Iris schwaecher
    # Augen-Leuchten je Bild aus dem Video
    glow = {}
    for t in range(first, last):
        e = Hs[t] @ np.array([EX / sx, EY / sy, 1.0]); e /= e[2]   # Leuchten in der Irismitte messen (dunkel, wenn sie nicht glueht)
        x, y = int(round(e[0])), int(round(e[1]))
        glow[t] = float(np.clip((fr[t][y - 3:y + 4, x - 3:x + 4].max(axis=2).mean() - 70.0) / 130.0, 0, 1))
    ks = list(range(first, last))
    gs = np.array([glow[k] for k in ks]); gs = np.convolve(np.r_[gs[-2:], gs, gs[:2]], np.ones(5) / 5, mode="valid")
    # Ausschnitt: Mitte und Groesse aus allen gedrehten Freistellern (tatsaechliche Pixel, Videoaufloesung)
    union = np.zeros((240, 320), np.float32)
    for t in ks:
        union = np.maximum(union, cv2.warpPerspective(a.astype(np.float32), Hs[t] @ D, (320, 240), flags=cv2.INTER_LINEAR))
    ys_, xs_ = np.nonzero(union > 0.04)
    cx, cy = (xs_.min() + xs_.max() + 1) / 2.0, (ys_.min() + ys_.max() + 1) / 2.0
    half = max(xs_.max() - xs_.min() + 1, ys_.max() - ys_.min() + 1) / 2.0 + 3
    side = int(round(2 * half * U))
    Sout = np.array([[U, 0, -(cx - half) * U], [0, U, -(cy - half) * U], [0, 0, 1.0]])
    res = []
    for i, t in enumerate(ks):
        g = float(gs[i])
        rgb = dim + g * (st - dim)
        pm = np.dstack([rgb * a[..., None], a * 255.0]).astype(np.float32)
        M = Sout @ Hs[t] @ D
        w = cv2.warpPerspective(pm, M, (side, side), flags=cv2.INTER_LANCZOS4, borderMode=cv2.BORDER_CONSTANT, borderValue=0)
        al = np.clip(w[..., 3], 0, 255)
        col = w[..., :3] / np.maximum(al[..., None] / 255.0, 1e-3)
        res.append(np.dstack([np.clip(col, 0, 255), al]).astype(np.uint8))
    # (18.11. 01:01 "genauso gut den Sound fuer das Kollektiv" - wie bei New Paradigm): Bild und Ton beginnen gemeinsam beim ersten
    # Sequenzbild - vorn das Einschalten aus dem Rauschen (Bild 0..12, Rauschen nur in der Form des Symbols, das Symbol blendet auf)
    sil = res[0][..., 3].astype(np.float32) / 255.0
    sil = cv2.GaussianBlur(cv2.dilate(sil, np.ones((9, 9), np.uint8)), (0, 0), 3)
    intro = []
    for t in range(0, first):
        nz = cv2.warpPerspective(fr[t], Sout, (side, side), flags=cv2.INTER_LINEAR)
        na = np.clip(nz.max(axis=2) / 70.0, 0, 1) * sil
        k = float(np.clip((t - 8) / 5.0, 0, 1)) ** 1.5
        lg = res[0].astype(np.float32)
        la = lg[..., 3] / 255.0 * k
        rgb = nz * (1 - la[..., None]) + lg[..., :3] * la[..., None]
        al = np.maximum(na * (1 - k), la)
        intro.append(np.dstack([np.clip(rgb, 0, 255), al * 255]).astype(np.uint8))
    res = intro + res
    print("   Kollektiv nach dem Video: %d Bilder (Einschalten %d + Drehung Bild %d..%d), Arbeitsflaeche %d px, Auge leuchtet in %d Bildern"
          % (len(res), len(intro), first, last - 1, side, int((gs > 0.5).sum())))
    return res


def project_frames_proc(n=48, S=512):
    """(18.11. 01:01) "Das Project koennte noch einiges schaerfer sein und ohne Artefakte": das Atom aus dem Briefing (brfcom4s) neu
    gezeichnet statt aus dem verrauschten 320x240-Video - Farben/Form nach dem scharfen Standbild (Wzpedia id-g0003), Bewegung wie im
    Video: das ganze Atom dreht sich um die Hochachse (7,5 Grad je Videobild = eine Umdrehung in 1,92 s; Bild 0 = Stern aus drei
    Strichen), drei Bahnen, je ein Elektron, Kern mit tuerkisem Ring. Nahtlose Schleife (n Bilder zu 80 ms = 2 Umdrehungen)."""
    import cv2
    R = S * 0.40
    c = S / 2.0
    alphas = [math.radians(a) for a in (90.0, 30.0, 150.0)]
    beta0 = [math.radians(a) for a in (90.0, 0.0, 200.0)]
    out = []
    for f in range(n):
        th = 2 * math.pi * f / (n / 2.0)             # zwei Umdrehungen je Schleife
        ct, st_ = math.cos(th), math.sin(th)
        rot = lambda p: np.array((p[0] * ct + p[2] * st_, p[1], -p[0] * st_ + p[2] * ct))
        back = np.zeros((S, S), np.float32); front = np.zeros((S, S), np.float32)
        eb = np.zeros((S, S), np.float32); ef = np.zeros((S, S), np.float32)
        for k, a in enumerate(alphas):
            d = np.array((math.cos(a), math.sin(a), 0.0)); z = np.array((0, 0, 1.0))
            pts = [rot(R * (math.cos(b) * d + math.sin(b) * z)) for b in np.linspace(0, 2 * math.pi, 361)]
            for p0, p1 in zip(pts[:-1], pts[1:]):
                layer = front if (p0[2] + p1[2]) < 0 else back      # Kamera schaut entlang +z: kleines z = vorn
                cv2.line(layer, (int(round((c + p0[0]) * 4)), int(round((c - p0[1]) * 4))), (int(round((c + p1[0]) * 4)), int(round((c - p1[1]) * 4))),
                         1.0, thickness=int(S * 0.0042 * 4) + 1, lineType=cv2.LINE_AA, shift=2)
            b = beta0[k] + 2 * math.pi * f / (n / 4.0)          # Elektron: vier Umlaeufe je Schleife
            e = rot(R * (math.cos(b) * d + math.sin(b) * z))
            cv2.circle(ef if e[2] < 0 else eb, (int(round((c + e[0]) * 4)), int(round((c - e[1]) * 4))), int(S * 0.028 * 4), 1.0, -1, cv2.LINE_AA, shift=2)
        def glow(m, s1, s2, w1, w2):
            return m + w1 * cv2.GaussianBlur(m, (0, 0), s1) + w2 * cv2.GaussianBlur(m, (0, 0), s2)
        green_core = np.array((105, 255, 55), np.float32); green_glow = np.array((25, 210, 15), np.float32)
        cyan = np.array((150, 255, 215), np.float32); cyan_glow = np.array((20, 240, 150), np.float32)
        def colorize(m, core, glowc):
            g = glow(m, S * 0.007, S * 0.028, 1.2, 0.9)
            return m[..., None] * core + np.clip(g - m, 0, None)[..., None] * glowc * 0.85
        img = colorize(back, green_core, green_glow) + colorize(eb, cyan, cyan_glow)
        # Kern: leuchtende Kugel + tuerkiser Ring (immer der Kamera zugewandt)
        yy, xx = np.mgrid[0:S, 0:S].astype(np.float32)
        r = np.hypot(xx - c, yy - c) / R
        ring = np.exp(-((r - 0.48) / 0.018) ** 2) * 0.75
        img += ring[..., None] * np.array((20, 125, 135), np.float32) + cv2.GaussianBlur(ring, (0, 0), S * 0.012)[..., None] * np.array((0, 80, 90), np.float32)
        core = np.clip(1 - r / 0.2, 0, 1)
        sphere = np.where(r < 0.2, 1.0, 0.0).astype(np.float32)
        img = img * (1 - cv2.GaussianBlur(sphere, (0, 0), 1.0)[..., None])          # Kern verdeckt die hinteren Bahnen
        img += (core ** 0.7)[..., None] * np.array((70, 255, 205), np.float32) + (core ** 2.5)[..., None] * np.array((150, 0, 40), np.float32)
        img += cv2.GaussianBlur(sphere, (0, 0), S * 0.05)[..., None] * np.array((0, 210, 150), np.float32) * 1.6
        img += colorize(front, green_core, green_glow) + colorize(ef, cyan, cyan_glow)
        img = np.clip(img, 0, 255)
        al = np.clip(img.max(axis=2) / 255.0 * 1.25, 0, 1)
        col = img / np.maximum(al[..., None], 1e-3)
        out.append(np.dstack([np.clip(col, 0, 255), al * 255]).astype(np.uint8))
    print("   Project neu gezeichnet: %d Bilder, %d px" % (n, S))
    return out


def resize(rgba, size, sharpen=False):
    im = Image.fromarray(rgba, "RGBA")
    if size > im.width:
        f = int(np.ceil(size / im.width))
        im = FL.upscale(np.asarray(im), f) if f > 1 else im
    out = FL.premul_resize(im, (size, size))
    if sharpen:
        r, g, b, a = out.split()
        rgb = Image.merge("RGB", (r, g, b)).filter(ImageFilter.UnsharpMask(radius=1.6, percent=60, threshold=2))
        out = Image.merge("RGBA", (*rgb.split(), a))
    return out


BASE_SFX = "/home/claude/warzone2100-modernized/data/base/audio"


def _decode(path, ss=0.0, dur=None, sr=22050):
    cmd = ["ffmpeg", "-v", "error", "-ss", str(ss)] + (["-t", str(dur)] if dur else []) + ["-i", path, "-ac", "1", "-ar", str(sr), "-f", "f32le", "-"]
    x = np.frombuffer(subprocess.run(cmd, capture_output=True, check=True).stdout, np.float32).copy()
    assert x.size > 0, path
    return x


def _active_rms(x, sr=22050):
    w = int(0.05 * sr)
    fr_ = np.array([np.sqrt(np.mean(x[i:i + w] ** 2)) for i in range(0, max(1, len(x) - w), w)])
    top = fr_[fr_ >= np.percentile(fr_, 50)]
    return float(np.sqrt(np.mean(top ** 2))) if top.size else 1e-6


def mix_sound(segs, dst, sr=22050, lufs=-16.0):
    """(19.11.) Klang aus mehreren Stuecken zusammensetzen: je Stueck Ausschnitt, Tonhoehe (rate), Ein-/Ausblenden, auf gleichen
    Pegel gebracht (aktiver Effektivwert) + gain_db, an Zeitpunkt 'at' gelegt; Gesamtlautheit wie die uebrigen Fraktionsklaenge
    (-16 LUFS, ebur128 gemessen), weiche Spitzenbegrenzung. Keine Pausen-Luecken, keine fremde Sprache."""
    parts = []
    for g in segs:
        if g["src"] == "WHOOSH":   # Luftrauschen beim Heranfliegen: gefiltertes Rauschen, Filter und Lautstaerke steigen an
            n_ = int(g["dur"] * sr)
            rng_ = np.random.default_rng(7)
            wn = rng_.standard_normal(n_).astype(np.float32)
            t_ = np.linspace(0, 1, n_, dtype=np.float32)
            a_ = np.exp(-2 * np.pi * (300 + 2600 * t_ ** 2) / sr)          # 1-Pol-Tiefpass, Grenzfrequenz steigt
            x = np.zeros(n_, np.float32); yv = 0.0
            for i_ in range(n_):
                yv = a_[i_] * yv + (1 - a_[i_]) * wn[i_]
                x[i_] = yv
            x = x - np.convolve(x, np.ones(64) / 64, mode="same")            # tiefes Brummen weg
            x *= t_ ** 2.2
        else:
            x = _decode(g["src"], g.get("ss", 0.0), g.get("dur"), sr)
        rate = g.get("rate", 1.0)
        if rate != 1.0:   # schneller abspielen = hoeher (Jeep statt Panzer)
            idx = np.arange(0, len(x) - 1, rate)
            x = np.interp(idx, np.arange(len(x)), x).astype(np.float32)
        fi, fo = int(g.get("fin", 0.01) * sr), int(g.get("fout", 0.05) * sr)
        if fi > 0: x[:fi] *= np.linspace(0, 1, fi, dtype=np.float32)
        if fo > 0: x[-fo:] *= np.linspace(1, 0, fo, dtype=np.float32)
        x *= (10 ** (g.get("rms_db", -20.0) / 20.0)) / max(1e-6, _active_rms(x, sr)) * (10 ** (g.get("gain_db", 0.0) / 20.0))
        parts.append((int(g["at"] * sr), x))
    n = max(o + len(x) for o, x in parts) + int(0.05 * sr)
    y = np.zeros(n, np.float32)
    for o, x in parts:
        y[o:o + len(x)] += x
    # Lautheit messen und angleichen
    r = subprocess.run(["ffmpeg", "-hide_banner", "-nostats", "-f", "f32le", "-ar", str(sr), "-ac", "1", "-i", "-", "-af", "ebur128", "-f", "null", "-"],
                       input=y.tobytes(), capture_output=True)
    import re as _re
    m = _re.findall(r"I:\s+(-?[0-9.]+) LUFS", r.stderr.decode("utf-8", "replace"))
    if m:
        y *= 10 ** ((lufs - float(m[-1])) / 20.0)
    pk = 0.78
    y = np.where(np.abs(y) > pk, np.sign(y) * (pk + (1 - pk) * np.tanh((np.abs(y) - pk) / (1 - pk))), y).astype(np.float32)
    subprocess.run(["ffmpeg", "-hide_banner", "-loglevel", "error", "-y", "-f", "f32le", "-ar", str(sr), "-ac", "1", "-i", "-", "-c:a", "libvorbis",
                    "-q:a", "4", "-fflags", "+bitexact", "-flags:a", "+bitexact", dst], input=y.tobytes(), check=True)
    print("   Klang %s: %.2f s, %d Stuecke" % (os.path.basename(dst), n / sr, len(parts)))


def _mf_or_base(name, fallback):
    p = os.path.join(OUT, "audio", "mf", name)
    return p if os.path.exists(p) else os.path.join(BASE_SFX, fallback)


# (18.11.) Nexus als gruener Kopf (sprechend, aus dem scharfen Standbild head1 ohne Ton-Linie) statt als Scheibe - Wahl des Nutzers
NEX_AS_HEAD = False
# (18.11. 17:52 "nein, nach der Scheibe kommt der Kopf und bleibt dann"): erst die Scheibe wie bisher (Video sub1_4bn), dann blendet
# sie in den sprechenden gruenen Kopf ueber, und der Kopf bleibt stehen (Endbild). Ton: Scheiben-Klang, dann die Nexus-Stimme genau
# dann, wenn der Kopf zu sprechen beginnt.
NEX_DISC_THEN_HEAD = True
NEX_XFADE = 8         # Bilder Ueberblendung Scheibe -> Kopf


def _alpha_half(fr):
    ys, xs = np.nonzero(fr[..., 3] > 128)
    return 0.5 * max(ys.max() - ys.min(), xs.max() - xs.min()), (ys.min() + ys.max()) / 2.0, (xs.min() + xs.max()) / 2.0


def _place(fr, scale, size):
    """Bild um den Logo-Mittelpunkt skaliert in eine quadratische Flaeche setzen"""
    r, cy, cx = _alpha_half(fr)
    im = Image.fromarray(fr, "RGBA")
    if abs(scale - 1.0) > 1e-3:
        im = im.resize((max(1, int(round(im.width * scale))), max(1, int(round(im.height * scale)))), Image.LANCZOS)
        cy, cx = cy * scale, cx * scale
    cv = Image.new("RGBA", (size, size), (0, 0, 0, 0))
    cv.paste(im, (int(round(size / 2 - cx)), int(round(size / 2 - cy))), im)
    return np.asarray(cv).copy()


def disc_then_head(disc, head, n_intro):
    rd, _, _ = _alpha_half(disc[-1])
    rh, _, _ = _alpha_half(head[-1])
    sc = rd / rh
    size = int(2 * rd * 1.12) + 8
    D = [_place(f, 1.0, size) for f in disc]
    H = [_place(f, sc, size) for f in head[n_intro - 1:]]
    out = list(D)
    a, b = D[-1].astype(np.float32), H[0].astype(np.float32)
    for k in range(1, NEX_XFADE + 1):
        t = k / float(NEX_XFADE + 1)
        t = t * t * (3 - 2 * t)
        out.append(np.clip(a * (1 - t) + b * t, 0, 255).astype(np.uint8))
    out += H
    return out, len(D) + NEX_XFADE + 1
FACTIONS = [
    # id, name, Quelle, Halten danach (ms, 0 = Schleife), vor/zurueck, Klang (Datei, ab s, Dauer s), Takt (ms), X jedes n-te Bild
    # (16.11. 19:54) Nexus: Loecher zwischen den X-Armen durchsichtig. Das grosse Symbol nach dem Anklicken spielt jede Animation bis
    # zum Schluss (Engine).
    # (17.11. 22:56) mit den scharfen Standbildern der Original-Renderings neu: New Paradigm vollstaendig wie in der Zwischensequenz
    # (Einschalten aus dem Rauschen, Sonne geht auf, Strahlen, Winkel knallen herein, Glanz) mit dem Originalklang dieser 6,5 s
    # (alle NP-Sequenzen beginnen gleich, danach setzt die Sprache ein) - Bild und Ton beginnen gemeinsam beim ersten Sequenzbild.
    # Nexus: Scheibe scharf, Inneres deckend (keine schwarzen Flecken), nur die Durchbrueche zwischen den X-Armen durchsichtig.
    # Kollektiv: aus dem Standbild (das Video ist stark verrauscht). Grosses Symbol jetzt mit allen Bildern (ruhiger Ablauf).
    # (19.11.) Scav, Nexus, Kollektiv neu (siehe scavanim.py / factsr.py): Klang wird zusammengesetzt (MIX), Menue-Schleife ab Bild
    # LOOP0 (factanim.txt 7. Wert), das grosse Symbol spielt SPLASH_N Bilder (8. Wert, 0 = alle).
    (0, "scav", "SCAV2", 0, False, "MIX", 80, 1),
    (1, "nex", "NEXSR", 3600000, False, "MIX", 80, 1),   # Kopf bleibt (Endbild "fuer immer")
    (2, "col", "COLSR", 0, False, "MIX", 80, 1),
    (3, "np", ("HD", "np.png", "cam1/sub13np1.mkv", 0, 168, (160, 176), 14, 70, 0.0, 0), 4500, False, ("cam1/sub13np1.flac", 0.0, 6.5), 80, 1),   # (18.11.) "PERFEKT - nicht mehr anfassen"
    (4, "project", "PROJECT", 0, False, ("brfcom4s.flac", 0.0, 3.0), 80, 1),
]

img_lines = []
txt_lines = []
sounds = []
for fid, name, src, hold, pingpong, snd, frame_ms, xstep in FACTIONS:
    loop0, splash_n = 0, 0
    if src == "SCAV2":
        import scavanim
        frames = scavanim.frames()
        loop0 = scavanim.LOOP0
    elif src == "NEXSR":
        import factsr
        frames, nex_head0, nex_laugh0 = factsr.nex_frames()
    elif src == "COLSR":
        import factsr
        frames = factsr.col_frames()
        loop0 = factsr.COL_FIRST
        splash_n = 78                             # (19.11.) grosses Symbol so lang wie der Klang (78 x 80 ms + 1,1 s = 7,3 s)
    elif src is None:
        frames = scav_frames()
    elif src == "PROJECT":
        frames = project_frames_proc()
    elif src == "COL":
        frames = col_frames_video()
    elif src == "NEXHEAD":
        import nexhead
        frames = nexhead.frames_still()
    elif src == "NEXDISCHEAD":
        import nexhead
        disc = hd_video("nexus.png", "cam1/sub1_4bn.mkv", 0, 170, (180, 200), 14, 60, holes_r=0.22, big_area=450)
        frames, nex_talk_frame = disc_then_head(disc, nexhead.frames_still(), nexhead.N_INTRO)
    elif src[0] == "HD":
        _, still, vid, first, last, rr, lo, hi, holes, big = src
        frames = hd_video(still, vid, first, last, rr, lo, hi, holes_r=holes, big_area=big)
    else:
        frames = union_crop(video_frames(os.path.join(V, src[0]), src[1], src[2], src[3], src[4]))
    n = len(frames)
    hd_master = {1: ("nex", n - 1), 2: ("col", 13), 3: ("np", n - 1), 4: ("project", 2)}.get(fid)
    if src == "NEXSR":   # feste Symbole (Menueknopf ohne Bewegung, Spielerliste): die stehende Scheibe
        hd_master = ("nex", nex_head0 - 1)
    if src == "NEXDISCHEAD":   # feste Symbole (Menueknopf ohne Bewegung, Spielerliste) bleiben die Scheibe
        hd_master = ("nex", nex_talk_frame - NEX_XFADE - 2)
    if hd_master:   # (17.11.) scharfes Standbild auch fuer die festen Symbole (faction_logos.py: Menueknopf, Lobby)
        Image.fromarray(frames[hd_master[1]], "RGBA").save(os.path.join(FL.MASTER, "master_%s_hd.png" % hd_master[0]))
    for tag, size in SIZES:
        sel = range(0, n, xstep) if tag == "X" else range(n)
        for j, k in enumerate(sel):
            fn = "f%d_%s_%03d.png" % (fid, tag, j)
            resize(frames[k], size, sharpen=(tag == "X" and xstep == 2)).save(os.path.join(IMGD, fn), optimize=True)
            img_lines.append("0,0,%s" % fn)   # Pfad relativ zu images/factanim/ (Ordner = Name der .img-Datei)
    txt_lines.append("%d %d %d %d %d %d %d %d" % (fid, n, frame_ms, hold, 1 if pingpong else 0, xstep, loop0, splash_n))   # 6. X jedes n-te Bild, 7. Schleifenbeginn, 8. Bilder des grossen Symbols
    # Klang
    ogg = "faction_%d.ogg" % fid
    ad = os.path.join(OUT, "audio", "mf"); os.makedirs(ad, exist_ok=True)
    if snd == "MIX":
        A2 = os.path.join(AUD, "cam2", "cam2acol.flac")
        if fid == 0:   # Aufprall (Blech-Klonk + dumpfer Schlag), Motor springt an, kurzer MG-Feuerstoss des Jeeps
            segs = [dict(src="WHOOSH", dur=0.40, at=0.0, rms_db=-24, fin=0.0, fout=0.02),
                    dict(src=_mf_or_base("mfui_clank.ogg", "sfx/explons/richet1.ogg"), at=0.38, rms_db=-14, fout=0.03),
                    dict(src=os.path.join(BASE_SFX, "sfx/explons/smlexpl.ogg"), dur=0.9, at=0.36, rms_db=-22, fout=0.4),
                    dict(src=_mf_or_base("tank_m_start.ogg", "sfx/vehicle/tstart.ogg"), dur=1.6, at=0.62, rate=1.25, rms_db=-21, fin=0.05, fout=0.45),
                    dict(src=_mf_or_base("mayday_mg_jeep.ogg", "sfx/weapons/mgbar1.ogg"), dur=0.65, at=1.62, rms_db=-17, fout=0.12)]
        elif fid == 1:   # Scheibe (Original-Klang bis vor die Stimme), Aufbau des Kopfes (Original bis vor die Stimme), Nexus-Lachen
            t_head = nex_head0 * frame_ms / 1000.0
            t_laugh = nex_laugh0 * frame_ms / 1000.0
            segs = [dict(src=os.path.join(AUD, "cam1", "sub1_4bn.flac"), ss=0.0, dur=t_head, at=0.0, rms_db=-20, fin=0.02, fout=0.25),
                    dict(src=os.path.join(AUD, "cam3", "cam3_cn.flac"), ss=factsr.NEX_HEAD_FIRST / 25.0, dur=3.40 - factsr.NEX_HEAD_FIRST / 25.0,
                         at=t_head, rms_db=-21, fin=0.10, fout=0.45),
                    dict(src=factsr.NEX_LAUGH, at=t_laugh, rms_db=-18, fin=0.01, fout=0.15)]
        else:   # Kollektiv
            # (19.11. 15:17 "Das Kollektiv Audio war vorher besser" + "Auch das Rattern der Maschine vom Kollektiv-Intro gibt es nicht")
            # -> wieder der Originalton der Kollektiv-Ankuendigung (cam2acol, Einschalt-Rauschen + Stimme bis zur ersten Sprechpause,
            # 7,3 s wie am 18.11.), darunter das Maschinen-Rattern aus dem Intro der zweiten Kampagne (cam2int2: das Symbol dreht sich
            # 8 s lang zu einem rhythmischen Maschinenklang - in allen drei Sprachfassungen gleich, also keine Sprache)
            A3 = os.path.join(AUD, "cam2", "cam2int2.flac")
            segs = [dict(src=A2, ss=0.0, dur=7.3, at=0.0, rms_db=-18, fin=0.01, fout=0.6),
                    dict(src=A3, ss=0.0, dur=7.3, at=0.0, rms_db=-25, fin=0.15, fout=0.8)]
        mix_sound(segs, os.path.join(ad, ogg))
        sounds.append(ogg)
        print("Fraktion", fid, name, n, "Bilder")
        continue
    f0, t0, dur = snd
    subprocess.run(["ffmpeg", "-hide_banner", "-loglevel", "error", "-y", "-ss", str(t0), "-t", str(dur), "-i", os.path.join(AUD, f0),
                    "-af", "afade=t=in:d=0.05,afade=t=out:st=%.2f:d=0.6,loudnorm=I=-16:TP=-1.5" % (dur - 0.6), "-ac", "1", "-ar", "22050",
                    "-c:a", "libvorbis", "-q:a", "4", "-fflags", "+bitexact", "-flags:a", "+bitexact", os.path.join(ad, ogg)], check=True)
    if src == "NEXDISCHEAD":
        # Scheiben-Klang, dann die Nexus-Stimme (wie beim Kopf allein ab 1,0 s) genau ab dem ersten sprechenden Kopf-Bild.
        # (18.11. 19:35 "es hat anscheinend nicht sofort geladen der sound"): in EINEM Filtergraphen mit amix ging der Scheiben-Klang
        # verloren (loudnorm puffert 3 s, der Klang ist nur 2,8 s lang) - die ersten 7,5 s waren stumm. Jetzt beide Teile einzeln
        # fertig machen (wie die anderen Klaenge) und erst dann mischen.
        import nexhead, tempfile
        delay = int(nex_talk_frame * frame_ms)
        td = tempfile.mkdtemp(prefix="nexsnd_")
        wa, wb = os.path.join(td, "a.wav"), os.path.join(td, "b.wav")
        FF = ["ffmpeg", "-hide_banner", "-loglevel", "error", "-y"]
        subprocess.run(FF + ["-ss", "0", "-t", "2.8", "-i", os.path.join(AUD, "cam1/sub1_4bn.flac"),
                             "-af", "aformat=channel_layouts=mono,aresample=22050,afade=t=in:d=0.05,afade=t=out:st=2.2:d=0.6,loudnorm=I=-16:TP=-1.5",
                             "-ac", "1", "-ar", "22050", wa], check=True)
        subprocess.run(FF + ["-ss", str(nexhead.AUD_T0), "-t", "4.6", "-i", nexhead.AUDIO,
                             "-af", "aformat=channel_layouts=mono,aresample=22050,afade=t=out:st=4.0:d=0.6,loudnorm=I=-16:TP=-1.5",
                             "-ac", "1", "-ar", "22050", wb], check=True)
        subprocess.run(FF + ["-i", wa, "-i", wb, "-filter_complex", "[1:a]adelay=%d[b];[0:a][b]amix=inputs=2:duration=longest:normalize=0" % delay,
                             "-ac", "1", "-ar", "22050", "-c:a", "libvorbis", "-q:a", "4", "-fflags", "+bitexact", "-flags:a", "+bitexact",
                             os.path.join(ad, ogg)], check=True)
        # Pruefung: der Scheiben-Klang muss am Anfang hoerbar sein
        pcm = subprocess.run(["ffmpeg", "-v", "error", "-i", os.path.join(ad, ogg), "-t", "1.0", "-f", "f32le", "-ac", "1", "-"],
                             capture_output=True, check=True).stdout
        head = np.frombuffer(pcm, np.float32)
        assert head.size > 0 and float(np.sqrt((head ** 2).mean())) > 0.02, "Nexus-Klang: Anfang stumm"
        for f_ in (wa, wb):
            os.remove(f_)
        os.rmdir(td)
    sounds.append(ogg)
    print("Fraktion", fid, name, n, "Bilder")

open(os.path.join(OUT, "images", "factanim.img"), "w").write("\n".join(img_lines) + "\n")
open(os.path.join(OUT, "images", "factanim.txt"), "w").write("\n".join(txt_lines) + "\n")
ap = os.path.join(OUT, "audio", "audio.json")
A = json.load(open(ap, encoding="utf-8"))
A["ModFaction"] = {"_name": "Faction choice", "data": [{"fileName": f, "loop": False, "range": 0, "volume": 90} for f in sounds]}
json.dump(A, open(ap, "w"), indent=1)
print("factanim:", len(img_lines), "Bilder,", ", ".join(sounds))
