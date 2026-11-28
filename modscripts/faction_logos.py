#!/usr/bin/env python3
"""faction_logos.py  --  Fraktionssymbole aus den ZWISCHENSEQUENZEN von Warzone 2100 (nicht aus den kleinen UI-Icons).

Quelle: die verlustfreien Original-Videos aus https://github.com/Warzone2100/wz-sequences  (stage_a/video/eng/*.mkv,
320x240, Escape-130 verlustfrei umkodiert).  Dort stehen die Logos gross auf schwarzem Grund:

   New Paradigm   cam1/sub13np1.mkv   Sonnenaufgang im Oval            (steht ruhig -> viele Bilder mitteln = weniger Rauschen)
   Kollektiv      cam2/cam2acol.mkv   Faeuste im Ring (dreht sich)     (ein einzelnes, aufrecht stehendes Bild, Nr. 25)
   Nexus          cam1/sub1_4bn.mkv   Metallscheibe mit N-E-U-S        (steht ruhig -> mitteln)
   Scavengers     (kein Logo in den Videos) -> eigenes Zeichen, im Stil der Scav-Teile (scav_logo())

Ablauf: Bild(er) holen -> Hintergrund-Freisteller (Leuchtkraft-Schluessel + kleine Loecher fuellen) -> beschneiden ->
        Master (RGBA) in /home/claude/w/logos/ -> Ausgaben fuer das Spiel (Menue-Knopf 44x44, Lobby-Symbol 22x19).

Aufruf:   python3 -I faction_logos.py  [ENGINE_DATA_DIR]       (Standard: ~/warzone2100-modernized/data/base/images/frontend)
"""
import os, subprocess, sys
import numpy as np
from PIL import Image, ImageDraw, ImageFilter
from scipy import ndimage as ndi

V = "/home/claude/warzone2100/wz-sequences/stage_a/video/eng"
HERE = os.path.dirname(os.path.abspath(__file__))
MASTER = os.path.join(HERE, "logos")
OUT = sys.argv[1] if len(sys.argv) > 1 else "/home/claude/warzone2100-modernized/data/base/images/frontend"
os.makedirs(MASTER, exist_ok=True)

W, H = 320, 240
MENU = 44   # Kantenlaenge der Hauptmenue-Symbole in Pixel


def grab(path, first, count, step=1):
    """liefert count Bilder ab Bild-Nr. first (jedes step-te) als float32 [n,H,W,3]"""
    sel = "select='gte(n,%d)*lt(n,%d)*not(mod(n-%d,%d))'" % (first, first + count * step, first, step)
    raw = subprocess.run(["ffmpeg", "-v", "error", "-i", path, "-vf", sel, "-vsync", "0", "-f", "rawvideo", "-pix_fmt", "rgb24", "-"],
                         capture_output=True).stdout
    n = len(raw) // (W * H * 3)
    assert n > 0, "keine Bilder aus " + path
    return np.frombuffer(raw[:n * W * H * 3], np.uint8).reshape(n, H, W, 3).astype(np.float32)


def matte(rgb, lo=7.0, hi=64.0, fill_area=2500, unpremult=True):
    """Freisteller fuer ein Logo auf schwarzem Grund -> RGBA (uint8).
    alpha = weicher Leuchtkraft-Schluessel; eingeschlossene dunkle Stellen (kleine Loecher) werden deckend gefuellt."""
    mx = rgb.max(axis=2)
    soft = np.clip((mx - lo) / (hi - lo), 0, 1)
    core = soft > 0.5
    core = ndi.binary_closing(core, iterations=2)
    filled = ndi.binary_fill_holes(core)
    holes = filled & ~core
    lab, n = ndi.label(holes)
    if n:
        areas = ndi.sum(holes, lab, range(1, n + 1))
        for i, a in enumerate(areas, 1):
            if a <= fill_area:
                core |= lab == i
    solid = ndi.gaussian_filter(core.astype(np.float32), 0.8)
    alpha = np.maximum(soft, solid * core)          # Rand bleibt weich, Inneres deckend
    # Farbe "entmultiplizieren": am Rand wuerde sonst dunkler Saum entstehen
    if unpremult:
        col = np.where(soft[..., None] < 0.999, np.clip(rgb / np.maximum(soft[..., None], 0.05), 0, 255), rgb)
    else:
        col = rgb
    return np.dstack([col, alpha * 255]).clip(0, 255).astype(np.uint8)


