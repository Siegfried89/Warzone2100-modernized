"""scavmodel.py - Hilfsbibliothek fuer selbst gebaute Scav-Modelle (KEIN Paket-Skript, wird importiert von crane.py, gantry.py).
(22.11. 19:45) neu aufgebaut, nachdem eine gleichnamige Datei sie ueberschrieben hatte - Ausgabe geprueft gegen scavgantry.pie aus Paket 227
(Punkte, Flaechen, UV und Verbinder identisch).

Model(page) sammelt Punkte (pts) und Dreiecke (pol) und schreibt eine PIE-3-Datei (text). Farben/Flaechen sind Bereiche der Scav-Texturseite
page-7-barbarians-arizona.png (UV 0..1): flach = Mitte des Bereichs, voll ("full") = ganzer Bereich ueber die Flaeche gespannt.
Ausrichtung: Dreiecke zeigen nach aussen (rechtshaendig), bei quad/tri/bar entscheidet ein Mittelpunkt, was "aussen" ist."""
import math

PAGE = "page-7-barbarians-arizona.png"

# Bereiche (u0, v0, u1, v1) auf der Texturseite, in Pixeln der 1024er-Seite
_S = 1024.0
FAC_SIDE = (336 / _S, 25 / _S, 380 / _S, 124 / _S)          # Fabrik-Wand (Beton/Wellblech)
TRUSS = (719 / _S, 778 / _S, 759 / _S, 803 / _S)             # Gitterfachwerk
DARKP = (886 / _S, 966 / _S, 965 / _S, 1008 / _S)            # dunkle Platte / Fensterband
STEEL = (702.5 / _S, 865.5 / _S, 702.5 / _S, 865.5 / _S)     # Stahl (nur flach)
YELLOW = (408 / _S, 700.5 / _S, 408 / _S, 700.5 / _S)        # Warngelb (nur flach)
ORANGE = (893 / _S, 985 / _S, 893 / _S, 985 / _S)            # Orange / Leuchte (nur flach)


def _sub(a, b): return (a[0] - b[0], a[1] - b[1], a[2] - b[2])
def _add(a, b): return (a[0] + b[0], a[1] + b[1], a[2] + b[2])
def _mul(a, s): return (a[0] * s, a[1] * s, a[2] * s)
def _dot(a, b): return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]
def _cross(a, b): return (a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0])
def _norm(a):
    l = math.sqrt(_dot(a, a))
    return _mul(a, 1.0 / l) if l > 1e-12 else (0.0, 0.0, 0.0)


def flat(reg):
    """UV der Bereichsmitte"""
    return ((reg[0] + reg[2]) / 2.0, (reg[1] + reg[3]) / 2.0)


def full(reg):
    """UV der vier Ecken: unten links, unten rechts, oben rechts, oben links"""
    u0, v0, u1, v1 = reg
    return [(u0, v1), (u1, v1), (u1, v0), (u0, v0)]


