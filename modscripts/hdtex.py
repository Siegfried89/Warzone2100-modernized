"""hdtex.py - hochaufgeloeste Combot-Texturen aus den kleinen MF-Texturen (32x32, 8 Bit mit Palette).
Wunsch 16.11. 21:41: "Die Combots sollten genau so aussehen wie auf den detaillierten gerenderten MF-Bildern."
Die Original-Texturen bleiben die Vorlage (Farbflaechen, Muster, Embleme), werden aber 4x so fein:
  - glatte Kanten statt Treppen (Farbflaechen werden weich hochgerechnet und wieder scharf getrennt),
  - Verlaeufe bleiben weich (wo die Vorlage nur Schattierungsstufen hat, wird weich interpoliert),
  - Panzerplatten: dunkle Fugen an harten Farbkanten, heller Grat oben/links, Schatten unten/rechts (wie lackierte Platten),
  - feines Korn und leichte Gebrauchsspuren, Metallglanz in einer Glanzkarte (_sm).
hd_atlas(O, P, keys, scale) liefert (Bild, Positionen, Hoehe) wie pieout.atlas - UVs bleiben gleich, nur das Bild ist groesser."""
import numpy as np
from PIL import Image, ImageFilter

CELL = 32


def _up(a, s):
    """weich hochrechnen (bikubisch), Kanten der Zelle wiederholt"""
    h, w = a.shape[:2]
    im = Image.fromarray(a.astype(np.float32), mode="F") if a.ndim == 2 else None
    if a.ndim == 2:
        return np.asarray(im.resize((w * s, h * s), Image.BICUBIC))
    return np.stack([np.asarray(Image.fromarray(a[..., c].astype(np.float32), mode="F").resize((w * s, h * s), Image.BICUBIC)) for c in range(a.shape[2])], axis=-1)


def _blur(a, r):
    from scipy.ndimage import gaussian_filter
    return gaussian_filter(np.asarray(a, np.float32), r, mode="nearest")


def hd_piece(tx, pal, s=4, seed=0):
    """tx: Indexbild (h,w), pal: (256,4) -> RGBA (h*s,w*s) und Glanz (h*s,w*s)"""
    h, w = tx.shape
    pal = np.asarray(pal, float)
    rgb = pal[tx][..., :3]
    # 1. harte Farbflaechen glatt: je Index eine weiche Maske, staerkste gewinnt
    idx = np.unique(tx)
    best = None; arg = None
    for i in idx:
        m = _up((tx == i).astype(float), s)
        if best is None:
            best = m; arg = np.full(m.shape, i, np.int32)
        else:
            sel = m > best; best = np.where(sel, m, best); arg = np.where(sel, i, arg)
    hard = pal[arg][..., :3]
    soft = np.clip(_up(rgb, s), 0, 255)
    # 2. wo die Nachbarfarben stark abweichen -> harte (glatte) Kante; sonst weicher Verlauf
    lum = rgb @ np.array([0.299, 0.587, 0.114])
    gx = np.abs(np.diff(lum, axis=1, append=lum[:, -1:])); gy = np.abs(np.diff(lum, axis=0, append=lum[-1:, :]))
    edge = np.clip((np.maximum(gx, gy) - 18.0) / 30.0, 0, 1)
    e_up = np.clip(_up(_blur(edge, 0.6), s), 0, 1)[..., None]
    col = soft * (1 - e_up) + hard * e_up
    # 3. Panzerplatten: Fugen an harten Kanten, Grat/Schatten (Licht von oben links)
    L = col @ np.array([0.299, 0.587, 0.114])
    Lb = _blur(L, s * 0.9)
    seam = np.clip((np.abs(L - Lb) - 10.0) / 40.0, 0, 1) * e_up[..., 0]
    col = col * (1 - 0.35 * seam[..., None])
    hx = np.roll(Lb, 1, axis=1) - np.roll(Lb, -1, axis=1); hy = np.roll(Lb, 1, axis=0) - np.roll(Lb, -1, axis=0)
    bevel = np.clip((hx + hy) / 60.0, -1, 1)          # >0: Kante zum Licht hin
    col = col * (1 + 0.10 * bevel[..., None])
    # 4. feines Korn, leichte Kratzer
    rng = np.random.default_rng(seed)
    H2, W2 = col.shape[:2]
    grain = rng.normal(0, 1, (H2, W2))
    grain = _blur(grain, 0.7)
    col = col * (1 + 0.035 * grain[..., None])
    scr = rng.random((H2, W2)) > 0.9975
    scr = _blur(scr.astype(float), 0.8) * 3.0
    col = col + np.clip(scr, 0, 1)[..., None] * 35.0
    col = np.clip(col, 0, 255)
    # Glanz: helle, gesaettigte Lackflaechen und Metall glaenzen, dunkle Stellen kaum
    mx = col.max(axis=2); mn = col.min(axis=2)
    sat = (mx - mn) / np.maximum(mx, 1)
    spec = np.clip(40 + 150 * (mx / 255.0) * (0.6 + 0.4 * (1 - sat)) - 90 * seam, 10, 230)
    alpha = np.clip(_up(pal[tx][..., 3], s), 0, 255)
    rgba = np.concatenate([col, alpha[..., None]], axis=-1)
    return rgba.astype(np.uint8), spec.astype(np.uint8)