def crop_pad(rgba, pad=4):
    a = rgba[..., 3] > 6
    ys, xs = np.nonzero(a)
    y0, y1, x0, x1 = ys.min(), ys.max() + 1, xs.min(), xs.max() + 1
    return rgba[max(y0 - pad, 0):y1 + pad, max(x0 - pad, 0):x1 + pad]


def upscale(rgba, f=3):
    """gleichmaessig hochrechnen (Lanczos, mit vormultiplizierter Farbe damit keine Raender ausfransen)"""
    im = Image.fromarray(rgba, "RGBA")
    arr = np.asarray(im).astype(np.float32)
    pm = arr.copy(); pm[..., :3] *= arr[..., 3:4] / 255.0
    chans = [Image.fromarray(pm[..., i]).resize((im.width * f, im.height * f), Image.LANCZOS) for i in range(4)]
    out = np.dstack([np.asarray(c) for c in chans]).astype(np.float32)
    a = np.clip(out[..., 3], 0, 255)
    rgb = out[..., :3] / np.maximum(a[..., None] / 255.0, 1e-3)
    big = np.dstack([np.clip(rgb, 0, 255), a]).astype(np.uint8)
    big = Image.fromarray(big, "RGBA")
    # leichte Scharfzeichnung (nur Farbe), Alphakanal bleibt
    r, g, b, al = big.split()
    rgbim = Image.merge("RGB", (r, g, b)).filter(ImageFilter.UnsharpMask(radius=2.2, percent=70, threshold=2))
    return Image.merge("RGBA", (*rgbim.split(), al))


def logo_np():
    f = grab(V + "/cam1/sub13np1.mkv", 175, 12)           # ab ca. 7 s, ruhig
    return matte(f.mean(axis=0))


def logo_col():
    f = grab(V + "/cam2/cam2acol.mkv", 25, 1)             # Bild 25: Kreuz aufrecht, rotes Auge leuchtet
    return matte(f[0], lo=6, hi=26, fill_area=350, unpremult=False)


def logo_nex():
    f = grab(V + "/cam1/sub1_4bn.mkv", 190, 12)           # ab ca. 7.6 s, ruhig
    return matte(f.mean(axis=0), lo=10, hi=70, fill_area=6000)


def logo_project():
    """Project (Wunsch 16.11.): das Hauptsymbol der Briefings (gruenes Atom mit Bahnen, brfcom4s.mkv), ohne Alpha/Beta/Gamma-Zeichen.
    Bild 12: die Bahnen bilden das 'Auge'. Je zwei Nachbarbilder gemittelt (weniger Rauschen)."""
    f = grab(V + "/brfcom4s.mkv", 12, 2)
    return matte(f.mean(axis=0), lo=10, hi=90, fill_area=0)


