"""fleeticons.py OUT - Wunsch 17.11. 22:13: Flotten-Menue "generell verschoenern. Da kann ruhig auch wunderschoene Icons und leuchtende UIs
drin sein. Es soll Bombe aussehen." -> leuchtende Neon-Icons (Linienzeichnung mit weichem Lichthof) fuer die Engine (titleui/modfleets.cpp):
images/modfleets.img + images/modfleets/*.png, je 64 x 64:
 0 Infanterie, 1 Cyborgs/Combots, 2 Panzer, 3 Artillerie, 4 Luft, 5 Systeme, 6 Einheiteneditor (Schraubenschluessel ueber Zahnrad),
 7 Flotte (Wimpel), 8 Favorit (Stern)."""
import sys, os, math
import numpy as np
from PIL import Image, ImageDraw, ImageFilter

OUT = sys.argv[1]
D = os.path.join(OUT, "images", "modfleets"); os.makedirs(D, exist_ok=True)
S = 64; K = 4                     # 4-fach ueberabgetastet zeichnen, dann verkleinern (glatte Linien)
CYAN = (110, 220, 255); GOLD = (255, 205, 90)

def neon(draw_fn, col=CYAN, glow=1.0):
    big = Image.new("L", (S * K, S * K), 0)
    d = ImageDraw.Draw(big)
    draw_fn(d, K)
    line = big.resize((S, S), Image.LANCZOS)
    halo = line.filter(ImageFilter.GaussianBlur(3.2))
    a_line = np.asarray(line, np.float32) / 255.0
    a_halo = np.clip(np.asarray(halo, np.float32) / 255.0 * 1.8 * glow, 0, 1)
    rgb = np.zeros((S, S, 3), np.float32)
    col = np.array(col, np.float32)
    rgb[:] = col
    core = np.clip(a_line * 1.2, 0, 1)[..., None]
    rgb = rgb * (1 - core * 0.55) + 255.0 * core * 0.55          # heller, fast weisser Kern
    alpha = np.maximum(a_line, a_halo * 0.75)
    out = np.dstack([np.clip(rgb, 0, 255), np.clip(alpha * 255, 0, 255)]).astype(np.uint8)
    return Image.fromarray(out, "RGBA")

def W(k, v): return int(v * k)
def poly(d, k, pts, width=2.2, close=True):
    p = [(W(k, x), W(k, y)) for x, y in pts]
    if close: p = p + [p[0]]
    d.line(p, fill=255, width=W(k, width), joint="curve")
def circ(d, k, cx, cy, r, width=2.2, fill=False):
    box = [W(k, cx - r), W(k, cy - r), W(k, cx + r), W(k, cy + r)]
    if fill: d.ellipse(box, fill=255)
    else: d.ellipse(box, outline=255, width=W(k, width))

def i_infantry(d, k):
    circ(d, k, 30, 13, 5.5)                                        # Helm/Kopf
    poly(d, k, [(24, 22), (36, 22), (39, 38), (21, 38)])           # Rumpf
    poly(d, k, [(24, 38), (21, 55)], close=False); poly(d, k, [(36, 38), (40, 55)], close=False)
    poly(d, k, [(36, 25), (50, 31), (54, 29)], close=False)        # Gewehr
def i_cyborg(d, k):
    poly(d, k, [(22, 8), (42, 8), (44, 22), (20, 22)])             # Kopf
    d.line([(W(k, 25), W(k, 15)), (W(k, 39), W(k, 15))], fill=255, width=W(k, 3.2))   # Visier
    poly(d, k, [(17, 26), (47, 26), (43, 44), (21, 44)])
    poly(d, k, [(17, 27), (9, 40), (12, 46)], close=False); poly(d, k, [(47, 27), (55, 40), (52, 46)], close=False)
    poly(d, k, [(25, 44), (23, 57)], close=False); poly(d, k, [(39, 44), (41, 57)], close=False)
def i_tank(d, k):
    poly(d, k, [(6, 42), (58, 42), (54, 52), (10, 52)])            # Kette
    for x in (14, 23, 32, 41, 50): circ(d, k, x, 47, 2.3, 1.6)
    poly(d, k, [(12, 34), (52, 34), (55, 42), (9, 42)])            # Wanne
    poly(d, k, [(22, 24), (40, 24), (42, 34), (20, 34)])           # Turm
    poly(d, k, [(40, 28), (60, 26)], close=False)                  # Rohr
def i_arty(d, k):
    poly(d, k, [(8, 50), (56, 50)], close=False)
    circ(d, k, 22, 46, 6); circ(d, k, 42, 46, 6)
    poly(d, k, [(18, 40), (46, 40), (40, 30), (24, 30)])
    poly(d, k, [(30, 32), (52, 8)], close=False, width=3.4)        # steiles Rohr
    for t in (0.35, 0.6): circ(d, k, 52 + 6 * t, 6 - 4 * t, 1.2, fill=True)