def _despeckle(tx, mat, amax):
    """Inseln eines Werkstoffs mit hoechstens amax Pixeln (8er-Nachbarschaft) bekommen den haeufigsten Index ihrer Nachbarn"""
    from scipy.ndimage import label
    M = mat[tx]; out = tx.copy(); kill = np.zeros(tx.shape, bool)
    st = np.ones((3, 3), int)
    for k in np.unique(M):
        lb, n = label(M == k, structure=st)
        if n <= 1:
            continue
        cnt = np.bincount(lb.ravel())
        small = np.where(cnt <= amax)[0]; small = small[small > 0]
        if len(small):
            kill |= np.isin(lb, small)
    if not kill.any() or kill.all():
        return out
    h, w = tx.shape
    for _ in range(4):
        ys, xs = np.where(kill)
        if len(ys) == 0:
            break
        for y, x in zip(ys, xs):
            nb = [out[(y + dy) % h, (x + dx) % w] for dy in (-1, 0, 1) for dx in (-1, 0, 1)
                  if (dy or dx) and not kill[(y + dy) % h, (x + dx) % w]]
            if nb:
                v, c = np.unique(nb, return_counts=True); out[y, x] = v[c.argmax()]; kill[y, x] = False
    return out


def _scale2x(a):
    """EPX/Scale2x (umlaufend): jede Zelle -> 2x2, Diagonalen werden geglaettet, 1 Pixel breite Linien bleiben erhalten"""
    A = np.roll(a, 1, 0); D = np.roll(a, -1, 0); C = np.roll(a, 1, 1); B = np.roll(a, -1, 1)
    e0 = np.where((C == A) & (C != D) & (A != B), A, a)
    e1 = np.where((A == B) & (A != C) & (B != D), B, a)
    e2 = np.where((D == C) & (D != B) & (C != A), C, a)
    e3 = np.where((B == D) & (B != A) & (D != C), D, a)
    h, w = a.shape
    o = np.empty((2 * h, 2 * w), a.dtype)
    o[0::2, 0::2] = e0; o[0::2, 1::2] = e1; o[1::2, 0::2] = e2; o[1::2, 1::2] = e3
    return o


