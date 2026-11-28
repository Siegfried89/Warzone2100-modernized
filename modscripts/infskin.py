"""infskin.py OUT - Wunsch 18.11. 20:06: "Ausserdem ist der Scavenger-Sprite-Hautton noch heller und hat noch mehr Detail als unsere 3D-Modelle."
Die Sprite-Haut (page-7-scavspr) ist hell und warm mit kraeftiger Licht-/Schattenzeichnung (Glanzlicht fast weiss-creme, Schatten orange-
braun); die 3D-Texturen hatten eine flache, rosige Haut ohne Zeichnung.
 - Fuer jede Textur der 3D-Scavenger (Modelle exbloke3d*.pie ausser NP-Soldaten und MF-Piloten) wird jedes Hautpixel neu eingefaerbt: Licht von vorn oben eingebacken
   (Normale des Modells an dieser Stelle), dazu Muskeln am Oberkoerper (Brust, Bauchmuskeln, Nabel, Schulter) und an den Oberarmen als
   Hoehenfeld - Farbe aus der Sprite-Hautpalette (Schatten -> Mittelton -> Hell -> Glanzlicht). Die vorhandene Zeichnung der Textur
   (Gesicht, Naehte) bleibt als Feinzeichnung erhalten; Augen, Mund, Haare, Kleidung werden nicht angefasst (nur Hautfarben).
 - Ebenen (alle Modelle gleich): 1 Rumpf+Kopf, 2/3 und 6/7 Ober-/Unterarme. Grundstellung blickt nach +z (die Animation dreht um 180
   Grad), hier umgerechnet auf vorn = -z, oben = +y. Koerper: Guertel y ~9, Schultern ~15, Kopf 15-21.
Laeuft NACH allen Skripten, die Infanterie-Texturen anlegen, VOR impostors.py.   infskin.py OUT"""
import sys, os, glob, re
import numpy as np
from PIL import Image
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from uvbake import uvmap
import animpose as ap
import scavbody as sb

OUT = sys.argv[1]
BD = os.path.join(OUT, "components", "bodies"); TP = os.path.join(OUT, "texpages")
L = np.array([0.35, 0.80, -0.50]); L /= np.linalg.norm(L)
# Sprite-Hautpalette (page-7-scavspr): Helligkeit -> Farbe
RAMP_S = np.array([0.30, 0.55, 0.75, 0.93, 1.10])
RAMP_C = np.array([[160, 92, 56], [214, 142, 92], [244, 190, 136], [252, 220, 174], [255, 241, 210]], float)


def bumps(p):
    """Hoehenfeld der Muskeln auf der Vorderseite des Oberkoerpers (Modellpunkt p: x, y, z) -> (h, dh/dx, dh/dy)"""
    x, y = p[..., 0], p[..., 1]
    h = np.zeros_like(x); hx = np.zeros_like(x); hy = np.zeros_like(x)
    def g(cx, cy, rx, ry, a):
        e = np.exp(-(((x - cx) / rx) ** 2 + ((y - cy) / ry) ** 2))
        return a * e, a * e * (-2 * (x - cx) / rx ** 2), a * e * (-2 * (y - cy) / ry ** 2)
    parts = [(-1.1, 13.45, 1.0, 0.62, 0.40), (1.1, 13.45, 1.0, 0.62, 0.40)]                    # Brustmuskeln
    for cy in (12.1, 11.35, 10.6):                                                            # Bauchmuskeln (3 Paare)
        parts += [(-0.5, cy, 0.40, 0.30, 0.20), (0.5, cy, 0.40, 0.30, 0.20)]
    parts += [(-2.45, 14.6, 0.70, 0.75, 0.30), (2.45, 14.6, 0.70, 0.75, 0.30)]                 # Schultern
    parts += [(0.0, 9.85, 0.16, 0.14, -0.22)]                                                 # Nabel
    for a in parts:
        dh, dx, dy = g(*a); h += dh; hx += dx; hy += dy
    return h, hx, hy


def is_skin(rgb):
    r, g, b = rgb[..., 0], rgb[..., 1], rgb[..., 2]
    gr = g / np.maximum(r, 1); bg = b / np.maximum(g, 1)
    pale = (gr < 0.885) & (r > 225) & (bg > 0.85)          # helle, rosige Glanzstellen der alten Haut
    return (r > 150) & (gr > 0.62) & ((gr < 0.84) | pale) & (bg > 0.68) & (bg < 0.96) & (r - b > 40)


