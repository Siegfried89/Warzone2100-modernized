#!/usr/bin/env python3
"""weapon_icons_gen.py - Symbol je Waffenart (Engine modreloadbars; Nutzer 11.12. 03:54 "ab jetzt fuer jede Waffenart ein Icon hinzufuegen,
beim Ladebalken und im Editor bei den Kategorien. Einfach zu erkennen, im WZ Stil, aber farbig und symbolhaft/gut und schnell zu erkennen").

WZ-Stil: dunkles, leicht abgerundetes Feld mit hellem Rand (wie die WZ-Knoepfe), darin ein klares farbiges Symbol mit dunkler Kontur.
Ausgabe: data/base/images/modweapicons.img + data/base/images/modweapicons/wi_<art>.png (je 48 x 48, wird verkleinert gezeichnet).
Reihenfolge = modreloadbars::Category (0..10); dahinter (11.12.) Bomben und die Systemtuerme fuer die Kategorie-Knoepfe des
Unit Designers (bomb, sensor, repair, construct, ecm, command).
"""
import math
import os
import cairocffi as cairo

ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", "data", "base", "images")
S = 48
CATS = ["mg", "cannon", "rocket", "missile", "artillery", "flame", "laser", "emp", "aa", "gauss", "other",
        "bomb", "sensor", "repair", "construct", "ecm", "command"]
COL = {
    "mg": (1.0, 0.86, 0.25), "cannon": (1.0, 0.55, 0.18), "rocket": (1.0, 0.30, 0.22), "missile": (0.95, 0.35, 0.85),
    "artillery": (0.85, 0.65, 0.35), "flame": (1.0, 0.42, 0.10), "laser": (0.30, 0.95, 1.0), "emp": (0.55, 0.55, 1.0),
    "aa": (0.45, 0.80, 1.0), "gauss": (0.35, 1.0, 0.75), "other": (0.75, 0.78, 0.80),
    "bomb": (0.80, 0.82, 0.88), "sensor": (0.47, 0.82, 1.0), "repair": (0.55, 0.94, 0.55), "construct": (1.0, 0.82, 0.35),
    "ecm": (0.90, 0.59, 0.90), "command": (1.0, 0.90, 0.55),
}


def frame(cr):
    r = 7
    cr.new_sub_path()
    for (cx, cy, a0) in ((S - r - 2, r + 2, -90), (S - r - 2, S - r - 2, 0), (r + 2, S - r - 2, 90), (r + 2, r + 2, 180)):
        cr.arc(cx, cy, r, math.radians(a0), math.radians(a0 + 90))
    cr.close_path()
    g = cairo.LinearGradient(0, 0, 0, S)
    g.add_color_stop_rgb(0, 0.10, 0.14, 0.22)
    g.add_color_stop_rgb(1, 0.03, 0.05, 0.09)
    cr.set_source(g)
    cr.fill_preserve()
    cr.set_line_width(2.2)
    cr.set_source_rgba(0.62, 0.70, 0.82, 0.95)
    cr.stroke()


def glyph(cr, path_fn, col):
    # dunkle Kontur, dann Farbe, dann Glanzlicht
    path_fn(cr)
    cr.set_source_rgba(0, 0, 0, 0.9)
    cr.set_line_width(4.0)
    cr.set_line_join(cairo.LINE_JOIN_ROUND)
    cr.stroke_preserve()
    g = cairo.LinearGradient(0, 8, 0, 40)
    g.add_color_stop_rgb(0, min(1, col[0] * 1.15 + 0.15), min(1, col[1] * 1.15 + 0.15), min(1, col[2] * 1.15 + 0.15))
    g.add_color_stop_rgb(1, col[0] * 0.75, col[1] * 0.75, col[2] * 0.75)
    cr.set_source(g)
    cr.fill()


def bullet(cr, x, y, w, h):
    cr.move_to(x, y + h)
    cr.line_to(x, y + w * 0.6)
    cr.curve_to(x, y - w * 0.2, x + w, y - w * 0.2, x + w, y + w * 0.6)
    cr.line_to(x + w, y + h)
    cr.close_path()


def p_mg(cr):
    for i in range(3):
        bullet(cr, 11 + i * 9.5, 13, 7, 22)


def p_cannon(cr):
    cr.move_to(13, 36); cr.line_to(13, 20); cr.curve_to(13, 6, 35, 6, 35, 20); cr.line_to(35, 36); cr.close_path()
    cr.rectangle(11, 36, 26, 5)


def p_rocket(cr):
    cr.move_to(24, 6); cr.curve_to(31, 12, 30, 18, 30, 30); cr.line_to(35, 38); cr.line_to(29, 37); cr.line_to(27, 41)
    cr.line_to(21, 41); cr.line_to(19, 37); cr.line_to(13, 38); cr.line_to(18, 30); cr.curve_to(18, 18, 17, 12, 24, 6); cr.close_path()


def p_missile(cr):
    cr.move_to(24, 5); cr.line_to(28, 12); cr.line_to(28, 30); cr.line_to(36, 40); cr.line_to(28, 38); cr.line_to(27, 43)
    cr.line_to(21, 43); cr.line_to(20, 38); cr.line_to(12, 40); cr.line_to(20, 30); cr.line_to(20, 12); cr.close_path()
    cr.move_to(28, 18); cr.line_to(34, 24); cr.line_to(28, 24); cr.close_path()
    cr.move_to(20, 18); cr.line_to(14, 24); cr.line_to(20, 24); cr.close_path()


def p_artillery(cr):
    # Flugbogen + Granate
    cr.move_to(8, 40); cr.curve_to(12, 4, 36, 4, 40, 30); cr.line_to(37, 31); cr.curve_to(33, 10, 15, 10, 11, 40); cr.close_path()
    cr.new_sub_path(); cr.arc(39, 37, 5, 0, 2 * math.pi)


