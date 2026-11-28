"""scavtip.py - (19.11. 15:17 "Beim grauen Schild der Scavengers fehlt unten die Spitze") Das Nutzerbild endet unten am Bildrand,
die Spitze des Schilds ist abgeschnitten (unten 450 px breit gerade abgeschnitten, unterste Rahmenplatten angeschnitten).

Ergaenzung: neuer Umriss = gemessener Rand bis kurz ueber dem Schnitt, dann weich (kubisch) in eine stumpfe Spitze in der Mitte,
deren Flanken parallel zur V-Kante der inneren Platte laufen (Rahmen gleich breit wie an den Seiten). Der Rahmen im neuen Bereich wird
aus dem Rahmen weiter oben "heruntergeschoben": jeder Bildpunkt nimmt die Farbe des Rahmens im gleichen Abstand zum Rand, aber
SHIFT Bildpunkte weiter oben entlang des Randes (Rost, Kanten, Glanz bleiben echt). Die innere Platte (oberhalb der V-Kante) bleibt.
extend(rgba) -> (rgba_neu, (ox, oy), info)  mit ox/oy = Versatz des Originals im neuen, quadratischen Bild."""
import numpy as np
from PIL import Image, ImageDraw
from scipy import ndimage as ndi

Y_KEEP = 1268        # bis hier bleibt der Rand des Originals unveraendert
Y_JOIN = 1300        # ab hier laeuft der neue Umriss
V_TIP = (676.0, 1338.0)   # Spitze der V-Kante der inneren Platte (Original)
V_SLOPE = 2.58       # dx/dy der V-Kante
BAND_W = 76.0        # Rahmenbreite (senkrecht zum Rand)
SHIFT = 300.0        # wie weit der Rahmen von oben "heruntergeschoben" wird (Bogenlaenge)


def _edge(al, y, side):
    xs = np.nonzero(al[int(y)] > 128)[0]
    return float(xs.min() if side < 0 else xs.max())


def _outline(al):
    """Linker und rechter Umriss (Polylinie von oben nach unten bis zur Spitze), Spitze, Mitte"""
    cx = V_TIP[0]
    tip_y = V_TIP[1] + BAND_W * np.sqrt(1 + V_SLOPE ** 2) / V_SLOPE
    sides = {}
    for side in (-1, 1):
        ys = np.arange(700, Y_JOIN + 1, 2.0)
        xs = np.array([_edge(al, y, side) for y in ys])
        s0 = np.polyfit(ys[-12:], xs[-12:], 1)[0]                     # Steigung am Anschluss
        p0 = np.array([xs[-1], ys[-1]]); p1 = np.array([cx, tip_y])
        L = np.linalg.norm(p1 - p0)
        t0 = np.array([s0, 1.0]); t0 /= np.linalg.norm(t0)
        t1 = np.array([-side * V_SLOPE, 1.0]); t1 /= np.linalg.norm(t1)
        u = np.linspace(0, 1, 120)[1:, None]
        h00 = 2 * u ** 3 - 3 * u ** 2 + 1; h10 = u ** 3 - 2 * u ** 2 + u; h01 = -2 * u ** 3 + 3 * u ** 2; h11 = u ** 3 - u ** 2
        curve = h00 * p0 + h10 * L * t0 + h01 * p1 + h11 * L * t1
        sides[side] = np.vstack([np.c_[xs, ys], curve])
    return sides, cx, tip_y


