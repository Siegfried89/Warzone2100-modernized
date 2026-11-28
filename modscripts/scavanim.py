"""scavanim.py - (19.11. "Alle anderen nochmal neu auflegen ... SEHR SEHR SEHR viel Sorgfalt auf die Animation") Scavenger-Wappen animiert.
Ablauf (80 ms je Bild):
  0..4   Wappen kracht von vorn herein (wird kleiner, Bewegungsunschaerfe, blendet auf)
  5      Aufprall: kurzer Lichtblitz auf dem Blech, Staubwolke und Funken unten, Bild wackelt (5..9)
  6..16  Scheinwerfer flackern an, die Leuchtkugel im Zahnrad glueht auf, das innere Zahnrad laeuft an
  16..   Metallglanz gleitet ueber das Wappen; Zahnrad dreht gleichmaessig (45 Grad = 1 Zahn je Schleife), Kugel pulsiert
Menue-Schleife ab Bild LOOP0 (nahtlos: Zahnrad 8-zaehlig, ein Zahn je Schleife). Das innere Zahnrad wird aus dem sichtbaren oberen Zahn
(8-fach symmetrisch) vollstaendig aufgebaut, der Grund dahinter (dunkle Vertiefung) ergaenzt; der Jeep bleibt davor."""
import os, math
import numpy as np
import cv2
from PIL import Image

HERE = os.path.dirname(os.path.abspath(__file__))
SRC = os.path.join(HERE, "logos", "master_scav_user.png")
N, LOOP0 = 40, 16
# (19.11. 15:17 "Beim grauen Schild der Scavengers fehlt unten die Spitze"): das Nutzerbild ist unten abgeschnitten -> scavtip.py
# ergaenzt die Spitze; das Bild wird dafuer groesser (quadratisch E x E), das Original liegt bei (OX, OY)
import scavtip
_TIP = os.path.join(HERE, "logos", "master_scav_user_tip.png")
if not os.path.exists(_TIP) or os.path.getmtime(_TIP) < os.path.getmtime(os.path.join(HERE, "scavtip.py")):
    _ext, (_ox, _oy), _inf = scavtip.extend(Image.open(SRC).convert("RGBA"))
    Image.fromarray(_ext).save(_TIP)
    open(_TIP + ".txt", "w").write("%d %d %d\n" % (_ox, _oy, _ext.shape[0]))
OX, OY, _E = (int(v) for v in open(_TIP + ".txt").read().split())
SRC = _TIP
W0 = float(_E)
# Lage im Original (1358 x 1358), verschoben um (OX, OY)
_s = lambda x, y: (x + OX, y + OY)
GEAR_C = _s(684.0, 593.0)
GEAR_R_IN, GEAR_R_ROOT, GEAR_R_TIP = 88.0, 114.0, 150.0
ROOF = [(0, 619 + OY), _s(796, 619), _s(801, 604), _s(876, 604), _s(881, 619), (W0, 619 + OY)]   # Oberkante Jeep vor dem Zahnrad
LIGHTS = [(_s(490, 860), 46, 1.0), (_s(875, 860), 46, 1.0), (_s(381, 828), 30, 0.6), (_s(985, 826), 30, 0.6)]
ORB = (_s(685, 592), 64)


def _ease(t):
    t = min(1.0, max(0.0, t))
    return t * t * (3 - 2 * t)


