#!/usr/bin/env python3
"""sensor_blips_gen.py - Sensor-Kontakte (Engine modsensorblips; Nutzer 11.12. 03:54 "Alle Einheiten werden auf dem Schlachtfeld auch im
Nebel des Krieges als kleine leuchtende Kreisicons dargestellt. Freundliche oder eigene gruen, feindliche rot, verbuendete blau, neutrale gelb").
Ausgabe: data/base/images/modsensorblips.img + modsensorblips/blip_{green,red,blue,yellow}.png (64 x 64): heller Ring mit weichem
Leuchten nach aussen und innen, kleiner heller Kernpunkt.
"""
import os
import numpy as np
from PIL import Image

ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", "data", "base", "images")
S = 64
COLS = {"green": (0.35, 1.0, 0.45), "red": (1.0, 0.25, 0.20), "blue": (0.35, 0.60, 1.0), "yellow": (1.0, 0.88, 0.25)}


def blip(col):
    yy, xx = np.mgrid[0:S, 0:S].astype(np.float32)
    r = np.hypot(xx - (S - 1) / 2, yy - (S - 1) / 2) / (S / 2)
    ring = np.exp(-((r - 0.52) / 0.055) ** 2)
    glow = np.exp(-((r - 0.52) / 0.22) ** 2) * 0.45
    core = np.exp(-(r / 0.13) ** 2) * 0.9
    a = np.clip(ring + glow + core, 0, 1) * np.clip((1 - r) / 0.08, 0, 1)
    white = np.clip(ring * 0.55 + core * 0.7, 0, 1)
    c = np.array(col)[None, None, :] * (1 - white[..., None]) + white[..., None]
    img = np.concatenate([c, a[..., None]], -1)
    return Image.fromarray((np.clip(img, 0, 1) * 255).astype(np.uint8), "RGBA")


def main():
    d = os.path.join(ROOT, "modsensorblips")
    os.makedirs(d, exist_ok=True)
    lines = []
    for name in ("green", "red", "blue", "yellow"):
        blip(COLS[name]).save(os.path.join(d, "blip_%s.png" % name))
        lines.append("0,0,blip_%s.png" % name)
    open(os.path.join(ROOT, "modsensorblips.img"), "w").write("\n".join(lines) + "\n")
    print("ok")


if __name__ == "__main__":
    main()
