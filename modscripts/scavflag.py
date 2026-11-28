"""scavflag.py OUT - Wunsch 14.11. (Punkt 8): "Scavengers erhalten als Marker eine coole Flagge ... mit viel Rot, etwas Gelb ... nicht zu gross ...
angenehme Rechteckproportionen (nicht zu laenglich)." und 17.11. 15:46: "oder du kannst schnell eine kleine bauen. Typische Scavenger-Farben
gelb und rot."
misc/scavflag.pie: rostiger Stahlrohr-Mast (mit Spitze), Tuch 3:2 in vier Streifen leicht gewellt, rot mit gelbem Schraegbalken, gelbem
Totenkopf-Wappen-Kreis und ausgefranstem Rand. Textur page-476-scavflag.png (128 x 128). Die Engine (display3d, renderDeliveryPoint)
stellt sie an jeden Sammelpunkt eines Scavenger-Spielers (Nummer am Boden bleibt).   scavflag.py OUT"""
import sys, os, math
import numpy as np
from PIL import Image, ImageDraw, ImageFilter

OUT = sys.argv[1]
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import ammobox as A

PAGE = "page-476-scavflag.png"
A.PAGE = PAGE
A.SZ = 128.0
R_CLOTH = (2, 2, 97, 65)       # Tuch (vorn); Rueckseite gespiegelt
R_POLE = (102, 2, 125, 125)    # Mast
R_TIP = (2, 70, 30, 98)        # Mastspitze (Messing)


def texture():
    S = 4
    img = Image.new("RGB", (128 * S, 128 * S), (40, 30, 26))
    d = ImageDraw.Draw(img)
    x0, y0, x1, y1 = [v * S for v in R_CLOTH]
    w, h = x1 - x0, y1 - y0
    d.rectangle([x0, y0, x1, y1], fill=(176, 24, 20))
    # gelber Schraegbalken von unten links nach oben rechts
    d.polygon([(x0, y1 - h * 0.12), (x0, y1), (x0 + w * 0.13, y1), (x1, y0 + h * 0.12), (x1, y0), (x1 - w * 0.13, y0)], fill=(232, 186, 30))
    # Wappenkreis mit Totenkopf (gelb auf dunkelrot)
    cx, cy, r = x0 + w * 0.36, y0 + h * 0.46, h * 0.27
    d.ellipse([cx - r, cy - r, cx + r, cy + r], fill=(120, 14, 12), outline=(232, 186, 30), width=int(2.2 * S))
    sk = r * 0.62
    d.ellipse([cx - sk * 0.75, cy - sk * 0.85, cx + sk * 0.75, cy + sk * 0.45], fill=(236, 200, 70))
    d.rectangle([cx - sk * 0.42, cy + sk * 0.2, cx + sk * 0.42, cy + sk * 0.75], fill=(236, 200, 70))
    for ex in (-1, 1):
        d.ellipse([cx + ex * sk * 0.38 - sk * 0.2, cy - sk * 0.35, cx + ex * sk * 0.38 + sk * 0.2, cy + sk * 0.05], fill=(60, 10, 8))
    for k in range(3):
        tx = cx - sk * 0.3 + k * sk * 0.3
        d.line([tx, cy + sk * 0.3, tx, cy + sk * 0.75], fill=(120, 14, 12), width=int(1.2 * S))
    # Gebrauchsspuren: dunkle Flecken, ausgefranster rechter Rand
    rng = np.random.RandomState(476)
    for _ in range(22):
        px, py = x0 + rng.rand() * w, y0 + rng.rand() * h
        rr = (0.5 + rng.rand() * 1.1) * S
        d.ellipse([px - rr, py - rr, px + rr, py + rr], fill=(90, 18, 14) if rng.rand() < 0.7 else (200, 150, 40))
    for k in range(9):
        fy = y0 + (k + 0.5) * h / 9
        d.polygon([(x1 - 3 * S, fy - 2.5 * S), (x1, fy), (x1 - 3 * S, fy + 2.5 * S)], fill=(40, 30, 26))
    # Mast: rostiges Stahlrohr
    px0, py0, px1, py1 = [v * S for v in R_POLE]
    for xx in range(px0, px1):
        t = (xx - px0) / max(1, px1 - px0 - 1)
        shade = 0.55 + 0.45 * math.sin(t * math.pi)
        d.line([xx, py0, xx, py1], fill=(int(120 * shade), int(84 * shade), int(58 * shade)))
    tx0, ty0, tx1, ty1 = [v * S for v in R_TIP]
    d.rectangle([tx0, ty0, tx1, ty1], fill=(196, 150, 60))
    img = img.resize((128, 128), Image.LANCZOS).filter(ImageFilter.SMOOTH)
    img.save(os.path.join(OUT, "texpages", PAGE))


def model():
    m = A.Model()
    H = 34.0                       # Masthoehe
    A.cylinder(m, (0, 0, 0), (0, H, 0), 0.9, R_POLE, 6, R_POLE)
    A.cylinder(m, (0, H, 0), (0, H + 1.8, 0), 1.5, R_TIP, 6, R_TIP)
    # Tuch 18 x 12 (3:2), vier Streifen, gewellt (z-Versatz), vom Mast nach +x
    W, Hc, N = 18.0, 12.0, 4
    top = H - 0.8
    xs = [W * k / N for k in range(N + 1)]
    zs = [2.2 * math.sin(k / N * math.pi * 1.4) for k in range(N + 1)]
    cx0, cy0, cx1, cy1 = R_CLOTH
    for k in range(N):
        a0, a1 = xs[k], xs[k + 1]
        z0, z1 = zs[k], zs[k + 1]
        droop0, droop1 = 0.4 * k, 0.4 * (k + 1)      # Tuch haengt aussen leicht durch
        v = [(a0 + 0.9, top - Hc - droop0, z0), (a1 + 0.9, top - Hc - droop1, z1), (a1 + 0.9, top - droop1, z1), (a0 + 0.9, top - droop0, z0)]
        u0 = cx0 + (cx1 - cx0) * k / N; u1 = cx0 + (cx1 - cx0) * (k + 1) / N
        uv = [(u0, cy1), (u1, cy1), (u1, cy0), (u0, cy0)]
        ids = [m.p(q) for q in v]
        uvn = [(uu / A.SZ, vv / A.SZ) for (uu, vv) in uv]
        # beide Seiten (Vorder- und Rueckseite mit gespiegelter Wicklung)
        m.pol.append((ids[0], ids[1], ids[2], uvn[0], uvn[1], uvn[2]))
        m.pol.append((ids[0], ids[2], ids[3], uvn[0], uvn[2], uvn[3]))
        m.pol.append((ids[0], ids[2], ids[1], uvn[0], uvn[2], uvn[1]))
        m.pol.append((ids[0], ids[3], ids[2], uvn[0], uvn[3], uvn[2]))
    return m


if __name__ == "__main__":
    os.makedirs(os.path.join(OUT, "misc"), exist_ok=True); os.makedirs(os.path.join(OUT, "texpages"), exist_ok=True)
    texture()
    open(os.path.join(OUT, "misc", "scavflag.pie"), "w", encoding="latin-1", newline="").write(model().text())
    print("Scav-Flagge: misc/scavflag.pie + %s" % PAGE)
