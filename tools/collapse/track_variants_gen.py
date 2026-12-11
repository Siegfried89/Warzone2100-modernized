#!/usr/bin/env python3
"""track_variants_gen.py - neue Kettenlaufwerke (Collapse Protocol).

Nutzer 11.12. 03:54: "Noch mehrere Versionen des Kettenantriebes machen. AAA Qualitaet. Als Trapez dass unten laenger ist, Als Trapez das
oben laenger ist, (Rhomboid Tank tracks), und eine variante die ein konisches Langloch beschreibt (hinten dicker als vorne)".

Je Form ein Modell mit beiden Ketten (wie die WZ-Laufwerke prltrk1/prmtrk2/prhtrk3), echte Geometrie:
  - Kettenband als geschlossene Schleife um die Rollen (Tangenten + Boegen), Lauf-/Innen-/Seitenflaechen,
  - Laufrollen mit Gummibandage und gewoelbter Scheibe, Leitrad, Turas (Zahnrad mit echten Zaehnen), Stuetzrollen oben,
  - Rahmenblech innen (zum Rumpf hin).
Kleine Teile (Greifstege, Bolzen, Fuehrungszaehne, Fugen) in Farb-/Normalen-/Glanzkarte (rr_kit: tlink/tlinkin/tlinkside), Verdeckung
eingebacken. Die Kettenglieder laufen beim Fahren (Textur-Animation 16 Bilder je Glied wie tracksanim.py - die Engine waehlt das Bild nach
der gefahrenen Strecke). Gebaut in mittlerer Groesse (wie prmtrk2); die Engine passt die Form beim Laden je Rumpf auf dessen
Kettenlaufwerk ein (src/modtrackvar.cpp: Lage/Breite der Ketten, Laenge, Hoehe - gleiche Textur).

Ausgabe: data/base/components/prop/modtrk_<form>_m.pie, data/base/modtex/page-<n>*.png
"""
import math
import os
import sys

import numpy as np

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import extparts_gen as ep   # noqa: E402
import rr_kit as k          # noqa: E402

ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..'))
FRAMES = 16
T = 2.2            # Dicke des Kettenbandes
W = 19.0           # Breite einer Kette
XC = 31.0          # Mitte der Kette (mittlere Groesse: x 21..41 wie prmtrk2)
L = 79.0           # Laenge (z -39.5 .. 39.5)
H = 24.0           # Hoehe
LINK = 3.1         # Glied-Teilung (wird auf ganzzahlig viele Glieder angepasst)



