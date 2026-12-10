#!/usr/bin/env python3
# Holo-Turm nach der PlayStation-Fassung von Warzone 2100 (Collapse Protocol, Wunsch 07.12. 17:47 "bring diesen holoturret wieder. Er ist
# etwas eckiger geformt ... Er ist der aus der WZ 2100 PS1 Version. Die PC version hatte den haesslichen. Dieser hier ist klar umrissen
# und on point. Nur noch den verwenden."): der Platzhalter-Turm (Waffenplaetze in der Hull Forge, Null-Waffe) als flacher, eckiger Keil
# mit schraeger Front, flachem Deck und einer erhabenen Leiste links - eigener Nachbau nach dem Bildschirmfoto (nur abgemessen).
# AAA-Vorgaben: echte Geometrie mit Fasen und gebogenen Normalen (klare Lichtkanten = "klar umrissen"), eigene Farb-/Normalen-/
# Glanzkarte, eingebackene Verdeckung. Hellgruen wie auf dem PS1-Bild, unabhaengig von der Spielerfarbe (die ist inzwischen ein
# Tarnmuster - darauf waere der Holo-Turm nicht mehr klar umrissen), mit leichtem Eigenleuchten und feinen Abtastzeilen (Hologramm).
# Ausgabe: data/base/components/weapons/modholoturret.pie, data/base/modtex/page-2925-modholo{,_nm,_spec,_glow}.png
# Nutzt die Werkzeuge von extparts_gen.py (Inseln packen, rastern, Verdeckung backen).
import math, os, sys
import numpy as np
from PIL import Image
from scipy import ndimage

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import extparts_gen as ep   # noqa: E402

ROOT = sys.argv[1] if len(sys.argv) > 1 else os.path.abspath(os.path.join(os.path.dirname(__file__), '..', '..'))
ep.PAGE = PAGE = 'page-2925-modholo'
ep.ATLAS = ep.CELL = 512
ep.GRID = 1
ep.PAD = 6
nrm = ep.nrm


def offset_poly(P, d):
    """einfaches konvexes Polygon (CCW in (z, y)) um d nach innen versetzen"""
    n = len(P)
    out = []
    for i in range(n):
        a, b, c = np.array(P[i - 1], float), np.array(P[i], float), np.array(P[(i + 1) % n], float)
        e1, e2 = nrm(b - a), nrm(c - b)
        n1, n2 = np.array([-e1[1], e1[0]]), np.array([-e2[1], e2[0]])   # Innennormalen (CCW)
        m = nrm(n1 + n2)
        out.append(b + m * d / max(np.dot(m, n1), 0.3))
    return out


def ccw(P):
    a = sum(P[i][0] * P[(i + 1) % len(P)][1] - P[(i + 1) % len(P)][0] * P[i][1] for i in range(len(P)))
    return P if a > 0 else list(reversed(P))


