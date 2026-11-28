"""tracks.py OUT -> Fahrspuren (Wunsch 18.11. 15:22 "Alle Fahrzeuge hinterlassen Fahrspuren"; 16:24: mit den WZ-Kettenabdruecken): Textur page-1360-tracks.png und drei flache
Spur-Stuecke (effects/modtrack_tank.pie, modtrack_half.pie, modtrack_tyre.pie), die die Engine (modtracks) hinter Ketten-, Halbketten- und
Radfahrzeugen auf den Boden legt und langsam verblassen laesst. Das Stueck liegt in der x-z-Ebene: x = quer (-50..50), z = laengs
(-50..50), 100 = eine Musterlaenge (Engine skaliert auf Spurbreite x Abschnittslaenge). Alpha = Eindrucktiefe (Engine mischt dunkel)."""
import sys, os, math
import numpy as np
from PIL import Image
from scipy import ndimage as ndi

PAGE = "page-1360-tracks.png"
N = 256
rng = np.random.default_rng(1360)


def soft_edges(w, edge):
    x = np.linspace(0, 1, w)
    e = np.clip(np.minimum(x, 1 - x) / edge, 0, 1)
    return e * e * (3 - 2 * e)


def tread(w, bars, bar_w, rim, deep, center_gap=False):
    """Kettenabdruck: Querstege (Greifer) als tiefe Rillen, zwei Kantenlinien, leichtes Krumel-Rauschen; v nahtlos"""
    v = (np.arange(N) + 0.5) / N
    ph = (v * bars) % 1.0
    bar = np.clip(1.25 - np.abs(ph - 0.5) / bar_w, 0, 1) ** 0.6                    # Steg mittig je Periode (klare Kante)
    x = np.linspace(0, 1, w)
    rimline = np.exp(-((x - rim) / 0.05) ** 2) + np.exp(-((x - (1 - rim)) / 0.05) ** 2)
    noise = ndi.gaussian_filter(rng.random((N, w)), (1.2, 1.0), mode="wrap")
    noise = (noise - noise.min()) / (noise.max() - noise.min())
    a = 0.42 + deep * bar[:, None] + 0.18 * rimline[None, :] + 0.16 * (noise - 0.5)
    if center_gap:
        # Fuehrungszaehne in der Mitte: der Steg ist dort unterbrochen (heller Mittelstreifen wie bei echten Panzerketten)
        gap = np.exp(-((x - 0.5) / 0.045) ** 2)
        a -= (deep * 0.85) * bar[:, None] * gap[None, :]
    a *= soft_edges(w, 0.12)[None, :]
    return np.clip(a, 0, 1)


def tyre(w):
    """Reifenspur: schmal, feines Profil (schraege Rillen im Wechsel), weiche Raender"""
    v = (np.arange(N) + 0.5) / N
    x = np.linspace(0, 1, w)
    X, V = np.meshgrid(x, v)
    zig = ((V * 32 + np.where(X < 0.5, X, 1 - X) * 1.6) % 1.0)
    groove = np.clip(1 - np.abs(zig - 0.5) / 0.18, 0, 1)
    noise = ndi.gaussian_filter(rng.random((N, w)), (1.0, 0.8), mode="wrap")
    noise = (noise - noise.min()) / (noise.max() - noise.min())
    a = 0.50 + 0.30 * groove + 0.14 * (noise - 0.5)
    a *= soft_edges(w, 0.22)[None, :]
    return np.clip(a, 0, 1)


BASE = "/tmp/claude-0/cmp/base"
WZ_TRACK_TILE = os.path.join(BASE, "texpages", "tertilesc1hw-128", "tile-51.png")   # WZ-Bodenkachel "Panzerspuren" (gerade)