# ---------------------------------------------------------------------------------------------------------------------------------
# Formen: Kreise (Mitte z, y; Innenradius des Bandes) im Uhrzeigersinn (Seitenansicht, z nach hinten, y nach oben): vorn oben zuerst
# ---------------------------------------------------------------------------------------------------------------------------------
def shapes():
    zf, zr = -L / 2 + T, L / 2 - T      # Aussenkante vorn/hinten minus Banddicke
    out = {}
    # 1) Trapez, unten laenger: grosses Leitrad/Turas unten an den Enden, oben kleine Umlenkrollen weit eingerueckt
    rb, rt, inset = 6.8, 2.6, 17.0
    out['tzl'] = dict(
        name='Trapezoid Tracks (long base)',
        circles=[(zf + rt + inset, H - T - rt, rt, 'roller'), (zr - rt - inset, H - T - rt, rt, 'roller'),
                 (zr - rb, T + rb, rb, 'sprocket'), (zf + rb, T + rb, rb, 'idler')],
        road=dict(n=4, r=4.9), returns=[])
    # 2) Trapez, oben laenger: Leitrad vorn oben, Turas hinten oben, Laufrollen unten (kuerzere Auflage), zwei Stuetzrollen
    rf, rs, rw = 5.6, 6.2, 4.8
    out['tzh'] = dict(
        name='Trapezoid Tracks (long top)',
        circles=[(zf + rf, H - T - rf, rf, 'idler'), (zr - rs, H - T - rs, rs, 'sprocket'),
                 (zr - rs - 7.5, T + rw, rw, 'road'), (zf + rf + 7.5, T + rw, rw, 'road')],
        road=dict(n=3, r=rw), returns=[(-0.30, 1.7), (0.28, 1.7)])
    # 3) Rhomboid (wie die ersten Panzer, Mark IV): hoeher als die anderen (umschliesst die Rumpfseite), Nase vorn oben am hoechsten und
    #    weit vorgezogen (lange flache Schraege vorn), oberes Trum faellt nach hinten leicht ab, Heck steil; Auflage hinten, viele kleine Rollen
    HR = H * 1.32
    rn, rr_, rbt = 3.2, 4.0, 4.4
    out['rho'] = dict(
        name='Rhomboid Tracks',
        circles=[(zf + rn, HR - T - rn, rn, 'idler'), (zr - rr_, HR * 0.86 - T - rr_, rr_, 'sprocket'),
                 (zr - 9.0, T + rbt, rbt, 'road'), (zf + 27.0, T + rbt, rbt, 'road')],
        road=dict(n=5, r=3.1), returns=[])
    # 4) konisches Langloch: vorn kleines Leitrad, hinten grosses Turas (hinten dicker als vorne), unten flach auf dem Boden
    r1, r2 = 4.2, H / 2 - T
    out['tap'] = dict(
        name='Tapered Tracks',
        circles=[(zf + r1, T + r1, r1, 'idler'), (zr - r2, T + r2, r2, 'sprocket')],
        road=dict(n=4, r=4.0), returns=[])
    return out


def ext_tangent(c1, r1, c2, r2):
    """Aussentangente fuer den Umlauf im Uhrzeigersinn (Aussenseite links der Laufrichtung)"""
    c1, c2 = np.asarray(c1, float), np.asarray(c2, float)
    d = c2 - c1
    D = float(np.linalg.norm(d))
    d /= D
    left = np.array([-d[1], d[0]])
    kk = (r1 - r2) / D
    n = kk * d + math.sqrt(max(0.0, 1 - kk * kk)) * left
    return c1 + r1 * n, c2 + r2 * n, n


def belt_path(circles):
    """geschlossene Innenkontur [(punkt, aussennormale)] und Bogenlaenge auf der Bandmitte"""
    nC = len(circles)
    tang = []
    for i in range(nC):
        a, b = circles[i], circles[(i + 1) % nC]
        tang.append(ext_tangent((a[0], a[1]), a[2], (b[0], b[1]), b[2]))
    pts = []
    for i in range(nC):
        z, y, r, _ = circles[i]
        c = np.array([z, y])
        n_in = tang[i - 1][2]          # Normale am Ende der eingehenden Tangente
        n_out = tang[i][2]             # Normale am Anfang der ausgehenden Tangente
        a0 = math.atan2(n_in[1], n_in[0])
        a1 = math.atan2(n_out[1], n_out[0])
        while a1 > a0:
            a1 -= 2 * math.pi           # im Uhrzeigersinn (Winkel nimmt ab)
        steps = max(1, int(math.ceil((a0 - a1) / math.radians(16.0))))
        for s in range(steps + 1):
            a = a0 + (a1 - a0) * s / steps
            nn = np.array([math.cos(a), math.sin(a)])
            pts.append((c + r * nn, nn))
        # gerades Stueck zur naechsten Rolle: Zwischenpunkte (fuer die Verdeckung und gleichmaessige Laengen)
        p0, p1, nn = tang[i]
        seg = float(np.linalg.norm(p1 - p0))
        m = max(1, int(seg / 10.0))
        for s in range(1, m):
            pts.append((p0 + (p1 - p0) * s / m, nn))
    # doppelte Punkte (Bogenende = Tangentenanfang) entfernen
    clean = []
    for p, n in pts:
        if clean and np.linalg.norm(p - clean[-1][0]) < 1e-4:
            continue
        clean.append((p, n))
    if np.linalg.norm(clean[0][0] - clean[-1][0]) < 1e-4:
        clean.pop()
    return clean