def chamfer_prism(part, mat, edge_mat, prof, x0, x1, c):
    """Prisma: Profil prof [(z, y)] (konvex) laengs x von x0 bis x1. Alle Kanten gefast (Breite c), Normalen auf den Fasen gebogen."""
    P = [np.array(p, float) for p in ccw(prof)]
    Q = offset_poly(P, c)                       # eingerueckt: Seitenflaechen
    n = len(P)
    xi0, xi1 = x0 + c, x1 - c
    seg_n = []
    for i in range(n):
        d = P[(i + 1) % n] - P[i]
        seg_n.append(nrm((0.0, -d[0], d[1])))  # (x, y, z): Aussennormale im Profil (z, y) -> 3D
    def V(x, zy):
        return (x, zy[1], zy[0])
    # Seitenflaechen x = x0 / x1 (eingeruecktes Profil)
    ep.flat_poly(part, mat, [V(x1, q) for q in Q], normal=(1, 0, 0))
    ep.flat_poly(part, mat, [V(x0, q) for q in reversed(Q)], normal=(-1, 0, 0))
    for i in range(n):
        j = (i + 1) % n
        sn = np.array([0.0, seg_n[i][1], seg_n[i][2]])
        # Laengsflaeche zwischen den Fasen
        L = float(np.linalg.norm(P[j] - P[i]))
        a0, a1 = P[i] + (P[j] - P[i]) * (c / max(L, 1e-6)), P[j] - (P[j] - P[i]) * (c / max(L, 1e-6))
        ch = part.chart(mat)
        q = [V(xi0, a0), V(xi1, a0), V(xi1, a1), V(xi0, a1)]
        w = xi1 - xi0; ll = float(np.linalg.norm(a1 - a0))
        uv = [(0, 0), (w, 0), (w, ll), (0, ll)]
        ep.add_tri(ch, ep.M_id(), [q[0], q[1], q[2]], [sn] * 3, [uv[0], uv[1], uv[2]])
        ep.add_tri(ch, ep.M_id(), [q[0], q[2], q[3]], [sn] * 3, [uv[0], uv[2], uv[3]])
        # Fasen links/rechts dieser Flaeche (zu den Seitenflaechen)
        for side, xs, xf, sx in ((1, xi1, x1, 1.0), (-1, xi0, x0, -1.0)):
            qa, qb = Q[i], Q[j]
            pts = [V(xs, a0), V(xs, a1), V(xf, qb), V(xf, qa)]
            ns = [sn, sn, np.array([sx, 0, 0]), np.array([sx, 0, 0])]
            ch = part.chart(edge_mat, {'edge'})
            uv = [(0, 0), (ll, 0), (ll, c * 1.4), (0, c * 1.4)]
            ep.add_tri(ch, ep.M_id(), [pts[0], pts[1], pts[2]], [ns[0], ns[1], ns[2]], [uv[0], uv[1], uv[2]])
            ep.add_tri(ch, ep.M_id(), [pts[0], pts[2], pts[3]], [ns[0], ns[2], ns[3]], [uv[0], uv[2], uv[3]])
    # Fasen zwischen zwei Laengsflaechen (an den Profilecken), ueber die ganze Breite, mit Eckdreiecken zu den Seiten
    for i in range(n):
        h, j = i - 1, (i + 1) % n
        Lh = float(np.linalg.norm(P[i] - P[h])); Li = float(np.linalg.norm(P[j] - P[i]))
        b0 = P[i] - (P[i] - P[h]) * (c / max(Lh, 1e-6))     # Ende der vorigen Flaeche
        b1 = P[i] + (P[j] - P[i]) * (c / max(Li, 1e-6))     # Anfang dieser Flaeche
        nh = np.array([0.0, seg_n[h][1], seg_n[h][2]]); ni = np.array([0.0, seg_n[i][1], seg_n[i][2]])
        ch = part.chart(edge_mat, {'edge'})
        q = [V(xi0, b0), V(xi1, b0), V(xi1, b1), V(xi0, b1)]
        w = xi1 - xi0; ll = float(np.linalg.norm(b1 - b0))
        uv = [(0, 0), (w, 0), (w, ll), (0, ll)]
        ep.add_tri(ch, ep.M_id(), [q[0], q[1], q[2]], [nh, nh, ni], [uv[0], uv[1], uv[2]])
        ep.add_tri(ch, ep.M_id(), [q[0], q[2], q[3]], [nh, ni, ni], [uv[0], uv[2], uv[3]])
        for xs, xf, sx in ((xi1, x1, 1.0), (xi0, x0, -1.0)):
            ch = part.chart(edge_mat, {'edge'})
            pts = [V(xs, b0), V(xs, b1), V(xf, Q[i])]
            ep.add_tri(ch, ep.M_id(), pts, [nh, ni, np.array([sx, 0, 0])], [(0, 0), (ll, 0), (ll / 2, c)])


def build():
    part = ep.Part('modholoturret')
    # Rumpf-Keil (z vorn negativ): Lippe vorn, schraege Front, flaches Deck, hinten gefast, senkrechtes Heck
    body = [(-9.0, 0.0), (8.4, 0.0), (8.4, 4.5), (7.4, 5.6), (-3.4, 5.6), (-9.0, 1.5)]
    chamfer_prism(part, 'holo', 'holoedge', body, -5.9, 5.9, 0.55)
    # erhabene Leiste links auf dem Deck, vorn abgeschraegt
    ridge = [(-4.4, 5.4), (6.8, 5.4), (6.8, 6.5), (6.1, 7.15), (-2.4, 7.15)]
    chamfer_prism(part, 'holo', 'holoedge', ridge, -4.7, -2.3, 0.3)
    return part


