#!/usr/bin/env python3
# Strato-Bomber (Wunsch 11.12. 03:54 "B52 artigen Bomber aus WZ und allen WZ Teilen in der Hull forge bauen"): Verbundrumpf nur aus
# WZ-Rumpfteilen (Python-Rumpf, Cobra-Fluegel/Leitwerk (hellgrau - im Spiel sichtbar), Viper-Doppelgondeln = 8 Triebwerke). Vorschau: composite_preview.py
import json, math, os, sys
import numpy as np
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import composite_preview as cp
parts = []
def P(body, center, rot=(0,0,0), stretch=(1,1,1), scale=1.0, flip=0):
    """Teil so setzen, dass die Mitte seiner (verformten) Huelle bei center liegt."""
    e = {"body": body, "pos": [0, 0, 0]}
    if any(rot): e["rot"] = [round(v,1) for v in rot]
    if any(abs(s-1)>1e-3 for s in stretch): e["stretch"] = [round(s,3) for s in stretch]
    if abs(scale-1)>1e-3: e["scale"] = scale
    if flip: e["flip"] = flip
    pts, _, _ = cp.load_pie(cp.find_pie(cp.BODY[body]['model']))
    M, _ = cp.part_matrix(e)
    W = (M @ pts.T).T
    c = (W.min(0) + W.max(0)) / 2
    e["pos"] = [round(float(center[i] - c[i]), 1) for i in range(3)]
    parts.append(e)
    return W + np.array(e["pos"])
# Rumpf: Python lang gezogen (Spitze vorn und hinten schon im Modell)
F = P("Body11ABT", (0, 28, 0), stretch=(0.9, 1.75, 3.4))
TOP = F[:, 1].max()
# Cockpit-Buckel vorn oben
P("Body7ABT", (0, TOP + 3, -66), stretch=(0.75, 0.5, 0.62))
sweep = 35.0
for side in (1, -1):
    th = side * (90 - sweep)
    d = np.array((math.sin(math.radians(th)), 0, math.cos(math.radians(th))))
    root = np.array((side * 14, TOP - 4, -25))
    fl = 1 if side < 0 else 0
    P("Body5REC", root + d * 55, rot=(th, 0, 0), stretch=(2.6, 0.3, 1.3), flip=fl)                 # Innenfluegel
    P("Body5REC", root + d * 150 + np.array((0, -4, 0)), rot=(th, 0, side * 3), stretch=(1.6, 0.22, 1.25), flip=fl)   # Aussenfluegel
    for s in (75, 145):                                                                          # Doppelgondeln (8 Triebwerke)
        pc = root + d * s
        for off in (-6.5, 6.5):
            P("Body1REC", pc + np.array((off, -26, -34)), stretch=(0.42, 1.0, 1.05))
        P("Body1REC", pc + np.array((0, -13, -14)), stretch=(0.12, 1.1, 0.6))                    # Pylon
# Seitenleitwerk: Retribution hochkant (Spitze oben), nach hinten geneigt
P("Body5REC", (0, TOP + 44, 138), rot=(0, 135, 0), stretch=(0.13, 1.7, 1.55))
# Hoehenleitwerk
for side in (1, -1):
    P("Body5REC", (side * 36, TOP - 6, 150), rot=(side * 60, 0, 0), stretch=(1.3, 0.22, 0.95), flip=(1 if side < 0 else 0))
comp = {"id": "CompBody_B52", "name": "Strato-Bomber", "unlock": ["Body11ABT"], "parts": parts,
        "mounts": [[0, 12, -40, 0], [0, 12, 20, 0]],
        "drives": [{"pos": [0, 22, 0], "scale": 0.25}]}
json.dump(comp, open(os.path.join(cp.ROOT, 'composites', 'wz_b52_stratobomber.json'), 'w'), indent=4)
