"""glanzlib.py - gemeinsame Werkzeuge fuer Glanzkarten (SPECULARMAP) und Normalenkarten (NORMALMAP), Wunsch 20.11.:
"Die Specularmaps der Solarpanele deutlich kraeftiger machen (die Normalmaps auch), dass man deutliche Sonnenreflexionen sehen kann.
Ebenso aber ein kleines bisschen weniger, bei den Python und anderen Metallruempfen und auch sehr vielen Gebaeuden."

Engine (tcmask*.frag): Glanz = Sonne x Glanzkarte(rot) x breite Keule; ab 0,75 zusaetzlich ein scharfer Spiegelreflex (MOD 20.11.).
Normalenkarten: Tangentenraum, "gruen oben" (OpenGL), aus der Bildzeile gesehen y nach unten -> n = (-dh/dx, +dh/dy, 1).
Alle Groessen sind auf die Original-Aufloesung 256 bezogen (die Seiten sind meist 4x hochgerechnet), damit die Wirkung auf 256er, 512er
und 1024er Seiten gleich ist."""
import numpy as np
import cv2


def to_float(img):
    """PIL-Bild -> (rgb 0..1, alpha 0..1 oder None)"""
    a = np.asarray(img.convert("RGBA")).astype(np.float32) / 255.0
    alpha = a[..., 3] if img.mode in ("RGBA", "LA", "P") and (a[..., 3] < 0.999).any() else None
    return a[..., :3], alpha


def luminance(rgb):
    return 0.299 * rgb[..., 0] + 0.587 * rgb[..., 1] + 0.114 * rgb[..., 2]


def saturation(rgb):
    mx = rgb.max(axis=2); mn = rgb.min(axis=2)
    return np.where(mx > 1e-3, (mx - mn) / np.maximum(mx, 1e-3), 0.0)


def blur(x, sigma):
    if sigma <= 0.05:
        return x
    return cv2.GaussianBlur(x.astype(np.float32), (0, 0), sigma, borderType=cv2.BORDER_REFLECT)


def scale_of(shape):
    """Bildpunkte je Original-Bildpunkt (256er-Seite = 1; hoechstens 4 - groessere Seiten haben feinere eigene Zeichnung)"""
    return min(4.0, max(shape[0], shape[1]) / 256.0)


def roughness(lum, f):
    """oertliche Unruhe der Helligkeit (Beton, Rost, Schmutz) 0..1 - glatte Bleche ~0"""
    m = blur(lum, 1.2 * f)
    v = blur((lum - m) ** 2, 1.2 * f)
    return np.clip(np.sqrt(np.maximum(v, 0)) / 0.07, 0.0, 1.0)


def height_from_lum(lum, f, fine=0.55, coarse=5.0):
    """Hoehenfeld aus der Helligkeit: Bandpass (Fugen/Kanten/Nieten), auf eine robuste Streuung normiert, -1..1"""
    h = blur(lum, fine * f) - blur(lum, coarse * f)
    s = float(np.percentile(np.abs(h), 95)) + 1e-4
    return np.clip(h / s, -1.5, 1.5)


def normal_from_height(h, strength, f):
    """Hoehenfeld -> Normalenkarte (uint8 RGB). strength = Neigung je Einheit Hoehenaenderung ueber einen Original-Bildpunkt"""
    gx = cv2.Sobel(h.astype(np.float32), cv2.CV_32F, 1, 0, ksize=3) / 8.0
    gy = cv2.Sobel(h.astype(np.float32), cv2.CV_32F, 0, 1, ksize=3) / 8.0
    k = strength * f   # Gradient je Feinpunkt -> je Original-Bildpunkt
    n = np.stack([-gx * k, gy * k, np.ones_like(gx)], -1)
    n /= np.linalg.norm(n, axis=-1, keepdims=True)
    return np.clip(n * 127.5 + 127.5, 0, 255).astype(np.uint8)


def fill_transparent(rgb, alpha):
    """Farbe unter durchsichtigen Stellen vom naechsten sichtbaren Punkt (keine Raender in den Karten)"""
    if alpha is None:
        return rgb
    vis = (alpha > 0.5).astype(np.uint8)
    if vis.all() or not vis.any():
        return rgb
    _, lab = cv2.distanceTransformWithLabels(1 - vis, cv2.DIST_L2, 5, labelType=cv2.DIST_LABEL_PIXEL)
    ys, xs = np.nonzero(vis)
    idx = np.zeros(lab.max() + 1, np.int64)
    idx[lab[ys, xs]] = ys * rgb.shape[1] + xs
    flat = rgb.reshape(-1, 3)
    return flat[idx[lab]].reshape(rgb.shape)


def metal_spec(rgb, f, lo, hi, paint_lo, paint_hi, rough_cut=0.55, bright_lo=0.12, bright_span=0.55):
    """Glanzkarte 0..1 fuer Metall-/Bauwerksseiten:
       - unbunte Flaechen = Metall: lo..hi je nach Helligkeit, raue Stellen (Beton, Rost) gedaempft,
       - farbige Lackflaechen: paint_lo..paint_hi,
       - dunkle Fugen und Schatten matt."""
    lum = luminance(rgb)
    sat = saturation(rgb)
    metal = np.clip(1.0 - sat / 0.32, 0.0, 1.0)
    bright = np.clip((lum - bright_lo) / bright_span, 0.0, 1.0)
    shine = lo + (hi - lo) * bright
    paint = paint_lo + (paint_hi - paint_lo) * lum
    s = paint * (1.0 - metal) + shine * metal
    r = roughness(lum, f)
    s *= 1.0 - rough_cut * r
    s *= np.clip((lum - 0.05) / 0.12, 0.0, 1.0)
    return np.clip(blur(s, 0.5 * f), 0.0, 1.0)