def frames(S=512, WORK=768):
    k = WORK / W0
    im = Image.open(SRC).convert("RGBA").resize((WORK, WORK), Image.LANCZOS)
    a = np.asarray(im).astype(np.float32)
    al = a[..., 3:4] / 255.0
    pm = np.dstack([a[..., :3] * al, a[..., 3:4]])          # vormultipliziert
    H = WORK
    yy, xx = np.mgrid[0:H, 0:H].astype(np.float32)
    cx, cy = GEAR_C[0] * k, GEAR_C[1] * k
    r = np.hypot(xx - cx, yy - cy)
    th = np.arctan2(-(yy - cy), xx - cx)                      # gegen den Uhrzeigersinn, y nach oben
    roof_y = np.interp(xx[0], [p[0] * k for p in ROOF], [p[1] * k for p in ROOF])
    above = yy < roof_y[None, :]
    rgb = a[..., :3]
    lum = rgb.mean(axis=2)
    # --- inneres Zahnrad: Zahnradpixel (hell, bronze) im Ring r_in..r_tip oberhalb des Jeeps
    band = (r > GEAR_R_IN * k) & (r < (GEAR_R_TIP + 4) * k)
    gearpx = band & above & (lum > 95)
    gearpx = cv2.morphologyEx(gearpx.astype(np.uint8), cv2.MORPH_OPEN, np.ones((3, 3), np.uint8)) > 0
    # Grund ergaenzen (Vertiefung hinter dem Zahnrad): Zahnradpixel + Rand ausmalen
    hole = cv2.dilate((gearpx | (band & above & (r > (GEAR_R_ROOT - 6) * k))).astype(np.uint8), np.ones((5, 5), np.uint8))
    hole = hole & (band | (r < (GEAR_R_TIP + 7) * k)).astype(np.uint8) & above.astype(np.uint8) & (r > (GEAR_R_IN + 1) * k).astype(np.uint8)
    bg_rgb = cv2.inpaint(np.clip(rgb, 0, 255).astype(np.uint8), hole, 7, cv2.INPAINT_TELEA).astype(np.float32)
    # Polar-Vorlage aus dem oberen Zahn (Sektor 67,5..112,5 Grad), 8-fach wiederholt
    NR, NT = int((GEAR_R_TIP + 6 - GEAR_R_IN) * k * 2), 1440
    rr = np.linspace(GEAR_R_IN * k, (GEAR_R_TIP + 6) * k, NR, dtype=np.float32)
    tt = np.radians(67.5) + (np.arange(NT, dtype=np.float32) / NT * 2 * np.pi - np.radians(67.5)) % np.radians(45.0)
    RR, TT = np.meshgrid(rr, tt, indexing="ij")
    mx_ = (cx + RR * np.cos(TT)).astype(np.float32); my_ = (cy - RR * np.sin(TT)).astype(np.float32)
    g_rgb = cv2.remap(rgb, mx_, my_, cv2.INTER_LINEAR)
    g_a = cv2.remap(gearpx.astype(np.float32), mx_, my_, cv2.INTER_LINEAR)
    # feste Beleuchtung: Helligkeit des Originals je Winkel / Helligkeit der Vorlage (oben 1, seitlich dunkler)
    ang = np.arange(NT) / NT * 360.0
    sel = gearpx & (r > GEAR_R_ROOT * k * 0.9)
    bins = ((np.degrees(th[sel]) % 360.0) / 360.0 * NT).astype(int) % NT
    ssum = np.bincount(bins, lum[sel], NT); scnt = np.bincount(bins, None, NT)
    ker = np.ones(33)
    ssum = np.convolve(np.r_[ssum[-16:], ssum, ssum[:16]], ker, mode="same")[16:-16]
    scnt = np.convolve(np.r_[scnt[-16:], scnt, scnt[:16]], ker, mode="same")[16:-16]
    shade = np.where(scnt > 20, ssum / np.maximum(scnt, 1), 1.0).astype(np.float32)
    ref = float(np.median(shade[(ang > 75) & (ang < 105)]))
    vis = (ang > -1) & (ang < 181) & (shade != 1)
    shade = np.where(vis, shade / ref, np.nan)
    shade = np.interp(np.arange(NT), np.arange(NT)[~np.isnan(shade)], shade[~np.isnan(shade)], period=NT).astype(np.float32)
    shade = np.convolve(np.r_[shade[-30:], shade, shade[:30]], np.ones(31) / 31, mode="same")[30:-30]
    shade = np.clip(shade, 0.55, 1.15)

    def gear_layer(phi):
        """Zahnrad um phi (Grad, im Uhrzeigersinn) gedreht -> (rgb, alpha) im Bild"""
        tq = (((th + np.radians(phi)) % (2 * np.pi)) / (2 * np.pi) * NT).astype(np.float32)
        rq = ((r - GEAR_R_IN * k) / ((GEAR_R_TIP + 6 - GEAR_R_IN) * k) * (NR - 1)).astype(np.float32)
        gr = cv2.remap(g_rgb, tq, rq, cv2.INTER_LINEAR, borderMode=cv2.BORDER_CONSTANT)
        ga = cv2.remap(g_a, tq, rq, cv2.INTER_LINEAR, borderMode=cv2.BORDER_CONSTANT)
        sh = shade[np.clip((((th) % (2 * np.pi)) / (2 * np.pi) * NT).astype(int), 0, NT - 1)]
        ga = ga * band * above
        return gr * sh[..., None], ga

    # Blech-Maske fuer den Glanz (grau, wenig Farbe) und Kantenmaske fuer den Aufprall-Blitz
    mxc, mnc = rgb.max(axis=2), rgb.min(axis=2)
    sat = (mxc - mnc) / np.maximum(mxc, 1)
    metal = np.clip(1.15 - sat * 1.6, 0.25, 1.0) * np.clip(mxc / 180.0, 0.35, 1.0)
    edge = cv2.GaussianBlur(np.abs(cv2.Laplacian(cv2.GaussianBlur(lum, (0, 0), 1.5), cv2.CV_32F)), (0, 0), 2.0)
    edge = np.clip(edge / np.percentile(edge[al[..., 0] > 0.5], 97), 0, 1)

    def glow_spot(c, rad, inten, col=(255, 236, 190), streak=True, halo=0.45, hr=1.6):
        x0, y0 = c[0] * k, c[1] * k
        d = np.hypot(xx - x0, yy - y0) / (rad * k)
        g = np.exp(-(d / 0.55) ** 2) * 1.0 + np.exp(-(d / hr) ** 2) * halo
        if streak:   # kurzer waagrechter Lichtstreif (Linse), klingt schnell ab
            g += np.exp(-((yy - y0) / (rad * k * 0.07)) ** 2) * np.exp(-(np.abs(xx - x0) / (rad * k * 1.3)) ** 1.5) * 0.35
        return g[..., None] * np.array(col, np.float32) * inten

    rng = np.random.default_rng(42)
    # Funken: Startpunkte an den unteren Schraegen des Schilds
    sparks = []
    for i in range(22):
        side = -1 if i % 2 == 0 else 1
        x0 = 679 + OX + side * rng.uniform(140, 470); y0 = 1290 + OY - abs(x0 - 679 - OX) * 0.55 + rng.uniform(-20, 20)
        v = rng.uniform(16, 34); an = math.radians(rng.uniform(15, 75)); vx = side * v * math.cos(an); vy = -v * math.sin(an)
        sparks.append((x0, y0, vx, vy, rng.uniform(0.6, 1.0)))
    dust = []
    for i in range(16):
        x0 = 679 + OX + rng.uniform(-560, 560); y0 = 1270 + OY - abs(x0 - 679 - OX) * 0.45 + rng.uniform(-10, 30)
        dust.append((x0, y0, rng.uniform(40, 90), rng.uniform(-6, 6), rng.uniform(-9, -3)))

    out = []
    for f in range(N):
        # Zahnrad: laeuft ab Bild 6 an, ab LOOP0 gleichmaessig 45 Grad je Schleife
        w = 45.0 / (N - LOOP0)
        if f <= 6:
            phi = 0.0
        elif f < LOOP0:
            u = (f - 6) / float(LOOP0 - 6)
            phi = w * (LOOP0 - 6) * 0.5 * u * u
        else:
            phi = w * (LOOP0 - 6) * 0.5 + w * (f - LOOP0)
        gr, ga = gear_layer(phi)
        base = bg_rgb * (1 - ga[..., None]) + gr * ga[..., None]
        # Leuchtkugel und Scheinwerfer
        orb_i = 0.0 if f < 6 else (_ease((f - 6) / 6.0) * (0.8 + 0.2 * math.cos(2 * math.pi * (f - LOOP0) / (N - LOOP0))))
        flick = [0, 0, 0, 0, 0, 0, 0, 0.9, 0.15, 1.0, 0.4, 1.0, 1.0][f] if f < 13 else 1.0
        add = glow_spot(ORB[0], ORB[1] * 0.8, 0.45 * orb_i, (255, 170, 70), streak=False, halo=0.12, hr=1.1)
        for c, rad, s_ in LIGHTS:
            add += glow_spot(c, rad, 0.75 * s_ * flick)
        # Metallglanz (Bild 16..32 einmal je Schleife)
        if LOOP0 <= f < LOOP0 + 18:
            t = (f - LOOP0) / 17.0
            pos = (-0.55 + 2.1 * t) * H
            d = (xx + yy * 0.55 - pos) / (0.085 * H)
            bandg = np.exp(-d * d) + 0.35 * np.exp(-((d + 1.6) ** 2) * 2.5)
            add += (bandg * metal * 120.0)[..., None] * np.array([1.0, 0.98, 0.92])
        # Aufprall-Blitz auf den Kanten
        if 5 <= f <= 7:
            add += (edge * (1.0 - (f - 5) / 3.0) * 140.0)[..., None]
        col = np.clip(base + add, 0, 255)
        frame = np.dstack([col * al, a[..., 3:4]])
        # Staub und Funken hinter/vor dem Wappen (eigene Ebene, vormultipliziert)
        fx = np.zeros((H, H, 4), np.float32)
        if f >= 5:
            tf = f - 5
            for (x0, y0, rad, vx, vy) in dust:
                if tf > 11: break
                px, py = (x0 + vx * tf * 6) * k, (y0 + vy * tf * 4) * k
                rr_ = (rad + tf * 22) * k
                op = 0.55 * math.exp(-tf / 4.0) * min(1.0, (tf + 1) / 2.0)
                g = np.exp(-((xx - px) ** 2 + (yy - py) ** 2) / (rr_ * rr_)) * op
                fx[..., :3] += g[..., None] * np.array((150, 128, 100), np.float32)
                fx[..., 3] += g * 255
            for (x0, y0, vx, vy, s_) in sparks:
                if tf > 8: break
                for sub in range(4):                                       # Leuchtspur (4 Teilschritte)
                    ts = tf + sub * 0.25
                    px = (x0 + vx * ts * 3.2) * k; py = (y0 + vy * ts * 3.2 + 9.0 * ts * ts) * k
                    if not (0 <= px < H and 0 <= py < H): continue
                    op = s_ * math.exp(-ts / 3.5) * (0.4 + 0.6 * sub / 3.0)
                    g = np.exp(-((xx - px) ** 2 + (yy - py) ** 2) / (2.2 * k * 6) ** 2) * op
                    fx[..., :3] += g[..., None] * np.array((255, 220, 140), np.float32)
                    fx[..., 3] += g * 255
        fx[..., 3] = np.clip(fx[..., 3], 0, 255)
        fx[..., :3] = np.minimum(fx[..., :3], fx[..., 3:4])
        frame = frame + fx * (1 - frame[..., 3:4] / 255.0)
        # Hereinkrachen (Bild 0..4), Aufprall-Stauchen und Wackeln
        if f < 5:   # fliegt aus der Tiefe heran (klein -> etwas zu gross), dreht sich gerade, Bewegungsunschaerfe
            acc = np.zeros_like(frame)
            for sub in (0.0, 0.17, 0.33, 0.5, 0.67, 0.83):
                u = (f + sub) / 5.0
                sc = 0.28 + 0.80 * u ** 2.2
                rot = -14.0 * (1 - u) ** 2
                M = cv2.getRotationMatrix2D((H / 2, H / 2), rot, sc * 0.92)
                acc += cv2.warpAffine(frame, M, (H, H), flags=cv2.INTER_LINEAR) * min(1.0, 0.2 + 1.2 * u)
            frame = acc / 6.0
        else:
            sq = 1.0 - 0.035 * math.exp(-(f - 5) / 1.2) * math.cos((f - 5) * 2.2)
            dx = 7.0 * math.exp(-(f - 5) / 1.6) * math.sin((f - 5) * 2.9) * k * 2
            dy = 5.0 * math.exp(-(f - 5) / 1.6) * math.cos((f - 5) * 3.7) * k * 2
            M = cv2.getRotationMatrix2D((H / 2, H * 0.62), 0, 0.92 * sq)
            M[0, 2] += dx; M[1, 2] += dy
            frame = cv2.warpAffine(frame, M, (H, H), flags=cv2.INTER_LINEAR)
        frame = cv2.resize(frame, (S, S), interpolation=cv2.INTER_AREA)
        alf = np.clip(frame[..., 3], 0, 255)
        colf = frame[..., :3] / np.maximum(alf[..., None] / 255.0, 1e-3)
        out.append(np.dstack([np.clip(colf, 0, 255), alf]).astype(np.uint8))
    return out