def add_quad(ch, P4, N4, UV4):
    ep.add_tri(ch, ep.M_id(), [P4[0], P4[1], P4[2]], [N4[0], N4[1], N4[2]], [UV4[0], UV4[1], UV4[2]])
    ep.add_tri(ch, ep.M_id(), [P4[0], P4[2], P4[3]], [N4[0], N4[2], N4[3]], [UV4[0], UV4[2], UV4[3]])


def belt(p, path, x0, x1, link):
    """Kettenband: Lauf-, Innen- und Seitenflaechen. v = Bogenlaenge der Bandmitte; danach ein Glied Verlaengerung (nur fuer die Textur,
    wird nicht ausgegeben), damit die Animation nicht aus der Insel laeuft."""
    n = len(path)
    inner = [np.array([0.0, q[0][1], q[0][0]]) for q in path]          # (x, y, z) ohne x
    nrm2 = [np.array([0.0, q[1][1], q[1][0]]) for q in path]
    mid = [inner[i] + nrm2[i] * (T / 2) for i in range(n)]
    s = [0.0]
    for i in range(1, n + 1):
        s.append(s[-1] + float(np.linalg.norm(mid[i % n] - mid[i - 1])))
    total = s[-1]
    nl = max(4, int(round(total / link)))
    p.link_period = total / nl
    ext = []      # (i, i+1, v0, v1) der Verlaengerung: dieselben Punkte wie der Anfang, v hinter dem Ende
    vv = 0.0
    i = 0
    while vv < p.link_period * 1.05 and i < n:
        ext.append((i, (i + 1) % n, total + s[i], total + s[i + 1]))
        vv = s[i + 1]
        i += 1
    charts = []
    for kind in ('out', 'in', 's0', 's1'):
        mat = {'out': 'tlink', 'in': 'tlinkin', 's0': 'tlinkside', 's1': 'tlinkside'}[kind]
        ch = p.chart(mat, ('anim',))
        charts.append(ch)

        def quad(i, j, v0, v1, ch=ch, kind=kind):
            a, b = inner[i], inner[j]
            na, nb = nrm2[i], nrm2[j]
            oa, ob = a + na * T, b + nb * T
            if kind == 'out':
                P4 = [oa + [x0, 0, 0], oa + [x1, 0, 0], ob + [x1, 0, 0], ob + [x0, 0, 0]]
                N4 = [na, na, nb, nb]
                UV = [(0, v0), (x1 - x0, v0), (x1 - x0, v1), (0, v1)]
            elif kind == 'in':
                P4 = [a + [x0, 0, 0], b + [x0, 0, 0], b + [x1, 0, 0], a + [x1, 0, 0]]
                N4 = [-na, -nb, -nb, -na]
                UV = [(0, v0), (0, v1), (x1 - x0, v1), (x1 - x0, v0)]
            else:
                xs = x0 if kind == 's0' else x1
                nx = np.array([-1.0 if kind == 's0' else 1.0, 0, 0])
                P4 = [a + [xs, 0, 0], oa + [xs, 0, 0], ob + [xs, 0, 0], b + [xs, 0, 0]]
                N4 = [nx] * 4
                UV = [(0, v0), (T, v0), (T, v1), (0, v1)]
            add_quad(ch, P4, N4, UV)
        for i2 in range(n):
            quad(i2, (i2 + 1) % n, s[i2], s[i2 + 1])
        ch.nreal = len(ch.tris)
        for (i2, j2, v0, v1) in ext:
            quad(i2, j2, v0, v1)
    return charts


