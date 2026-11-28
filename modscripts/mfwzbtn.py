"""mfwzbtn.py OUT - Wunsch 17.11. 14:14: "ALLE neuen Befehlsbuttons in unserem Mod sollen im WZ Stil sein ... so schoen wie die originale WZ."
Die zwoelf Tasten unter dem Combot-Auswahlfeld (modpanel.cpp: MELEE/ALL/RANGED, STAY/TETHER/PURSUE, GUARD/ATTACK/MOVE,
PATROL/RETFIRE/STOP) bekommen statt der Metal-Fatigue-Schrifttasten Knoepfe im Stil der WZ-Befehlsknoepfe (image_ord_*):
lavendelfarbener Rand, dunkelblaue Flaeche, helles Sinnbild. Wo WZ ein passendes Sinnbild hat, wird genau dieses genommen
(Feuer frei, Erwidern, Feuer halten, Position halten/bewachen/verfolgen, Patrouille); die anderen sind im selben Stil gezeichnet.
Ueberschreibt nur die zwoelf Tasten-Bilder in images/mfui/ (gleiche Namen und Groesse 51x28 -> keine Engine-Aenderung).
Die Combot-Zustandsanzeige darueber bleibt im MF-Stil (Anzeige, keine Befehlstasten).   Laeuft NACH mfui.py."""
import sys, os
import numpy as np
from PIL import Image, ImageDraw, ImageFilter

OUT = sys.argv[1]
SRC = "/tmp/claude-0/cmp/base/images/intfac"
D = os.path.join(OUT, "images", "mfui")
BW, BH = 51, 28
SS = 4
W_ = (236, 240, 255, 255)


