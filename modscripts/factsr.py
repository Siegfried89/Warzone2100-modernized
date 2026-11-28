"""factsr.py - (19.11. "Alle anderen nochmal neu auflegen und wirklich SEHR SEHR SEHR viel Sorgfalt auf die Animation (Sprites) geben.
(Besonders Kollektiv.) Und die Nexus anim spielte nicht ganz und hatte noch Artefakte. Und sie huepft auch auf und ab.")

Kollektiv und Nexus jetzt direkt aus den Zwischensequenzen, Bild fuer Bild genau wie im Video (echte 3D-Drehung der Faeuste, des Auges,
der Scheibe), aber sauber: zeitlich entrauscht (Nachbarbilder per optischem Fluss ausgerichtet) und mit Real-ESRGAN 4-fach scharf
hochgerechnet (fmvsr). Fester Bildausschnitt um die Symbolmitte -> nichts huepft. Die 320x240-Videos haben um 16/15 zu breite Pixel:
Ring und Scheibe werden wieder kreisrund.

  Kollektiv: Einschalten aus dem Rauschen (Bild 0..12), danach die Drehung Bild 13..112 (das Video wiederholt sie genau nach 100 Bildern
             -> nahtlose Schleife im Menue), Auge blitzt wie im Video auf (Lichtstrahlen inklusive).
  Nexus:     Scheibe aus sub1_4bn (Einschalten, Taumeln, steht), loest sich in Rauschen auf, dann der gruene Nexus-Kopf aus cam3_cn
             (Kreisboegen fliegen herein, Kopf erscheint) und lacht (Nexus-Lachen aus dem Spiel, Mund/Augen leuchten im Takt), Kopf bleibt.
"""
import os, sys, subprocess, math
import numpy as np
import cv2
from PIL import Image
from scipy import ndimage as ndi

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import fmvsr

V = "/home/claude/warzone2100/wz-sequences/stage_a/video/eng"
PAR = 15.0 / 16.0        # Pixel der Videos sind 16/15 zu breit
S_OUT = 512              # Arbeitsgroesse der fertigen Bilder (X-Groesse 224 wird daraus verkleinert)
NEX_LAUGH = "/home/claude/warzone2100-modernized/data/base/audio/nexus/laugh3.ogg"


def grab(vid, first, count):
    sel = "select='gte(n,%d)*lt(n,%d)'" % (first, first + count)
    raw = subprocess.run(["ffmpeg", "-v", "error", "-i", os.path.join(V, vid), "-vf", sel, "-vsync", "0", "-f", "rawvideo",
                          "-pix_fmt", "rgb24", "-"], capture_output=True).stdout
    n = len(raw) // (320 * 240 * 3)
    return np.frombuffer(raw[:n * 320 * 240 * 3], np.uint8).reshape(n, 240, 320, 3).astype(np.float32)


def key_alpha(rgb, lo, hi, U, small_holes):
    """Freisteller auf schwarzem Grund: weicher Helligkeitsschluessel; kleine eingeschlossene dunkle Stellen (Schatten in den Faeusten,
    Buchstaben) deckend, grosse (echte Durchbrueche) bleiben durchsichtig"""
    mx = rgb.max(axis=2)
    soft = np.clip((mx - lo) / (hi - lo), 0, 1)
    core = ndi.binary_closing(soft > 0.5, iterations=U)
    filled = ndi.binary_fill_holes(core)
    holes = filled & ~core
    lab, n = ndi.label(holes)
    keep = core.copy()
    if n:
        areas = ndi.sum(holes, lab, np.arange(1, n + 1))
        ok = np.zeros(n + 1, bool); ok[1:] = areas <= small_holes
        keep |= ok[lab]
    solid = ndi.gaussian_filter(keep.astype(np.float32), 0.6 * U)
    return np.maximum(soft, solid * keep)


