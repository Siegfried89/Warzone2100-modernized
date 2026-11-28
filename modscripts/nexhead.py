"""nexhead.py - Nexus-Kopf-Animation (Wunsch 18.11. 12:05: "Die Nexus-Kopf-Version hat noch starke Artefakte und fehlende Teile. Bitte
genauso perfekt machen wie die uebrigen Animationen, z. B. New Paradigm").
Die scharfen Standbilder (fmv_src/head1/2) stammen aus einer anders gefaerbten Fassung und lassen sich nicht auf die Videos ausrichten
(Uebereinstimmung nur ~0,6) - daraus entstanden die Fehlstellen. Jetzt komplett aus der Zwischensequenz cam3_cn (Nexus-Kopf im Kreis):
Kreisboegen fliegen herein, Rauschen, der Kopf erscheint und spricht. Die gruene Ton-Linie quer durchs Bild wird je Bild herausgerechnet
(Inpainting), zwei Nachbarbilder gemittelt (weniger Rauschen), Freisteller nach Leuchtkraft, alle Bilder gleicher Ausschnitt.
Funktion frames() liefert RGBA-Bilder fuer factanim.py; als Skript: Vorschau-Streifen + GIF."""
import os, sys
import numpy as np
from PIL import Image
from scipy import ndimage as ndi

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import faction_logos as FL
import fmvhd as HD

VID = os.path.join(FL.V, "cam3", "cam3_cn.mkv")
FIRST, LAST = 4, 176          # Boegen fliegen herein (0,2 s) ... Kopf spricht (7 s)


def remove_line(f):
    import cv2
    r, g, b = f[..., 0], f[..., 1], f[..., 2]
    line = (g > 60) & (g > 1.45 * r) & (g > 1.15 * b)
    rows = line.sum(axis=1)
    band = np.zeros_like(line)
    for y in np.nonzero(rows > 40)[0]:
        band[max(0, y - 2):y + 3, :] = True
    m = (band & (line | (f.max(axis=2) > 25))).astype(np.uint8)
    if m.sum() == 0:
        return f
    m = cv2.dilate(m, np.ones((3, 3), np.uint8))
    return cv2.inpaint(np.clip(f, 0, 255).astype(np.uint8), m * 255, 4, cv2.INPAINT_TELEA).astype(np.float32)


def frames():
    raw = HD.grab(VID, FIRST, LAST - FIRST + 2)
    raw = np.stack([remove_line(f) for f in raw])
    # Kreis des Kopf-Bildschirms (Ring) aus den ruhigen Sprechbildern: Mitte + Radius
    talk = raw[-40:].mean(axis=0).max(axis=2)
    ys, xs = np.nonzero(talk > 40)
    cy0, cx0 = float(np.median(ys)), float(np.median(xs))
    rad = float(np.percentile(np.hypot(ys - cy0, xs - cx0), 97))
    H_, W_ = raw.shape[1:3]
    yy, xx = np.mgrid[0:H_, 0:W_].astype(np.float32)
    rr = np.hypot(yy - cy0, xx - cx0)
    disc = np.clip((rad + 2.0 - rr) / 4.0, 0, 1)          # deckende Scheibe mit weichem Rand
    # ab wann ist die Scheibe da? (Rauschkugel / Kopf: viel Helligkeit innerhalb des Rings)
    inner = [float((f.max(axis=2)[rr < rad * 0.8] > 30).mean()) for f in raw]
    out = []
    for i in range(0, len(raw) - 1, 2):
        rgb = np.clip((raw[i] + raw[i + 1]) / 2.0 * 1.18, 0, 255)
        mx = rgb.max(axis=2)
        key = np.clip((mx - 10.0) / 50.0, 0, 1)
        k = np.clip((max(inner[i], inner[i + 1]) - 0.04) / 0.10, 0, 1)   # Scheibe blendet mit dem Rauschen/Kopf ein
        alpha = np.maximum(key, disc * k)
        rgba = np.dstack([rgb, alpha * 255]).astype(np.uint8)
        out.append(rgba)
    # gemeinsamer quadratischer Ausschnitt um den Ring (die herein fliegenden Boegen kommen von weiter aussen)
    half = int(rad * 1.18) + 6
    cy, cx = int(round(cy0)), int(round(cx0))
    res = []
    for f in out:
        cv = np.zeros((2 * half, 2 * half, 4), np.uint8)
        y0, x0 = cy - half, cx - half
        ys0, xs0 = max(y0, 0), max(x0, 0)
        ys1, xs1 = min(cy + half, f.shape[0]), min(cx + half, f.shape[1])
        cv[ys0 - y0:ys1 - y0, xs0 - x0:xs1 - x0] = f[ys0:ys1, xs0:xs1]
        # zum Rand hin ausblenden (Boegen fliegen sauber herein statt abgeschnitten)
        q = np.mgrid[0:2 * half, 0:2 * half].astype(np.float32)
        er = np.hypot(q[0] - half, q[1] - half)
        cv[..., 3] = (cv[..., 3] * np.clip((half - er) / 10.0, 0, 1)).astype(np.uint8)
        res.append(cv)
    return res


