"""fmvhd.py - Hilfen fuer schaerfere Fraktionssymbole (Wunsch 17.11. 22:56): die Videos der Zwischensequenzen sind nur 320 x 240, von
Wzpedia gibt es aber Standbilder der Original-Renderings (640 x 512 / 720 x 576, Ordner fmv_src/). Ein Standbild zeigt eine Stellung
des Videos; es wird auf das Video ausgerichtet (Massstab x/y + Versatz, Kreuzkorrelation) und dann in jedem Videobild ueberall dort
eingesetzt, wo das Bild mit dieser Stellung uebereinstimmt (ruhende Teile = scharf aus dem Standbild, bewegte Teile = aus dem Video,
hochgerechnet). Farben des Videos werden an das Standbild angeglichen, damit keine Naehte entstehen."""
import subprocess
import numpy as np
from PIL import Image, ImageFilter
from scipy import ndimage as ndi

W, H = 320, 240


def grab(path, first, count):
    sel = "select='gte(n,%d)*lt(n,%d)'" % (first, first + count)
    raw = subprocess.run(["ffmpeg", "-v", "error", "-i", path, "-vf", sel, "-vsync", "0", "-f", "rawvideo", "-pix_fmt", "rgb24", "-"],
                         capture_output=True).stdout
    n = len(raw) // (W * H * 3)
    assert n > 0, path
    return np.frombuffer(raw[:n * W * H * 3], np.uint8).reshape(n, H, W, 3).astype(np.float32)


def load_still(path):
    return np.asarray(Image.open(path).convert("RGB")).astype(np.float32)


def _resize(a, w, h):
    return np.dstack([np.asarray(Image.fromarray(a[..., c]).resize((w, h), Image.LANCZOS)) for c in range(a.shape[2])])


def _ncc_best(ref_l, img_l):
    """beste Verschiebung von img (kleiner/gleich) in ref, normierte Kreuzkorrelation ueber FFT; liefert (score, dy, dx)"""
    R = ref_l - ref_l.mean(); I = img_l - img_l.mean()
    H_, W_ = R.shape
    h, w = I.shape
    P = np.zeros((H_ + h, W_ + w)); P[:H_, :W_] = R
    Q = np.zeros_like(P); Q[:h, :w] = I
    c = np.fft.irfft2(np.fft.rfft2(P) * np.conj(np.fft.rfft2(Q)), s=P.shape)
    k = np.unravel_index(np.argmax(c), c.shape)
    dy, dx = k
    if dy > H_: dy -= P.shape[0]
    if dx > W_: dx -= P.shape[1]
    return c[k] / (np.linalg.norm(R) * np.linalg.norm(I) + 1e-9), dy, dx


def register(still, ref, sx_range=(0.40, 0.60), sy_range=(0.40, 0.60), step=0.01):
    """Abbildung Standbild -> Video: video = still * (sx, sy) + (ox, oy). Grobe Suche, dann fein."""
    ref_l = ref.mean(axis=2)
    best = (-1, 0, 0, 0, 0)
    def tryit(sx, sy):
        nonlocal best
        w, h = int(round(still.shape[1] * sx)), int(round(still.shape[0] * sy))
        if w < 8 or h < 8: return
        img = _resize(still, w, h).mean(axis=2)
        # Ausschnitt: nur die Mitte des Standbilds (Raender sind schwarz und wuerden die Suche verwaschen)
        sc, dy, dx = _ncc_best(ref_l, img)
        if sc > best[0]:
            best = (sc, sx, sy, dx, dy)
    for sx in np.arange(sx_range[0], sx_range[1] + 1e-9, step):
        for sy in np.arange(sy_range[0], sy_range[1] + 1e-9, step):
            tryit(sx, sy)
    sc, sx0, sy0, _, _ = best
    for sx in np.arange(sx0 - step, sx0 + step + 1e-9, step / 5):
        for sy in np.arange(sy0 - step, sy0 + step + 1e-9, step / 5):
            tryit(sx, sy)
    sc, sx, sy, dx, dy = best
    w, h = int(round(still.shape[1] * sx)), int(round(still.shape[0] * sy))
    return dict(score=sc, sx=w / still.shape[1], sy=h / still.shape[0], ox=float(dx), oy=float(dy))