def road_wheel(p, z, y, r, xa, xb, sx, tyre=True, sides=10):
    """Laufrolle zwischen xa und xb (x aufsteigend): EIN Drehkoerper von der Rumpfseite (offen, vom Rahmen verdeckt) ueber die Bandage
    (Gummi bzw. Stahl) zur gewoelbten Aussenscheibe mit Nabe - sparsam (ca. 120 Dreiecke), Feines in den Karten. sx = Seite (+1 rechts)"""
    wdt = xb - xa
    rim = r * 0.80
    prof = [(0.0, rim), (0.10 * wdt, r), (0.90 * wdt, r), (wdt, rim), (wdt * 0.97, r * 0.55), (wdt + 0.5, r * 0.30), (wdt + 0.5, 0.0)]
    # Bandage und Scheibe getrennt (eigene Materialien): Bandage = Punkte 0..3, Scheibe/Nabe = 3..6
    band, disc = prof[:4], prof[3:]
    c = (xa, y, z) if sx > 0 else (xb, y, z)
    ax = 'x' if sx > 0 else '-x'
    k.lathe(p, 'black' if tyre else 'steel', band, c, axis=ax, sides=sides, sharp=50.0)
    k.lathe(p, 'lgrey', disc, c, axis=ax, sides=sides, sharp=35.0)


def sprocket(p, z, y, r, xa, xb, sx):
    """Turas: Zahnkranz aussen (echte Zaehne), Trommel, Nabe mit Kappe"""
    teeth = max(9, int(round(2 * math.pi * r / 3.2)))
    wdt = xb - xa
    a, b = (xb - wdt * 0.30, xb) if sx > 0 else (xa, xa + wdt * 0.30)
    poly = []
    for i in range(teeth * 2):
        ang = 2 * math.pi * i / (teeth * 2)
        rr = r + 0.9 if i % 2 == 0 else r - 0.5
        poly.append((math.cos(ang) * rr, math.sin(ang) * rr))
    M = ep.mul(ep.M_t((a + b) / 2, y, z), ep.M_ry(math.pi / 2))   # lokal z -> Modell x (Dicke), lokal x/y -> Modell -z/y
    ep.extrude(p, 'steel', poly, b - a, M, side_mat='steel', flags=(), side_flags=('edge',))
    c = (xa, y, z) if sx > 0 else (xb, y, z)
    ax = 'x' if sx > 0 else '-x'
    drum = [(0.0, r * 0.7), (wdt * 0.68, r * 0.7)]
    k.lathe(p, 'dgrey', drum, c, axis=ax, sides=10, sharp=50.0)
    cap = [(wdt, r * 0.42), (wdt + 0.9, r * 0.34), (wdt + 1.2, r * 0.18), (wdt + 1.2, 0.0)]
    k.lathe(p, 'steel', cap, c, axis=ax, sides=10, sharp=40.0)


def frame_plate(p, path, xs, sx):
    """Rahmenblech innen (zum Rumpf hin) in der Schleife, leicht eingerueckt"""
    pts = [np.array(q[0]) - np.array(q[1]) * 1.2 for q in path]
    poly = [(float(q[0]), float(q[1])) for q in pts]       # (z, y)
    # flach in der Ebene x = xs; ep.flat_poly erwartet 3D-Punkte
    P3 = [(xs, y, z) for (z, y) in poly]
    ep.flat_poly(p, 'dgrey', P3, normal=(float(sx), 0, 0), flags=('rivets',))   # nach aussen sichtbar (zwischen den Rollen)


