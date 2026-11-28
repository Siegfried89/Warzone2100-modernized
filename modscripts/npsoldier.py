"""npsoldier.py OUT - Wunsch 17.11. 16:10: "Soldatenmodelle aus dem Scavengermodell erzeugen. Mit Helm, Wuestentarn, Schutzweste ... wie das
US Marine Corps in Afghanistan oder Irak. Mit neuen Gesichtstexturen (alternierend). Es geht darum New Paradigm (das aus Ex-Soldaten und
Soeldnern besteht) abzubilden."
Aus dem 3D-Scav-Infanteristen (exbloke3d + Lauf-/Feuer-Posen):
 - Gefechtshelm (Kugelschale mit kleinem Rand, vorn ueber den Augenbrauen, hinten tiefer bis in den Nacken) statt der Haare, in allen Posen
   (starre Uebertragung wie combhair.py); Helmbezug im Wuestentarn.
 - Hose und Hemd/Aermel im digitalen Wuestentarn (sand, hellbraun, dunkelbraun), Wuestenstiefel (coyote).
 - Plattentraeger-Weste (coyote) mit MOLLE-Gurtband und Magazintaschen vorn.
 - Vier Gesichter abwechselnd (alternativeModels, Auswahl nach Einheiten-Nummer - auch beim Setzen per Cheat). (18.11. 20:46 "Die Soldaten
   haben noch ein Gesicht VOR dem Gesichtstuch??? Der Mund und alles, was nicht Balaclava Wuestentarn ist, WEG"): alle vier tragen eine
   Balaklava im digitalen Wuestentarn (je ein eigenes Muster), das ganze Gesicht ist bedeckt - nur die Brille ist zu sehen:
   Schutzbrille, Sonnenbrille, Sonnenbrille, Schutzbrille. Keine Gesichtszuege mehr unter dem Stoff (nur weiches Licht von oben).
 - (20:46 "Die Helme sollen nach typischer US-Marine-Helmform geformt sein, nicht nach einer Schuessel"): Helm in der Form des
   PASGT/LWH - hohe, oben flache Kuppel mit steilen Seiten, vorn knapp ueber den Augenbrauen, an den Seiten tief ueber die Ohren
   heruntergezogen, hinten bis in den Nacken, unten leicht ausgestellt; Tarnbezug mit Helmband.
Vorlagen: "NP Soldier" (Gewehr), "NP Soldier RPG" (Bunkerbrecher), "NP Soldier HMG" (schweres MG). Die Ruempfe gehoeren der Fraktion
New Paradigm (Engine modfactech); Scavenger-Spieler duerfen alles.
Laeuft NACH scavyelbb.py (nutzt combhair, newguys_lib, bbtube); VOR infbuild.py/combotsonly.py.   npsoldier.py OUT"""
import sys, os, json, math, copy
import numpy as np
from PIL import Image

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import combhair as CH
import headshape as HS
import newguys_lib as ng
import bbtube

OUT = sys.argv[1]; bbtube.OUT = OUT
B = os.path.join(OUT, "components", "bodies"); TP = os.path.join(OUT, "texpages")
def rd(p): return open(p, encoding="latin-1").read()
def wr(p, t): open(p, "w", encoding="latin-1", newline="").write(t)

# ---------------------------------------------------------------- Textur
SRC = np.array(Image.open(os.path.join(TP, "page-32-punk.png")).convert("RGBA")).astype(float)
H, Wd = SRC.shape[:2]
rgb = SRC[..., :3] / 255.0
mx = rgb.max(-1); mn = rgb.min(-1); V = mx; S = np.where(mx > 0, (mx - mn) / np.maximum(mx, 1e-6), 0)
d = np.maximum(mx - mn, 1e-6)
r, g, b = rgb[..., 0], rgb[..., 1], rgb[..., 2]
Hh = np.where(mx == r, ((g - b) / d) % 6, np.where(mx == g, (b - r) / d + 2, (r - g) / d + 4)) / 6.0
Hh = np.where(mx - mn < 1e-6, 0, Hh)
LUM = 0.3 * r + 0.59 * g + 0.11 * b
yy, xx = np.mgrid[0:H, 0:Wd]
def rect(x0, y0, x1, y1): return (xx >= x0) & (xx < x1) & (yy >= y0) & (yy < y1)