def frame(pressed):
    """WZ-Befehlsknopf: Rand und Flaeche aus image_ord_*: Farben wie das Original (Rand hell-lavendel, Flaeche dunkelblau)"""
    s = SS
    im = Image.new("RGBA", (BW * s, BH * s), (0, 0, 0, 0))
    d = ImageDraw.Draw(im)
    rad = 5 * s
    d.rounded_rectangle([0, 0, BW * s - 1, BH * s - 1], rad, fill=(150, 156, 206, 255) if not pressed else (190, 196, 240, 255))
    d.rounded_rectangle([2 * s, 2 * s, BW * s - 1 - 2 * s, BH * s - 1 - 2 * s], rad - 2 * s,
                        fill=(34, 40, 92, 255) if not pressed else (70, 82, 160, 255))
    d.rounded_rectangle([3 * s, 3 * s, BW * s - 1 - 3 * s, BH * s // 2], rad - 3 * s,
                        fill=(46, 54, 114, 255) if not pressed else (88, 102, 182, 255))
    return im


def wz_icon(name):
    """helles Sinnbild aus einem WZ-Befehlsknopf (image_ord_<name>up) ausschneiden -> RGBA (Hintergrund durchsichtig)"""
    for f in ("image_ord_%sup.png" % name, "image_ord_%s_up.png" % name):
        p = os.path.join(SRC, f)
        if os.path.exists(p): break
    a = np.array(Image.open(p).convert("RGBA")).astype(np.float64)
    h, w = a.shape[:2]
    inner = a[3:h - 3, 3:w - 3, :3]
    fill = np.median(inner.reshape(-1, 3), axis=0)
    lum = a[..., :3].mean(2)
    fl = fill.mean()
    alpha = np.clip((lum - fl - 18.0) / 70.0, 0, 1)
    alpha[:3, :] = 0; alpha[-3:, :] = 0; alpha[:, :3] = 0; alpha[:, -3:] = 0
    out = np.zeros_like(a)
    out[..., :3] = np.clip(a[..., :3] * 1.08 + 10, 0, 255)
    out[..., 3] = alpha * 255
    im = Image.fromarray(out.astype(np.uint8), "RGBA")
    return im.crop(im.getbbox())


def paste_icon(base, icon, pressed):
    big = base.resize((BW, BH), Image.LANCZOS)
    ic = icon
    if ic.height > BH - 6:
        f = (BH - 6) / ic.height
        ic = ic.resize((max(1, round(ic.width * f)), BH - 6), Image.LANCZOS)
    x = (BW - ic.width) // 2
    y = (BH - ic.height) // 2 + (1 if pressed else 0)
    sh = Image.new("RGBA", (BW, BH), (0, 0, 0, 0))
    sh.alpha_composite(ic, (x + 1, y + 1))
    a = np.array(sh); a[..., :3] = 0; a[..., 3] = (a[..., 3] * 0.55).astype(np.uint8)
    big.alpha_composite(Image.fromarray(a, "RGBA"))
    big.alpha_composite(ic, (x, y))
    return big


def drawn(glyph):
    """eigenes Sinnbild im WZ-Stil (weiss, 4x uebersampelt) -> RGBA"""
    im = Image.new("RGBA", (BW * SS, BH * SS), (0, 0, 0, 0))
    glyph(ImageDraw.Draw(im), BW * SS, BH * SS, SS)
    sm = im.resize((BW, BH), Image.LANCZOS)
    return sm.crop(sm.getbbox())


# ---------------------------------------------------------------- eigene Sinnbilder (wie die WZ-Sinnbilder: weiss, schlicht)
def sword(d, tip, hilt, s, wdt=2.4):
    """Klinge von tip nach hilt, Parierstange quer, kurzer Griff"""
    import math
    dx, dy = hilt[0] - tip[0], hilt[1] - tip[1]
    L = math.hypot(dx, dy); ux, uy = dx / L, dy / L
    px, py = -uy, ux
    d.line([tip, hilt], fill=W_, width=int(wdt * s))
    g = 3.2 * s
    d.line([(hilt[0] - px * g, hilt[1] - py * g), (hilt[0] + px * g, hilt[1] + py * g)], fill=W_, width=int(1.9 * s))
    d.line([hilt, (hilt[0] + ux * 3.4 * s, hilt[1] + uy * 3.4 * s)], fill=W_, width=int(2.6 * s))


def g_melee(d, w, h, s):
    # zwei gekreuzte Schwerter
    cx, cy = w / 2, h / 2
    sword(d, (cx - 8 * s, cy - 8 * s), (cx + 4.5 * s, cy + 4.5 * s), s)
    sword(d, (cx + 8 * s, cy - 8 * s), (cx - 4.5 * s, cy + 4.5 * s), s)


def g_cross(d, cx, cy, r, s, wdt=2.0):
    d.ellipse([cx - r, cy - r, cx + r, cy + r], outline=W_, width=int(wdt * s))
    for dx, dy in ((1, 0), (-1, 0), (0, 1), (0, -1)):
        d.line([cx + dx * r * 0.45, cy + dy * r * 0.45, cx + dx * r * 1.35, cy + dy * r * 1.35], fill=W_, width=int(wdt * s))
    d.ellipse([cx - 1.3 * s, cy - 1.3 * s, cx + 1.3 * s, cy + 1.3 * s], fill=W_)


def g_ranged(d, w, h, s):
    g_cross(d, w / 2, h / 2, 6.5 * s, s)


def g_all(d, w, h, s):
    # Schwert links, Fadenkreuz rechts
    cx, cy = w / 2 - 8 * s, h / 2
    sword(d, (cx + 4 * s, cy - 8 * s), (cx - 2.5 * s, cy + 4.5 * s), s, 2.2)
    g_cross(d, w / 2 + 8 * s, h / 2, 5.2 * s, s, 1.8)


def g_guard_order(d, w, h, s):
    # Fahne auf einem Punkt (Position bewachen)
    cx, cy = w / 2 - 2 * s, h / 2
    d.line([cx, cy - 8 * s, cx, cy + 8 * s], fill=W_, width=int(2.0 * s))
    d.polygon([(cx + 1 * s, cy - 8 * s), (cx + 10 * s, cy - 5 * s), (cx + 1 * s, cy - 1.5 * s)], fill=W_)
    d.ellipse([cx - 6 * s, cy + 6 * s, cx + 6 * s, cy + 10 * s], outline=W_, width=int(1.6 * s))


def g_stop(d, w, h, s):
    import math
    cx, cy, r = w / 2, h / 2, 8.5 * s
    pts = [(cx + r * math.cos(math.radians(22.5 + 45 * k)), cy + r * math.sin(math.radians(22.5 + 45 * k))) for k in range(8)]
    d.polygon(pts, outline=W_, width=int(2.0 * s))
    d.rectangle([cx - 4.5 * s, cy - 1.4 * s, cx + 4.5 * s, cy + 1.4 * s], fill=W_)


# ---------------------------------------------------------------- die zwoelf Tasten
icons = {
    "melee": drawn(g_melee), "all": drawn(g_all), "ranged": drawn(g_ranged),
    "stay": wz_icon("halt"), "tether": wz_icon("guard"), "pursue": wz_icon("pursue"),
    "b_guard": drawn(g_guard_order), "b_attack": wz_icon("fatwill"), "b_move": wz_icon("holdfire"),
    "b_patrol": wz_icon("patrol"), "b_retfire": wz_icon("retfire"), "b_stop": drawn(g_stop),
}
n = 0
for key, ic in icons.items():
    if key.startswith("b_"):
        paste_icon(frame(False), ic, False).save(os.path.join(D, key + ".png")); n += 1
    else:
        paste_icon(frame(False), ic, False).save(os.path.join(D, key + "_off.png"))
        paste_icon(frame(True), ic, True).save(os.path.join(D, key + "_on.png")); n += 2
# aktive Fassung der sechs Befehlstasten (heller, wie die gedrueckten WZ-Knoepfe) - an images/mfui.img anhaengen,
# Reihenfolge = modui.h B_GUARD_ON .. B_STOP_ON (nach METALPANEL)
img = os.path.join(OUT, "images", "mfui.img")
lines = [l for l in open(img).read().split("\n") if l.strip() and not l.strip().endswith("_on2.png")]
for key in ("b_guard", "b_attack", "b_move", "b_patrol", "b_retfire", "b_stop"):
    paste_icon(frame(True), icons[key], True).save(os.path.join(D, key + "_on2.png")); n += 1
    lines.append("0,0,%s_on2.png" % key)
open(img, "w", newline="\n").write("\n".join(lines) + "\n")
print("Combot-Tasten im WZ-Stil: %d Bilder" % n)