def p_flame(cr):
    cr.move_to(24, 43); cr.curve_to(10, 42, 9, 28, 16, 20); cr.curve_to(16, 26, 19, 28, 21, 27); cr.curve_to(17, 18, 22, 10, 27, 5)
    cr.curve_to(27, 13, 34, 17, 35, 26); cr.curve_to(36, 22, 35, 19, 34, 17); cr.curve_to(41, 26, 40, 42, 24, 43); cr.close_path()


def p_laser(cr):
    cr.move_to(6, 27); cr.line_to(30, 21); cr.line_to(30, 17); cr.line_to(43, 24); cr.line_to(30, 31); cr.line_to(30, 27); cr.line_to(6, 31)
    cr.close_path()


def p_emp(cr):
    cr.move_to(28, 4); cr.line_to(13, 27); cr.line_to(22, 27); cr.line_to(17, 44); cr.line_to(35, 19); cr.line_to(26, 19); cr.line_to(31, 4)
    cr.close_path()


def p_aa(cr):
    cr.new_sub_path(); cr.arc(24, 24, 15, 0, 2 * math.pi); cr.new_sub_path(); cr.arc_negative(24, 24, 11, 2 * math.pi, 0)
    cr.rectangle(22, 4, 4, 13); cr.rectangle(22, 31, 4, 13); cr.rectangle(4, 22, 13, 4); cr.rectangle(31, 22, 13, 4)


def p_gauss(cr):
    cr.rectangle(7, 15, 34, 5); cr.rectangle(7, 28, 34, 5)
    for i in range(4):
        cr.rectangle(10 + i * 8, 20, 4, 8)


def p_other(cr):
    cr.new_sub_path(); cr.arc(24, 24, 10, 0, 2 * math.pi)


def p_bomb(cr):
    # Fliegerbombe: Tropfen mit Spitze nach unten, Leitwerk oben
    cr.move_to(24, 44); cr.curve_to(15, 36, 15, 22, 18, 16); cr.line_to(30, 16); cr.curve_to(33, 22, 33, 36, 24, 44); cr.close_path()
    cr.move_to(18, 16); cr.line_to(13, 5); cr.line_to(22, 9); cr.line_to(26, 9); cr.line_to(35, 5); cr.line_to(30, 16); cr.close_path()


def p_sensor(cr):
    # Ortung: Punkt mit zwei Wellenboegen
    cr.new_sub_path(); cr.arc(14, 34, 5, 0, 2 * math.pi)
    for r, w in ((14, 4.5), (25, 4.5)):
        cr.new_sub_path(); cr.arc(14, 34, r + w / 2, math.radians(-90), 0); cr.arc_negative(14, 34, r - w / 2, 0, math.radians(-90)); cr.close_path()


def p_repair(cr):
    # Schraubenschluessel (schraeg)
    cr.save(); cr.translate(24, 24); cr.rotate(math.radians(-45))
    cr.rectangle(-3.5, -6, 7, 24)
    cr.new_sub_path(); cr.arc(0, -11, 9, 0, 2 * math.pi)
    cr.rectangle(-3, -22, 6, 11)
    cr.restore()


def p_construct(cr):
    # Hammer
    cr.save(); cr.translate(24, 24); cr.rotate(math.radians(-35))
    cr.rectangle(-3, -6, 6, 25)
    cr.rectangle(-13, -15, 26, 10)
    cr.restore()


def p_ecm(cr):
    # Stoersender: Zickzack-Welle mit Querstrich
    cr.move_to(5, 26); cr.line_to(12, 14); cr.line_to(19, 34); cr.line_to(26, 14); cr.line_to(33, 34); cr.line_to(40, 14); cr.line_to(44, 22)
    cr.line_to(44, 28); cr.line_to(41, 23); cr.line_to(33, 40); cr.line_to(26, 21); cr.line_to(19, 40); cr.line_to(12, 21); cr.line_to(5, 32)
    cr.close_path()


def p_command(cr):
    # Kommando: fuenfzackiger Stern
    for k in range(10):
        r = 19 if k % 2 == 0 else 8
        a = math.radians(-90 + k * 36)
        x, y = 24 + r * math.cos(a), 25 + r * math.sin(a)
        if k == 0:
            cr.move_to(x, y)
        else:
            cr.line_to(x, y)
    cr.close_path()


PATHS = {"bomb": p_bomb, "sensor": p_sensor, "repair": p_repair, "construct": p_construct, "ecm": p_ecm, "command": p_command,
         "mg": p_mg, "cannon": p_cannon, "rocket": p_rocket, "missile": p_missile, "artillery": p_artillery, "flame": p_flame,
         "laser": p_laser, "emp": p_emp, "aa": p_aa, "gauss": p_gauss, "other": p_other}


def main():
    d = os.path.join(ROOT, "modweapicons")
    os.makedirs(d, exist_ok=True)
    lines = []
    for c in CATS:
        surf = cairo.ImageSurface(cairo.FORMAT_ARGB32, S, S)
        cr = cairo.Context(surf)
        cr.set_fill_rule(cairo.FILL_RULE_EVEN_ODD)
        frame(cr)
        glyph(cr, PATHS[c], COL[c])
        name = "wi_%s.png" % c
        surf.write_to_png(os.path.join(d, name))
        lines.append("0,0,%s" % name)
    with open(os.path.join(ROOT, "modweapicons.img"), "w") as f:
        f.write("\n".join(lines) + "\n")
    print(len(lines), "Symbole")


if __name__ == "__main__":
    main()
