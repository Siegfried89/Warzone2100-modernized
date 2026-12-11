#!/usr/bin/env python3
"""spider_gen.py - Spinnen-Laufwerke (Collapse Protocol).

Nutzer 11.12. 03:54: "Neue 3 Antrieb/propulsion: Ausgehend vom Supreme commander Monkeylord, 6 Beinigen Walker antried der dieselbe (oder gut
nachgebaute) Animation benutzt. Ebenso die Cybran schiffe, die, ich glaube, achtbeinig sind? auch diese animation kopieren/genauestens
nachbauen. Fuer Beide eigene AAA Modelle bauen die mindestens auf Art Revolution mod Standard sind. Komplett mit Details und allen Texturen
die es gibt."

Eigene Modelle und eigene Animation (nachgebaut, nichts uebernommen):
 - modspider6: sechs hohe, gewoelbte Beine (Monkeylord-Art) an einem sechseckigen Huefttraeger; Dreifuss-Gang (je drei Beine stehen,
   drei schwingen), beim Rennen kuerzere Bodenzeit und hoeherer Schritt.
 - modspider8: acht kurze Insektenbeine an einem langen Kiel (Cybran-Zerstoerer, der an Land laeuft); Wellen-/Viererschritt; im Wasser
   eine eigene Haltung mit hochgeklappten Beinen (modspider8_swim.pie), der Rumpf liegt dann tief im Wasser.
Jedes Beinglied ist eine eigene Ebene, bewegt per ANIMOBJECT (Gelenke wie ein Skelett, Beinstellung per inverser Kinematik). Die Engine
waehlt das Bild nach der zurueckgelegten Strecke (gaitStride / gaitRunStride, gaitBlends 2: Gehen, Rennen) - die Fuesse gleiten nicht.
Texturen: Farbe, Normalen, Glanz, Teamfarbe, Leuchten (rote Lampen), eingebackene Verdeckung (in der Grundhaltung gebacken).
Masse: y nach oben, vorn = -z. Anschluss 1 = Huefte (dort sitzt der Rumpf).

Ausgabe: data/base/components/prop/modspider6_{std,run}.pie, modspider8_{std,run,swim}.pie, data/base/modtex/page-2988*, page-2989*
"""
import math
import os
import sys

import numpy as np

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import rr_kit as k   # noqa: E402

ep = k.ep
nrm = k.nrm
ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..'))
UP = np.array([0.0, 1.0, 0.0])
NF = 32            # Bilder je Gangzyklus (je Stufe)
SWIM_DROP = 17.0   # Schwimm-Haltung: so viel tiefer als an Land


# ---------------------------------------------------------------------------------------------------------------------------------
# Skelett und Gang
# ---------------------------------------------------------------------------------------------------------------------------------
class Spec:
    def __init__(self, name, sockets, Lc, Lf, Lt, foot_r, groups, stride, run_stride, duty, run_duty, lift, run_lift, hip_y):
        self.name = name
        self.sockets = sockets          # [(Sockel (x, y, z), Grundrichtung (Grad, 0 = vorn, +90 = rechts), Fuss-Abstand vom Sockel)]
        self.Lc, self.Lf, self.Lt = Lc, Lf, Lt
        self.foot_r = foot_r
        self.groups = groups            # Phasenversatz je Bein (0..1)
        self.stride, self.run_stride = stride, run_stride
        self.duty, self.run_duty = duty, run_duty
        self.lift, self.run_lift = lift, run_lift
        self.hip_y = hip_y


def hdir(deg):
    a = math.radians(deg)
    return np.array([math.sin(a), 0.0, -math.cos(a)])