def shade(buf, ao):
    S = ep.ATLAS
    col = np.zeros((S, S, 3)); hgt = np.zeros((S, S)); spc = np.zeros((S, S)); glw = np.zeros((S, S, 3))
    GREEN = np.array([118.0, 226.0, 128.0])
    for gid, (part, ch) in enumerate(buf.charts):
        m = buf.chart == gid
        if not m.any():
            continue
        pos = buf.pos[m]; nr = buf.nrm[m]
        nr = nr / (np.linalg.norm(nr, axis=1, keepdims=True) + 1e-9)
        x, y, z = pos[:, 0], pos[:, 1], pos[:, 2]
        seed = gid * 131 + 7
        n1 = ep.fbm(buf.cu[m] * 0.8, buf.cv[m] * 0.8, seed, 3) - 0.5
        scan = 0.86 + 0.14 * np.cos(y * 2 * math.pi / 0.55)          # feine waagerechte Abtastzeilen
        if ch.mat == 'holoedge':
            C = np.repeat(np.array([[196.0, 255.0, 204.0]]), len(x), 0) * (1 + 0.04 * n1[:, None])
            Hh = np.zeros(len(x)); Sp = 190 + 20 * n1
            G = C * 0.55
        else:
            Hh = np.zeros(len(x))
            top = nr[:, 1] > 0.9
            front = (nr[:, 2] < -0.4) & (nr[:, 1] > 0.2)
            bottom = nr[:, 1] < -0.9
            # Deck: Plattenfugen und ein Ring (Kennzeichen wie auf dem PS1-Bild)
            seam = (np.abs(z - 1.6) < 0.09) | (np.abs(x - 0.6) < 0.09)
            rr = np.sqrt((x - 2.9) ** 2 + (z - 3.7) ** 2)
            ring = np.clip(1 - np.abs(rr - 1.45) / 0.16, 0, 1)
            disc = np.clip(1 - rr / 0.55, 0, 1)
            deck = top & (y < 5.8)
            Hh = np.where(deck, -0.07 * seam + 0.06 * ring + 0.03 * disc, Hh)
            # Front: drei waagerechte Schlitze
            fy = (y - 1.5) / 4.1
            slot = np.zeros(len(x))
            for k in range(3):
                slot = np.maximum(slot, np.clip(1 - np.abs(fy - (0.3 + 0.2 * k)) / 0.035, 0, 1) * (np.abs(x) < 3.8))
            slot = np.where(front, slot, 0.0)
            Hh = Hh - 0.08 * slot
            C = GREEN[None] * (1 + 0.06 * n1[:, None])
            C = C * (1 - 0.7 * slot[:, None]) * (1 - 0.35 * np.where(deck, seam, 0)[:, None])
            C = C + np.where(deck, ring, 0)[:, None] * np.array([[60.0, 29.0, 60.0]])
            C = np.where(bottom[:, None], C * 0.4, C)
            Sp = 110 + 14 * n1 + np.where(deck, 70 * ring, 0)
            G = C * (0.30 * scan)[:, None] * (1 - slot[:, None])
            G = G + np.where(deck, ring, 0)[:, None] * np.array([[50.0, 110.0, 60.0]])
            G = np.where(bottom[:, None], 0.0, G)
        col[m] = C; hgt[m] = Hh; spc[m] = Sp; glw[m] = G
    covered = buf.chart >= 0
    texel = buf.parts[0].texel
    gx = (np.roll(hgt, -1, 1) - np.roll(hgt, 1, 1)) * 0.5 * texel
    gy = (np.roll(hgt, -1, 0) - np.roll(hgt, 1, 0)) * 0.5 * texel
    same = (np.roll(buf.chart, -1, 1) == np.roll(buf.chart, 1, 1)) & covered
    gx = np.where(same, gx, 0.0)
    same = (np.roll(buf.chart, -1, 0) == np.roll(buf.chart, 1, 0)) & covered
    gy = np.where(same, gy, 0.0)
    nm = np.stack([-gx, gy, np.ones_like(gx)], -1)
    nm /= np.linalg.norm(nm, axis=-1, keepdims=True)
    col = col * (0.45 + 0.55 * ao)[..., None]
    spc = spc * (0.4 + 0.6 * ao)
    return col, nm, spc, glw


def main():
    buf = ep.Buf()
    part = build()
    ep.pack(part, 0, 0)
    ep.raster(buf, part)
    buf.parts = [part]
    a = ep.bake_ao(part, buf, 0, 0, maxd=5.0, stride=2)
    col, nm, spc, glw = shade(buf, a)
    covered = buf.chart >= 0
    col = ep.dilate(col, covered); nm = ep.dilate(nm, covered); spc = ep.dilate(spc, covered); glw = ep.dilate(glw, covered)
    td = os.path.join(ROOT, 'data', 'base', 'modtex')
    Image.fromarray(col.clip(0, 255).astype(np.uint8)).save(os.path.join(td, PAGE + '.png'))
    Image.fromarray(((nm * 0.5 + 0.5) * 255).clip(0, 255).astype(np.uint8)).save(os.path.join(td, PAGE + '_nm.png'))
    Image.fromarray(np.repeat(spc.clip(0, 255).astype(np.uint8)[..., None], 3, -1)).save(os.path.join(td, PAGE + '_spec.png'))
    Image.fromarray(glw.clip(0, 255).astype(np.uint8)).save(os.path.join(td, PAGE + '_glow.png'))
    path = os.path.join(ROOT, 'data', 'base', 'components', 'weapons', 'modholoturret.pie')
    n, t = ep.write_pie(part, path)
    txt = open(path).read().replace('TYPE 10200', 'TYPE 200', 1)      # ohne Spielerfarben-Maske
    open(path, 'w').write(txt)
    print('modholoturret Punkte', n, 'Dreiecke', t, 'Texel/Einheit %.1f' % part.texel)


if __name__ == '__main__':
    main()
