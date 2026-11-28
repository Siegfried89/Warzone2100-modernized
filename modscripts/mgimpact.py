"""MG-Einschlag: Projektil unsichtbar (kein flightGfx), Einschlag = kleiner Staubschwall (hellbraune Pixel) + ein paar gelbe Funken.
Gleicher Effekt fuer Treffer und Fehlschuss, fuer jedes Ziel. Gilt fuer alle echten Maschinengewehre (auch Turm, VTOL, Zyborg, Rotary).
Textur page-440-mgimpact.png (256 x 256, Bilder je 40 x 40 nebeneinander: Reihe 1 Staub, Reihe 2 Funken, je 6 Bilder),
Effekt effects/fxmgimp.pie (PIE 2, Alpha-Mischung, zur Kamera gedreht).
mgimpact.py OUT"""
import sys, os, json, math, random
import numpy as np
from PIL import Image

OUT = sys.argv[1]
N, FW, RATE = 6, 40, 60
PAGE = "page-440-mgimpact.png"


def paint():
    rnd = random.Random(2024)
    img = np.zeros((256, 256, 4), np.uint8)

    def px(fx, fy, x, y, col, a, size=2):
        for dx in range(size):
            for dy in range(size):
                xx, yy = int(round(x)) + dx, int(round(y)) + dy
                if 2 <= xx < FW - 2 and 2 <= yy < FW - 2:
                    X, Y = fx * FW + xx, fy * FW + yy
                    old = img[Y, X]
                    if a >= old[3]: img[Y, X] = (col[0], col[1], col[2], a)

    # Staub: Pixelwolke, waechst, steigt auf, wird durchsichtig
    DUST = [(214, 184, 136), (196, 160, 110), (176, 140, 94), (226, 200, 156)]
    seeds = [(rnd.uniform(0, 2 * math.pi), rnd.uniform(0.2, 1.0), rnd.choice(DUST), rnd.random()) for _ in range(46)]
    for f in range(N):
        t = f / (N - 1)
        R = 5 + 13 * (1 - (1 - t) ** 2)
        alpha = int(235 * (1 - t ** 1.6))
        if alpha < 8: continue
        for (ang, rr, col, jit) in seeds:
            # etwas Haufen am Boden, hoeher mit der Zeit
            x = 20 + math.cos(ang) * rr * R * 1.15
            y = 31 - abs(math.sin(ang)) * rr * R * 0.95 - t * 5.0 - jit * 2.0
            px(f, 0, x, y, col, alpha, 2 if (jit > 0.35 or f < 2) else 1)
    # Funken: wenige gelbe Punkte mit kurzem orangem Schweif, fliegen nach oben/aussen und fallen
    sp = []
    for k in range(6):
        ang = math.radians(rnd.uniform(25, 155)) * (1 if rnd.random() < 0.5 else 1)
        sp.append((ang, rnd.uniform(2.0, 3.8), rnd.uniform(0.0, 0.5)))
    for f in range(N - 1):
        t = f / (N - 2)
        alpha = int(255 * (1 - max(0.0, t - 0.55) / 0.45))
        for (ang, v, g) in sp:
            r = v * (f + 0.6)
            x = 20 + math.cos(ang) * r * 1.3
            y = 30 - math.sin(ang) * r + g * f * f * 0.9
            col = (255, int(236 - 70 * t), int(96 - 50 * t))
            px(f, 1, x, y, col, alpha, 2 if f < 3 else 1)
            # Schweif (ein Pixel zurueck in Flugrichtung, orange)
            xt = 20 + math.cos(ang) * (r - v * 0.8) * 1.3
            yt = 30 - math.sin(ang) * (r - v * 0.8) + g * (f - 0.5) ** 2 * 0.9
            if f > 0: px(f, 1, xt, yt, (255, 150, 40), int(alpha * 0.8), 1)
    # (17.11., Wunsch 12.11. "MG-Einschlag nach Zielart"): Reihe 2 Fels/Beton (graue Splitter + grauer Staub), Reihe 3 Wasser
    # (weisse/hellblaue Spritzer steigen und fallen), Reihe 4 Metall (viele helle Funken, kein Staub)
    ROCK = [(150, 148, 142), (120, 118, 112), (176, 172, 164), (96, 94, 90)]
    rseeds = [(rnd.uniform(0, 2 * math.pi), rnd.uniform(0.2, 1.0), rnd.choice(ROCK), rnd.random()) for _ in range(34)]
    chips = [(math.radians(rnd.uniform(20, 160)), rnd.uniform(2.2, 4.4), rnd.uniform(0.2, 0.7)) for _ in range(9)]
    for f in range(N):
        t = f / (N - 1)
        R = 4 + 10 * (1 - (1 - t) ** 2)
        alpha = int(225 * (1 - t ** 1.5))
        if alpha < 8: continue
        for (ang, rr, col, jit) in rseeds:
            x = 20 + math.cos(ang) * rr * R * 1.1
            y = 31 - abs(math.sin(ang)) * rr * R * 0.9 - t * 4.0 - jit * 2.0
            px(f, 2, x, y, col, alpha, 2 if jit > 0.4 else 1)
        for (ang, v, g) in chips:
            r = v * (f + 0.6)
            px(f, 2, 20 + math.cos(ang) * r * 1.2, 30 - math.sin(ang) * r + g * f * f, (70, 68, 64), min(255, alpha + 30), 2 if f < 3 else 1)
    drops = [(math.radians(rnd.uniform(55, 125)), rnd.uniform(2.5, 5.0), rnd.uniform(0.6, 1.1)) for _ in range(22)]
    for f in range(N):
        t = f / (N - 1)
        alpha = int(240 * (1 - t ** 2.0))
        for (ang, v, g) in drops:
            r = v * (f + 0.8)
            x = 20 + math.cos(ang) * r * 0.9
            y = 32 - math.sin(ang) * r + g * f * f * 1.1
            col = (235, 245, 255) if v > 3.6 else (170, 205, 235)
            px(f, 3, x, y, col, alpha, 2 if f < 2 else 1)
        # Ring auf dem Wasser
        rr = 3 + 3 * f
        for k in range(24):
            a = 2 * math.pi * k / 24
            px(f, 3, 20 + math.cos(a) * rr, 33 + math.sin(a) * rr * 0.3, (210, 230, 250), int(alpha * 0.7), 1)
    msp = [(math.radians(rnd.uniform(10, 170)), rnd.uniform(2.4, 5.2), rnd.uniform(0.0, 0.6)) for _ in range(16)]
    for f in range(N - 1):
        t = f / (N - 2)
        alpha = int(255 * (1 - max(0.0, t - 0.45) / 0.55))
        for (ang, v, g) in msp:
            r = v * (f + 0.5)
            x = 20 + math.cos(ang) * r * 1.3
            y = 28 - math.sin(ang) * r + g * f * f * 0.8
            px(f, 4, x, y, (255, 255, int(220 - 120 * t)), alpha, 2 if f < 2 else 1)
            xt = 20 + math.cos(ang) * (r - v * 0.9) * 1.3
            yt = 28 - math.sin(ang) * (r - v * 0.9) + g * (f - 0.5) ** 2 * 0.8
            if f > 0: px(f, 4, xt, yt, (255, 190, 80), int(alpha * 0.85), 1)
        if f < 2:
            for dx in range(-2, 3):
                for dy in range(-2, 3):
                    if dx * dx + dy * dy <= 4: px(f, 4, 20 + dx, 28 + dy, (255, 255, 230), 255, 1)
    return Image.fromarray(img, "RGBA")