def leg_chain(spec, i, foot):
    """Gelenkpunkte S (Sockel), C (Ende Huefte), K (Knie), F (Fuss) fuer Fusspunkt foot - Knie nach oben aussen"""
    S = np.asarray(spec.sockets[i][0], float)
    h = foot - S; h[1] = 0.0
    if np.linalg.norm(h) < 1e-6:
        h = hdir(spec.sockets[i][1])
    h = nrm(h)
    C = S + h * spec.Lc
    d = foot - C
    r = float(np.dot(d, h)); dv = float(d[1])
    D = math.hypot(r, dv)
    Lf, Lt = spec.Lf, spec.Lt
    D = min(max(D, abs(Lf - Lt) + 1e-3), (Lf + Lt) * 0.999)
    th = math.atan2(dv, r)
    al = math.acos(max(-1.0, min(1.0, (Lf * Lf + D * D - Lt * Lt) / (2 * Lf * D))))
    K = C + Lf * (math.cos(th + al) * h + math.sin(th + al) * UP)
    F = K + Lt * nrm(foot - K) if np.linalg.norm(foot - K) > 1e-6 else foot
    return S, C, K, F, h


def frame_of(a, b, h):
    """Gliedachse von a nach b: lokal x laengs, z seitlich (waagerecht, senkrecht zur Beinebene), y in der Beinebene nach oben"""
    x = nrm(b - a)
    z = nrm(np.cross(h, UP))
    y = nrm(np.cross(z, x))
    z = np.cross(x, y)
    R = np.stack([x, y, z], 1)
    return R, np.asarray(a, float)


def foot_at(spec, i, phase, run):
    """Fusspunkt (Koerperkoordinaten) im Gangzyklus; phase 0..1, Weg je Zyklus = stride"""
    S, deg, reach = spec.sockets[i]
    S = np.asarray(S, float)
    base = S + hdir(deg) * reach
    base[1] = 0.0
    stride = spec.run_stride if run else spec.stride
    duty = spec.run_duty if run else spec.duty
    lift = spec.run_lift if run else spec.lift
    q = (phase + spec.groups[i]) % 1.0
    sweep = stride * duty                      # in der Standphase bewegt sich der Fuss so weit nach hinten (Koerper faehrt vor)
    if q < duty:
        t = q / duty
        dz = -sweep / 2 + sweep * t
        y = 0.0
    else:
        t = (q - duty) / (1 - duty)
        s = t * t * (3 - 2 * t)
        dz = sweep / 2 - sweep * s
        y = lift * math.sin(math.pi * t) ** 0.8
        y += lift * 0.25 * math.sin(math.pi * t) * (1 - t)   # Fuss frueh anheben, spaeter flach aufsetzen
    return base + np.array([0.0, y, dz])


def pose(spec, phase=None, run=False, swim=False):
    """je Bein (S, C, K, F, h); phase None = Grundstellung"""
    out = []
    for i in range(len(spec.sockets)):
        S, deg, reach = spec.sockets[i]
        S = np.asarray(S, float)
        if swim:
            # hochgeklappt: Fuss neben dem Sockel, ueber der Wasserlinie (Knie hoch, Unterschenkel zurueck am Oberschenkel)
            foot = S + hdir(deg) * (spec.Lc + spec.Lf * 0.55) + UP * (spec.Lf * 0.35)
        elif phase is None:
            foot = S + hdir(deg) * reach
            foot[1] = 0.0
        else:
            foot = foot_at(spec, i, phase, run)
        out.append(leg_chain(spec, i, foot))
    return out


def seg_frames(spec, legs):
    """je Glied (Huefte, Oberschenkel, Unterschenkel) je Bein: (R, Ursprung)"""
    fr = []
    for (S, C, K, F, h) in legs:
        fr.append(frame_of(S, C, h))
        fr.append(frame_of(C, K, h))
        fr.append(frame_of(K, F, h))
    return fr


# ---------------------------------------------------------------------------------------------------------------------------------
# Geometrie der Glieder (lokal: x laengs von 0 bis L, y oben, z seitlich) - beim Bauen mit der Grundhaltung in Modellkoordinaten
# ---------------------------------------------------------------------------------------------------------------------------------
def M_of(R, o):
    M = np.eye(4); M[:3, :3] = R; M[:3, 3] = o
    return M


def tp(M, q):
    return (M @ np.array([q[0], q[1], q[2], 1.0]))[:3]