# ---------------------------------------------------------------- (18.11. 13:25) aus dem scharfen Standbild
STILL = os.path.join(HERE, "fmv_src", "head1_clean.png")   # head1 ohne die gelbe Ton-Linie (Band durch die Zeilen darueber ersetzt)
AUDIO = "/home/claude/warzone2100/wz-sequences/stage_a/audio/eng/cam3/cam3_cn.flac"
AUD_T0 = 1.0          # Ton ab 1,0 s: die Stimme setzt mit dem Sprechen des Kopfes ein (Bild 17)
N_INTRO, N_TOTAL = 17, 57
RING_S0 = 1.15        # Startgroesse des hereinfliegenden Rings


def envelope(n, t0=AUD_T0, dt=0.08):
    import subprocess
    raw = subprocess.run(["ffmpeg", "-v", "error", "-ss", str(t0), "-t", str(n * dt + 0.2), "-i", AUDIO, "-ac", "1", "-ar", "8000",
                          "-f", "s16le", "-"], capture_output=True).stdout
    x = np.frombuffer(raw, np.int16).astype(np.float32) / 32768.0
    w = int(8000 * dt)
    e = np.array([np.sqrt(np.mean(x[i * w:(i + 1) * w] ** 2)) if (i + 1) * w <= len(x) else 0.0 for i in range(n)])
    e = e / max(1e-6, np.percentile(e, 95))
    return np.clip(ndi.gaussian_filter1d(e, 0.8), 0, 1.3)