def hd_piece_clean(tx, pal, s=4):
    """(Wunsch 19.11. 23:59 "die Texturen ... nach dem Screenshot ausrichten") saubere Fassung von hd_piece wie die gerenderten MF-Bilder:
    kein Korn, keine Kratzer, keine Pixeltreppen. Die Vorlage wird in Werkstoffe zerlegt (Palettenbereiche: Rampe 1..127, Rampe 128..225,
    jede Sonderfarbe ab 226 einzeln) - Werkstoffgrenzen werden glatt und scharf (weiche Masken, staerkste gewinnt, schmaler Uebergang),
    innerhalb eines Werkstoffs wird die Helligkeit weich hochgerechnet (Verlaeufe bleiben Verlaeufe), danach leicht nachgeschaerft (feine
    Linien bleiben sichtbar) und wieder durch die Farbrampe des Werkstoffs geschickt (Farben exakt aus der Konzernpalette).
    An Werkstoffgrenzen eine feine dunkle Fuge (Plattenkante). Kacheln wiederholen sich -> alle Filter umlaufend."""
    from scipy.ndimage import gaussian_filter as gf
    pal = np.asarray(pal, float)
    if pal.shape[1] < 4:
        pal = np.concatenate([pal, np.full((len(pal), 1), 255.0)], 1)
    lum = pal[:, :3] @ np.array([0.299, 0.587, 0.114])
    mat = np.zeros(256, np.int32); mat[1:128] = 1; mat[128:226] = 2
    groups = {}
    for i in range(226, 256):
        key = tuple(int(v) // 12 for v in pal[i][:3])
        mat[i] = groups.setdefault(key, 3 + len(groups))
    # einzelne Sprenkel anderer Werkstoffe (1 Pixel, Rauschen der 8-Bit-Vorlage) -> Farbe der Umgebung (laengere Linien bleiben)
    tx = _despeckle(np.asarray(tx), mat, 1)
    # Pixeltreppen weg, feine Linien bleiben: Scale2x (EPX) zweimal auf das Indexbild -> 4x, dann auf s skalieren
    T = _scale2x(_scale2x(np.asarray(tx)))
    if s != 4:
        T = np.asarray(Image.fromarray(T.astype(np.uint8)).resize((tx.shape[1] * s, tx.shape[0] * s), Image.NEAREST))
    M = mat[T]
    Sh = lum[T]
    mats = np.unique(M)
    soft = np.stack([gf((M == k).astype(np.float32), 0.42 * s, mode="wrap") for k in mats], -1)
    W = np.exp((soft - soft.max(-1, keepdims=True)) * 22.0); W /= W.sum(-1, keepdims=True)
    col = np.zeros(M.shape + (3,), np.float32)
    for n, k in enumerate(mats):
        m = (M == k).astype(np.float32)
        num = gf(Sh * m, 0.35 * s, mode="wrap"); den = gf(m, 0.35 * s, mode="wrap")
        Sk = np.where(den > 1e-4, num / np.maximum(den, 1e-4), Sh)
        Sk = Sk + 0.7 * (Sk - gf(Sk, 1.0 * s, mode="wrap"))
        ids = np.unique(T[M == k])
        order = np.argsort(lum[ids]); ls = lum[ids][order]; cs = pal[ids][order][:, :3]
        if len(ids) == 1:
            ck = np.broadcast_to(cs[0], M.shape + (3,))
        else:
            ls = ls + np.arange(len(ls)) * 1e-3          # streng steigend fuer interp
            ck = np.stack([np.interp(Sk, ls, cs[:, c]) for c in range(3)], -1)
        col += W[..., n:n + 1] * ck
    seam = np.clip((0.78 - soft.max(-1)) / 0.28, 0, 1)
    col = col * (1 - 0.22 * seam[..., None])
    col = np.clip(col, 0, 255)
    mx = col.max(axis=2); mn = col.min(axis=2)
    sat = (mx - mn) / np.maximum(mx, 1)
    spec = np.clip(45 + 150 * (mx / 255.0) * (0.6 + 0.4 * (1 - sat)) - 80 * seam, 10, 230)
    alpha = np.clip(gf(pal[T][..., 3], 0.5 * s, mode="wrap"), 0, 255)
    rgba = np.concatenate([col, alpha[..., None]], axis=-1)
    return rgba.astype(np.uint8), spec.astype(np.uint8)


def hd_atlas(O, P, keys, scale=4):
    n = len(keys); cols = 8; rows = (n + cols - 1) // cols; H = 1
    while H < rows * CELL:
        H *= 2
    im = np.zeros((H * scale, 256 * scale, 4), np.uint8)
    sp = np.zeros((H * scale, 256 * scale), np.uint8)
    pos = {}
    for i, k in enumerate(keys):
        ob = O[k]; w, h = ob['w'], ob['h']
        raw = ob['tex'] if ob['tex'] is not None else bytes(w * h)
        tx = np.frombuffer(raw[:w * h], np.uint8).reshape(h, w)
        if (w, h) != (CELL, CELL):
            tx = np.asarray(Image.fromarray(tx).resize((CELL, CELL), Image.NEAREST))
        rgba, spec = hd_piece(tx, P, scale, seed=int(k) if str(k).isdigit() else i)
        cx, cy = (i % cols) * CELL, (i // cols) * CELL
        im[cy * scale:(cy + CELL) * scale, cx * scale:(cx + CELL) * scale] = rgba
        sp[cy * scale:(cy + CELL) * scale, cx * scale:(cx + CELL) * scale] = spec
        pos[k] = (cx, cy)
    return Image.fromarray(im, "RGBA"), pos, H, Image.fromarray(np.stack([sp, sp, sp], -1), "RGB")


def team_palette(P, P7):
    """(16.11. 22:50) Teamfarben-Rampe (Index 1..127) -> Grau wie pieout._decode (Spielerfarbe per tcmask), Rest = Konzernpalette"""
    Q = [tuple(int(c) for c in v) for v in P]
    for i in range(1, 128):
        L = int(min(255, P7[i][0] / 200.0 * 0.5 * 255))
        Q[i] = (L, L, L, 255)
    return Q


def atlas_hd(O, P, keys, ts=96, aw=1024, team=False, clean=False):
    """wie mf_src/pieout.atlas (je Netz ein Block aus NxN Wiederholungen, Rand GUT), aber mit hd_piece-Texturen und OHNE Teamfarben-Maske
    (Wunsch 16.11. 21:41: Combots in den echten Konzernfarben). Liefert (Bild, pos, H, Glanzbild). Vorher pieout.TS = ts setzen."""
    import math
    import pieout as PO
    GUT = PO.GUT
    items = [(k, mi) for k in keys for mi in range(len(O[k]['meshes']))]
    pos = {k: [None] * len(O[k]['meshes']) for k in keys}
    layout = []; x0 = 0; y0 = 0; rowh = 0
    for k, mi in items:
        N = PO._need_n(O[k]['meshes'][mi]); bw = N * ts + 2 * GUT
        if x0 + bw > aw:
            x0 = 0; y0 += rowh; rowh = 0
        layout.append((k, mi, N, x0, y0)); x0 += bw; rowh = max(rowh, bw)
    H = 1
    while H < y0 + rowh:
        H *= 2
    im = Image.new('RGBA', (aw, H), (0, 0, 0, 0)); sp = Image.new('L', (aw, H), 0); mk = Image.new('L', (aw, H), 0)
    for k, mi, N, bx, by in layout:
        x = O[k]['meshes'][mi]
        w, h, bpp = x['w'], x['h'], x['bpp']
        raw = x.get('tex')
        if raw is not None and bpp == 8 and w > 0 and h > 0:
            tx = np.frombuffer(raw[:w * h], np.uint8).reshape(h, w)
            sc = max(1, int(round(ts / max(w, h))))
            if clean:
                rgba, spec = hd_piece_clean(tx, P, max(sc, 4))
            else:
                rgba, spec = hd_piece(tx, P, sc, seed=int(k) * 7 + mi if str(k).isdigit() else mi)
            t = Image.fromarray(rgba, 'RGBA').resize((ts, ts), Image.LANCZOS)
            tsp = Image.fromarray(spec, 'L').resize((ts, ts), Image.LANCZOS)
            tm = Image.fromarray((np.clip(_up(((tx >= 1) & (tx <= 127)).astype(float), sc), 0, 1) * 255).astype(np.uint8), 'L').resize((ts, ts), Image.LANCZOS) if team else Image.new('L', (ts, ts), 0)
        else:
            a, m = PO._decode(x, P) if raw is not None else (np.zeros((max(h, 1), max(w, 1), 4), np.uint8), None)
            t = Image.fromarray(a).resize((ts, ts), Image.BICUBIC)
            tsp = Image.new('L', (ts, ts), 60)
            tm = Image.fromarray(m).resize((ts, ts), Image.BICUBIC) if (team and m is not None) else Image.new('L', (ts, ts), 0)
        full = Image.new('RGBA', (N * ts + 2 * GUT, N * ts + 2 * GUT)); fs = Image.new('L', full.size); fm = Image.new('L', full.size)
        for ty in range(-1, N + 1):
            for tx_ in range(-1, N + 1):
                ox = GUT + tx_ * ts; oy = GUT + ty * ts
                if ox >= full.width or oy >= full.height or ox + ts <= 0 or oy + ts <= 0:
                    continue
                full.paste(t, (ox, oy)); fs.paste(tsp, (ox, oy)); fm.paste(tm, (ox, oy))
        im.paste(full, (bx, by)); sp.paste(fs, (bx, by)); mk.paste(fm, (bx, by)); pos[k][mi] = dict(x=bx + GUT, y=by + GUT, N=N)
    if team:
        return im, pos, H, sp.convert('RGB'), mk
    return im, pos, H, sp.convert('RGB')


# (Wunsch 19.11. 23:59 "nach dem Screenshot", 20.11. 00:54 "Das Rimtech blau ist viel staerker, das MilAgro Rot ist viel heller und schoen
# kraeftig rot"): Konzernfarben nach dem MF-Bild des Nutzers (gemessen, je dunkel/mittel/hell; die Haupt-Toene kraeftiger als gemessen, weil
# das Bild durch Dunst blasser wirkt). Je Konzern: (Hauptfarbe Rampe 1..127, Zweitfarbe Rampe 128..225)
PROMO = {0: (((22, 42, 100), (38, 80, 175), (95, 145, 225)), ((170, 162, 110), (225, 218, 150), (252, 250, 185))),     # Rimtech blau / creme
         1: (((140, 28, 22), (210, 42, 34), (250, 100, 75)), ((60, 60, 62), (120, 124, 126), (185, 188, 190))),       # Mil-Agro rot / grau
         2: (((88, 64, 83), (124, 95, 116), (160, 128, 148)), ((59, 62, 40), (86, 90, 63), (171, 176, 118)))}        # Neuropa lila / oliv


def _promo_ramp(pal, lo, hi, tones, hist=None):
    """Rampe lo..hi nach Helligkeit sortiert auf die Toene legen. Mit hist (Nutzung der Indizes in den Texturen): nach Nutzungs-Anteil -
    die Haelfte der bemalten Flaeche bekommt mindestens den Mittel-Ton (vorher nach Rang: viele dunkle, selten benutzte Indizes zogen
    die haeufigen Indizes ins Dunkle -> "schwach in der Farbe")"""
    d, m, l = [np.array(t, float) for t in tones]
    white = np.array([255.0, 255.0, 255.0])
    anchors = [(0.0, d * 0.5), (0.12, d), (0.5, m), (0.88, l), (1.0, l * 0.6 + white * 0.4)]
    idx = list(range(lo, hi + 1)); lum = [0.299 * pal[i][0] + 0.587 * pal[i][1] + 0.114 * pal[i][2] for i in idx]
    order = sorted(range(len(idx)), key=lambda k: lum[k]); out = [tuple(c) for c in pal]
    if hist is not None:
        w = np.array([float(hist[idx[k]]) for k in order]); w = w + max(w.sum(), 1.0) * 0.0005
    else:
        w = np.ones(len(order))
    cum = np.cumsum(w) - w / 2; ts = cum / w.sum()
    for k, t in zip(order, ts):
        for (t0, c0), (t1, c1) in zip(anchors[:-1], anchors[1:]):
            if t <= t1:
                c = c0 + (c1 - c0) * ((t - t0) / max(t1 - t0, 1e-6)); break
        a = pal[idx[k]][3] if len(pal[idx[k]]) > 3 else 255
        out[idx[k]] = (int(round(c[0])), int(round(c[1])), int(round(c[2])), a)
    return out


def promo_palette(pal, corp, hist=None):
    """Palette eines Konzerns (0 Rimtech, 1 Mil-Agro, 2 Neuropa) auf die Bild-Farben legen (Rampen 1..127 und 128..225)"""
    q = _promo_ramp(list(pal), 1, 127, PROMO[corp][0], hist)
    return _promo_ramp(q, 128, 225, PROMO[corp][1], hist)


def index_histogram(objs):
    """Nutzung der Palettenindizes in den 8-Bit-Texturen der Netze (fuer promo_palette)"""
    hist = np.zeros(256)
    for ob in objs:
        for x in ob['meshes']:
            raw = x.get('tex')
            if raw is None or x.get('bpp') != 8 or x['w'] <= 0 or x['h'] <= 0:
                continue
            hist += np.bincount(np.frombuffer(raw[:x['w'] * x['h']], np.uint8), minlength=256)
    return hist