def beam(p, mat, M, x0, x1, h0, h1, w0, w1, y0=0.0, y1=0.0, flags=()):
    """verjuengter Balken laengs x (Querschnitt h hoch, w breit; Mitte bei y0/y1)"""
    P = [(x0, y0 - h0 / 2, -w0 / 2), (x1, y1 - h1 / 2, -w1 / 2), (x1, y1 - h1 / 2, w1 / 2), (x0, y0 - h0 / 2, w0 / 2),
         (x0, y0 + h0 / 2, -w0 / 2), (x1, y1 + h1 / 2, -w1 / 2), (x1, y1 + h1 / 2, w1 / 2), (x0, y0 + h0 / 2, w0 / 2)]
    k.hexa(p, mat, [tp(M, q) for q in P], flags=flags)


def ridge(p, mat, M, x0, x1, y0, y1, w0, w1, h, flags=('edge',)):
    """dachfoermige Panzerplatte oben auf einem Glied (Grat in der Mitte)"""
    for s in (-1, 1):
        P = [(x0, y0, 0.0), (x1, y1, 0.0), (x1, y1, s * w1 / 2), (x0, y0, s * w0 / 2),
             (x0, y0 + h, 0.0), (x1, y1 + h * 0.6, 0.0), (x1, y1, s * w1 / 2 * 0.85), (x0, y0 + h * 0.15, s * w0 / 2 * 0.9)]
        k.hexa(p, mat, [tp(M, q) for q in P], flags=flags)


def knuckle(p, mat, M, x, r, w, sides=14):
    """Gelenkscheibe um die Seitenachse (lokal z) an Stelle x"""
    prof = [(-w / 2, 0.0), (-w / 2, r * 0.85), (-w / 2 + w * 0.12, r), (w / 2 - w * 0.12, r), (w / 2, r * 0.85), (w / 2, 0.0)]
    ep.lathe(p, mat, prof, sides, ep.mul(M, ep.M_t(x, 0.0, 0.0), ep.M_rx(math.pi / 2)), flags=(), sharp=40.0, close_ends=False)
    # Achsbolzen
    ep.lathe(p, 'steel', [(-w / 2 - 0.8, 0.0), (-w / 2 - 0.8, r * 0.35), (w / 2 + 0.8, r * 0.35), (w / 2 + 0.8, 0.0)], 10,
             ep.mul(M, ep.M_t(x, 0.0, 0.0), ep.M_rx(math.pi / 2)), flags=(), sharp=40.0, close_ends=False)


def piston(p, M, a, b, r):
    """Hydraulik: Zylinder (Stahl) und blanke Kolbenstange zwischen den lokalen Punkten a und b"""
    A, B = tp(M, a), tp(M, b)
    m = A + (B - A) * 0.55
    ep.tube(p, 'steel', [A, m], r, 8, flags=())
    ep.tube(p, 'chrome', [m - (B - A) * 0.04, B], r * 0.55, 8, flags=())
    for q in (A, B):
        ep.lathe(p, 'gunmetal', [(-r * 1.1, 0.0), (-r * 1.1, r * 1.3), (r * 1.1, r * 1.3), (r * 1.1, 0.0)], 8,
                 ep.mul(M_of(np.eye(3), q), M_of(M[:3, :3], np.zeros(3)), ep.M_rx(math.pi / 2)), flags=(), close_ends=False)


def lamp(p, M, x, y, z, r):
    c = tp(M, (x, y, z))
    ep.lathe(p, 'lamp_red', [(0.0, 0.0), (0.0, r), (r * 0.5, r * 0.8), (r * 0.7, 0.0)], 8,
             ep.mul(M_of(M[:3, :3], c), ep.M_rx(0.0)), flags=(), close_ends=False)