def obj_alpha(prgb, lo=4.0, U=2, small_holes=1200, glow_hi=70.0, open_k=5, solid_on=True, close_k=17):
    """(19.11.) Alpha fuer ein Symbol auf schwarzem Grund (nach dem Hochrechnen ist der Grund ~1): alles, was zu einer grossen Flaeche
    gehoert (auch dunkle Faeuste im Schatten), ist deckend; duenne helle Strahlen/Leuchten (Augenblitz) bleiben durchscheinend
    (Deckkraft ~ Helligkeit); kleine eingeschlossene dunkle Stellen deckend, grosse Durchbrueche durchsichtig."""
    mx = prgb.max(axis=2)
    glow = np.clip((mx - 2.0) / glow_hi, 0, 1)
    if not solid_on:
        return glow
    # duenne Strukturen (Lichtstrahlen des Augenblitzes, 1-3 px) fallen beim Oeffnen mit einer Kreisscheibe weg -> nur Leuchten
    # rotes Leuchten (Strahlen um das Auge, dicht an der Mitte flaechig) ist kein Koerper: kraeftig rot und nicht hell -> nur Leuchten
    r_, g_, b_ = prgb[..., 0], prgb[..., 1], prgb[..., 2]
    redglow = (r_ > 1.9 * g_) & (r_ > 1.5 * b_) & (mx < 110)
    cand = (mx > lo) & ~redglow
    obj = cv2.morphologyEx(cand.astype(np.uint8), cv2.MORPH_OPEN, cv2.getStructuringElement(cv2.MORPH_ELLIPSE, (open_k, open_k)))
    # dunkle Schattenstellen in den Faeusten und die Schlitze der Federarme schliessen (im Video schwarz, gehoeren aber zum Koerper)
    obj = cv2.morphologyEx(obj, cv2.MORPH_CLOSE, cv2.getStructuringElement(cv2.MORPH_ELLIPSE, (close_k, close_k))) > 0
    filled = ndi.binary_fill_holes(obj)
    holes = filled & ~obj
    lab, n = ndi.label(holes)
    keep = obj.copy()
    if n:
        areas = ndi.sum(holes, lab, np.arange(1, n + 1))
        ok = np.zeros(n + 1, bool); ok[1:] = areas <= small_holes
        keep |= ok[lab]
    lab2, n2 = ndi.label(keep)
    if n2 > 1:   # Kruemel abseits (Rauschen) weg
        areas = ndi.sum(keep, lab2, np.arange(1, n2 + 1))
        ok = np.zeros(n2 + 1, bool); ok[1:] = areas >= 0.004 * areas.max()
        keep = ok[lab2]
    solid = cv2.GaussianBlur(keep.astype(np.float32), (0, 0), 0.8)
    return np.maximum(solid * (mx > 1.5), glow)


def realpha(p, **kw):
    """vormultipliziertes Bild aus dem Zwischenspeicher: Alpha neu bestimmen (Farbe bleibt die beobachtete auf Schwarz)"""
    q = p.astype(np.float32).copy()
    q[..., 3] = obj_alpha(q[..., :3], **kw) * 255.0
    return q