def i_air(d, k):
    poly(d, k, [(32, 6), (36, 22), (58, 34), (58, 38), (36, 32), (35, 48), (43, 55), (43, 58), (32, 54), (21, 58), (21, 55), (29, 48), (28, 32),
                (6, 38), (6, 34), (28, 22)])
def i_systems(d, k):
    for a in range(8):
        t = 2 * math.pi * a / 8
        d.line([(W(k, 32 + 15 * math.cos(t)), W(k, 32 + 15 * math.sin(t))), (W(k, 32 + 22 * math.cos(t)), W(k, 32 + 22 * math.sin(t)))], fill=255, width=W(k, 5))
    circ(d, k, 32, 32, 15); circ(d, k, 32, 32, 6)
def i_designer(d, k):
    i_systems(d, k)
    poly(d, k, [(14, 52), (40, 26)], close=False, width=4.5)       # Schraubenschluessel quer ueber dem Zahnrad
    d.arc([W(k, 36), W(k, 14), W(k, 54), W(k, 32)], start=200, end=520, fill=255, width=W(k, 3.2))
def i_fleet(d, k):
    poly(d, k, [(16, 8), (16, 58)], close=False, width=3)
    poly(d, k, [(17, 10), (52, 18), (17, 28)])
    poly(d, k, [(17, 30), (44, 36), (17, 42)])
def i_star(d, k):
    pts = []
    for a in range(10):
        r = 26 if a % 2 == 0 else 11
        t = -math.pi / 2 + math.pi * a / 5
        pts.append((32 + r * math.cos(t), 33 + r * math.sin(t)))
    poly(d, k, pts)

def i_plus(d, k):
    poly(d, k, [(32, 12), (32, 52)], close=False, width=5); poly(d, k, [(12, 32), (52, 32)], close=False, width=5)
def i_rename(d, k):
    poly(d, k, [(14, 50), (18, 38), (44, 12), (52, 20), (26, 46)])            # Stift
    poly(d, k, [(40, 16), (48, 24)], close=False)
    poly(d, k, [(10, 56), (54, 56)], close=False, width=2.5)
def i_update(d, k):
    d.arc([W(k, 12), W(k, 12), W(k, 52), W(k, 52)], start=200, end=340, fill=255, width=W(k, 4))
    d.arc([W(k, 12), W(k, 12), W(k, 52), W(k, 52)], start=20, end=160, fill=255, width=W(k, 4))
    poly(d, k, [(50, 22), (52, 32), (42, 30)]); poly(d, k, [(14, 42), (12, 32), (22, 34)])
def i_delete(d, k):
    poly(d, k, [(16, 16), (48, 48)], close=False, width=5); poly(d, k, [(48, 16), (16, 48)], close=False, width=5)
def i_globe(d, k):
    circ(d, k, 32, 32, 21, 2.6)
    d.ellipse([W(k, 22), W(k, 11), W(k, 42), W(k, 53)], outline=255, width=W(k, 2.2))
    poly(d, k, [(11, 32), (53, 32)], close=False); poly(d, k, [(15, 21), (49, 21)], close=False); poly(d, k, [(15, 43), (49, 43)], close=False)
def i_left(d, k):
    poly(d, k, [(40, 12), (20, 32), (40, 52)], close=False, width=5)
def i_right(d, k):
    poly(d, k, [(24, 12), (44, 32), (24, 52)], close=False, width=5)
def i_stats(d, k):
    for i, h in enumerate((18, 30, 22, 40)):
        x = 12 + i * 11
        poly(d, k, [(x, 54), (x + 7, 54), (x + 7, 54 - h), (x, 54 - h)])
def i_burst(d, k):
    pts = []
    for a in range(16):
        r = 24 if a % 2 == 0 else 10
        t = math.pi * a / 8
        pts.append((32 + r * math.cos(t), 32 + r * math.sin(t)))
    poly(d, k, pts)
def i_rof(d, k):
    for x in (14, 28, 42):
        poly(d, k, [(x, 50), (x, 24), (x + 4, 14), (x + 8, 24), (x + 8, 50)])
def i_range(d, k):
    circ(d, k, 32, 32, 22, 2.4); circ(d, k, 32, 32, 12, 2.4); circ(d, k, 32, 32, 3, fill=True)
    for a, b in (((32, 4), (32, 14)), ((32, 50), (32, 60)), ((4, 32), (14, 32)), ((50, 32), (60, 32))): poly(d, k, [a, b], close=False)
def i_shield(d, k):
    poly(d, k, [(32, 8), (52, 16), (50, 36), (32, 56), (14, 36), (12, 16)])