def build_coxa(p, M, L, big):
    r = 4.6 if big else 3.4
    # senkrechtes Drehgelenk am Sockel
    ep.lathe(p, 'gunplate', [(-r * 0.9, 0.0), (-r * 0.9, r * 0.95), (-r * 0.6, r * 1.1), (r * 0.6, r * 1.1), (r * 0.9, r * 0.95), (r * 0.9, 0.0)],
             14, M, flags=(), sharp=40.0, close_ends=False)
    beam(p, 'gunmetal', M, 0.0, L, r * 1.5, r * 1.3, r * 1.4, r * 1.2, flags=('edge',))
    ridge(p, 'gunplate', M, r * 0.4, L * 0.95, r * 0.72, r * 0.62, r * 1.6, r * 1.3, r * 0.5)
    lamp(p, M, L * 0.45, r * 0.75, 0.0, r * 0.22)


def build_femur(p, M, L, big):
    h0, h1 = (7.5, 5.2) if big else (5.0, 3.6)
    w0, w1 = (6.0, 4.6) if big else (4.2, 3.2)
    knuckle(p, 'gunplate', M, 0.0, h0 * 0.62, w0 * 1.2)
    knuckle(p, 'gunplate', M, L, h1 * 0.66, w1 * 1.25)
    beam(p, 'gunmetal', M, h0 * 0.4, L - h1 * 0.4, h0, h1, w0, w1, flags=('edge',))
    # Panzerplatten oben (zweigeteilt, leicht versetzt) und seitliche Teamfarben-Streifen
    ridge(p, 'gunplate', M, h0 * 0.6, L * 0.52, h0 / 2, (h0 + h1) / 4 + 0.4, w0 * 1.08, w0 * 0.98, h0 * 0.32)
    ridge(p, 'gunplate', M, L * 0.48, L - h1 * 0.7, (h0 + h1) / 4 + 0.2, h1 / 2, w0 * 0.98, w1 * 1.05, h1 * 0.30)
    for s in (-1, 1):
        P = [(L * 0.22, -h0 * 0.18, s * w0 * 0.5), (L * 0.62, -h1 * 0.15, s * w1 * 0.55), (L * 0.62, -h1 * 0.15, s * (w1 * 0.55 + 0.35)),
             (L * 0.22, -h0 * 0.18, s * (w0 * 0.5 + 0.35)),
             (L * 0.22, h0 * 0.18, s * w0 * 0.5), (L * 0.62, h1 * 0.2, s * w1 * 0.55), (L * 0.62, h1 * 0.2, s * (w1 * 0.55 + 0.35)),
             (L * 0.22, h0 * 0.18, s * (w0 * 0.5 + 0.35))]
        k.hexa(p, 'teamc', [tp(M, q) for q in P], flags=())
    # Hydraulik unten
    piston(p, M, (h0 * 0.8, -h0 * 0.62, 0.0), (L * 0.82, -h1 * 0.58, 0.0), 1.25 if big else 0.9)
    lamp(p, M, L * 0.12, h0 * 0.55, 0.0, 0.7 if big else 0.5)


