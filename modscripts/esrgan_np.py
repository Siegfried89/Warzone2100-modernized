"""esrgan_np.py - Real-ESRGAN general x4v3 (SRVGGNetCompact, 0.25 dn-Mischung) in reinem numpy.
Liest NUR die Gewichte (ncnn .param/.bin, Daten) aus wz-sequences/models - kein fremder Code wird ausgefuehrt.
sr4(rgb_uint8_or_float HxWx3 0..255) -> 4x groesseres Bild float 0..255."""
import numpy as np, os, re

MODEL = "/home/claude/warzone2100/wz-sequences/models/realesr-general-x4v3-dn025.ncnn"
_W = None


def _load():
    global _W
    if _W is not None:
        return _W
    layers = []
    for line in open(MODEL + ".param"):
        p = line.split()
        if len(p) > 2 and p[0] in ("Convolution", "PReLU"):
            kv = dict(x.split("=") for x in p[6:])
            layers.append((p[0], kv))
    raw = open(MODEL + ".bin", "rb").read()
    off = 0
    out = []
    last_in = 3
    for typ, kv in layers:
        if typ == "Convolution":
            O = int(kv["0"]); n = int(kv["6"]); I = n // (O * 9)
            flag = int.from_bytes(raw[off:off + 4], "little"); off += 4
            assert flag == 0, hex(flag)
            w = np.frombuffer(raw, np.float32, n, off).reshape(O, I, 3, 3); off += 4 * n
            b = np.frombuffer(raw, np.float32, O, off); off += 4 * O
            # fuer im2col: (I*9, O) in Reihenfolge (ky, kx, I)
            out.append(("C", np.ascontiguousarray(w.transpose(2, 3, 1, 0).reshape(9 * I, O)), b.copy()))
        else:
            C = int(kv["0"])
            s = np.frombuffer(raw, np.float32, C, off); off += 4 * C
            out.append(("P", s.copy()))
    assert off == len(raw), (off, len(raw))
    _W = out
    return out


def _conv(x, w, b):
    H, W_, C = x.shape
    xp = np.pad(x, ((1, 1), (1, 1), (0, 0)), mode="edge" if C == 3 else "constant")
    cols = np.empty((H, W_, 9 * C), np.float32)
    k = 0
    for ky in range(3):
        for kx in range(3):
            cols[:, :, k * C:(k + 1) * C] = xp[ky:ky + H, kx:kx + W_]
            k += 1
    return (cols.reshape(-1, 9 * C) @ w).reshape(H, W_, -1) + b


def sr4(img):
    L = _load()
    x = np.asarray(img, np.float32) / 255.0
    H, W_ = x.shape[:2]
    h = x
    for item in L:
        if item[0] == "C":
            h = _conv(h, item[1], item[2])
        else:
            s = item[1]
            h = np.where(h > 0, h, h * s)
    # PixelShuffle 4: 48 Kanaele = 3 * 16, ncnn-Reihenfolge (c, dy, dx)
    h = h.reshape(H, W_, 3, 4, 4).transpose(0, 3, 1, 4, 2).reshape(H * 4, W_ * 4, 3)
    up = np.repeat(np.repeat(x, 4, axis=0), 4, axis=1)
    return np.clip((h + up) * 255.0, 0, 255)


if __name__ == "__main__":
    import sys, time
    from PIL import Image
    im = np.asarray(Image.open(sys.argv[1]).convert("RGB"))
    t = time.time()
    o = sr4(im)
    print("%.1fs" % (time.time() - t), o.shape)
    Image.fromarray(o.astype(np.uint8)).save(sys.argv[2])