def new_body(model, im, pos, nor, lid, skin):
    """(Wunsch 21.11. 00:21 "... muskuloeser ... dass man es gut beim nackten Oberkoerper sieht") Haut fuer den neuen Rumpf und die
    neuen Oberarme aus infbody.py: Licht von vorn oben UND von hinten oben (der Ruecken war einheitlich dunkel - jetzt mit Zeichnung),
    Muskeln aus scavbody.py (grosse Formen verstaerkt, feine nur hier: Bauchmuskeln, Nabel, Saegemuskel, Schluesselbein, Brustkante,
    Wirbelsaeule, Latissimus-Kante, Rinne Deltamuskel/Bizeps). Rinnen etwas dunkler, Woelbungen etwas heller. Kopf wie bisher.
    -> Helligkeit s je Texel"""
    P = np.nan_to_num(pos) / sb.K                       # Masse der Grundstellung (vor dem Ausgleich der Gesamthoehe)
    n = nor.copy()
    L1 = np.array([-0.35, 0.80, 0.50]); L1 /= np.linalg.norm(L1)      # Grundstellung blickt nach +z
    L2 = np.array([0.30, 0.72, -0.60]); L2 /= np.linalg.norm(L2)
    # Rumpf = Ebene 1 in den Rumpf-Karten der Seite (ab Zeile 144 der 256er Grundseite; Kopf und Hals liegen darueber)
    rows = (np.arange(P.shape[0]) * 256.0 / P.shape[1])[:, None]
    body = skin & (lid == 0) & (rows >= 144.0) & (rows < 256.0)
    hf = np.zeros(P.shape[:2]); g = np.zeros(P.shape)
    if body.any():
        Q = P[body]
        h1, g1 = sb.grad(lambda X: 0.6 * sb.torso_geo(X) + sb.torso_fine(X), Q)
        hf[body] = sb.torso_fine(Q); g[body] = g1
    LV = ap.levels(open(model, encoding="latin-1").read())
    T0, T1 = sb.ARM_T[0] - 0.05, sb.ARM_T[-1] + 0.03
    for li in (1, 5):
        m = skin & (lid == li)
        if not m.any(): continue
        C = LV[li]["points"][-2:] / sb.K                  # die beiden Deckel-Mitten (infbody.build_arm)
        eL = (C[1] - C[0]) / (T1 - T0)
        A0 = C[0] - eL * T0; A1 = A0 + eL
        Q = P[m]
        h1, g1 = sb.grad(lambda X: sb.arm_fine(X, A0, A1), Q)
        hf[m] = h1; g[m] = g1
    gt = g - (g * n).sum(-1, keepdims=True) * n           # Gefaelle in der Flaeche
    n2 = n - 1.7 * gt
    n2 /= np.maximum(np.linalg.norm(n2, axis=-1, keepdims=True), 1e-9)
    lam = np.clip(np.maximum(n2 @ L1, 0.94 * (n2 @ L2)) * 0.75 + 0.25, 0, 1)
    s = (0.58 + 0.58 * lam) * (1.0 - 0.30 * np.clip(-hf / 0.10, 0, 1)) * (1.0 + 0.10 * np.clip(hf / 0.08, 0, 1))
    # Kopf und Hals (und alles ohne neue Form) wie bisher: ein Licht von vorn oben
    head = ~(body | np.isin(lid, (1, 2, 5, 6)))
    s_old = 0.58 + 0.58 * np.clip((nor @ L1) * 0.75 + 0.25, 0, 1)
    return np.where(head, s_old, s), body