def build_tibia(p, M, L, big):
    h0, h1 = (6.2, 3.0) if big else (4.2, 2.2)
    w0, w1 = (5.2, 2.6) if big else (3.6, 1.9)
    knuckle(p, 'gunplate', M, 0.0, h0 * 0.6, w0 * 1.15)
    xs = L * 0.78
    beam(p, 'gunmetal', M, h0 * 0.35, xs, h0, h1, w0, w1, flags=('edge',))
    # Kralle: Kegel zur Spitze (genau bei x = L, dort steht der Fuss)
    ep.lathe(p, 'gunplate', [(0.0, 0.0), (0.0, h1 * 0.62), (L * 0.06, h1 * 0.55), (L - xs - 0.2, 0.35), (L - xs, 0.0)], 10,
             ep.mul(M, ep.M_t(xs, 0.0, 0.0), ep.M_rz(-math.pi / 2)), flags=('edge',), sharp=35.0, close_ends=False)
    # Panzerschale oben mit Sporn nach hinten, Teamfarbe als schmaler Grat
    ridge(p, 'gunplate', M, h0 * 0.5, xs * 0.62, h0 / 2, (h0 + h1) / 4 + 0.6, w0 * 1.1, w1 * 1.3, h0 * 0.45)
    ridge(p, 'teamc', M, xs * 0.6, xs * 0.95, (h0 + h1) / 4 + 0.6, h1 / 2, w1 * 1.3, w1 * 1.05, h1 * 0.35, flags=())
    for s in (-1, 1):   # seitliche Dornen an der Kralle
        P = [(xs * 0.9, -h1 * 0.3, s * w1 * 0.4), (xs * 1.06, -h1 * 0.15, s * w1 * 0.4), (xs * 1.06, -h1 * 0.15, s * w1 * 0.4 + s * 0.3),
             (xs * 0.9, -h1 * 0.3, s * w1 * 0.4 + s * 0.3),
             (xs * 0.9, h1 * 0.3, s * w1 * 0.4), (xs * 1.06, h1 * 0.15, s * w1 * 0.4), (xs * 1.06, h1 * 0.15, s * (w1 * 0.4 + 2.2)),
             (xs * 0.9, h1 * 0.3, s * (w1 * 0.4 + 0.3))]
        k.hexa(p, 'gunplate', [tp(M, q) for q in P], flags=('edge',))
    piston(p, M, (h0 * 0.7, -h0 * 0.55, 0.0), (xs * 0.62, -h1 * 0.75, 0.0), 1.0 if big else 0.75)


def build_hip6(p, spec):
    y = spec.hip_y
    R = 17.0
    # sechseckiger Traeger (Ober- und Unterplatte), Bauchpanzer, Sockel
    pts = [(R * math.sin(math.radians(a)), -R * math.cos(math.radians(a))) for a in range(0, 360, 60)]
    k.ep.extrude(p, 'gunmetal', [(x, -z) for (x, z) in pts], 5.0, ep.mul(ep.M_t(0.0, y, 0.0), ep.M_rx(math.pi / 2)), side_mat='gunplate',
                 flags=('edge',))
    pts2 = [(R * 0.72 * math.sin(math.radians(a + 30)), -R * 0.72 * math.cos(math.radians(a + 30))) for a in range(0, 360, 60)]
    k.ep.extrude(p, 'gunplate', [(x, -z) for (x, z) in pts2], 3.0, ep.mul(ep.M_t(0.0, y + 3.6, 0.0), ep.M_rx(math.pi / 2)), side_mat='gunmetal',
                 flags=('edge',))
    # Bauch: umgedrehter Pyramidenstumpf mit roter Lampe
    k.lathe(p, 'gunmetal', [(0.0, R * 0.85), (-7.0, R * 0.55), (-10.0, R * 0.25), (-10.5, 0.0)], (0.0, y - 2.4, 0.0), sides=6, sharp=30.0)
    k.lathe(p, 'lamp_red', [(0.0, 2.2), (-1.4, 1.6), (-1.8, 0.0)], (0.0, y - 12.6, 0.0), sides=10)
    # Drehkranz oben (dort sitzt der Rumpf)
    k.lathe(p, 'steel', [(0.0, 9.5), (1.2, 9.5), (1.4, 8.5), (1.4, 0.0)], (0.0, y + 5.1, 0.0), sides=18)
    for i, (S, deg, reach) in enumerate(spec.sockets):
        S = np.asarray(S, float)
        d = hdir(deg)
        k.lathe(p, 'gunplate', [(-3.6, 0.0), (-3.6, 5.6), (-2.6, 6.4), (2.6, 6.4), (3.6, 5.6), (3.6, 0.0)], tuple(S), sides=14, sharp=35.0)
        # Versteifung vom Sockel zur Mitte
        k.bar(p, 'gunmetal', tuple(S - d * 2.0 + UP * -2.5), (0.0, y - 4.0, 0.0), 1.2, sides=6)
        lamp(p, M_of(np.eye(3), S + d * 3.0 + UP * 3.6), 0.0, 0.0, 0.0, 0.6)
    k.connector(p, 0.0, y + 6.6, 0.0)


