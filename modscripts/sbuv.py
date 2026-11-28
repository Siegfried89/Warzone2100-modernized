"""sbuv.py - (17.11. 14:44) gemeinsame, nahtlose Sandsack-Abbildung fuer Graeben, Gruben und Sandsack-Mauern.
Entlang der Wand laeuft v nach der WELT-Koordinate (x bzw. z; ein Feld = 128 = Vielfaches der Periode) - benachbarte Felder und
Teilstuecke schliessen ohne senkrechte Schnittkante aneinander. Quer (Hoehe) laeuft u nach der Hoehe y (Periode 50 Texel)."""
import math
import trenchtex as TX

PXV = 2.0                     # Texel je Einheit entlang der Wand (Periode 128 Texel = 64 Einheiten)
PXU = 1.57                    # Texel je Einheit in der Hoehe
SBX, SBY = TX.SB2_AT
PER_U, PER_V = TX.SB2_PER_U, TX.SB2_PER_V
PIECE = 60.0                  # hoechstens so lang je Teilstueck (< 64 Einheiten, damit das Fenster in den Streifen passt)


def _v0(s):
    return SBY + (s * PXV) % PER_V


def _u0(y):
    return SBX + (y * PXU) % PER_U


def wall_axis(p0, p1):
    """'x' wenn die Wand entlang x laeuft, 'z' entlang z, sonst None (schraeg)"""
    if abs(p1[1] - p0[1]) < 1e-6: return "x"
    if abs(p1[0] - p0[0]) < 1e-6: return "z"
    return None


def side_pieces(p0, p1, y0, y1, s_offset=0.0):
    """senkrechte Flaeche p0 -> p1 (x, z) von y0 bis y1: Liste von (a, b, uvs) mit a, b = (x, z) und uvs fuer bl, br, tr, tl (Texel)"""
    ax = wall_axis(p0, p1)
    L = math.hypot(p1[0] - p0[0], p1[1] - p0[1])
    n = max(1, int(math.ceil(L / PIECE - 1e-9)))
    h = (y1 - y0) * PXU
    ua = _u0(y0)
    out = []
    for i in range(n):
        t0, t1 = i / n, (i + 1) / n
        a = (p0[0] + (p1[0] - p0[0]) * t0, p0[1] + (p1[1] - p0[1]) * t0)
        b = (p0[0] + (p1[0] - p0[0]) * t1, p0[1] + (p1[1] - p0[1]) * t1)
        if ax == "x": sa, sb = a[0], b[0]
        elif ax == "z": sa, sb = a[1], b[1]
        else: sa, sb = s_offset + L * t0, s_offset + L * t1
        lo = min(sa, sb)
        vlo = _v0(lo); vhi = vlo + abs(sb - sa) * PXV
        va, vb = (vlo, vhi) if sa <= sb else (vhi, vlo)
        out.append((a, b, [(ua, va), (ua, vb), (ua + h, vb), (ua + h, va)]))
    return out


def top_pieces(bl, br, tr, tl, across_w):
    """Oberseite (bl -> br entlang der Wand): Teilstuecke mit nahtlosem v, u quer ueber die Breite"""
    ax = wall_axis(bl, br)
    L = math.hypot(br[0] - bl[0], br[1] - bl[1])
    n = max(1, int(math.ceil(L / PIECE - 1e-9)))
    w = min(PER_U * 2 - 2, max(1.0, across_w * PXU))
    ua = SBX + 1.0
    out = []
    lerp = lambda p, q, t: (p[0] + (q[0] - p[0]) * t, p[1] + (q[1] - p[1]) * t)
    for i in range(n):
        t0, t1 = i / n, (i + 1) / n
        a0, b0 = lerp(bl, br, t0), lerp(bl, br, t1)          # Kante bl-br
        a1, b1 = lerp(tl, tr, t0), lerp(tl, tr, t1)          # Kante tl-tr
        if ax == "x": sa, sb = a0[0], b0[0]
        elif ax == "z": sa, sb = a0[1], b0[1]
        else: sa, sb = L * t0, L * t1
        lo = min(sa, sb)
        vlo = _v0(lo); vhi = vlo + abs(sb - sa) * PXV
        va, vb = (vlo, vhi) if sa <= sb else (vhi, vlo)
        out.append(((a0, b0, b1, a1), [(ua, va), (ua, vb), (ua + w, vb), (ua + w, va)]))
    return out