done = {}
for model in sorted(glob.glob(os.path.join(BD, "exbloke3d*.pie"))):
    t = open(model, encoding="latin-1").read()
    page = re.search(r"^TEXTURE \d+ (\S+)", t, re.M).group(1)
    if page in done:
        continue
    if page.startswith("page-32-npsold"):
        continue    # nur die Scavenger (der Wunsch galt ihrer Haut); NP-Soldaten und MF-Piloten tragen Tarnstoff in Hautnaehe
    path = os.path.join(TP, page)
    if not os.path.exists(path):
        continue
    im = np.asarray(Image.open(path).convert("RGBA")).astype(float)
    H, W = im.shape[:2]
    pos, nor, lid = uvmap(model, W, H)
    if len(ap.levels(t)[1]["points"]) != 12:
        # neuer Oberkoerper (infbody.py)
        rgb = im[..., :3]
        skin = is_skin(rgb) & (im[..., 3] > 128) & ~np.isnan(pos[..., 0]) & np.isin(lid, (0, 1, 2, 5, 6))
        if skin.sum() == 0:
            done[page] = 0; continue
        # einzelne dunkle Texel mitten in der Haut (alte Seite: dort lag keine Flaeche) wuerden auf dem neuen Rumpf als Punkte sitzen
        from scipy import ndimage as ndi
        hole = ~skin & ~np.isnan(pos[..., 0]) & np.isin(lid, (0, 1, 5)) & ((ndi.uniform_filter(skin.astype(float), 3) > 0.6) | (ndi.uniform_filter(skin.astype(float), 5) > 0.75))
        if hole.any():
            _, (iy, ix) = ndi.distance_transform_edt(~skin, return_indices=True)
            im[..., :3][hole] = im[..., :3][iy[hole], ix[hole]]
            rgb = im[..., :3]; skin = skin | hole
        s, body = new_body(model, im, pos, nor, lid, skin)
        # vorhandene Feinzeichnung der Seite bleibt an Kopf, Unterarmen und Haenden; Rumpf und Oberarme sind neu aufgeteilt (dort
        # laegen sonst alte Kanten quer ueber den Muskeln)
        lum = rgb.mean(-1); med = np.median(lum[skin])
        s = np.where(body | np.isin(lid, (1, 5)), s, s * np.clip(lum / med, 0.6, 1.25) ** 0.7)
        arm = skin & np.isin(lid, (1, 2, 5, 6)); body = skin & body
        if arm.sum() > 50 and body.sum() > 50:
            f = float(np.median(s[arm]) / max(np.median(s[body]), 1e-6))
            s = np.where(body, s * np.clip(f, 1.0, 1.35), s)
        col = np.stack([np.interp(s, RAMP_S, RAMP_C[:, c]) for c in range(3)], -1)
        out = im.copy()
        out[..., :3][skin] = col[skin]
        rest = is_skin(rgb) & (im[..., 3] > 128) & ~skin
        if rest.any():
            from scipy import ndimage as ndi
            _, (iy, ix) = ndi.distance_transform_edt(~skin, return_indices=True)
            out[..., :3][rest] = out[..., :3][iy[rest], ix[rest]]
        Image.fromarray(np.clip(out, 0, 255).astype(np.uint8), "RGBA").save(path)
        done[page] = int(skin.sum())
        continue
    # die Ebenen liegen im Modell um 180 Grad gedreht (Grundstellung blickt nach +z, die Animation dreht sie nach vorn = -z)
    pos[..., 0] *= -1; pos[..., 2] *= -1; nor[..., 0] *= -1; nor[..., 2] *= -1
    rgb = im[..., :3]
    skin = is_skin(rgb) & (im[..., 3] > 128) & ~np.isnan(pos[..., 0]) & np.isin(lid, (0, 1, 2, 5, 6))
    if skin.sum() == 0:
        done[page] = 0; continue
    n = nor.copy()
    # Muskeln: nur Oberkoerper-Vorderseite (Ebene 1, Normale nach vorn, unterhalb des Halses)
    tor = skin & (lid == 0) & (nor[..., 2] < -0.35) & (pos[..., 1] < 14.6)
    p = np.nan_to_num(pos)
    h, hx, hy = bumps(p)
    k = tor[..., None].astype(float)
    n = n - k * np.stack([hx, hy, np.zeros_like(hx)], -1) * 1.3
    n /= np.maximum(np.linalg.norm(n, axis=-1, keepdims=True), 1e-9)
    lam = np.clip((n @ L) * 0.75 + 0.25, 0, 1)                       # weiches Licht (auch die Seiten bekommen etwas)
    ao = 1.0 - 0.22 * tor * np.clip(-h / 0.22, 0, 1)                  # Nabel dunkler
    s = (0.58 + 0.58 * lam) * ao
    # vorhandene Feinzeichnung (Helligkeit gegen den Median der Haut) bleibt
    lum = rgb.mean(-1); med = np.median(lum[skin])
    s = s * np.clip(lum / med, 0.6, 1.25) ** 0.7
    # (Wunsch 20.11. 02:13 "Bei der Scavenger-Infanterie ist der Arm jetzt gut in der Helligkeit. Aber warum der Koerper nicht?"): der
    # Rumpf lag mit seiner Vorderseite schraeger zum eingebackenen Licht als die Arme und hatte dazu die Muskel-Schatten -> dunkler.
    # Haut des Rumpfs (Ebene 1 unterhalb des Halses) jetzt im Mittel so hell wie die Arme
    arm = skin & np.isin(lid, (1, 2, 5, 6))
    body = skin & (lid == 0) & (pos[..., 1] < 14.6)
    if arm.sum() > 50 and body.sum() > 50:
        f = float(np.median(s[arm]) / max(np.median(s[body]), 1e-6))
        s = np.where(body, s * np.clip(f, 1.0, 1.35), s)
    col = np.stack([np.interp(s, RAMP_S, RAMP_C[:, c]) for c in range(3)], -1)
    out = im.copy()
    out[..., :3][skin] = col[skin]
    # Hautpixel ausserhalb der Modellflaechen (Raender, ungenutzte Stellen): Farbe des naechsten neu gefaerbten Pixels, damit beim
    # Filtern an den Naehten keine alte Farbe durchscheint
    rest = is_skin(rgb) & (im[..., 3] > 128) & ~skin
    if rest.any():
        from scipy import ndimage as ndi
        _, (iy, ix) = ndi.distance_transform_edt(~skin, return_indices=True)
        out[..., :3][rest] = out[..., :3][iy[rest], ix[rest]]
    Image.fromarray(np.clip(out, 0, 255).astype(np.uint8), "RGBA").save(path)
    done[page] = int(skin.sum())
print("Infanterie-Haut wie die Sprites (heller, mit Licht und Muskeln): %d Texturen, %d Hautpixel" % (len([v for v in done.values() if v]), sum(done.values())))