def build_hip8(p, spec):
    y = spec.hip_y
    # langer Kiel (Cybran-Schiff an Land): flacher Rahmen mit Seitenholmen, darunter ein Kielbalken
    k.box(p, 'gunmetal', (-11.0, y - 2.4, -30.0), (11.0, y + 2.4, 30.0), bevel=1.0, flags=('edge',))
    k.box(p, 'gunplate', (-8.0, y + 2.0, -26.0), (8.0, y + 4.2, 26.0), bevel=0.8, flags=('edge',))
    k.hexa(p, 'gunmetal', [(-6.0, y - 9.0, -24.0), (6.0, y - 9.0, -24.0), (6.0, y - 9.0, 24.0), (-6.0, y - 9.0, 24.0),
                           (-10.0, y - 2.0, -30.0), (10.0, y - 2.0, -30.0), (10.0, y - 2.0, 30.0), (-10.0, y - 2.0, 30.0)], flags=('edge',))
    for s in (-1, 1):
        k.bar(p, 'steel', (s * 11.5, y, -28.0), (s * 11.5, y, 28.0), 1.1, sides=8)
        for z in (-20.0, 0.0, 20.0):
            lamp(p, M_of(np.eye(3), np.array([s * 11.8, y + 2.8, z])), 0.0, 0.0, 0.0, 0.5)
    for i, (S, deg, reach) in enumerate(spec.sockets):
        k.lathe(p, 'gunplate', [(-2.8, 0.0), (-2.8, 4.2), (-2.0, 4.9), (2.0, 4.9), (2.8, 4.2), (2.8, 0.0)], tuple(S), sides=12, sharp=35.0)
    k.lathe(p, 'lamp_red', [(0.0, 1.8), (-1.2, 1.3), (-1.5, 0.0)], (0.0, y - 9.0, 0.0), sides=10)
    k.connector(p, 0.0, y + 4.4, 0.0)


# ---------------------------------------------------------------------------------------------------------------------------------
# Ausgabe: je Glied eine Ebene, Punkte im Gliedsystem, Bewegung per ANIMOBJECT
# ---------------------------------------------------------------------------------------------------------------------------------
def euler_xyz(R):
    """R = Rx(p) Ry(d) Rz(r) (wie levelAnimMatrix in der Engine) -> (p, d, r) in Grad"""
    d = math.asin(max(-1.0, min(1.0, R[0, 2])))
    if abs(R[0, 2]) < 0.9999:
        p_ = math.atan2(-R[1, 2], R[2, 2])
        r = math.atan2(-R[0, 1], R[0, 0])
    else:
        p_ = math.atan2(R[2, 1], R[1, 1]); r = 0.0
    return math.degrees(p_), math.degrees(d), math.degrees(r)


def Rx(a):
    c, s = math.cos(a), math.sin(a); return np.array([[1, 0, 0], [0, c, -s], [0, s, c]])


def Ry(a):
    c, s = math.cos(a), math.sin(a); return np.array([[c, 0, s], [0, 1, 0], [-s, 0, c]])


def Rz(a):
    c, s = math.cos(a), math.sin(a); return np.array([[c, -s, 0], [s, c, 0], [0, 0, 1]])


def frame_line(i, R, o):
    p_, d, r = euler_xyz(R)
    # Pruefung: die Engine setzt die Drehung genau so wieder zusammen
    Rb = Rx(math.radians(p_)) @ Ry(math.radians(d)) @ Rz(math.radians(r))
    assert np.abs(Rb - R).max() < 1e-4, (R, Rb)
    # Datei: Lage (x, Tiefe, Hoehe) * 1000; Winkel (Neigung, Rollen, Richtung) * -1000
    return '\t%d %d %d %d %d %d %d 1 1 1' % (i, round(o[0] * 1000), round(o[2] * 1000), round(o[1] * 1000),
                                            round(-p_ * 1000), round(-r * 1000), round(-d * 1000))