def extend(img, pad=24):
    img = np.asarray(img).astype(np.float32)
    H, W = img.shape[:2]
    al = img[..., 3]
    sides, cx, tip_y = _outline(al)
    newH = int(np.ceil(tip_y)) + 4
    E = max(W, newH + 2 * pad)
    ox, oy = (E - W) // 2, pad
    # neue Maske: Original bis Y_KEEP, darunter das Polygon aus beiden Umrissen (4-fach ueberabgetastet fuer weiche Kanten)
    SS = 4
    poly = [(x, y) for x, y in sides[-1] if y >= Y_KEEP - 40] + [(x, y) for x, y in sides[1][::-1] if y >= Y_KEEP - 40]
    m = Image.new("L", (W * SS, newH * SS), 0)
    ImageDraw.Draw(m).polygon([((x + 0.5) * SS, (y + 0.5) * SS) for x, y in poly], fill=255)
    m = np.asarray(m.resize((W, newH), Image.BOX)).astype(np.float32)
    newal = np.zeros((newH, W), np.float32)
    newal[:min(H, newH)] = al[:min(H, newH)]
    yy = np.arange(newH)[:, None]
    newal = np.where(yy < Y_KEEP, newal, m)
    # Bereich, der neu gemalt wird: unterhalb Y_KEEP und ausserhalb (unterhalb) der V-Kante der inneren Platte
    xx = np.arange(W)[None, :].astype(np.float32)
    v_y = V_TIP[1] - np.abs(xx - cx) / V_SLOPE                          # V-Kante: y in Abhaengigkeit von x
    below_v = yy > v_y + 2
    rep = (yy >= Y_KEEP) & below_v & (newal > 0)
    # Rand-Polylinien mit Bogenlaenge, fuer jeden neuen Bildpunkt: naechster Randpunkt, Abstand, Quelle weiter oben
    out = np.zeros((newH, W, 4), np.float32)
    src = np.zeros((newH, W, 4), np.float32); src[:min(H, newH)] = img[:min(H, newH)]
    out[:] = src
    out[..., 3] = newal
    py, px = np.nonzero(rep)
    from scipy.spatial import cKDTree
    res = np.zeros((len(py), 4), np.float32)
    for side in (-1, 1):
        P = sides[side]
        seg = np.diff(P, axis=0); sl = np.linalg.norm(seg, axis=1); s = np.r_[0, np.cumsum(sl)]
        # dichte Abtastung der Polylinie
        dense_s = np.arange(0, s[-1], 0.5)
        dense = np.c_[np.interp(dense_s, s, P[:, 0]), np.interp(dense_s, s, P[:, 1])]
        tan = np.gradient(dense, axis=0); tan /= np.linalg.norm(tan, axis=1, keepdims=True) + 1e-9
        nrm = np.c_[-side * tan[:, 1], side * tan[:, 0]] * -1          # nach innen zeigend
        nrm *= np.sign((cx - dense[:, 0]) * nrm[:, 0] + 1e-9)[:, None] * 0 + 1
        # Innen-Richtung pruefen: Normale soll zur Mitte zeigen
        flip = ((cx - dense[:, 0]) * nrm[:, 0]) < 0
        nrm[flip] *= -1
        sel = (px < cx) if side < 0 else (px >= cx)
        q = np.c_[px[sel], py[sel]].astype(np.float32)
        kd = cKDTree(dense)
        d, i = kd.query(q)
        sp = np.clip(dense_s[i] - SHIFT, 0, None)
        j = np.clip((sp / 0.5).astype(int), 0, len(dense) - 1)
        sx = dense[j, 0] + nrm[j, 0] * d; sy = dense[j, 1] + nrm[j, 1] * d
        for c in range(4):
            res[sel, c] = ndi.map_coordinates(img[..., c], [sy, sx], order=1, mode="nearest")
    # weicher Uebergang am oberen Rand des neuen Bereichs (Y_KEEP .. +24) und an der V-Kante (2 px)
    wy = np.clip((py - Y_KEEP) / 24.0, 0, 1)
    wv = np.clip((py - (V_TIP[1] - np.abs(px - cx) / V_SLOPE) - 2) / 3.0, 0, 1)
    w = (wy * wv)[:, None]
    keep = out[py, px, :3]
    orig_ok = (src[py, px, 3] > 200)[:, None]
    base = np.where(orig_ok, keep, res[:, :3])
    out[py, px, :3] = base * (1 - w) + res[:, :3] * w
    # Mittelnaht weich (3 Spalten)
    c = int(round(cx)); yb = int(V_TIP[1])
    out[yb:, c - 1:c + 2, :3] = ndi.uniform_filter1d(out[yb:, c - 3:c + 4, :3], 5, axis=1)[:, 2:5]
    big = np.zeros((E, E, 4), np.float32)
    big[oy:oy + newH, ox:ox + W] = out
    return big.clip(0, 255).astype(np.uint8), (ox, oy), dict(cx=cx, tip=tip_y, E=E)


if __name__ == "__main__":
    import sys
    im = Image.open(sys.argv[1]).convert("RGBA")
    o, off, info = extend(im)
    print(info, off, o.shape)
    Image.fromarray(o).save(sys.argv[2])