def build(key, d):
    p = k.RRPart('modtrk_' + key, 5.0)
    circles = d['circles']
    path = belt_path(circles)
    p.belt_charts = []
    for sx in (-1, 1):
        x0, x1 = sx * XC - W / 2, sx * XC + W / 2
        p.belt_charts += belt(p, path, x0, x1, LINK)
        xin = x0 if sx > 0 else x1                    # Rumpfseite
        frame_plate(p, path, xin + sx * 0.6, sx)
        wa, wb = x0 + 1.4, x1 - 1.4                   # Rollen etwas schmaler als das Band
        for (z, y, r, kind) in circles:
            rr = r - 0.15
            if kind == 'sprocket':
                sprocket(p, z, y, rr, wa, wb, sx)
            elif kind == 'roller':
                road_wheel(p, z, y, rr, wa + 2.0, wb - 2.0, sx, tyre=False, sides=8)
            else:
                road_wheel(p, z, y, rr, wa, wb, sx, tyre=(kind != 'idler'))
        # Laufrollen auf dem unteren Trum zwischen den bodennahen Rollen
        low = [c for c in circles if c[1] - c[2] < T + 0.5]
        if len(low) >= 2:
            za = min(c[0] for c in low); zb = max(c[0] for c in low)
            ra = [c[2] for c in low if c[0] == za][0]; rb = [c[2] for c in low if c[0] == zb][0]
            n = d['road']['n']; r = d['road']['r']
            z0, z1 = za + ra + r + 0.4, zb - rb - r - 0.4
            for i in range(n):
                z = z0 + (z1 - z0) * (i / max(1, n - 1)) if n > 1 else (z0 + z1) / 2
                road_wheel(p, z, T + r, r - 0.1, wa, wb, sx)
        # Stuetzrollen unter dem oberen Trum
        for (f, r) in d['returns']:
            road_wheel(p, f * L, H - T - r, r - 0.1, sx * XC - 3.0, sx * XC + 3.0, sx, tyre=False, sides=8)
    return p


def pack_noanimrot(part, cell_x, cell_y):
    """wie ep.pack, aber Kettenband-Inseln nie drehen (v muss in der Textur senkrecht laufen - die Animation verschiebt v)"""
    boxes = []
    for ci, ch in enumerate(part.charts):
        uv = np.array([v[2] for t in ch.tris for v in t])
        mn, mx = uv.min(0), uv.max(0)
        w, h = mx - mn
        rot = (h > w * 1.15) and ('anim' not in ch.flags)
        boxes.append((ci, mn, (h, w) if rot else (w, h), rot))
    area = sum(b[2][0] * b[2][1] for b in boxes)
    s = math.sqrt((ep.CELL - 2 * ep.PAD) ** 2 * 0.62 / max(area, 1e-6))
    order = sorted(boxes, key=lambda b: -b[2][1])
    place = {}
    for _ in range(300):
        place = {}
        x = y = ep.PAD; shelf = 0; ok = True
        for ci, mn, (w, h), rot in order:
            pw, ph = max(2, int(math.ceil(w * s))) + ep.PAD, max(2, int(math.ceil(h * s))) + ep.PAD
            if x + pw > ep.CELL:
                x = ep.PAD; y += shelf; shelf = 0
            if y + ph > ep.CELL or pw > ep.CELL:
                ok = False; break
            place[ci] = (x, y)
            x += pw; shelf = max(shelf, ph)
        if ok:
            break
        s *= 0.97
    part.texel = s
    for ci, mn, (w, h), rot in boxes:
        ox, oy = place[ci]
        ch = part.charts[ci]
        nt = []
        for t in ch.tris:
            vv = []
            for (pp, nn, (u, v)) in t:
                lu, lv = u - mn[0], v - mn[1]
                if rot:
                    lu, lv = (v - mn[1]), (u - mn[0])
                vv.append((pp, nn, (u, v), (cell_x * ep.CELL + ox + lu * s + ep.PAD / 2.0, cell_y * ep.CELL + oy + lv * s + ep.PAD / 2.0)))
            nt.append(vv)
        ch.ptris = nt
        ch.rot = rot
        ch.size = (w, h)
    return s