SKIN = (((Hh <= 0.12) | (Hh >= 0.95)) & (S > 0.10) & (S < 0.70) & (V > 0.33))
BLUE = (Hh >= 0.50) & (Hh <= 0.86) & (S > 0.15) & (V > 0.12)
TROUSERS = rect(60, 0, 215, 95) & BLUE
CROTCH = rect(90, 241, 158, 256) & (V > 0.2) & ~SKIN            # grauer Keil unter dem Guertel -> Hosenstoff
BOOTS = rect(0, 0, 64, 62) & (S < 0.25) & (V > 0.06) & (V < 0.75)
# Aermel: die ganze Arm-Insel wird Tarnstoff - die Haende zeigen per UV auf die rechte Seitenhaelfte (Haut, siehe hands_uv)
SHIRT = (rect(0, 137, 176, 150) & SKIN) | (rect(150, 86, 176, 150) & SKIN) | (rect(176, 86, 256, 222) & SKIN)
VEST = rect(0, 150, 176, 222) & SKIN
PANTTOP = rect(0, 222, 186, 246) & SKIN
HAIR = rect(205, 68, 232, 96)
FRONT = rect(92, 150, 166, 222)                                  # Brust (vorn, z > 0)


def camo(seed, scale=1.0):
    """digitales Wuestentarn (2-Pixel-Raster): Sand-Grund, hellbraune und dunkelbraune Flecken, helle Sprenkel"""
    from scipy.ndimage import gaussian_filter
    rs = np.random.RandomState(seed)
    n = H // 2
    a = gaussian_filter(rs.randn(n, n), 2.2 * scale); a /= a.std()
    c = gaussian_filter(rs.randn(n, n), 1.6 * scale); c /= c.std()
    e = gaussian_filter(rs.randn(n, n), 1.0); e /= e.std()
    col = np.zeros((n, n, 3)); col[:] = (196, 178, 140)
    col[a > 0.55] = (164, 136, 98)
    col[(c > 0.9) & (a > -0.2)] = (120, 98, 70)
    col[e > 1.45] = (218, 206, 176)
    return np.repeat(np.repeat(col, 2, 0), 2, 1)


def shade(region, ref=None):
    L = LUM[region]
    ref = ref if ref is not None else max(0.05, float(np.median(L)) if L.size else 0.5)
    return np.clip(LUM / ref, 0.55, 1.30)