def i_flame(d, k):
    d.arc([W(k, 16), W(k, 22), W(k, 48), W(k, 56)], start=150, end=390, fill=255, width=W(k, 3))
    poly(d, k, [(17, 34), (24, 18), (30, 28), (34, 8), (42, 26), (47, 34)], close=False, width=3)
def i_cross(d, k):
    poly(d, k, [(26, 10), (38, 10), (38, 26), (54, 26), (54, 38), (38, 38), (38, 54), (26, 54), (26, 38), (10, 38), (10, 26), (26, 26)])
def i_speed(d, k):
    for x in (10, 26, 42): poly(d, k, [(x, 14), (x + 12, 32), (x, 50)], close=False, width=4)
def i_weight(d, k):
    poly(d, k, [(18, 26), (46, 26), (54, 54), (10, 54)])
    d.arc([W(k, 22), W(k, 8), W(k, 42), W(k, 30)], start=180, end=360, fill=255, width=W(k, 3))
def i_power(d, k):
    poly(d, k, [(36, 6), (16, 36), (30, 36), (26, 58), (48, 26), (34, 26)])
def i_sensor(d, k):
    for r in (8, 16, 24): d.arc([W(k, 14 - r), W(k, 50 - r), W(k, 14 + r), W(k, 50 + r)], start=270, end=360, fill=255, width=W(k, 3))
    circ(d, k, 14, 50, 3, fill=True)

ICONS = [("mf_infantry.png", i_infantry, CYAN), ("mf_cyborg.png", i_cyborg, CYAN), ("mf_tank.png", i_tank, CYAN), ("mf_arty.png", i_arty, CYAN),
         ("mf_air.png", i_air, CYAN), ("mf_systems.png", i_systems, CYAN), ("mf_designer.png", i_designer, GOLD), ("mf_fleet.png", i_fleet, CYAN),
         ("mf_star.png", i_star, GOLD)]
# 9..11: Knopf-Vorlagen genau wie die WZ-Befehlsknoepfe (image_ord_*: Rand, Form, Hintergrund) - aus den Original-Bildern ohne Sinnbild
# 12..19: Aktionen (neu, umbenennen, aktualisieren, loeschen, ueberall, links, rechts, Werteleiste), 20..29: Werte-Sinnbilder
EXTRA = [("mf_new.png", i_plus, CYAN), ("mf_rename.png", i_rename, CYAN), ("mf_update.png", i_update, CYAN), ("mf_delete.png", i_delete, (255, 120, 110)),
         ("mf_use.png", i_globe, (130, 255, 160)), ("mf_left.png", i_left, CYAN), ("mf_right.png", i_right, CYAN), ("mf_stats.png", i_stats, CYAN),
         ("mf_s_damage.png", i_burst, (255, 150, 90)), ("mf_s_rof.png", i_rof, (255, 210, 90)), ("mf_s_range.png", i_range, (255, 110, 110)),
         ("mf_s_armour.png", i_shield, (140, 200, 255)), ("mf_s_thermal.png", i_flame, (255, 140, 60)), ("mf_s_hp.png", i_cross, (120, 255, 140)),
         ("mf_s_speed.png", i_speed, CYAN), ("mf_s_weight.png", i_weight, (200, 200, 220)), ("mf_s_power.png", i_power, GOLD), ("mf_s_sensor.png", i_sensor, (160, 255, 200))]
lines = []
for name, fn, col in ICONS:
    neon(fn, col).save(os.path.join(D, name))
    lines.append("0,0,%s" % name)
INTFAC = "/tmp/claude-0/cmp/base/images/intfac/"
def blank(src):
    a = np.asarray(Image.open(INTFAC + src).convert("RGBA")).copy()
    fill = a[12, 3].copy()                   # direkt innerhalb des Randes (nie Teil des Sinnbilds)
    a[22, 6:30] = a[22, 5]                   # Schatten des Sinnbilds auf der unteren Randlinie entfernen
    a[2:22, 3:33] = fill                     # Sinnbild entfernen, Rand/Form/Hintergrund bleiben
    a[3:21, 2:34] = fill
    return Image.fromarray(a, "RGBA")
for name, src in (("mf_btn_up.png", "image_ord_guardup.png"), ("mf_btn_down.png", "image_ord_patroldown.png")):
    blank(src).save(os.path.join(D, name)); lines.append("0,0,%s" % name)
Image.open(INTFAC + "image_des_hilight.png").convert("RGBA").save(os.path.join(D, "mf_btn_hi.png")); lines.append("0,0,mf_btn_hi.png")
for name, fn, col in EXTRA:
    neon(fn, col).save(os.path.join(D, name))
    lines.append("0,0,%s" % name)
open(os.path.join(OUT, "images", "modfleets.img"), "w", encoding="utf-8", newline="\n").write("\n".join(lines) + "\n")
print("Flotten-Icons: images/modfleets.img (%d Bilder)" % len(lines))