def frames_still(U=1):
    st = np.asarray(Image.open(STILL).convert("RGB")).astype(np.float32)
    PADS = 24                                   # Rand, damit der vergroesserte Ring beim Hereinfliegen nirgends abgeschnitten wird
    st = np.pad(st, ((PADS, PADS), (PADS, PADS), (0, 0)))
    H_, W_ = st.shape[:2]
    CX, CY, RD, RO = 320.0 + PADS, 250.0 + PADS, 194.0, 222.0
    yy, xx = np.mgrid[0:H_, 0:W_].astype(np.float32)
    rr = np.hypot(xx - CX, yy - CY)
    mx = st.max(axis=2)
    key = np.clip((mx - 12.0) / 40.0, 0, 1)
    disc = np.clip((RD + 2 - rr) / 4.0, 0, 1)
    ringzone = (rr > RD - 2) & (rr < RO + 8)
    a_ring = key * ringzone
    a_disc = np.maximum(disc, key * (rr <= RD))
    # Leuchtstellen (Augen, Mund): sehr hell im Gesicht
    glow = np.clip((mx - 150.0) / 70.0, 0, 1) * (np.abs(xx - CX) < 120) * (rr < 170)
    eyes = glow * (yy < 220 + PADS)
    mouth = glow * (yy >= 220 + PADS)
    rng = np.random.default_rng(5)
    thr = ndi.gaussian_filter(rng.random((H_, W_)).astype(np.float32), 1.2)
    thr = (thr - thr.min()) / (thr.max() - thr.min())
    env = envelope(N_TOTAL)
    # Kiefer folgt den Silben: feinere Huellkurve (40 ms, ungeglaettet), langsamer Grundpegel abgezogen -> 0 (zu) .. 1 (offen)
    e2 = envelope(N_TOTAL * 2, dt=0.04)
    e2 = np.maximum(e2[0::2], e2[1::2])[:N_TOTAL]
    base = ndi.minimum_filter1d(e2, 5)
    jaw_env = np.clip((e2 - base - 0.08) / 0.45, 0, 1)
    # Kiefer: Bereich unterhalb der leuchtenden Zahnreihe (Zeile ~350), Breite des Kinns, unten zum Hals hin auslaufend
    JAW_Y, JAW_MAX = 349.0 + PADS, 11.0
    def cosw(c, half):
        g = np.clip(1 - np.abs(xx - c) / half, 0, 1)
        return 0.5 - 0.5 * np.cos(np.pi * g)
    mouth_w = cosw(317.0 + PADS, 52.0) ** 0.7                    # Mundoeffnung: an den Mundwinkeln zu, in der Mitte am weitesten
    chin_w = cosw(316.0 + PADS, 96.0)
    k = np.clip((yy - JAW_Y) / 28.0, 0, 1)                # direkt unter dem Mund die Mundform, 28 px tiefer die Kinnform
    hy = np.clip((yy - (JAW_Y - 1.5)) / 3.0, 0, 1) * np.clip((445.0 + PADS - yy) / 50.0, 0, 1)
    jaw_w = (mouth_w * (1 - k) + chin_w * k) * hy
    out = []
    for f in range(N_TOTAL):
        img = st.copy()
        # Kreisboegen fliegen herein: Drehung -110 -> 0 Grad, Ringradius 1,25 -> 1
        tr = np.clip(f / 9.0, 0, 1); e = 1 - (1 - tr) ** 3
        ang = np.radians(-110.0 * (1 - e)); sc = RING_S0 - (RING_S0 - 1.0) * e
        ca, sa = np.cos(ang), np.sin(ang)
        # Quellkoordinaten fuer den Ring (inverse Drehung/Skalierung um die Mitte)
        dx, dy = (xx - CX) / sc, (yy - CY) / sc
        sx = CX + dx * ca + dy * sa; sy = CY - dx * sa + dy * ca
        ring_rgb = np.stack([ndi.map_coordinates(st[..., c], [sy, sx], order=1) for c in range(3)], -1)
        ring_a = ndi.map_coordinates(a_ring, [sy, sx], order=1) * tr
        # Scheibe mit Kopf baut sich auf (Bild 6..16): koerniges Einblenden + Aufblitzen
        td = np.clip((f - 6) / 9.0, 0, 1)
        dis = np.clip((td * 1.25 - thr) / 0.12, 0, 1) if td < 1 else np.ones_like(thr)
        flash = 1.0 + 0.6 * max(0.0, 1 - abs(f - 15) / 2.5)
        disc_rgb = img * flash
        disc_a = a_disc * dis
        # Sprechen: Mund leuchtet mit der Stimme, Augen pulsieren leicht
        if f >= N_INTRO - 1:
            m = 0.55 + 0.75 * float(env[f]); ev = 0.9 + 0.25 * float(env[f])
            disc_rgb = disc_rgb * (1 + (m - 1) * mouth[..., None] + (ev - 1) * eyes[..., None])
            # (18.11.) Kiefer bewegt sich mit der Stimme: Unterlippe und Kinn ruecken nach unten, dazwischen dunkler Mundraum
            d = JAW_MAX * float(jaw_env[f])
            if d > 0.3:
                # Unterlippe/Kinn ruecken nach unten: direkt am Mund mit der Mundform (linsenfoermig), weiter unten mit dem Kinn
                shift = d * jaw_w
                disc_rgb = np.stack([ndi.map_coordinates(disc_rgb[..., c], [yy - shift, xx], order=1, mode='nearest') for c in range(3)], -1)
                # dunkler Mundraum zwischen Zahnreihe und Unterlippe, weiche Kanten, Lichtsaum oben (Zahnreihe leuchtet hinein)
                t = d * mouth_w
                inner = ((yy >= JAW_Y) & (yy < JAW_Y + t)).astype(np.float32)
                inner = ndi.gaussian_filter(inner, 1.1)
                disc_rgb = disc_rgb * (1 - 0.85 * inner[..., None]) + inner[..., None] * np.array([3.0, 20.0, 9.0])
        # Holo-Flimmern: feine wandernde Bildzeilen und leichtes Helligkeitszittern (erst nach dem Aufbau)
        if f >= N_INTRO - 1:
            scan = 1.0 - 0.05 * (0.5 + 0.5 * np.sin(2 * np.pi * (yy / 3.0 - f * 0.37)))
            fl = 1.0 + 0.035 * float(np.sin(f * 2.3) * np.sin(f * 0.71))
            disc_rgb = disc_rgb * (scan * fl)[..., None]
        # zusammensetzen (Scheibe ueber Ring)
        A = disc_a + ring_a * (1 - disc_a)
        rgb = (disc_rgb * disc_a[..., None] + ring_rgb * (ring_a * (1 - disc_a))[..., None]) / np.maximum(A, 1e-4)[..., None]
        rgba = np.dstack([np.clip(rgb, 0, 255), np.clip(A, 0, 1) * 255]).astype(np.uint8)
        # quadratischer Ausschnitt um den Ring
        # (18.11.) Ausschnitt so gross, dass der hereinfliegende (groessere) Ring nie am Rand abgeschnitten wird
        h = int(RO * RING_S0) + 8
        cv = np.zeros((2 * h, 2 * h, 4), np.uint8)
        y0, x0 = int(CY) - h, int(CX) - h
        ys0, xs0 = max(y0, 0), max(x0, 0)
        ys1, xs1 = min(int(CY) + h, rgba.shape[0]), min(int(CX) + h, rgba.shape[1])
        cv[ys0 - y0:ys1 - y0, xs0 - x0:xs1 - x0] = rgba[ys0:ys1, xs0:xs1]
        out.append(cv)
    return out


if __name__ == "__main__":
    SP = sys.argv[1] if len(sys.argv) > 1 else "/tmp"
    fr = frames_still()
    print(len(fr), fr[0].shape)
    big = fr
    bg = (18, 28, 52, 255)
    def onbg(rgba):
        im = Image.new("RGBA", (rgba.shape[1], rgba.shape[0]), bg)
        im.alpha_composite(Image.fromarray(rgba.astype(np.uint8), "RGBA"))
        return im.convert("RGB")
    sel = list(range(0, len(big), max(1, len(big) // 12)))[:12]
    w = big[0].shape[1]
    strip = Image.new("RGB", (w * 6, w * 2), bg[:3])
    for k, i in enumerate(sel):
        strip.paste(onbg(big[i]), ((k % 6) * w, (k // 6) * w))
    strip.save(os.path.join(SP, "nexhead_strip.png"))
    gif = [onbg(b).resize((224, 224), Image.LANCZOS) for b in big]
    gif[0].save(os.path.join(SP, "nexhead.gif"), save_all=True, append_images=gif[1:], duration=80, loop=0)