def warp_still(still, reg, box, U):
    """Standbild in die Arbeitsflaeche (Videoausschnitt box = x0, y0, x1, y1, U-fach) abbilden"""
    x0, y0, x1, y1 = box
    Wc, Hc = (x1 - x0) * U, (y1 - y0) * U
    # Arbeitspixel (cx, cy) -> Video (x0 + (cx + .5)/U - .5, ...) -> Standbild ((v - o)/s)
    a = 1.0 / (U * reg["sx"]); b = (x0 - reg["ox"]) / reg["sx"]      # Pillow rechnet mit Pixelmitten
    d = 1.0 / (U * reg["sy"]); e = (y0 - reg["oy"]) / reg["sy"]
    im = Image.fromarray(np.clip(still, 0, 255).astype(np.uint8), "RGB")
    out = im.transform((Wc, Hc), Image.AFFINE, (a, 0, b, 0, d, e), resample=Image.BICUBIC)
    return np.asarray(out).astype(np.float32)


def still_at_video(still, reg):
    """Standbild auf Videogroesse (fuer Farbabgleich / Vergleich)"""
    return warp_still(still, reg, (0, 0, W, H), 1)


def color_fit(src, dst, mask):
    """Verstaerkung je Kanal src -> dst (ohne Versatz: Schwarz bleibt Schwarz, sonst entsteht ein grauer Schleier um das Logo)"""
    gains = []
    for c in range(3):
        x = src[..., c][mask]; y = dst[..., c][mask]
        gains.append(float(np.dot(x, y) / max(np.dot(x, x), 1e-6)))
    def f(img):
        return np.clip(img * np.array(gains, np.float32), 0, 255)
    return f


def upscale(rgb, U):
    im = Image.fromarray(np.clip(rgb, 0, 255).astype(np.uint8), "RGB")
    big = im.resize((im.width * U, im.height * U), Image.LANCZOS)
    big = big.filter(ImageFilter.UnsharpMask(radius=1.5, percent=55, threshold=3))
    return np.asarray(big).astype(np.float32)


def guided(frames, ref, still, reg, box, U=2, thr=26.0, pre=1.0, masks=None):
    """frames: Videobilder (float, H x W x 3). ref: Videobild, das der Stellung des Standbilds entspricht.
    Liefert Liste der zusammengesetzten Bilder (Arbeitsflaeche, U-fach); masks (Liste) bekommt je Bild den Anteil des Standbilds."""
    x0, y0, x1, y1 = box
    sv = warp_still(still, reg, (0, 0, ref.shape[1], ref.shape[0]), 1)
    lum = ref.max(axis=2)
    m = (lum > 20) & (sv.max(axis=2) > 20)
    vid2still = color_fit(ref, sv, m) if m.sum() > 200 else (lambda a: a)
    hs = warp_still(still, reg, box, U)
    refb = ndi.gaussian_filter(ref, (pre, pre, 0))
    out = []
    for f in frames:
        fc = vid2still(f)
        d = np.abs(ndi.gaussian_filter(f, (pre, pre, 0)) - refb).max(axis=2)
        mk = np.clip(1.0 - d / thr, 0, 1)
        mk = ndi.minimum_filter(mk, 3)                       # an bewegten Kanten lieber Video
        mk = mk[y0:y1, x0:x1]
        mkU = np.asarray(Image.fromarray((mk * 255).astype(np.uint8)).resize(((x1 - x0) * U, (y1 - y0) * U), Image.BILINEAR)).astype(np.float32) / 255
        mkU = ndi.gaussian_filter(mkU, U * 0.7)[..., None]
        up = upscale(fc[y0:y1, x0:x1], U)
        out.append(mkU * hs + (1 - mkU) * up)
        if masks is not None: masks.append(mkU[..., 0])
    return out