class Model:
    def __init__(self, page=PAGE):
        self.page = page
        self.pts = []
        self.pol = []      # (Indizes (a, b, c), UVs ((u, v), (u, v), (u, v)))

    def p(self, x, y, z):
        self.pts.append((float(x), float(y), float(z)))
        return len(self.pts) - 1

    def tri(self, a, b, c, uva, uvb, uvc, center=None):
        """Dreieck aus Punkt-Indizes; zeigt von center weg (wenn angegeben)"""
        if center is not None:
            pa, pb, pc = self.pts[a], self.pts[b], self.pts[c]
            n = _cross(_sub(pb, pa), _sub(pc, pa))
            cen = ((pa[0] + pb[0] + pc[0]) / 3.0, (pa[1] + pb[1] + pc[1]) / 3.0, (pa[2] + pb[2] + pc[2]) / 3.0)
            if _dot(n, _sub(cen, center)) < 0:
                b, c = c, b
                uvb, uvc = uvc, uvb
        self.pol.append(((a, b, c), (uva, uvb, uvc)))

    def quad(self, q0, q1, q2, q3, reg, center=None, full=False):
        """Viereck (Punkte gegen den Uhrzeigersinn von aussen gesehen, oder center angeben)"""
        i = len(self.pts)
        for q in (q0, q1, q2, q3):
            self.p(*q)
        uv = globals()["full"](reg) if full else [flat(reg)] * 4
        tris = ((0, 1, 2), (0, 2, 3))
        if center is not None:
            n = _cross(_sub(q1, q0), _sub(q2, q0))
            cen = _mul(_add(_add(q0, q1), _add(q2, q3)), 0.25)
            if _dot(n, _sub(cen, center)) < 0:
                tris = ((0, 2, 1), (0, 3, 2))
        for t in tris:
            self.pol.append(((i + t[0], i + t[1], i + t[2]), (uv[t[0]], uv[t[1]], uv[t[2]])))

    def box(self, x0, x1, y0, y1, z0, z1, side, top, front=None, back=None, full_front=False, full_side=False):
        """Quader: Seiten (x) = side, Ober-/Unterseite = top, Vorder-/Rueckseite (z) = front/back (sonst side).
        full_front: Vorder- und Rueckseite mit ganzem Bereich, full_side: die Seiten mit ganzem Bereich, sonst flach."""
        fr = front if front is not None else side
        bk = back if back is not None else fr
        self.quad((x0, y0, z1), (x1, y0, z1), (x1, y1, z1), (x0, y1, z1), bk, full=full_front)
        self.quad((x1, y0, z0), (x0, y0, z0), (x0, y1, z0), (x1, y1, z0), fr, full=full_front)
        self.quad((x1, y0, z1), (x1, y0, z0), (x1, y1, z0), (x1, y1, z1), side, full=full_side)
        self.quad((x0, y0, z0), (x0, y0, z1), (x0, y1, z1), (x0, y1, z0), side, full=full_side)
        self.quad((x0, y1, z1), (x1, y1, z1), (x1, y1, z0), (x0, y1, z0), top)
        self.quad((x0, y0, z0), (x1, y0, z0), (x1, y0, z1), (x0, y0, z1), top)

    def bar(self, a, b, t, reg):
        """Vierkant-Stab der Staerke t von a nach b (4 Seiten + 2 Deckel, flach)"""
        a = tuple(map(float, a)); b = tuple(map(float, b))
        d = _norm(_sub(b, a))
        # Bezugsachse: die Hochachse, bei (fast) senkrechten Staeben die x-Achse
        w = _norm(_cross(d, (0.0, 1.0, 0.0) if abs(d[1]) < 0.95 else (1.0, 0.0, 0.0)))
        u = _norm(_cross(w, d))
        h = t / 2.0
        def corners(p):
            return [_add(p, _add(_mul(u, h), _mul(w, -h))), _add(p, _add(_mul(u, h), _mul(w, h))),
                    _add(p, _add(_mul(u, -h), _mul(w, h))), _add(p, _add(_mul(u, -h), _mul(w, -h)))]
        A, B = corners(a), corners(b)
        mid = _mul(_add(a, b), 0.5)
        for k in range(4):
            k2 = (k + 1) % 4
            self.quad(A[k], A[k2], B[k2], B[k], reg, mid)
        self.quad(A[0], A[1], A[2], A[3], reg, mid)
        self.quad(B[0], B[1], B[2], B[3], reg, mid)

    def prism(self, cx, cz, r, y0, y1, n, side, top):
        """stehendes n-Eck-Prisma (Radius r, Hoehe y0..y1) um (cx, cz): Mantel = side, Deckel = top"""
        ring = [(cx + r * math.cos(2 * math.pi * k / n), cz + r * math.sin(2 * math.pi * k / n)) for k in range(n)]
        c = (float(cx), (y0 + y1) / 2.0, float(cz))
        for k in range(n):
            (xa, za), (xb, zb) = ring[k], ring[(k + 1) % n]
            self.quad((xa, y0, za), (xb, y0, zb), (xb, y1, zb), (xa, y1, za), side, c)
        uv = flat(top)
        for y in (y0, y1):
            ci = self.p(cx, y, cz)
            ids = [self.p(x, y, z) for x, z in ring]
            for k in range(n):
                self.tri(ci, ids[k], ids[(k + 1) % n], uv, uv, uv, c)

    def text(self, connectors=None):
        L = ["PIE 3", "TYPE 200", "TEXTURE 0 %s 0 0" % self.page, "LEVELS 1", "LEVEL 1", "POINTS %d" % len(self.pts)]
        L += ["\t%.3f %.3f %.3f" % q for q in self.pts]
        L.append("POLYGONS %d" % len(self.pol))
        for (a, b, c), uv in self.pol:
            L.append("\t200 3 %d %d %d %s" % (a, b, c, " ".join("%.6f %.6f" % t for t in uv)))
        if connectors:
            L.append("CONNECTORS %d" % len(connectors))
            L += ["\t%d %d %d" % tuple(int(round(v)) for v in cn) for cn in connectors]
        return "\n".join(L) + "\n"