def square_par(prgb, alpha, S):
    """vormultipliziertes Bild + Alpha: x um PAR stauchen, mittig auf ein Quadrat, auf S x S verkleinern -> RGBA float (vormultipliziert)"""
    h, w = alpha.shape
    w2 = int(round(w * PAR))
    a4 = np.dstack([prgb, alpha * 255.0]).astype(np.float32)
    a4 = cv2.resize(a4, (w2, h), interpolation=cv2.INTER_AREA)
    side = max(h, w2)
    cv = np.zeros((side, side, 4), np.float32)
    cv[(side - h) // 2:(side - h) // 2 + h, (side - w2) // 2:(side - w2) // 2 + w2] = a4
    return cv2.resize(cv, (S, S), interpolation=cv2.INTER_AREA)


def unpremul(p):
    al = np.clip(p[..., 3], 0, 255)
    col = p[..., :3] / np.maximum(al[..., None] / 255.0, 1e-3)
    return np.dstack([np.clip(col, 0, 255), al]).astype(np.uint8)


def over(top, bot):
    """vormultipliziert: top ueber bot"""
    a = top[..., 3:4] / 255.0
    return top + bot * (1 - a)


# ------------------------------------------------------------------------------------------------------------------- Kollektiv
COL_BOX = (51, 10, 259, 218)        # fester Ausschnitt (Videopixel) um den Ring, alle Bilder (Faeuste + Lichtstrahlen passen hinein)
COL_FIRST, COL_LAST = 13, 113       # Drehung (100 Bilder = genau eine Wiederholung im Video)


COL_STEP = 7.2      # Grad je Videobild: das Kreuz dreht sich starr in der Bildebene, 720 Grad je 100 Bilder (= nahtlose Schleife)


def col_alpha(main):
    """(19.11. 15:17 "fehlen an der Kollektiv Grafik immer ein paar Stuecke (die Staebe), und an manchen Stellen (am Arm hinter den
    Faeusten) ist es ploetzlich transparent") Die dunklen Teile (Federn zwischen den Windungen, Handgelenke, Schattenseiten der
    Faeuste, Ring im Schatten) sind im Video kaum heller als der schwarze Grund - ein Helligkeitsschluessel schneidet sie heraus.
    Das Symbol dreht sich aber starr in der Bildebene (gemessen: 7,2 Grad je Bild um die Ringmitte). Deshalb: alle 100 Bilder auf
    dieselbe Lage zurueckdrehen, dort die Umrisse sammeln (Bildpunkt gehoert zum Koerper, wenn er in mind. 20 % der Lagen hell ist -
    jede Seite wird irgendwann vom Licht getroffen), kleine Luecken schliessen -> eine saubere Silhouette; fuer jedes Bild wieder
    hingedreht = Deckkraft. Die Zwischenraeume zwischen Armen und Ring bleiben durchsichtig, Leuchten/Strahlen des Auges kommen
    weich dazu."""
    A = np.stack([m.astype(np.float32) for m in main])
    n, S = A.shape[0], A.shape[1]
    lum = A[..., :3].max(-1)
    # Ringmitte: Bildpunkte, die in fast allen Bildern hell sind und auf einem Kreisring liegen (der Ring steht)
    st = (lum > 25).mean(0)
    yy, xx = np.mgrid[0:S, 0:S].astype(np.float32)
    d0 = np.hypot(xx - S * 0.527, yy - S * 0.523)
    sel = (st > 0.85) & (d0 > S * 0.29) & (d0 < S * 0.41)
    ys, xs = np.nonzero(sel)
    M_ = np.c_[2 * xs, 2 * ys, np.ones(len(xs))]
    c = np.linalg.lstsq(M_, xs ** 2 + ys ** 2, rcond=None)[0]
    cx, cy = float(c[0]), float(c[1])
    # Feinlage der Drehmitte: kleinste Abweichung der zurueckgedrehten Bilder
    def score(px, py):
        C = np.stack([cv2.warpAffine(lum[t], cv2.getRotationMatrix2D((px, py), COL_STEP * t, 1.0), (S, S)) for t in range(0, n, 4)])
        return float(np.abs(C - np.median(C, 0)).mean())
    best = min((score(cx + dx, cy + dy), dx, dy) for dx in np.arange(-3, 3.1, 0.5) for dy in np.arange(-3, 3.1, 0.5))
    cx, cy = cx + best[1], cy + best[2]
    cnt = np.zeros((S, S), np.float32)
    for t in range(n):
        M = cv2.getRotationMatrix2D((cx, cy), COL_STEP * t, 1.0)
        c3 = cv2.warpAffine(A[t, ..., :3], M, (S, S), flags=cv2.INTER_LINEAR)
        l = c3.max(-1); r, g, b = c3[..., 0], c3[..., 1], c3[..., 2]
        red = (r > 1.9 * g) & (r > 1.5 * b) & (l < 110)          # Strahlen des Augenblitzes sind kein Koerper
        cnt += ((l > 7) & ~red)
    sil = (cnt / n) > 0.2
    sil = cv2.morphologyEx(sil.astype(np.uint8), cv2.MORPH_CLOSE, cv2.getStructuringElement(cv2.MORPH_ELLIPSE, (7, 7))) > 0
    filled = ndi.binary_fill_holes(sil); holes = filled & ~sil
    lab, k = ndi.label(holes)
    if k:
        ar = ndi.sum(holes, lab, np.arange(1, k + 1)); ok = np.zeros(k + 1, bool); ok[1:] = ar < 0.012 * S * S; sil |= ok[lab]
    lab, k = ndi.label(sil)
    if k > 1:
        ar = ndi.sum(sil, lab, np.arange(1, k + 1)); sil = lab == (np.argmax(ar) + 1)
    soft = cv2.GaussianBlur(sil.astype(np.float32), (0, 0), 0.9)
    print("   Kollektiv: Drehmitte (%.1f, %.1f), Silhouette %.1f %% der Flaeche" % (cx, cy, 100.0 * sil.mean()))
    out = []
    for t in range(n):
        M = cv2.getRotationMatrix2D((cx, cy), -COL_STEP * t, 1.0)
        a_ = cv2.warpAffine(soft, M, (S, S), flags=cv2.INTER_LINEAR)
        glow = np.clip((lum[t] - 2.0) / 70.0, 0, 1)
        q = A[t].copy()
        q[..., 3] = np.maximum(a_, glow) * 255.0
        q[..., :3] = np.minimum(q[..., :3], q[..., 3:4])        # vormultipliziert: Farbe nie heller als die Deckkraft
        out.append(q)
    col_alpha.center = (cx, cy)
    return out


def col_frames(S=S_OUT):
    fr = grab("cam2/cam2acol.mkv", 0, COL_LAST + 2)
    x0, y0, x1, y1 = COL_BOX

    def run():
        res = []
        for t in range(COL_FIRST, COL_LAST):
            d = fmvsr.denoise(fr, t, radius=1)
            s = fmvsr.sr(d[y0:y1, x0:x1])
            a = key_alpha(s, 7.0, 34.0, 4, small_holes=5000)
            res.append(square_par(s, a, S))
            print("   Kollektiv SR %d/%d" % (t - COL_FIRST + 1, COL_LAST - COL_FIRST), flush=True)
        return res
    main = fmvsr.cached("col", {"box": COL_BOX, "rng": [COL_FIRST, COL_LAST], "S": S, "v": 3}, run)
    main = col_alpha(main)
    # Einschalten aus dem Rauschen (wie im Video): Rauschen in einer weichen Kreisflaeche (Bildschirm), das Symbol blendet auf
    first = main[0]
    yy, xx = np.mgrid[0:S, 0:S].astype(np.float32)
    sil = np.clip((0.47 * S - np.hypot(xx - S / 2, yy - S / 2)) / (0.06 * S), 0, 1) ** 1.5
    intro = []
    for t in range(COL_FIRST):
        nz = fr[t][y0:y1, x0:x1]
        nz = cv2.resize(nz, (nz.shape[1] * 2, nz.shape[0] * 2), interpolation=cv2.INTER_NEAREST)      # grobes Fernsehrauschen
        na = np.clip(nz.max(axis=2) / 90.0, 0, 1)
        n4 = square_par(nz * na[..., None], na, S)
        k = float(np.clip((t - 6) / 6.0, 0, 1)) ** 1.6
        n4[..., 3] = np.maximum(n4[..., 3], 255.0 * (0.55 + 0.45 * n4[..., 3] / 255.0))     # dunkles Bildschirmrauschen, deckend
        noise = n4 * (sil[..., None] * (1 - 0.85 * k))
        # (19.11.) das Symbol dreht sich schon waehrend des Einschaltens (wie im Video): erstes Bild der Drehung um die fehlenden
        # Bilder zurueckgedreht -> keine Doppelbilder mit dem Rauschbild
        Mb = cv2.getRotationMatrix2D(col_alpha.center, COL_STEP * (COL_FIRST - t), 1.0)
        logo = cv2.warpAffine(first, Mb, (S, S), flags=cv2.INTER_LINEAR) * k
        intro.append(over(logo, noise))
    out = [unpremul(f) for f in intro + main]
    print("   Kollektiv aus dem Video (Real-ESRGAN): %d Bilder (Einschalten %d + Drehung %d)" % (len(out), len(intro), len(main)))
    return out


# ------------------------------------------------------------------------------------------------------------------- Nexus
NEX_BOX = (54, 9, 262, 217)          # Scheibe: Mitte (158,113), Halbmesser ~88 Videopixel (y)
NEX_DISC_END = 148                   # Videobild (25/s): Scheibe steht wieder (Taumeln 40..125); Ton bis 5,92 s (Stimme ab 6,05 s)
NEX_HEAD_FIRST, NEX_HEAD_LAST = 8, 80   # cam3_cn: Boegen fliegen herein (0,32 s) .. Kopf steht (3,2 s, danach spricht er)
NEX_DISSOLVE = 6                     # Bilder: Scheibe zerfaellt in Rauschen, waehrend die Boegen hereinfliegen
NEX_LAUGH_REF = 266                  # cam3_cn: ruhiger, gruener Kopf von vorn (Bezug der Verfolgung)
NEX_LAUGH_FIRST, NEX_LAUGH_LAST = 270, 400   # 10,8 .. 16,0 s: wird rot, kommt naeher, grinst, wird wieder gruen
NEX_LAUGH_RED = 275                  # 11,0 s: rot (Lachen beginnt)


def _drop_voice_line(d):
    """Die waagrechte Sprach-Huellkurve unten im Bild (gruen/gelb, quer ueber die ganze Breite) entfernen: lange waagrechte Struktur
    (>= 120 px) in den unteren Zeilen; Kinn und Mund (kuerzer) bleiben."""
    lum = d.max(axis=2)
    m = (lum > 18).astype(np.uint8)
    m[:188] = 0
    line = cv2.morphologyEx(m, cv2.MORPH_OPEN, np.ones((1, 120), np.uint8))
    line = cv2.dilate(line, np.ones((5, 9), np.uint8))
    # aus Zeilen darueber/darunter auffuellen (Kinn laeuft durch, schwarzer Grund bleibt schwarz)
    src = np.clip(d, 0, 255).astype(np.uint8)
    return cv2.inpaint(src, line, 4, cv2.INPAINT_TELEA).astype(np.float32)


def _track_affine(fr):
    """Bild-zu-Bild-Verfolgung (ECC auf Kantenbildern, affin) ab fr[0] -> Liste 2x3 (fr[0] -> fr[t])"""
    def prep(f):
        l = f.max(axis=2).astype(np.float32); l[205:, :] = 0
        g = cv2.GaussianBlur(l, (0, 0), 1.5)
        m = np.sqrt(cv2.Sobel(g, cv2.CV_32F, 1, 0) ** 2 + cv2.Sobel(g, cv2.CV_32F, 0, 1) ** 2)
        return (m / (m.max() + 1e-6)).astype(np.float32)
    crit = (cv2.TERM_CRITERIA_EPS | cv2.TERM_CRITERIA_COUNT, 100, 1e-5)
    Ws = [np.eye(2, 3, dtype=np.float32)]
    prev = prep(fr[0])
    for t in range(1, len(fr)):
        cur = prep(fr[t]); w = np.eye(2, 3, dtype=np.float32)
        try:
            _, w = cv2.findTransformECC(prev, cur, w, cv2.MOTION_AFFINE, crit, None, 5)
        except cv2.error:
            pass
        Ws.append((np.vstack([w, [0, 0, 1]]) @ np.vstack([Ws[-1], [0, 0, 1]]))[:2].astype(np.float32))
        prev = cur
    return Ws


def _nex_head_geometry(fr):
    """Mitte und Ringhalbmesser des Kopf-Rings in cam3_cn (aus den ruhigen Bildern 72..79)"""
    m = np.max([fr[t].max(axis=2) for t in range(72, 80)], axis=0)
    ys, xs = np.nonzero(m > 40)
    cy, cx = (ys.min() + ys.max()) / 2.0, (xs.min() + xs.max()) / 2.0
    r = (ys.max() - ys.min()) / 2.0
    return cx, cy, r


def laugh_env(n, dt=0.08):
    raw = subprocess.run(["ffmpeg", "-v", "error", "-i", NEX_LAUGH, "-ac", "1", "-ar", "8000", "-f", "s16le", "-"], capture_output=True).stdout
    x = np.frombuffer(raw, np.int16).astype(np.float32) / 32768.0
    w = int(8000 * dt)
    e = np.array([np.sqrt(np.mean(x[i * w:(i + 1) * w] ** 2)) if (i + 1) * w <= len(x) else 0.0 for i in range(n)])
    return np.clip(e / max(1e-6, np.percentile(e, 95)), 0, 1.3)


def nex_laugh_frames():
    d = float(subprocess.run(["ffprobe", "-v", "error", "-show_entries", "format=duration", "-of", "csv=p=0", NEX_LAUGH],
                             capture_output=True, text=True).stdout)
    return int(math.ceil(d / 0.08)) + 2


def nex_frames(S=S_OUT):
    """-> (Bilder, Bildnummer Beginn Kopf, Bildnummer Beginn Lachen)"""
    disc = grab("cam1/sub1_4bn.mkv", 0, NEX_DISC_END + 4)
    head = grab("cam3/cam3_cn.mkv", 0, 90)
    hx, hy, hr = _nex_head_geometry(head)
    DR = 88.0                                   # Scheibenhalbmesser (Videopixel, y) - der Kopf-Ring wird gleich gross
    sc = DR / hr
    x0, y0, x1, y1 = NEX_BOX
    half = (y1 - y0) / 2.0
    hbox = (int(round(hx - half / sc)), int(round(hy - half / sc)), int(round(hx + half / sc)), int(round(hy + half / sc)))

    def crop(f, box):
        bx0, by0, bx1, by1 = box
        P = 60
        fp = np.pad(f, ((P, P), (P, P), (0, 0)))
        return fp[by0 + P:by1 + P, bx0 + P:bx1 + P]

    def run_disc():
        res = []
        for k, t in enumerate(range(20, NEX_DISC_END, 2)):
            d = fmvsr.denoise(disc, t, radius=2)
            s = fmvsr.sr(crop(d, NEX_BOX))
            a = key_alpha(s, 9.0, 40.0, 4, small_holes=1800)
            res.append(square_par(s, a, S))
            print("   Nexus-Scheibe SR %d" % (k + 1), flush=True)
        return res

    def run_head():
        res = []
        for k, t in enumerate(range(NEX_HEAD_FIRST, NEX_HEAD_LAST, 2)):
            d = fmvsr.denoise(head, t, radius=2)
            s = fmvsr.sr(crop(d, hbox))
            a = key_alpha(s, 10.0, 46.0, 4, small_holes=0)
            res.append(square_par(s, a, S))
            print("   Nexus-Kopf SR %d" % (k + 1), flush=True)
        # ruhiger Kopf fuer das Lachen: Bild 76, mit den Nachbarn 73..79 entrauscht
        d = fmvsr.denoise(head, 76, radius=3, sigma=7.0)
        s = fmvsr.sr(crop(d, hbox))
        a = key_alpha(s, 10.0, 46.0, 4, small_holes=0)
        res.append(square_par(s, a, S))
        return res
    D = [realpha(f, small_holes=900) for f in fmvsr.cached("nexdisc", {"box": NEX_BOX, "end": NEX_DISC_END, "S": S, "v": 2}, run_disc)]
    Hh = [realpha(f, glow_hi=40.0, solid_on=False) for f in fmvsr.cached("nexhead", {"box": hbox, "rng": [NEX_HEAD_FIRST, NEX_HEAD_LAST], "S": S, "v": 2}, run_head)]
    steady = Hh.pop()
    # (19.11.) Kopf auf dunkler, deckender Scheibe (wie im Video vor schwarzem Grund), sobald er erscheint (Videobild 64)
    ys_, xs_ = np.nonzero(steady[..., 3] > 128)
    cR = ((ys_.min() + ys_.max()) / 2.0, (xs_.min() + xs_.max()) / 2.0)
    Rr = (ys_.max() - ys_.min()) / 2.0
    yy0, xx0 = np.mgrid[0:S, 0:S].astype(np.float32)
    backing = np.clip((0.83 * Rr - np.hypot(yy0 - cR[0], xx0 - cR[1])) / 3.0, 0, 1)

    def backed(f, w):
        out_ = f.copy()
        b = backing * w
        out_[..., 3] = np.maximum(out_[..., 3], b * 255.0)     # Farbe (vormultipliziert) bleibt: dunkler Grund = Schwarz wie im Video
        return out_
    i_app = (60 - NEX_HEAD_FIRST) // 2
    Hh = [backed(h, float(np.clip((i - i_app + 1) / 3.0, 0, 1))) for i, h in enumerate(Hh)]
    steady = backed(steady, 1.0)
    # Einschalten der Scheibe aus dem Rauschen (Videobild 0..19, wie im Video): Rauschen nur in der Scheibenform
    first = D[0]
    sil = cv2.GaussianBlur((first[..., 3] > 20).astype(np.float32), (0, 0), 4)
    intro = []
    for t in range(0, 20, 2):
        nz = crop(disc[t], NEX_BOX)
        nz = cv2.resize(nz, (nz.shape[1] * 2, nz.shape[0] * 2), interpolation=cv2.INTER_NEAREST)
        na = np.clip(nz.max(axis=2) / 90.0, 0, 1)
        n4 = square_par(nz * na[..., None], na, S)
        k = float(np.clip((t - 4) / 14.0, 0, 1)) ** 1.4
        n4[..., 3] = np.maximum(n4[..., 3], 255.0 * (0.55 + 0.45 * n4[..., 3] / 255.0))
        intro.append(over(first * k, n4 * (sil[..., None] * (1 - 0.9 * k))))
    frames = intro + D
    n_head = len(frames)
    # Scheibe zerfaellt koernig in Rauschen, waehrend die Boegen hereinfliegen
    rng = np.random.default_rng(11)
    thr = cv2.GaussianBlur(rng.random((S, S)).astype(np.float32), (0, 0), 1.5)
    thr = (thr - thr.min()) / (thr.max() - thr.min())
    last = D[-1]
    for i, h in enumerate(Hh):
        f = h
        if i < NEX_DISSOLVE:
            p = (i + 1) / float(NEX_DISSOLVE + 1)
            keep = np.clip(((1 - p) * 1.25 - thr) / 0.12, 0, 1)
            spark = np.clip(1 - np.abs(((1 - p) * 1.25 - thr) / 0.06), 0, 1) * (last[..., 3] / 255.0)
            dd = last * keep[..., None]
            dd[..., :3] += spark[..., None] * np.array((150, 230, 200), np.float32)
            dd[..., 3] = np.maximum(dd[..., 3], spark * 255)
            f = over(dd, h)
        frames.append(f)
    # (19.11. 15:17 "es fehlte aber zum Lachen noch das Bewegen des Kopfes (wie in den Zwischensequenzen)") Das Lachen jetzt aus der
    # Zwischensequenz selbst: in cam3_cn (wie in cam3_1bn, cam3ad2n, cam2diin) wird der Kopf beim hoehnischen Lachen rot, kommt naeher
    # (bis 1,19-fach), neigt sich und grinst breit (11,0..15,4 s; der Ton dort ist in allen Sprachfassungen gleich = kein Text),
    # danach wird er wieder gruen. Diese Bilder (10,8..16,0 s) werden genau wie der Kopfaufbau entrauscht und hochgerechnet. Das
    # Naeherkommen wird zu 60 % ausgeglichen (sonst ragt der Kopf aus dem Bild); Neigen, Nicken und der Rest des Zooms bleiben.
    # Die dunkle Scheibe hinter dem Gesicht wandert mit (Lage aus der Bild-zu-Bild-Verfolgung).
    L0, L1, RED = NEX_LAUGH_FIRST, NEX_LAUGH_LAST, NEX_LAUGH_RED
    lv = grab("cam3/cam3_cn.mkv", NEX_LAUGH_REF, L1 - NEX_LAUGH_REF + 4)
    Wt = _track_affine(lv)                                           # Videobild NEX_LAUGH_REF -> jedes Bild (Videopixel)
    side = hbox[2] - hbox[0]
    w2 = int(round(side * PAR))

    def v2o(px, py):      # Videopixel -> Ausgabebild (Ausschnitt hbox, PAR, Quadrat, S)
        return (((px - hbox[0]) * PAR + (side - w2) / 2.0) * S / side, (py - hbox[1]) * S / side)

    def o2v(ox_, oy_):
        return ((ox_ * side / S - (side - w2) / 2.0) / PAR + hbox[0], oy_ * side / S + hbox[1])
    hc_v = o2v(cR[1], cR[0])                                         # Kopfmitte (Videopixel) im ruhigen Kopf
    nets = {}
    for t in range(L0, L1, 2):
        Wv = np.vstack([Wt[t - NEX_LAUGH_REF], [0, 0, 1]])
        sc_t = float(np.sqrt(abs(np.linalg.det(Wv[:2, :2]))))
        c_t = sc_t ** -0.6
        ctr = Wv @ np.array([hc_v[0], hc_v[1], 1.0])
        C = np.array([[c_t, 0, (1 - c_t) * ctr[0]], [0, c_t, (1 - c_t) * ctr[1]], [0, 0, 1]])
        nets[t] = C @ Wv

    def run_laugh():
        res = []
        for k, t in enumerate(range(L0, L1, 2)):
            d = fmvsr.denoise(lv, t - NEX_LAUGH_REF, radius=2)
            d = _drop_voice_line(d)                                  # Sprach-Linie unten (gehoert nicht zum Kopf)
            d = cv2.warpAffine(d, nets[t][:2].astype(np.float32), (d.shape[1], d.shape[0]), flags=cv2.INTER_LINEAR)
            s_ = fmvsr.sr(crop(d, hbox))
            a_ = key_alpha(s_, 10.0, 46.0, 4, small_holes=0)
            res.append(square_par(s_, a_, S))
            print("   Nexus-Lachen SR %d" % (k + 1), flush=True)
        return res
    LF = [realpha(f, glow_hi=40.0, solid_on=False)
          for f in fmvsr.cached("nexlaugh", {"box": hbox, "rng": [L0, L1], "S": S, "v": 3, "c": 0.6}, run_laugh)]
    yy1, xx1 = np.mgrid[0:S, 0:S].astype(np.float32)
    vign = np.clip((0.49 * S - np.hypot(xx1 - S / 2, yy1 - S / 2)) / (0.03 * S), 0, 1)   # weicher Rand statt Bildkante
    lastH = Hh[-1]
    for k, t in enumerate(range(L0, L1, 2)):
        N = nets[t]
        c_o = v2o(*(N @ np.array([hc_v[0], hc_v[1], 1.0]))[:2])
        r_o = 0.83 * Rr * float(np.sqrt(abs(np.linalg.det(N[:2, :2]))))
        b = np.clip((r_o - np.hypot(yy1 - c_o[1], xx1 - c_o[0])) / 3.0, 0, 1)
        f = LF[k].copy()
        f[..., 3] = np.maximum(f[..., 3], b * 255.0)
        f *= vign[..., None]
        if k == 0:
            n_laugh = len(frames) + 3 + (RED - L0) // 2              # Lachen setzt mit dem Rotwerden ein
            for j in range(3):                                       # weich vom aufgebauten Kopf hinueber
                u = (j + 1) / 4.0
                frames.append(lastH * (1 - u) + f * u)
        frames.append(f)
    for j in range(3):                                               # zum ruhigen Kopf (Endbild, bleibt stehen)
        u = (j + 1) / 3.0
        frames.append(frames[-1] * (1 - u) + steady * u if j == 0 else frames[-1] * (1 - u) + steady * u)
    out = [unpremul(np.clip(f, 0, 255)) for f in frames]
    print("   Nexus aus den Videos (Real-ESRGAN): %d Bilder (Scheibe %d, Kopf ab %d, Lachen ab %d)" % (len(out), n_head, n_head, n_laugh))
    return out, n_head, n_laugh