def tex_frames(img):
    """je Reihe 6 Bilder: x = 0..239, Reihe 0 y = 0..39 (Staub), Reihe 1 y = 40..79 (Funken)"""
    return img


def build_pie(rows=((0, 12.0, 12.0, 0.0), (1, 15.0, 13.0, 1.0))):
    def quad(hs, yo, z, row):
        x0, y0, x1, y1 = 0, row * FW, FW, row * FW + FW
        pts = [(hs, hs + yo, z), (-hs, hs + yo, z), (-hs, -hs + yo, z), (hs, -hs + yo, z)]
        uv = [(x1, y0), (x0, y0), (x0, y1), (x1, y1)]
        return pts, uv
    pts = []; quads = []
    for (row, hs, yo, z) in rows:
        q_pts, q_uv = quad(hs, yo, z, row)
        quads.append((len(pts), q_uv)); pts += q_pts
    polys = []
    for base, uv in quads:
        for (a, b, c, ia, ib, ic) in ((0, 1, 2, 0, 1, 2), (0, 2, 3, 0, 2, 3), (3, 2, 1, 3, 2, 1), (3, 1, 0, 3, 1, 0)):
            u = [uv[ia], uv[ib], uv[ic]]
            polys.append("\t4200 3 %d %d %d %d %d %d %d %s" % (a + base, b + base, c + base, N, RATE, FW, FW, " ".join("%d %d" % p for p in u)))
    t = ["PIE 2", "TYPE 221", "TEXTURE 0 %s 256 256" % PAGE, "LEVELS 1", "LEVEL 1", "POINTS %d" % len(pts)]
    t += ["\t%g %g %g" % p for p in pts]
    t += ["POLYGONS %d" % len(polys)] + polys + ["CONNECTORS 1", "\t0 0 0", ""]
    return "\n".join(t)


def main():
    os.makedirs(os.path.join(OUT, "effects"), exist_ok=True); os.makedirs(os.path.join(OUT, "texpages"), exist_ok=True)
    paint().save(os.path.join(OUT, "texpages", PAGE))
    open(os.path.join(OUT, "effects", "fxmgimp.pie"), "w", encoding="latin-1", newline="").write(build_pie())
    # (17.11.) Varianten je Ziel: Fels/Beton, Wasser, Metall (Engine projectile.cpp waehlt nach dem getroffenen Ziel)
    for nm, rows in (("fxmgimp_rock.pie", ((2, 12.0, 12.0, 0.0), (1, 12.0, 12.0, 1.0))), ("fxmgimp_water.pie", ((3, 14.0, 12.0, 0.0),)),
                     ("fxmgimp_metal.pie", ((4, 15.0, 13.0, 0.0),))):
        open(os.path.join(OUT, "effects", nm), "w", encoding="latin-1", newline="").write(build_pie(rows))
    wp = os.path.join(OUT, "stats", "weapons.json"); W = json.load(open(wp, encoding="utf-8"))
    skip = {"ZNULLWEAPON", "bbaawep", "Superweapon"}
    n = 0
    for k, v in W.items():
        if not isinstance(v, dict) or v.get("weaponSubClass") != "MACHINE GUN" or k in skip: continue
        if k.startswith("MFA_") and not k.startswith("MFA_GattlingGun"): continue
        v.pop("flightGfx", None)
        v["hitGfx"] = "fxmgimp.pie"; v["missGfx"] = "fxmgimp.pie"; v["waterGfx"] = "fxmgimp_water.pie"; v["facePlayer"] = 1
        n += 1
    json.dump(W, open(wp, "w", encoding="utf-8"), indent="\t", sort_keys=True)
    print("MG-Einschlag: %d Waffen ohne Flug-Grafik, Effekt fxmgimp.pie" % n)


main()