class Writer:
    def __init__(self, spec, rest_frames, seg_ranges, hip_range, out_names, page):
        self.spec = spec
        self.rest = rest_frames
        self.seg_ranges = seg_ranges
        self.hip_range = hip_range
        self.out = out_names
        self.page = page

    def level_geometry(self, part, rng, M):
        Minv = np.linalg.inv(M)
        Rinv = Minv[:3, :3]
        pts, pidx, polys = [], {}, []
        for ch in part.charts[rng[0]:rng[1]]:
            for t in ch.ptris:
                ids = []
                for (p, n, uvl, px) in t:
                    q = (Minv @ np.array([p[0], p[1], p[2], 1.0]))[:3]
                    key = tuple(round(float(c), 3) for c in q)
                    if key not in pidx:
                        pidx[key] = len(pts); pts.append(key)
                    ids.append(pidx[key])
                if len(set(ids)) < 3:
                    continue
                ns = [Rinv @ np.asarray(v[1], float) for v in t]
                polys.append((ids, ns, [(v[3][0] / ep.ATLAS, v[3][1] / ep.ATLAS) for v in t]))
        return pts, polys

    def __call__(self, part, path, page, tc=True, glow=True):
        spec = self.spec
        levels = [(self.hip_range, np.eye(4))] + [(rng, M_of(*self.rest[j])) for j, rng in enumerate(self.seg_ranges)]
        geo = [self.level_geometry(part, rng, M) for rng, M in levels]
        conn = part.connectors[0] if part.connectors else (0.0, spec.hip_y, 0.0)
        # Bildfolgen je Ebene: Grundhaltung (1 Bild), Gang (Gehen NF + Rennen NF), Wasser (1 Bild)
        anims = {}
        anims['std'] = [[(np.eye(3), np.zeros(3))]] + [[f] for f in seg_frames(spec, pose(spec))]
        walk = [seg_frames(spec, pose(spec, q / NF, run=False)) for q in range(NF)]
        run = [seg_frames(spec, pose(spec, q / NF, run=True)) for q in range(NF)]
        seq = walk + run
        anims['run'] = [[(np.eye(3), np.zeros(3))] * (2 * NF)] + [[seq[f][j] for f in range(2 * NF)] for j in range(len(self.seg_ranges))]
        # im Wasser liegt der Rumpf tief: alles um SWIM_DROP tiefer (Kiel unter Wasser, die hochgeklappten Beine darueber)
        drop = np.array([0.0, -SWIM_DROP, 0.0])
        anims['swim'] = [[(np.eye(3), drop)]] + [[(R, o + drop)] for (R, o) in seg_frames(spec, pose(spec, swim=True))]
        total = 0
        for kind, fname in self.out.items():
            # (11.12.) Gang weich zwischen den Bildern (die Engine bleibt am Zyklusende in der Gangstufe, display3d modAnimWrapBlock)
            o = ['PIE 3', 'TYPE %d' % (10200 if tc else 200), 'INTERPOLATE %d' % (1 if kind == 'run' else 0), 'TEXTURE 0 %s.png 0 0' % page,
                 'NORMALMAP 0 %s_nm.png' % page,
                 'SPECULARMAP 0 %s_spec.png' % page]
            if kind == 'std' and 'run' in self.out:
                o.append('EVENT 1 %s' % self.out['run'])
            o.append('LEVELS %d' % len(levels))
            for li, (pts, polys) in enumerate(geo):
                o += ['LEVEL %d' % (li + 1), 'POINTS %d' % len(pts)]
                o += ['\t%g %g %g' % q for q in pts]
                o.append('NORMALS %d' % len(polys))
                o += ['\t' + ' '.join('%g %g %g' % tuple(round(float(c), 4) for c in n) for n in ns) for _, ns, _ in polys]
                o.append('POLYGONS %d' % len(polys))
                o += ['\t200 3 %d %d %d ' % tuple(ids) + ' '.join('%.6f %.6f' % uv for uv in uvs) for ids, _, uvs in polys]
                fr = anims[kind][li]
                o.append('ANIMOBJECT 40 0 %d' % len(fr))
                o += [frame_line(fi, R, org) for fi, (R, org) in enumerate(fr)]
                if li == 0:
                    cy = conn[1] if kind != 'swim' else conn[1] - SWIM_DROP
                    o.append('CONNECTORS 1')
                    o.append('\t%d %d %d' % (round(conn[0]), round(conn[2]), round(cy)))
                total += len(polys)
            open(os.path.join(ROOT, 'data', 'base', 'components', 'prop', fname), 'w').write('\n'.join(o) + '\n')
        return sum(len(g[0]) for g in geo), sum(len(g[1]) for g in geo)