def write_pie_anim(part, path, page):
    """wie rr_kit.write_pie, aber ohne die Verlaengerungs-Dreiecke und mit Textur-Animation fuer das Kettenband"""
    pts, pidx = [], {}
    polys = []
    tH = part.link_period * part.texel / FRAMES / ep.ATLAS
    for ch in part.charts:
        nreal = getattr(ch, 'nreal', len(ch.ptris))
        anim = 'anim' in ch.flags
        for t in ch.ptris[:nreal]:
            ids = []
            for (pp, n, uvl, px) in t:
                key = tuple(round(float(c), 3) for c in pp)
                if key not in pidx:
                    pidx[key] = len(pts); pts.append(key)
                ids.append(pidx[key])
            if len(set(ids)) < 3:
                continue
            polys.append((ids, [v[1] for v in t], [(v[3][0] / ep.ATLAS, v[3][1] / ep.ATLAS) for v in t], anim))
    o = ['PIE 3', 'TYPE 200', 'TEXTURE 0 %s.png 0 0' % page, 'NORMALMAP 0 %s_nm.png' % page, 'SPECULARMAP 0 %s_spec.png' % page,
         'LEVELS 1', 'LEVEL 1', 'POINTS %d' % len(pts)]
    o += ['\t%g %g %g' % q for q in pts]
    o.append('NORMALS %d' % len(polys))
    o += ['\t' + ' '.join('%g %g %g' % tuple(round(float(c), 4) for c in n) for n in ns) for _, ns, _, _ in polys]
    o.append('POLYGONS %d' % len(polys))
    for ids, _, uvs, anim in polys:
        if anim:
            o.append('\t4200 3 %d %d %d %d %d %.6f %.6f ' % (tuple(ids) + (FRAMES, 100, 1.0, tH)) + ' '.join('%.6f %.6f' % uv for uv in uvs))
        else:
            o.append('\t200 3 %d %d %d ' % tuple(ids) + ' '.join('%.6f %.6f' % uv for uv in uvs))
    open(path, 'w').write('\n'.join(o) + '\n')
    return pts, len(polys)


def main():
    from PIL import Image
    pages = {'tzl': 'page-2983', 'tzh': 'page-2984', 'rho': 'page-2985', 'tap': 'page-2986'}
    only = sys.argv[1:]
    for key, d in shapes().items():
        if only and key not in only:
            continue
        part = build(key, d)
        page = pages[key]
        ep.PAGE = page
        ep.ATLAS = ep.CELL = 1024
        ep.GRID = 1
        ep.PAD = 6
        buf = ep.Buf()
        pack_noanimrot(part, 0, 0)
        ep.raster(buf, part)
        buf.parts = [part]
        a = k.bake_ao(part, buf, 14.0, stride=2, ground=0.0)
        col, nm, spc, tcm, glw = k.shade(buf, a, part)
        covered = buf.chart >= 0
        col = ep.dilate(col, covered); nm = ep.dilate(nm, covered); spc = ep.dilate(spc, covered)
        td = os.path.join(ROOT, 'data', 'base', 'modtex')
        Image.fromarray(col.clip(0, 255).astype(np.uint8)).save(os.path.join(td, page + '.png'))
        Image.fromarray(((nm * 0.5 + 0.5) * 255).clip(0, 255).astype(np.uint8)).save(os.path.join(td, page + '_nm.png'))
        Image.fromarray(np.repeat(spc.clip(0, 255).astype(np.uint8)[..., None], 3, -1)).save(os.path.join(td, page + '_spec.png'))
        dm = os.path.join(ROOT, 'data', 'base', 'components', 'prop', 'modtrk_%s_m.pie' % key)
        pts, npoly = write_pie_anim(part, dm, page)
        print('%-4s %-30s Punkte %5d Dreiecke %5d Texel/Einheit %.2f Glied %.2f' % (key, d['name'], len(pts), npoly, part.texel, part.link_period))


if __name__ == '__main__':
    main()