if __name__ == "__main__":
    import sys
    SP = sys.argv[1]
    fr = frames()
    bg = (24, 32, 52)
    tiles = []
    for i in range(0, N, 2):
        im = Image.new("RGBA", (fr[i].shape[1], fr[i].shape[0]), bg + (255,))
        im.alpha_composite(Image.fromarray(fr[i], "RGBA"))
        tiles.append(im.convert("RGB").resize((200, 200), Image.LANCZOS))
    sheet = Image.new("RGB", (200 * 10, 200 * 2), bg)
    for j, t in enumerate(tiles):
        sheet.paste(t, ((j % 10) * 200, (j // 10) * 200))
    sheet.save(os.path.join(SP, "scav_sheet.png"))
    gif = []
    for f_ in fr:
        im = Image.new("RGBA", (f_.shape[1], f_.shape[0]), bg + (255,)); im.alpha_composite(Image.fromarray(f_, "RGBA"))
        gif.append(im.convert("RGB").resize((256, 256), Image.LANCZOS))
    gif[0].save(os.path.join(SP, "scav.gif"), save_all=True, append_images=gif[1:] * 2, duration=80, loop=0)
    big = Image.new("RGBA", (512, 512), bg + (255,)); big.alpha_composite(Image.fromarray(fr[20], "RGBA")); big.convert("RGB").save(os.path.join(SP, "scav_f20.png"))
