"""fmvsr.py - (19.11.) Zwischensequenz-Bilder sauber und scharf: zeitliches Entrauschen (Nachbarbilder per optischem Fluss
ausgerichtet und gewichtet gemittelt) + 4-fach-Hochrechnung mit Real-ESRGAN (esrgan_np, nur Gewichte als Daten gelesen).
Die echte 3D-Bewegung bleibt genau wie im Video (kein Verbiegen eines Standbilds). Ergebnisse werden zwischengespeichert
(fmv_src/sr_cache), weil die Hochrechnung einige Sekunden je Bild braucht."""
import os, hashlib, json
import numpy as np
import cv2
import esrgan_np

HERE = os.path.dirname(os.path.abspath(__file__))
CACHE = os.path.join(HERE, "fmv_src", "sr_cache")


def _flow():
    d = cv2.DISOpticalFlow_create(cv2.DISOPTICAL_FLOW_PRESET_MEDIUM)
    return d


def denoise(frames, t, radius=1, sigma=9.0):
    """Bild t entrauschen: Nachbarn t-radius..t+radius auf t ausgerichtet (DIS-Fluss), je Pixel nach Uebereinstimmung gewichtet"""
    I = frames[t].astype(np.float32)
    g0 = cv2.cvtColor(np.clip(I, 0, 255).astype(np.uint8), cv2.COLOR_RGB2GRAY)
    acc = I.copy(); wsum = np.ones(I.shape[:2], np.float32)
    D = _flow()
    H, W = g0.shape
    gx, gy = np.meshgrid(np.arange(W, dtype=np.float32), np.arange(H, dtype=np.float32))
    for k in range(-radius, radius + 1):
        n = t + k
        if k == 0 or n < 0 or n >= len(frames):
            continue
        J = frames[n].astype(np.float32)
        g1 = cv2.cvtColor(np.clip(J, 0, 255).astype(np.uint8), cv2.COLOR_RGB2GRAY)
        fl = D.calc(g0, g1, None)
        Jw = cv2.remap(J, gx + fl[..., 0], gy + fl[..., 1], cv2.INTER_LINEAR, borderMode=cv2.BORDER_CONSTANT)
        diff = cv2.GaussianBlur(np.abs(Jw - I).mean(axis=2), (0, 0), 1.0)
        w = np.exp(-(diff / sigma) ** 2) * (0.85 if abs(k) == 1 else 0.5)
        acc += Jw * w[..., None]; wsum += w
    return acc / wsum[..., None]


def sr(img):
    """4-fach hochrechnen (float 0..255)"""
    return esrgan_np.sr4(np.clip(img, 0, 255))


def cached(name, params, fn):
    """fn() -> Liste von float/uint8-Bildern; Ergebnis (uint8) unter name+Hash der Parameter speichern"""
    os.makedirs(CACHE, exist_ok=True)
    h = hashlib.md5(json.dumps(params, sort_keys=True).encode()).hexdigest()[:10]
    p = os.path.join(CACHE, "%s_%s.npz" % (name, h))
    if os.path.exists(p):
        return list(np.load(p)["a"])
    res = [np.clip(r, 0, 255).astype(np.uint8) for r in fn()]
    np.savez_compressed(p, a=np.stack(res))
    return res