def scav_logo():
    """Scavengers: kein Logo in den Videos -> eigenes Zeichen: rostige Scheibe, darauf Totenkopf ueber gekreuzten Schraubenschluesseln,
    genietet - im Look der Scav-Teile (Rost, Schweissnaht, Gelb als Warnfarbe)."""
    S = 480
    im = Image.new("RGBA", (S, S), (0, 0, 0, 0)); d = ImageDraw.Draw(im)
    c = S // 2
    # Scheibe: Aussenring (dunkles Eisen), Rost-Flaeche, Nietenkranz
    d.ellipse((6, 6, S - 6, S - 6), fill=(46, 38, 30, 255))
    d.ellipse((22, 22, S - 22, S - 22), fill=(122, 78, 42, 255))
    rng = np.random.RandomState(7)
    px = np.asarray(im).astype(np.float32)
    yy, xx = np.mgrid[0:S, 0:S]
    rr = np.hypot(xx - c, yy - c)
    noise = ndi.gaussian_filter(rng.randn(S, S), 3) * 40 + ndi.gaussian_filter(rng.randn(S, S), 10) * 90
    inside = (rr < c - 22)
    px[..., 0] = np.where(inside, np.clip(px[..., 0] + noise, 40, 220), px[..., 0])
    px[..., 1] = np.where(inside, np.clip(px[..., 1] + noise * 0.7, 25, 170), px[..., 1])
    px[..., 2] = np.where(inside, np.clip(px[..., 2] + noise * 0.4, 15, 120), px[..., 2])
    im = Image.fromarray(px.astype(np.uint8), "RGBA"); d = ImageDraw.Draw(im)
    for k in range(16):                                   # Nieten
        a = k * np.pi / 8
        x, y = c + (c - 40) * np.cos(a), c + (c - 40) * np.sin(a)
        d.ellipse((x - 9, y - 9, x + 9, y + 9), fill=(190, 160, 110, 255), outline=(40, 30, 22, 255), width=2)
    # gekreuzte Schluessel (Eisenfarbe)
    def wrench(ang):
        L = 330
        w = Image.new("RGBA", (S, S), (0, 0, 0, 0)); wd = ImageDraw.Draw(w)
        wd.rounded_rectangle((c - L // 2, c - 15, c + L // 2, c + 15), 12, fill=(74, 76, 80, 255), outline=(24, 24, 26, 255), width=4)
        for sx in (-1, 1):
            wd.ellipse((c + sx * L // 2 - 38, c - 38, c + sx * L // 2 + 38, c + 38), fill=(74, 76, 80, 255), outline=(24, 24, 26, 255), width=4)
            wd.ellipse((c + sx * L // 2 - 18, c - 18, c + sx * L // 2 + 18, c + 18), fill=(122, 78, 42, 255))
        return w.rotate(ang, resample=Image.BICUBIC)
    for ang in (45, -45):
        im.alpha_composite(wrench(ang))
    d = ImageDraw.Draw(im)
    # Totenkopf (gelb-bleich, Warnfarbe)
    bone, edge = (232, 214, 150, 255), (40, 30, 20, 255)
    d.ellipse((c - 92, c - 128, c + 92, c + 56), fill=bone, outline=edge, width=5)
    d.rounded_rectangle((c - 56, c + 20, c + 56, c + 92), 18, fill=bone, outline=edge, width=5)
    for sx in (-1, 1):
        d.ellipse((c + sx * 44 - 30, c - 56, c + sx * 44 + 30, c + 8), fill=(20, 14, 10, 255))
    d.polygon([(c, c + 4), (c - 14, c + 38), (c + 14, c + 38)], fill=(20, 14, 10, 255))
    for k in range(-3, 4):
        d.line((c + k * 14, c + 52, c + k * 14, c + 90), fill=edge, width=4)
    d.arc((c - 56, c + 62, c + 56, c + 98), 0, 180, fill=edge, width=4)
    im = im.filter(ImageFilter.GaussianBlur(0.6))
    arr = np.asarray(im).copy()
    arr[..., 3] = np.where(rr < c - 4, arr[..., 3], 0)
    return arr


def fit(img, w, h, margin=0):
    """Bild unter Beibehaltung des Seitenverhaeltnisses in eine transparente w x h Flaeche einpassen"""
    img = img.copy()
    img.thumbnail((w - 2 * margin, h - 2 * margin), Image.LANCZOS)
    cv = Image.new("RGBA", (w, h), (0, 0, 0, 0))
    cv.alpha_composite(img, ((w - img.width) // 2, (h - img.height) // 2))
    return cv


def premul_resize(img, size):
    """verkleinern in vormultiplizierter Farbe (kein dunkler Rand)"""
    a = np.asarray(img).astype(np.float32)
    pm = a.copy(); pm[..., :3] *= a[..., 3:4] / 255.0
    ch = [Image.fromarray(pm[..., i]).resize(size, Image.LANCZOS) for i in range(4)]
    o = np.dstack([np.asarray(c) for c in ch]).astype(np.float32)
    al = np.clip(o[..., 3], 0, 255)
    rgb = o[..., :3] / np.maximum(al[..., None] / 255.0, 1e-3)
    return Image.fromarray(np.dstack([np.clip(rgb, 0, 255), al]).astype(np.uint8), "RGBA")


def glow(img, radius=5, strength=0.9, tint=(255, 235, 160)):
    """_hi-Fassung: weicher heller Schein hinter dem Logo (Hover / ausgewaehlt)"""
    a = np.asarray(img.split()[3]).astype(np.float32) / 255.0
    g = ndi.gaussian_filter(a, radius) * strength
    layer = np.zeros((img.height, img.width, 4), np.float32)
    layer[..., 0], layer[..., 1], layer[..., 2] = tint
    layer[..., 3] = np.clip(g * 255, 0, 255)
    base = Image.fromarray(layer.astype(np.uint8), "RGBA")
    base.alpha_composite(img)
    return base


def main():
    masters = {}
    for key, fn in (("np", logo_np), ("col", logo_col), ("nex", logo_nex)):
        hd = os.path.join(MASTER, "master_%s_hd.png" % key)
        if os.path.exists(hd):   # (17.11.) aus den scharfen Original-Standbildern (factanim.py schreibt sie)
            big = Image.fromarray(crop_pad(np.asarray(Image.open(hd).convert("RGBA"))), "RGBA")
            big.save(os.path.join(MASTER, "master_%s.png" % key))
            masters[key] = big
            print(key, "Master (scharf)", big.size)
            continue
        arr = crop_pad(fn())
        big = upscale(arr, 3)
        big.save(os.path.join(MASTER, "master_%s.png" % key))
        masters[key] = big
        print(key, "Master", big.size)
    user = os.path.join(MASTER, "master_scav_user.png")
    if os.path.exists(user):
        sc = Image.open(user).convert("RGBA")          # Wunsch 16.11.: das vom Spieler gelieferte Scavengers-Wappen
    else:
        sc = Image.fromarray(scav_logo(), "RGBA")
        sc.save(os.path.join(MASTER, "master_scav.png"))
    masters["scav"] = sc
    hdp = os.path.join(MASTER, "master_project_hd.png")
    if os.path.exists(hdp):   # (18.11.) neu gezeichnetes Atom (factanim.py)
        masters["project"] = Image.fromarray(crop_pad(np.asarray(Image.open(hdp).convert("RGBA"))), "RGBA")
    else:
        pr = crop_pad(logo_project())
        masters["project"] = upscale(pr, 3)
    masters["project"].save(os.path.join(MASTER, "master_project.png"))
    # Ausgaben: Dateiname-Teil wie im Spiel (Normal = Scavengers, NEXUS, Collective, NewParadigm, Project)
    names = {"scav": "Normal", "nex": "NEXUS", "col": "Collective", "np": "NewParadigm", "project": "Project"}
    for key, nm in names.items():
        m = masters[key]
        # Menue-Knopf MENU x MENU (mit 4 px Rand fuer den Schein) - Hauptmenue, unter dem Spiel-Logo
        big = fit(m, 512, 512, int(512 * 4 / MENU))
        menu = premul_resize(big, (MENU, MENU))
        menu.save(os.path.join(OUT, "image_faction_menu_%s.png" % nm))
        glow(menu, 1.6, 1.0).save(os.path.join(OUT, "image_faction_menu_%s_hi.png" % nm))
        # Lobby-Symbol 22x19
        small = premul_resize(fit(m, 512, 512, 0), (19, 19))
        s22 = Image.new("RGBA", (22, 19), (0, 0, 0, 0)); s22.alpha_composite(small, (1, 0))
        s22.save(os.path.join(OUT, "image_faction_%s.png" % nm))
        glow(s22, 1.2, 0.9).save(os.path.join(OUT, "image_faction_%s_hi.png" % nm))
        print(nm, "geschrieben")


if __name__ == "__main__":
    main()