def save_gray(path, s):
    from PIL import Image
    v = (np.clip(s, 0, 1) * 255 + 0.5).astype(np.uint8)
    Image.fromarray(np.stack([v, v, v], -1), "RGB").save(path, optimize=True)


def save_rgb(path, n):
    from PIL import Image
    Image.fromarray(n, "RGB").save(path, optimize=True)


def lit_preview(rgb, spec, nrm, light=(-0.5, 0.55, 0.67)):
    """flache Vorschau wie im Spiel (Sonne schraeg von links oben, Blick senkrecht): Umgebung + Licht + Glanz + Spiegelreflex"""
    L = np.array(light, np.float32); L /= np.linalg.norm(L)
    V = np.array((0, 0, 1), np.float32)
    H = (L + V); H /= np.linalg.norm(H)
    n = nrm.astype(np.float32) / 127.5 - 1.0
    ndl = np.clip(n @ L, 0, 1)
    ndh = np.clip(n @ H, -1, 1)
    g = np.exp(-(np.arccos(ndh) / 0.33) ** 2)
    mirror = np.clip((spec - 0.75) * 4.0, 0, 1)
    gm = 2.2 * mirror * np.exp(-(np.arccos(ndh) / 0.11) ** 2)
    out = rgb * 0.55 + rgb * ndl[..., None] * 0.65 + ((g * spec + gm) * ndl)[..., None] * 0.9
    return np.clip(out, 0, 1)


def half(img_arr):
    """auf halbe Groesse (Karten brauchen nicht die volle Aufloesung - spart Platz im Paket)"""
    h, w = img_arr.shape[:2]
    return cv2.resize(img_arr, (max(1, w // 2), max(1, h // 2)), interpolation=cv2.INTER_AREA)


def link_maps(path, maps, overwrite=False):
    """Traegt in den Kopf einer PIE-Datei (vor LEVELS) zu jeder TEXTURE-Zeile, deren Seite in maps steht, die Karten ein:
    maps = {Texturseite: (Normalenkarte oder None, Glanzkarte oder None)}. Je Kachelsatz (Zahl nach TEXTURE) eine Zeile.
    Reihenfolge im Kopf: TEXTURE/TCMASK ..., alle NORMALMAP, dann alle SPECULARMAP (PIE 2/3 verlangen NORMALMAP vor SPECULARMAP).
    Vorhandene Karten bleiben (ausser overwrite). Rueckgabe: geaendert?"""
    t = open(path, encoding="latin-1").read()
    lines = t.split("\n")
    lv = next((i for i, l in enumerate(lines) if l.startswith("LEVELS")), None)
    if lv is None:
        return False
    head, rest = lines[:lv], lines[lv:]
    tex = [l.split() for l in head if l.startswith("TEXTURE")]
    if not tex:
        return False
    def ts_of(l):
        p = l.split()
        return p[1] if len(p) > 1 else "0"
    nl = [l for l in head if l.startswith("NORMALMAP")]
    sl = [l for l in head if l.startswith("SPECULARMAP")]
    changed = False
    for parts in tex:
        if len(parts) < 3 or parts[2] not in maps:
            continue
        ts, (nm, sm) = parts[1], maps[parts[2]]
        if nm:
            if overwrite:
                nl = [l for l in nl if ts_of(l) != ts]
            if all(ts_of(l) != ts for l in nl):
                nl.append("NORMALMAP %s %s" % (ts, nm)); changed = True
        if sm:
            if overwrite:
                sl = [l for l in sl if ts_of(l) != ts]
            if all(ts_of(l) != ts for l in sl):
                sl.append("SPECULARMAP %s %s" % (ts, sm)); changed = True
    base = [l for l in head if not l.startswith(("NORMALMAP", "SPECULARMAP"))]
    k = max(i for i, l in enumerate(base) if l.startswith(("TEXTURE", "TCMASK"))) + 1
    new = base[:k] + nl + sl + base[k:]
    if new == head and not changed:
        return False
    open(path, "w", encoding="latin-1", newline="").write("\n".join(new + rest))
    return True


def make_maps(src_png, out_dir, name_base, spec_kw, nstrength, fine=0.7):
    """Glanz- und Normalenkarte einer Texturseite (halbe Groesse) nach out_dir/<name_base>_sm.png / _nm.png; Rueckgabe (nm, sm) Dateinamen"""
    import os
    from PIL import Image
    im = Image.open(src_png)
    rgb, alpha = to_float(im)
    rgb = fill_transparent(rgb, alpha)
    f = scale_of(rgb.shape)
    spec = metal_spec(rgb, f, **spec_kw)
    h = height_from_lum(luminance(rgb), f, fine=fine)
    nrm = normal_from_height(h, nstrength, f)
    nm, sm = name_base + "_nm.png", name_base + "_sm.png"
    save_rgb(os.path.join(out_dir, nm), half(nrm))
    save_gray(os.path.join(out_dir, sm), half(spec.astype(np.float32)))
    return nm, sm