def build_page(variant):
    out = SRC.copy()
    cam = camo(4100 + variant)
    f_tr = shade(TROUSERS); f_sh = shade(SHIRT); f_v = shade(VEST)
    for mask, f in ((TROUSERS, f_tr), (CROTCH, shade(CROTCH)), (SHIRT, f_sh), (PANTTOP, shade(PANTTOP))):
        out[mask, :3] = np.clip(cam[mask] * f[mask][:, None], 0, 255)
    # Stiefel coyote
    fb = np.clip(LUM / max(0.05, float(np.median(LUM[BOOTS]))), 0.45, 1.4)
    out[BOOTS, :3] = np.clip(np.array((150, 122, 86))[None, :] * fb[BOOTS][:, None], 0, 255)
    # Weste: coyote mit MOLLE-Gurtband (waagerechte Baender, Steg alle 6 Pixel), vorn drei Magazintaschen
    vest = np.zeros((H, Wd, 3)); vest[:] = (132, 108, 76)
    band = ((yy - 152) % 6 < 2) & ((xx % 7) != 0)
    vest[band] *= 0.78
    pouch = FRONT & (yy >= 186) & (yy < 214) & (((xx - 92) % 24) < 20)
    vest[pouch] = (120, 98, 70)
    flap = pouch & (yy < 191)
    vest[flap] = (100, 82, 58)
    seam = FRONT & (yy >= 186) & (yy < 214) & (((xx - 92) % 24) >= 20)
    vest[seam] = (82, 66, 46)
    out[VEST, :3] = np.clip(vest[VEST] * f_v[VEST][:, None], 0, 255)
    # Helm-Bezug (ehemaliger Haarbereich): Tarnmuster, etwas dunkler
    hc = camo(4200 + variant, 0.6)
    out[HAIR, :3] = hc[HAIR] * 0.92; out[HAIR, 3] = 255
    # Hauttoene und Gesichter (Wunsch 17.11. 16:43: "coole Gesichter ... Sonnenbrillen und Gesichtsschutz/Balaklava, alternierend")
    #   a: Schutzbrille + sandfarbenes Gesichtstuch (Shemagh) ueber Nase und Mund, Handschuhe
    #   b: dunkle Sonnenbrille + schwarze Balaklava, Handschuhe
    #   c: Sonnenbrille, Gesicht frei (Bartstoppeln), Kinnriemen des Helms
    #   d: Schutzbrille + Halstuch/Balaklava in Coyote bis ueber die Nase, Handschuhe
    skin_left = SKIN & ~SHIRT & ~VEST & ~PANTTOP
    tone = [(0.95, 0.86, 0.78), (0.56, 0.43, 0.34), (0.86, 0.74, 0.62), (0.74, 0.60, 0.48)][variant]
    out[skin_left, :3] = np.clip(out[skin_left, :3] * np.array(tone)[None, :], 0, 255)
    rs = np.random.RandomState(77 + variant)
    FACE = rect(0, 48, 92, 137) & (V > 0.06)   # ganzer Kopf-Bereich (auch Mund/Zaehne, die nicht hautfarben sind)
    NECK = (rect(0, 120, 176, 150) & SKIN)
    shade_f = np.clip(LUM / max(0.05, float(np.median(LUM[FACE]))), 0.55, 1.3)

    def cloth(mask, base, pattern=0.0, seed=0):
        col = np.zeros((H, Wd, 3)); col[:] = base
        if pattern > 0:   # feines Karomuster (Shemagh)
            chk = (((xx // 3) + (yy // 3)) % 2 == 0)
            col[chk] *= (1.0 - pattern)
        out[mask, :3] = np.clip(col[mask] * shade_f[mask][:, None], 0, 255)

    def glasses(kind):
        if kind == "goggles":   # Schutzbrille: dunkle Scheiben mit hellem Rahmen, breites Band rundum
            out[rect(29, 96, 66, 104), :3] = (70, 66, 56)        # (21:05) flacher: auf dem neuen Kopf von den Brauen bis ueber die Nase
            out[rect(31, 97, 64, 103), :3] = (24, 26, 30)
            out[rect(46, 99, 49, 102), :3] = (70, 66, 56)        # Steg
            out[rect(33, 98, 38, 99) | rect(50, 98, 55, 99), :3] = (150, 160, 170)
            out[rect(0, 98, 29, 103) | rect(66, 98, 92, 103), :3] = (52, 48, 40)
        else:                   # Sonnenbrille (Wrap-around): schmal, dunkel, Buegel zur Seite
            out[rect(32, 99, 46, 105) | rect(49, 99, 63, 105), :3] = (18, 18, 20)
            out[rect(46, 100, 49, 102), :3] = (40, 40, 42)
            out[rect(34, 100, 39, 101) | rect(51, 100, 56, 101), :3] = (110, 118, 126)
            out[rect(18, 100, 32, 102) | rect(63, 100, 77, 102), :3] = (26, 26, 28)

    # Balaklava: ganzer Kopf-Bereich und Hals im Wuestentarn (eigenes Muster je Gesicht), ohne Gesichtszuege - die Helligkeit kommt nur
    # aus einem weichen Licht von oben (Stirn heller, Kinn dunkler), nicht mehr aus der gemalten Haut (Mund, Augen, Bart waren durchzusehen)
    # (22:42 "Vergiss die Haut wieder und ueberall Wuestentarn"): Balaklava ueber den ganzen Kopf und Hals. Die Schutzbrille ist jetzt ein
    # 3D-Teil (headshape.goggles_mesh): auf den Augen oder vorn auf dem Helm; bei der Brille auf dem Helm ein schmaler Augenschlitz.
    bal = camo(4300 + variant, 0.7)
    lightv = np.clip(1.06 - 0.22 * (yy - 48) / 89.0, 0.8, 1.06)
    for mk in (FACE, NECK):
        out[mk, :3] = np.clip(bal[mk] * lightv[mk][:, None], 0, 255)
        out[mk, 3] = 255
    if GOG_MODE[variant] == "helmet":     # Augenschlitz der Balaklava (Augen im Schatten)
        slit = rect(34, 98, 60, 104) & ~(rect(34, 98, 36, 99) | rect(58, 98, 60, 99) | rect(34, 103, 36, 104) | rect(58, 103, 60, 104))
        out[slit, :3] = np.clip(SRC[slit, :3] * np.array(tone)[None, :] * 0.72, 0, 255)
    skin = SRC.copy()
    sk = SKIN
    skin[sk, :3] = np.clip(skin[sk, :3] * np.array(tone)[None, :], 0, 255)
    if True:   # Handschuhe (coyote) wie auf den Bildern (alle mit Balaklava)
        g = SKIN & rect(150, 86, 256, 222)
        fg = np.clip(LUM / max(0.05, float(np.median(LUM[g]))), 0.55, 1.3)
        skin[g, :3] = np.clip(np.array((150, 126, 92))[None, :] * fg[g][:, None], 0, 255)
    cov = helmet_cover(variant)
    skin[COVER[1]:COVER[1] + COVER[2], COVER[0]:COVER[0] + COVER[2], :3] = cov
    skin[COVER[1]:COVER[1] + COVER[2], COVER[0]:COVER[0] + COVER[2], 3] = 255
    g0x, g0y, g1x, g1y = GOG_RECT
    skin[g0y:g1y, g0x:g1x, :3] = goggles_tex(g1x - g0x, g1y - g0y); skin[g0y:g1y, g0x:g1x, 3] = 255
    for r_, col in ((FRAME_RECT, (30, 29, 27)), (STRAP_RECT, (118, 108, 80)), (BAND_RECT, (74, 76, 54)), (EYE_RECT, (206, 214, 150))):
        skin[r_[1]:r_[3], r_[0]:r_[2], :3] = col; skin[r_[1]:r_[3], r_[0]:r_[2], 3] = 255
    page = Image.new("RGBA", (2 * Wd, H), (0, 0, 0, 255))
    page.paste(Image.fromarray(out.astype(np.uint8), "RGBA"), (0, 0)); page.paste(Image.fromarray(skin.astype(np.uint8), "RGBA"), (Wd, 0))
    return page


def hands_uv(text, level10_only=False):
    """Seite ist doppelt so breit: u halbieren; Haende (Unterarm-Ebenen 3/7, Flaechen mit |x| > 8,2) auf die rechte Haelfte (Haut).
    level10_only: nur LEVEL 10 (Bazooka-Rohr aus bbtube, 256 breit gerechnet) halbieren"""
    L = text.split("\n"); lvl = 0; P = None; i = 0
    while i < len(L):
        ln = L[i]
        if ln.startswith("LEVEL "):
            lvl = int(ln.split()[1])
        elif ln.startswith("POINTS"):
            n = int(ln.split()[1]); P = [tuple(float(v) for v in L[i + 1 + k].split()[:3]) for k in range(n)]; i += n
        elif ln.startswith("POLYGONS"):
            m = int(ln.split()[1])
            for k in range(m):
                t = L[i + 1 + k].split(); c = int(t[1]); idx = [int(x) for x in t[2:2 + c]]
                ta = 4 if int(t[0], 16) & 0x4000 else 0      # Texturanimation: 4 Werte (Bilder, Takt, Breite, Hoehe) vor den UVs
                anim = t[2 + c:2 + c + ta]; uv = [float(x) for x in t[2 + c + ta:2 + c + ta + 2 * c]]
                if level10_only and lvl != 10: continue
                hand = (not level10_only) and lvl in (3, 7) and abs(sum(P[j][0] for j in idx) / c) > 8.2
                for q in range(c): uv[2 * q] = uv[2 * q] / 2 + (0.5 if hand else 0.0)
                if ta: anim = [anim[0], anim[1], "%.6f" % (float(anim[2]) / 2), anim[3]]   # Bildbreite wie die UVs halbieren
                L[i + 1 + k] = "\t" + " ".join(t[:2 + c] + anim + ["%.6f" % x for x in uv])
            i += m
        i += 1
    return "\n".join(L)


# ---------------------------------------------------------------- Helm
# Helmband (olivgruen) und Katzenaugen (hell gelbgruen): eigene kleine Farbflecken oben links in der Koerpertextur (dort liegt keine Flaeche -
# nachgemessen fuer alle NP- und MF-Modelle), Texturpunkt in der Mitte des Flecks
# Alles am Helm liegt in der rechten Seitenhaelfte (u >= 0,5 der 512 breiten Seite): daran erkennt infhead.py Teile, die schon im Endmass
# sind (Helm, Band, Brille). Rechtecke in Koordinaten der rechten Haelfte (Seite: +256).
GOG_RECT = (116, 8, 244, 72)                       # Vorderseite der Schutzbrille 128 x 64
FRAME_RECT, STRAP_RECT, BAND_RECT, EYE_RECT = (116, 76, 124, 84), (128, 76, 136, 84), (140, 76, 148, 84), (152, 76, 160, 84)
GOG_MODE = ("eyes", "helmet", "helmet", "eyes")    # a/d: Brille auf den Augen, b/c: auf dem Helm (wie 24th MEU, Irak 2003)
def _ruv(r_): return ((Wd + (r_[0] + r_[2]) / 2) / 256.0, ((r_[1] + r_[3]) / 2) / 256.0)
BAND_UV, EYE_UV, FRAME_UV, STRAP_UV = _ruv(BAND_RECT), _ruv(EYE_RECT), _ruv(FRAME_RECT), _ruv(STRAP_RECT)
GOG_UV = ((Wd + GOG_RECT[0] + 0.5) / 256.0, (GOG_RECT[1] + 0.5) / 256.0, (Wd + GOG_RECT[2] - 0.5) / 256.0, (GOG_RECT[3] - 0.5) / 256.0)


def goggles_tex(w, h):
    """Vorderseite der Schutzbrille im Rahmen-Rechteck (u -1..1 quer, v 0 unten .. 1 oben): schwarzer Gummirahmen, zwei grosse dunkle
    Rauchglaeser mit Spiegelung, Steg ueber der Nase, Lueftungsschlitze oben"""
    yy_, xx_ = np.mgrid[0:h, 0:w] + 0.5
    u = xx_ / w * 2 - 1; v = 1 - yy_ / h
    col = np.zeros((h, w, 3)); col[:] = (30, 29, 27)
    for cu in (-0.47, 0.47):
        du = (u - cu) / 0.41; dv = (v - 0.54) / 0.33
        d = np.abs(du) ** 2.4 + np.abs(dv) ** 2.4
        inner = (np.abs(u) > 0.11) & (d < 1.0)
        rim = (np.abs(u) > 0.09) & (d >= 1.0) & (d < 1.22)
        col[rim] = (62, 60, 54)
        g = np.clip(v, 0, 1)
        lens = np.stack([22 + 26 * (1 - g), 24 + 26 * (1 - g), 28 + 24 * (1 - g)], -1) + np.array((6, 3, 0))
        refl = np.clip(1 - np.abs((u - cu) * 0.9 + (v - 0.70) * 1.1) / 0.16, 0, 1) * (v > 0.45)
        lens = lens * (1 - 0.45 * refl[..., None]) + np.array((160, 170, 182)) * 0.45 * refl[..., None]
        top = inner & (dv > 0.82)
        col[inner] = lens[inner]
        col[top] = col[top] * 0.6 + np.array((120, 128, 136)) * 0.4
    vent = (v > 0.90) & (np.abs(u) < 0.8) & ((xx_ // 3) % 3 == 0)
    col[vent] = (50, 49, 45)
    return col
# (21:49) Helmbezug: eigene 96x96-Flaeche in der rechten Seitenhaelfte (frei, nur die Haende liegen weiter unten rechts), Scheitel in der
# Mitte, Unterkante am Kreisrand; das digitale Wuestentarn wird auf dem Helm selbst (3D) gerastert -> gleich grosse Tarn-"Pixel" ueberall
COVER = (12, 8, 96)                      # x, y, Groesse in der rechten Haelfte (Seite: u 268..364)
def helmet_uv2(phi, s_):
    r = (COVER[2] / 2 - 1) * min(1.0, s_)
    px = Wd + COVER[0] + COVER[2] / 2 + r * math.sin(phi); py = COVER[1] + COVER[2] / 2 + r * math.cos(phi)
    return (px / 256.0, py / 256.0)      # hands_uv halbiert u spaeter (Seite 512 breit)


def _h3(c):
    s_ = np.sin(c[..., 0] * 12.9898 + c[..., 1] * 78.233 + c[..., 2] * 37.719) * 43758.5453
    return s_ - np.floor(s_)


def _vnoise(p):
    i = np.floor(p); f = p - i; f = f * f * (3 - 2 * f)
    n = lambda a, b, c: _h3(i + np.array([a, b, c], float))
    x0 = n(0, 0, 0) * (1 - f[..., 0]) + n(1, 0, 0) * f[..., 0]; x1 = n(0, 1, 0) * (1 - f[..., 0]) + n(1, 1, 0) * f[..., 0]
    x2 = n(0, 0, 1) * (1 - f[..., 0]) + n(1, 0, 1) * f[..., 0]; x3 = n(0, 1, 1) * (1 - f[..., 0]) + n(1, 1, 1) * f[..., 0]
    y0 = x0 * (1 - f[..., 1]) + x1 * f[..., 1]; y1 = x2 * (1 - f[..., 1]) + x3 * f[..., 1]
    return y0 * (1 - f[..., 2]) + y1 * f[..., 2]


def helmet_cover(variant):
    """Bezug: digitales Wuestentarn wie Hose/Weste (gleiche Farben), Rasterzelle 0,11 (knapp 1 cm), Flecken aus 3D-Rauschen"""
    n = COVER[2]
    yy_, xx_ = np.mgrid[0:n, 0:n] + 0.5
    dx = xx_ - n / 2; dy = yy_ - n / 2
    s_ = np.clip(np.hypot(dx, dy) / (n / 2 - 1), 0, 1); ph = np.arctan2(dx, dy)
    P3 = np.array([[HS.helmet_point(a, b) for a, b in zip(ra, rb)] for ra, rb in zip(ph, s_)], float)
    cell = np.floor(P3 / 0.11) + 37.0 * variant
    big = 0.65 * _vnoise(cell / 5.5 + 3) + 0.35 * _vnoise(cell / 2.4 + 11)
    dark = 0.6 * _vnoise(cell / 3.6 + 29) + 0.4 * _vnoise(cell / 1.7 + 5)
    spk = _h3(cell + 0.5)
    col = np.zeros((n, n, 3)); col[:] = (196, 178, 140)
    col[big > 0.56] = (164, 136, 98)
    col[(dark > 0.62) & (big > 0.42)] = (120, 98, 70)
    col[(spk > 0.93) & (big <= 0.56)] = (218, 206, 176)
    return col


HELMET_UV = ((206 + 230) / 2 / 256.0, (70 + 94) / 2 / 256.0)
def helmet_uv(phi, th):
    u0, v0, u1, v1 = 207, 70, 230, 94
    return ((u0 + (u1 - u0) * (0.5 + 0.5 * math.sin(phi) * th / 1.9)) / 256.0, (v0 + (v1 - v0) * (0.5 + 0.5 * math.cos(phi) * th / 1.9)) / 256.0)


def helmet_geometry(head_pts):
    """US-Marine-Helm (PASGT/LWH): oben flache, hohe Kuppel mit steilen Seiten; der Rand liegt vorn knapp ueber den Augenbrauen, steigt
    zu den Seiten tief ueber die Ohren herab und haengt hinten bis in den Nacken, unten leicht ausgestellt."""
    lo, hi = head_pts.min(0), head_pts.max(0)
    c = (lo + hi) / 2.0
    rx = (hi[0] - lo[0]) / 2 + 0.46
    rz = (hi[2] - lo[2]) / 2 + 0.42
    top = hi[1] + 0.55
    cy = c[1] + 0.05
    ry = top - cy
    NL, NM = 9, 20
    def rim(phi):       # Randhoehe (Anteil von ry, relativ zu cy): vorn +0.42, Seiten -0.62, hinten -0.55
        return -0.3425 + 0.485 * math.cos(phi) + 0.2775 * math.cos(2 * phi)
    def radius(y):      # waagerechter Radius-Faktor auf Hoehe y: Superellipse oben (flache Kuppel, steile Seiten), unten ausgestellt
        u = (y - cy) / ry
        if u >= 0:
            return max(0.0, 1.0 - abs(u) ** 2.6) ** (1 / 2.6)
        return 1.0 + 0.09 * min(1.0, (-u / 0.62)) ** 2
    pts = [(c[0], top, c[2])]
    uvs = [helmet_uv(0, 0)]
    for i in range(1, NL + 1):
        for j in range(NM):
            phi = 2 * math.pi * j / NM                    # 0 = vorn (+z)
            y_rim = cy + ry * rim(phi)
            t = (i / NL) ** 0.85
            y = top - (top - y_rim) * t
            k = radius(y) * (1.04 if i == NL else 1.0)
            x = c[0] + rx * k * math.sin(phi)
            z = c[2] + rz * k * math.cos(phi)
            pts.append((x, y, z)); uvs.append(helmet_uv(phi, 1.9 * t))
    tris = []
    def idx(i, j): return 0 if i == 0 else 1 + (i - 1) * NM + (j % NM)
    for j in range(NM):
        tris.append((0, idx(1, j), idx(1, j + 1)))
    for i in range(1, NL):
        for j in range(NM):
            a, b2, c2, d2 = idx(i, j), idx(i, j + 1), idx(i + 1, j + 1), idx(i + 1, j)
            tris.append((a, d2, c2)); tris.append((a, c2, b2))
    return np.array(pts), uvs, tris, c


def add_helmet(base_text, text):
    """Haare entfernen, Helm in LEVEL 1 einbauen (Grundpose -> Pose wie combhair.make_comb_text)"""
    _, _, _, bpts, _, _, bpol = CH._level1(base_text)
    L, ip, n, pts, iq, m, pol = CH._level1(text)
    head = CH._head_idx(bpts, bpol)
    R, t = CH._kabsch(bpts[head], pts[head])
    hp, huv, tris, hc = HS.helmet_mesh(helmet_uv2, band_uv=BAND_UV, eye_uv=EYE_UV, goggles=GOG_MODE[_CUR_VARIANT[0]], gog_uv=GOG_UV, frame_uv=FRAME_UV, strap_uv=STRAP_UV)   # im Endmass passend zum neuen Kopf (headshape.py; infhead.py laesst ihn so)
    hp = (R @ hp.T).T + t
    ctr = (R @ hc) + t
    fixed = []
    for a, b2, c2 in tris:
        nrm = np.cross(hp[b2] - hp[a], hp[c2] - hp[a])
        cen = (hp[a] + hp[b2] + hp[c2]) / 3 - ctr
        fixed.append((a, b2, c2) if nrm @ cen >= 0 else (a, c2, b2))
    keep = [p for p in pol if not CH._is_hair(p)]
    newp = ["\t" + " ".join(str(x) for x in p) for p in keep]
    for a, b2, c2 in fixed:
        uv = " ".join("%.6f %.6f" % huv[k] for k in (a, b2, c2))
        newp.append("\t200 3 %d %d %d %s" % (a + n, b2 + n, c2 + n, uv))
        newp.append("\t200 3 %d %d %d %s" % (a + n, c2 + n, b2 + n, " ".join("%.6f %.6f" % huv[k] for k in (a, c2, b2))))   # beidseitig (Rand)
    out = L[:ip] + ["POINTS %d" % (n + len(hp))] + L[ip + 1:ip + 1 + n] + ["\t%.4f %.4f %.4f" % tuple(q) for q in hp]
    out += L[ip + 1 + n:iq] + ["POLYGONS %d" % len(newp)] + newp + L[iq + 1 + m:]
    return "\n".join(out)


# ---------------------------------------------------------------- Modelle
base_body = rd(os.path.join(B, "exbloke3d.pie"))
VARS = "abcd"
_CUR_VARIANT = [0]
for vi, v in enumerate(VARS):
    _CUR_VARIANT[0] = vi
    page = "page-32-npsold%s.png" % v
    img = build_page(vi); img.save(os.path.join(TP, page))
    tube = bbtube.paste_bb(Image.new("RGBA", (256, 512), (0, 0, 0, 255)))
    big = Image.new("RGBA", (512, 512), (0, 0, 0, 255)); big.paste(img, (0, 0)); big.paste(tube.crop((0, 256, 256, 512)), (0, 256))
    big.save(os.path.join(TP, "page-32-npsold%s-bb.png" % v))
    for rifle in (True, False):
        sfx = "p" + v + ("" if rifle else "b")
        for a in ("exbloke3d", "runanim3d", "fireknee3d"):
            t = rd(os.path.join(B, a + ".pie"))
            t = hands_uv(add_helmet(base_body, t))
            t = t.replace("runanim3d.pie", "runanim3d%s.pie" % sfx).replace("fireknee3d.pie", "fireknee3d%s.pie" % sfx)
            if rifle:
                t = t.replace("page-32-punk.png", page)
            else:
                t = ng.scale_v(t.replace("page-32-punk.png", "page-32-npsold%s-bb.png" % v))
            f = os.path.join(B, "%s%s.pie" % (a, sfx)); wr(f, t)
            if not rifle:
                bbtube.level10(f)
                wr(f, hands_uv(rd(f), level10_only=True))

# ---------------------------------------------------------------- Ruempfe und Vorlagen
bp = os.path.join(OUT, "stats", "body.json"); bs = json.load(open(bp, encoding="utf-8"))
tp_ = os.path.join(OUT, "stats", "templates.json"); tp = json.load(open(tp_, encoding="utf-8"))
src = bs["B1BaBaPunk01"]
for bid, mdl, alts, nm in (("B1NPSoldier01", "exbloke3dpa.pie", ["exbloke3dpb.pie", "exbloke3dpc.pie", "exbloke3dpd.pie"], "NP Soldier"),
                           ("B1NPSoldierB01", "exbloke3dpab.pie", ["exbloke3dpbb.pie", "exbloke3dpcb.pie", "exbloke3dpdb.pie"], "NP Soldier RPG")):
    v = copy.deepcopy(src)
    for k in ("variantGroup", "variantRank", "variantWeight"): v.pop(k, None)
    v.update({"id": bid, "model": mdl, "alternativeModels": alts, "name": nm, "hitpoints": 46, "armourKinetic": 4, "armourHeat": 2,
              "buildPower": 12, "buildPoints": 30})
    bs[bid] = v
base_t = tp["BaBaPunk"]
for tid, nm, body, wep in (("NPSoldier", "NP Soldier", "B1NPSoldier01", "BabaMG"), ("NPSoldierRPG", "NP Soldier RPG", "B1NPSoldierB01", "BabaBB"),
                           ("NPSoldierHMG", "NP Soldier HMG", "B1NPSoldier01", "BabaHeavyMG")):
    t = copy.deepcopy(base_t); t.update({"id": tid, "name": nm, "body": body, "weapons": [wep], "available": True}); tp[tid] = t
json.dump(bs, open(bp, "w", encoding="utf-8"), indent="\t", sort_keys=True); json.dump(tp, open(tp_, "w", encoding="utf-8"), indent="\t", sort_keys=True)
print("NP-Soldaten: Helm, Wuestentarn, Weste, 4 Gesichter (Brillen, Balaklava, Shemagh); Vorlagen NPSoldier, NPSoldierRPG, NPSoldierHMG")