def build(spec, big, hipfn):
    p = k.RRPart(spec.name, 4.0)
    rest = seg_frames(spec, pose(spec))
    n0 = len(p.charts)
    hipfn(p, spec)
    hip_range = (n0, len(p.charts))
    ranges = []
    builders = (build_coxa, build_femur, build_tibia)
    lens = (spec.Lc, spec.Lf, spec.Lt)
    for j, (R, o) in enumerate(rest):
        a = len(p.charts)
        builders[j % 3](p, M_of(R, o), lens[j % 3], big)
        ranges.append((a, len(p.charts)))
    return p, rest, ranges, hip_range


def spider6():
    hip_y = 34.0
    socks = []
    for deg in (-38.0, 38.0, -90.0, 90.0, -142.0, 142.0):
        d = hdir(deg)
        socks.append((tuple(d * 14.5 + UP * hip_y), deg, 48.0 + 14.5))
    # Dreifuss: vorn links, mitte rechts, hinten links zusammen
    groups = [0.0, 0.5, 0.5, 0.0, 0.0, 0.5]
    spec = Spec('modspider6', socks, 12.0, 48.0, 64.0, 0, groups, stride=56.0, run_stride=88.0, duty=0.62, run_duty=0.46,
                lift=13.0, run_lift=19.0, hip_y=hip_y)
    # Sockelposition: ab dort zaehlt der Fussabstand
    spec.sockets = [(s, deg, 46.0) for (s, deg, _) in socks]
    return spec


def spider8():
    hip_y = 22.0
    socks = []
    for (z, deg) in ((-24.0, 48.0), (-8.0, 80.0), (8.0, 104.0), (24.0, 134.0)):
        for s in (-1, 1):
            socks.append(((s * 12.0, hip_y - 1.0, z), s * deg, 30.0))
    # Viererschritt: L1 R2 L3 R4 gegen R1 L2 R3 L4
    groups = []
    for i in range(4):
        groups += [0.0 if i % 2 == 0 else 0.5, 0.5 if i % 2 == 0 else 0.0]
    spec = Spec('modspider8', socks, 7.0, 30.0, 38.0, 0, groups, stride=44.0, run_stride=66.0, duty=0.58, run_duty=0.48,
                lift=8.0, run_lift=12.0, hip_y=hip_y)
    return spec


def make(spec, big, hipfn, page, outs, atlas):
    part, rest, ranges, hip_range = build(spec, big, hipfn)
    w = Writer(spec, rest, ranges, hip_range, outs, page)
    old = k.write_pie
    k.write_pie = w
    try:
        k.build_and_write(part, ROOT, page, os.path.join('data', 'base', 'components', 'prop', outs['std']), atlas=atlas, maxd=24.0, tc=True,
                          ground=0.0, stride=2)
    finally:
        k.write_pie = old


def main():
    os.makedirs(os.path.join(ROOT, 'data', 'base', 'components', 'prop'), exist_ok=True)
    want = set(sys.argv[1:])
    if not want or '6' in want:
        make(spider6(), True, build_hip6, 'page-2988', {'std': 'modspider6_std.pie', 'run': 'modspider6_run.pie'}, 2048)
    if not want or '8' in want:
        make(spider8(), False, build_hip8, 'page-2989', {'std': 'modspider8_std.pie', 'run': 'modspider8_run.pie',
                                                         'swim': 'modspider8_swim.pie'}, 1024)


if __name__ == '__main__':
    main()
