#!/usr/bin/env python3
"""sensor_blips_gen.py - Sensor-Kontakte (Engine modsensorblips; Nutzer 11.12. 03:54 "Alle Einheiten werden auf dem Schlachtfeld auch im
Nebel des Krieges als kleine leuchtende Kreisicons dargestellt. Freundliche oder eigene gruen, feindliche rot, verbuendete blau, neutrale gelb").
Ausgabe: data/base/images/modsensorblips.img + modsensorblips/blip_{green,red,blue,yellow}.png (64 x 64): heller Ring mit weichem
Leuchten nach aussen und innen, kleiner heller Kernpunkt.
(Nutzer 11.12. 19:02 "Normale sensoren geben nur die normalen kreis sensorsignale. Weitspektrumsenoren sollen die signale in Dreieck
(Flugzeuge) quadrate (Panzer) I (Infanterie/Cyborgs) Rauten (Vorschlag?) umwandeln."): dazu dieselben Leuchtzeichen als Dreieck, Quadrat,
"I" und Raute (Vorschlag: Raute = Unterstuetzung - Bau-, Reparatur-, Sensor-, Kommando-, Stoereinheiten) - blip_<form>_<farbe>.png.
Reihenfolge in der .img: Form x 4 + Farbe (Formen: Kreis, Dreieck, Quadrat, I, Raute; Farben: gruen, rot, blau, gelb).
"""
import os
import numpy as np
from PIL import Image

ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", "data", "base", "images")
S = 64
COLS = {"green": (0.35, 1.0, 0.45), "red": (1.0, 0.25, 0.20), "blue": (0.35, 0.60, 1.0), "yellow": (1.0, 0.88, 0.25)}


def sd_box(x, y, hx, hy):
    qx, qy = np.abs(x) - hx, np.abs(y) - hy
    return np.hypot(np.maximum(qx, 0), np.maximum(qy, 0)) + np.minimum(np.maximum(qx, qy), 0)


def shape_dist(shape, x, y):
    """Abstand zur Umrisslinie (Kreis, Dreieck, Quadrat, Raute) bzw. zum Rand der gefuellten I-Form; x, y in -1..1"""
    if shape == "circle":
        return np.abs(np.hypot(x, y) - 0.52)
    if shape == "square":
        return np.abs(sd_box(x, y, 0.42, 0.42))
    if shape == "diamond":
        return np.abs((np.abs(x) + np.abs(y) - 0.56) / np.sqrt(2.0))
    if shape == "triangle":
        # gleichseitig, Spitze oben (Bild-y waechst nach unten)
        k = np.sqrt(3.0)
        px, py = np.abs(x), -(y - 0.12)
        r = 0.5
        px2 = px - r
        py2 = py + r / k
        cond = px2 + k * py2 > 0
        px3 = np.where(cond, (px2 - k * py2) / 2, px2)
        py3 = np.where(cond, (-k * px2 - py2) / 2, py2)
        px3 = px3 - np.clip(px3, -2 * r, 0)
        d = -np.hypot(px3, py3) * np.sign(py3)
        return np.abs(d)
    if shape == "I":
        d = np.minimum(sd_box(x, y, 0.1, 0.5), np.minimum(sd_box(x, y - 0.44, 0.3, 0.07), sd_box(x, y + 0.44, 0.3, 0.07)))
        return np.maximum(d, 0)   # gefuellt: innen 0
    raise ValueError(shape)


def blip(col, shape="circle"):
    yy, xx = np.mgrid[0:S, 0:S].astype(np.float32)
    x, y = (xx - (S - 1) / 2) / (S / 2), (yy - (S - 1) / 2) / (S / 2)
    r = np.hypot(x, y)
    d = shape_dist(shape, x, y)
    ring = np.exp(-(d / 0.055) ** 2)
    glow = np.exp(-(d / 0.22) ** 2) * 0.45
    core = np.exp(-(r / 0.13) ** 2) * 0.9 if shape != "I" else np.zeros_like(r)
    a = np.clip(ring + glow + core, 0, 1) * np.clip((1 - np.maximum(np.abs(x), np.abs(y))) / 0.08, 0, 1)
    white = np.clip(ring * 0.55 + core * 0.7, 0, 1)
    c = np.array(col)[None, None, :] * (1 - white[..., None]) + white[..., None]
    img = np.concatenate([c, a[..., None]], -1)
    return Image.fromarray((np.clip(img, 0, 1) * 255).astype(np.uint8), "RGBA")


def main():
    d = os.path.join(ROOT, "modsensorblips")
    os.makedirs(d, exist_ok=True)
    lines = []
    for shape in ("circle", "triangle", "square", "I", "diamond"):
        for name in ("green", "red", "blue", "yellow"):
            fn = "blip_%s.png" % name if shape == "circle" else "blip_%s_%s.png" % (shape.lower(), name)
            blip(COLS[name], shape).save(os.path.join(d, fn))
            lines.append("0,0,%s" % fn)
    open(os.path.join(ROOT, "modsensorblips.img"), "w").write("\n".join(lines) + "\n")
    print("ok")


if __name__ == "__main__":
    main()