def wz_band():
    """(18.11. 16:24 "Es GIBT Kettenabdruecke im Boden schon in WZ ... Texturen immer von WZ nehmen"): eine Kette aus der WZ-Kachel 51
    (Arizona/Rockies, zwei Kettenabdruecke auf durchsichtigem Grund, laengs nahtlos): linke Spur ausgeschnitten, 128 hoch."""
    a = np.asarray(Image.open(WZ_TRACK_TILE).convert("RGBA")).astype(np.float32) / 255.0
    col = a[..., 3].mean(axis=0)
    xs = np.nonzero(col > 0.08)[0]
    mid = (xs.min() + xs.max()) // 2
    left = xs[xs < mid]
    x0, x1 = max(0, left.min() - 2), min(a.shape[1], left.max() + 3)
    return a[:, x0:x1]


def build():
    """Seite 256 x 256: Kette (WZ-Abdruck, 64 breit), Halbkette (schmaler), Reifen (schmal, Stege laengs verwischt - Gummi statt Glieder);
    jede Spur 2-mal untereinander = 256 hoch (v laeuft laengs, nahtlos)"""
    band = wz_band()
    tex = np.zeros((N, N, 4), np.float32)
    regions = {"tank": (0, 64), "half": (64, 48), "tyre": (112, 24)}
    def put(x0, w, img):
        im = Image.fromarray((np.clip(img, 0, 1) * 255).astype(np.uint8), "RGBA").resize((w, 128), Image.LANCZOS)
        t = np.asarray(im).astype(np.float32) / 255.0
        tex[0:128, x0:x0 + w] = t
        tex[128:256, x0:x0 + w] = t
    put(*regions["tank"], band)
    put(*regions["half"], band)
    tyre = band.copy()
    tyre = ndi.gaussian_filter(tyre, (3.0, 0.0, 0.0), mode="wrap")      # Querstege laengs verwischen (Reifen haben keine Glieder)
    tyre[..., 3] *= 0.85
    put(*regions["tyre"], tyre)
    return (np.clip(tex, 0, 1) * 255).astype(np.uint8), regions


def piece(x0, w, q):
    """ein Spurstueck = ein Viertel der WZ-Kachel (32 von 128 Pixeln laengs); q = 0..3 welches Viertel. Die Engine legt die Viertel
    der Reihe nach hintereinander (je Fahrzeug fortlaufend) - so laeuft das WZ-Muster nahtlos weiter. 4 Viertel = 64 Welteinheiten
    (WZ: 128 je Kachel, Einheiten im Mod halb so gross)."""
    u0, u1 = (x0 + 0.5) / N, (x0 + w - 0.5) / N
    v0, v1 = q * 0.125, (q + 1) * 0.125
    pts = [(-50, 0, -50), (50, 0, -50), (50, 0, 50), (-50, 0, 50)]
    uvs = [(u0, v1), (u1, v1), (u1, v0), (u0, v0)]
    out = ["PIE 3", "TYPE 200", "TEXTURE 0 %s 0 0" % PAGE, "LEVELS 1", "LEVEL 1", "POINTS 4"]
    out += ["\t%d %d %d" % p for p in pts]
    tris = [(0, 1, 2), (0, 2, 3), (0, 2, 1), (0, 3, 2)]      # beidseitig (Blick von oben, Reihenfolge egal)
    out.append("POLYGONS %d" % len(tris))
    for a, b, c in tris:
        out.append("\t200 3 %d %d %d %.6f %.6f %.6f %.6f %.6f %.6f" % (a, b, c, *uvs[a], *uvs[b], *uvs[c]))
    return "\n".join(out) + "\n"


def install(OUT):
    os.makedirs(os.path.join(OUT, "texpages"), exist_ok=True); os.makedirs(os.path.join(OUT, "effects"), exist_ok=True)
    img, regions = build()
    Image.fromarray(img, "RGBA").save(os.path.join(OUT, "texpages", PAGE))
    for name, (x0, w) in regions.items():
        for q in range(4):
            open(os.path.join(OUT, "effects", "modtrack_%s_%d.pie" % (name, q)), "w").write(piece(x0, w, q))
    print("Fahrspuren: Kette, Halbkette, Reifen (page-1360)")


if __name__ == "__main__":
    install(sys.argv[1])
