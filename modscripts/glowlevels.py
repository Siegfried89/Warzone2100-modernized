"""glowlevels.py OUT - (Wunsch 22.11. 22:54 "Glow maps") Leucht-Ebenen (Engine modglowlevel.cpp):
 - "Zu den roten Augen der Kollektiv-Infanterie Glowmaps hinzufuegen. Und einen kurzen Godrays-Effekt (so aehnlich wie beim Combot)."
   Die Kollektiv-Krieger (Rodin-Modell) haben ein rotes Kybernetik-Auge. In allen ihren Modellen (Grundmodell, Laufen, Schiessen, Zielen,
   Knien, Schulter; Varianten col/colb) kommt eine Leucht-Ebene dazu: die Augen-Dreiecke noch einmal, hauchduenn davor, mit der
   Animation ihrer Ebene, Texturseite page-1407-glowlvl-eye.png (roter Lichtpunkt mit weissem Kern, sonst schwarz). Die Engine zeichnet sie
   additiv und unbeleuchtet und setzt einen kleinen Lichthof mit sehr kurzen, langsam drehenden Strahlen davor (effects/modeyerays.pie,
   wie effects/mfeyeglow.pie am Combot-Auge, nur rot und klein).
 - "178 Indirect Weapons Lab: die blauen Scheiben ab und zu aufgluehen lassen; 179 Laser Optics Lab: die langen roten Scheiben oben ab und zu
   aufgluehen lassen." - indlab.pie / lasoptlab.pie (Merkmal und baubares Gebaeude) bekommen eine Leucht-Ebene mit allen Flaechen, die
   blaue bzw. rote Scheiben zeigen; ihre Seite (page-1408 / page-1409) ist die Laborseite page-10 mit NUR diesen Scheiben (aufgehellt),
   sonst schwarz. Die Engine laesst sie alle 6-13 Sekunden gut 2 Sekunden aufgluehen (je Gebaeude zu einem anderen Zeitpunkt).
VOR ktx2pack.py (braucht die PNG-Seiten).   glowlevels.py OUT"""
import sys, os, re, glob, math
import numpy as np
from PIL import Image

OUT = sys.argv[1]
BASE = "/tmp/claude-0/cmp/base"
TP = os.path.join(OUT, "texpages")


def find_page(name):
    for d in (TP, os.path.join(BASE, "texpages")):
        p = os.path.join(d, name)
        if os.path.exists(p): return p
    return None


def parse_levels(text):
    """-> Kopfzeilen, Liste der Ebenen (je Zeilenliste)"""
    L = text.replace("\r", "").split("\n")
    first = next(i for i, l in enumerate(L) if l.startswith("LEVEL "))
    head = L[:first]
    levels, cur = [], None
    for l in L[first:]:
        if l.startswith("LEVEL "):
            cur = [l]; levels.append(cur)
        elif cur is not None:
            cur.append(l)
    return head, levels


def level_geom(lv):
    pts, polys = [], []
    i = 0
    while i < len(lv):
        t = lv[i].split()
        if t and t[0] == "POINTS":
            n = int(t[1]); pts = [list(map(float, lv[i + 1 + k].split()[:3])) for k in range(n)]; i += n
        elif t and t[0] == "POLYGONS":
            n = int(t[1])
            for k in range(n):
                p = lv[i + 1 + k].split(); fl = int(p[0], 16); nv = int(p[1]); idx = list(map(int, p[2:2 + nv])); rest = p[2 + nv:]
                if fl & 0x4000: rest = rest[4:]
                uv = [(float(rest[2 * q]), float(rest[2 * q + 1])) for q in range(nv)]
                polys.append((idx, uv))
            i += n
        i += 1
    return np.array(pts, float), polys


def anim_block(lv):
    for i, l in enumerate(lv):
        t = l.split()
        if t and t[0] == "ANIMOBJECT":
            n = int(t[2]) if len(t) > 2 and int(t[1]) > 0 else 0
            # ANIMOBJECT <zeit> <zyklen> <bilder>: danach <bilder> Zeilen
            frames = int(t[3]) if len(t) > 3 else 0
            return lv[i:i + 1 + frames]
    return []


def face_normal(P, center=None):
    """Flaechennormale, nach aussen gerichtet (weg von der Modellmitte - die Wicklung der Flaechen ist nicht einheitlich)"""
    n = np.cross(P[1] - P[0], P[2] - P[0]); ln = np.linalg.norm(n)
    if ln < 1e-9: return np.zeros(3)
    n = n / ln
    if center is not None and np.dot(n, P.mean(0) - center) < 0: n = -n
    return n


def glow_level(num, page, tw, th, verts, tris, anim, typ="202"):
    out = ["LEVEL %d" % num, "TYPE %s" % typ, "TEXTURE 0 %s %d %d" % (page, tw, th), "POINTS %d" % len(verts)]
    out += ["\t%.4f %.4f %.4f" % tuple(v) for v in verts]
    out.append("POLYGONS %d" % len(tris))
    for (a, b, c, ua, ub, uc) in tris:
        out.append("\t200 3 %d %d %d %.6f %.6f %.6f %.6f %.6f %.6f" % (a, b, c, ua[0], ua[1], ub[0], ub[1], uc[0], uc[1]))
    out += anim
    return out


def write_pie(path, head, levels, extra):
    head = [("LEVELS %d" % (len(levels) + 1)) if l.startswith("LEVELS ") else l for l in head]
    lines = head[:]
    for lv in levels:
        while lv and lv[-1] == "": lv = lv[:-1]
        lines += lv
    lines += extra
    open(path, "w", encoding="latin-1", newline="").write("\n".join(lines) + "\n")


# ---------------------------------------------------------------- 1) rote Augen der Kollektiv-Infanterie
EYE_PAGE = "page-1407-glowlvl-eye.png"
G = 64
yy, xx = np.mgrid[0:G, 0:G]
r = np.hypot(xx - (G - 1) / 2, yy - (G - 1) / 2) / ((G - 1) / 2)
core = np.clip(1 - r / 0.42, 0, 1) ** 1.3
halo = np.clip(1 - r, 0, 1) ** 2.0
img = np.zeros((G, G, 3))
img += np.array([255, 30, 18]) * halo[..., None]
img += np.array([0, 190, 150]) * (core ** 2)[..., None]
Image.fromarray(np.clip(img, 0, 255).astype(np.uint8), "RGB").save(os.path.join(TP, EYE_PAGE))

# Lichthof mit kurzen Strahlen (23:16 "soll am besten so wie der vom Neuropa-Combot sein - der Effekt passt super, nur eben in rot"):
# genau eyeglow.py (Textur und Form von effects/mfeyeglow.pie), Farben rot statt lila, auf 0,30 verkleinert (Kopf der Infanterie);
# (23.11. 04:23 "der Godrays ist zu gross und geht auch nach hinten - nur nach vorne, kurz wie beim Neuropa-Combot"): Strahlen halb so
# lang; die Engine (modglowlevel.cpp) setzt den Lichthof vor das Gesicht und blendet ihn aus, wenn man den Krieger von hinten sieht
RAYS_PAGE = "page-1410-eyerays.png"
EYE_SCALE = 0.30    # (23.11. 04:23 "zu gross ... kurz sein wie beim Neuropa-Combot") vorher 0.38 und doppelt so lange Strahlen
im = np.zeros((64, 128, 3), float)
red = np.array((255, 48, 34), float); hot = np.array((255, 222, 212), float)
y2, x2 = np.mgrid[0:64, 0:64]
rr = np.hypot(x2 - 31.5, y2 - 31.5) / 31.5
halo = np.clip(1 - rr, 0, 1) ** 2.2
hotm = np.clip(1 - rr / 0.28, 0, 1) ** 2
im[:, :64] = red[None, None, :] * halo[..., None] + (hot - red)[None, None, :] * hotm[..., None] * 0.8
along = np.clip(1 - x2 / 63.0, 0, 1) ** 1.6
across = np.exp(-((y2 - 31.5) / 9.0) ** 2)
im[:, 64:] = red[None, None, :] * (along * across)[..., None]
Image.fromarray(np.clip(im, 0, 255).astype(np.uint8), "RGB").save(os.path.join(TP, RAYS_PAGE))
pts, pol = [], []
def quad(p0, p1, p2, p3, uv):
    b = len(pts); pts.extend([tuple(c * EYE_SCALE for c in q) for q in (p0, p1, p2, p3)])
    (u0, v0), (u1, v1), (u2, v2), (u3, v3) = uv
    for (a, c, d, ua, uc, ud) in ((b, b + 1, b + 2, (u0, v0), (u1, v1), (u2, v2)), (b, b + 2, b + 3, (u0, v0), (u2, v2), (u3, v3))):
        pol.append((a, c, d, ua, uc, ud)); pol.append((a, d, c, ua, ud, uc))
R = 5.5
quad((-R, -R, 0), (R, -R, 0), (R, R, 0), (-R, R, 0), ((0.0, 1.0), (0.5, 1.0), (0.5, 0.0), (0.0, 0.0)))
for i, Lr in enumerate((7.5, 5.0, 6.5, 4.5, 7.0, 5.5, 6.2, 4.8)):
    a = math.radians(i * 45.0 + 12.0); dx, dy = math.cos(a), math.sin(a); nx, ny = -dy, dx
    w = 0.9; r0 = 1.5
    quad((dx * r0 + nx * w, dy * r0 + ny * w, 0.0), (dx * Lr + nx * w * 0.4, dy * Lr + ny * w * 0.4, 0.0),
         (dx * Lr - nx * w * 0.4, dy * Lr - ny * w * 0.4, 0.0), (dx * r0 - nx * w, dy * r0 - ny * w, 0.0),
         ((0.5, 0.0), (1.0, 0.0), (1.0, 1.0), (0.5, 1.0)))
o = ["PIE 3", "TYPE 202", "TEXTURE 0 %s 0 0" % RAYS_PAGE, "LEVELS 1", "LEVEL 1", "POINTS %d" % len(pts)]
o += ["\t%.3f %.3f %.3f" % p for p in pts]
o.append("POLYGONS %d" % len(pol))
for a, b, c, ua, ub, uc in pol:
    o.append("\t200 3 %d %d %d %.5f %.5f %.5f %.5f %.5f %.5f" % (a, b, c, ua[0], ua[1], ub[0], ub[1], uc[0], uc[1]))
os.makedirs(os.path.join(OUT, "effects"), exist_ok=True)
open(os.path.join(OUT, "effects", "modeyerays.pie"), "w").write("\n".join(o) + "\n")

EYE_UV = (180.0 / 512, 199.5 / 512)    # Mitte des roten Auges auf der Kollektiv-Seite (gleiche UV fuer 512er und 1024er Seite)
EYE_R = 6.0 / 512                       # Leucht-Radius (Seitenanteil)


def eye_center_on(page):
    """rotes Auge in der Naehe der erwarteten Stelle suchen (falls die Seite neu gebacken wurde)"""
    p = find_page(page)
    if not p: return EYE_UV
    T = np.asarray(Image.open(p).convert("RGB")).astype(float); H, W = T.shape[:2]
    cx, cy = EYE_UV[0] * W, EYE_UV[1] * H; rad = 24 * W / 512
    x0, x1, y0, y1 = int(max(0, cx - rad)), int(min(W, cx + rad)), int(max(0, cy - rad)), int(min(H, cy + rad))
    S = T[y0:y1, x0:x1]
    m = (S[..., 0] > 95) & (S[..., 1] < S[..., 0] * 0.5) & (S[..., 2] < S[..., 0] * 0.5)
    if m.sum() < 3: return EYE_UV
    ys, xs = np.nonzero(m)
    return ((x0 + xs.mean() + 0.5) / W, (y0 + ys.mean() + 0.5) / H)


n_eye = 0
for path in sorted(glob.glob(os.path.join(OUT, "components", "bodies", "*3dcol*.pie"))):
    text = open(path, encoding="latin-1").read()
    if "glowlvl" in text: continue
    head, levels = parse_levels(text)
    page = next((l.split()[2] for l in head if l.startswith("TEXTURE")), None)
    if page is None: continue
    ec = eye_center_on(page)
    best = None
    for li, lv in enumerate(levels):
        P, polys = level_geom(lv)
        hit = []
        for idx, uv in polys:
            U = np.array(uv)
            if len(idx) != 3: continue
            # Dreieck ueberdeckt den Augenpunkt (oder liegt ganz nah daran)?
            v0, v1, v2 = U
            d = (v1[1] - v2[1]) * (v0[0] - v2[0]) + (v2[0] - v1[0]) * (v0[1] - v2[1])
            if abs(d) < 1e-12: continue
            inside = False
            for ox in (-0.5, 0, 0.5):
                for oy in (-0.5, 0, 0.5):
                    px, py = ec[0] + ox * EYE_R * 0.5, ec[1] + oy * EYE_R * 0.5
                    w0 = ((v1[1] - v2[1]) * (px - v2[0]) + (v2[0] - v1[0]) * (py - v2[1])) / d
                    w1 = ((v2[1] - v0[1]) * (px - v2[0]) + (v0[0] - v2[0]) * (py - v2[1])) / d
                    if w0 >= -0.02 and w1 >= -0.02 and 1 - w0 - w1 >= -0.02: inside = True
            if inside: hit.append((idx, uv))
        if hit and (best is None or len(hit) > len(best[1])): best = (li, hit, P)
    if best is None:
        print("   kein Auge gefunden:", os.path.basename(path)); continue
    li, hit, P = best
    verts, tris = [], []
    for idx, uv in hit:
        Q = P[idx]; nrm = face_normal(Q, P.mean(0) * np.array([1, 0, 1]) + np.array([0, Q[:, 1].mean(), 0]))
        base = len(verts)
        for q in Q: verts.append(q + nrm * 0.07)
        nuv = [(0.5 + (u - ec[0]) / (2 * EYE_R), 0.5 + (v - ec[1]) / (2 * EYE_R)) for (u, v) in uv]
        tris.append((base, base + 1, base + 2, nuv[0], nuv[1], nuv[2]))
    extra = glow_level(len(levels) + 1, EYE_PAGE, 0, 0, verts, tris, anim_block(levels[li]))
    write_pie(path, head, levels, extra)
    n_eye += 1

# ---------------------------------------------------------------- 2) Labore: Scheiben gluehen ab und zu auf
LABS = (("indlab.pie", "page-1408-glowlvl-pulse-blue.png", "blue"), ("lasoptlab.pie", "page-1409-glowlvl-pulse-red.png", "red"))   # Farbe im Namen: Engine-Licht
n_lab = 0
for model, gpage, kind in LABS:
    path = None
    for d in (os.path.join(OUT, "features"), os.path.join(OUT, "structs")):
        for f in (os.listdir(d) if os.path.isdir(d) else []):
            if f.lower() == model: path = os.path.join(d, f)
    if path is None:
        print("   Modell fehlt:", model); continue
    text = open(path, encoding="latin-1").read()
    if "glowlvl" in text: continue
    head, levels = parse_levels(text)
    ver = int(head[0].split()[1])
    tl = next(l for l in head if l.startswith("TEXTURE")).split()
    page = tl[2]; tw, th = (float(tl[3]), float(tl[4])) if len(tl) >= 5 and float(tl[3]) > 0 else (1.0, 1.0)
    src = find_page(page)
    T = np.asarray(Image.open(src).convert("RGBA")).astype(float); H, W = T.shape[:2]
    rr_, gg, bb = T[..., 0], T[..., 1], T[..., 2]
    if kind == "blue":
        mask = ((bb > rr_ + 18) & (gg > rr_ + 12) & (bb >= gg - 10)) | ((bb > 70) & (bb > rr_ + 28) & (bb > gg * 0.95))   # dunkles Blaugruen der Glasscheiben + helle Punkte
    else:
        mask = (rr_ > 110) & (rr_ > gg + 55) & (rr_ > bb + 55)
    P, polys = level_geom(levels[0])
    used = np.zeros((H, W), bool)
    verts, tris = [], []
    for idx, uv in polys:
        U = np.array(uv) / [tw, th] if ver == 2 else np.array(uv)
        px = U * [W, H]
        x0, y0 = np.floor(px.min(0)).astype(int); x1, y1 = np.ceil(px.max(0)).astype(int)
        x0, y0 = max(0, x0), max(0, y0); x1, y1 = min(W, max(x0 + 1, x1)), min(H, max(y0 + 1, y1))
        if mask[y0:y1, x0:x1].sum() < 6: continue
        Q = P[idx]
        if kind == "red" and face_normal(Q[:3], (P.min(0) + P.max(0)) / 2)[1] < 0.35: continue   # nur die Scheiben oben (keine Tueren)
        used[y0:y1, x0:x1] = True
        for q in range(1, len(idx) - 1):
            tri = [0, q, q + 1]
            T3 = Q[tri]; nrm = face_normal(T3, (P.min(0) + P.max(0)) / 2)
            base = len(verts)
            for v in T3: verts.append(v + nrm * 0.35)
            tris.append((base, base + 1, base + 2, tuple(U[tri[0]]), tuple(U[tri[1]]), tuple(U[tri[2]])))
    if not tris:
        print("   keine Scheiben gefunden:", model); continue
    m = mask & used
    glow = np.zeros((H, W, 3))
    col = T[..., :3]
    if kind == "blue":
        # (23:16 "noch etwas sanfter, keine dunklen Pixel mehr - das sieht haesslich aus"): die Scheiben als geschlossene Flaeche
        # (Luecken und dunkle Flecken zugemacht), gleichmaessiges weiches Blau, nur ein Hauch der Textur, weich auslaufender Rand
        from scipy import ndimage
        mm = ndimage.binary_closing(m, structure=np.ones((5, 5)), iterations=2)
        mm = ndimage.binary_fill_holes(mm) & used
        lum = ndimage.gaussian_filter(col.mean(-1), 2.0)
        lum = (lum - lum[mm].min()) / max(1.0, np.ptp(lum[mm])) if mm.any() else lum
        tone = 0.88 + 0.12 * lum
        glow[mm] = (np.array([70, 160, 255]) * 0.78)[None, :] * tone[mm][:, None]
        glow = ndimage.gaussian_filter(glow, sigma=(1.6, 1.6, 0))
        m = mm
    else:
        glow[m] = np.clip(col[m] * np.array([1.6, 0.9, 0.7]) + np.array([60, 20, 0]), 0, 255)
    if kind != "blue":
        # weicher Rand (Lichthof in die Nachbarpixel)
        from PIL import ImageFilter
        gimg = Image.fromarray(glow.astype(np.uint8), "RGB")
        soft = np.asarray(gimg.filter(ImageFilter.GaussianBlur(1.2))).astype(float)
        glow = np.maximum(glow, soft * 0.8)
    Image.fromarray(np.clip(glow, 0, 255).astype(np.uint8), "RGB").save(os.path.join(TP, gpage))
    # neue Ebene: PIE 3 braucht 0..1-UV; PIE 2 behaelt Pixel-UV mit der Seitengroesse des Kopfes
    if ver == 2:
        tris = [(a, b, c, (ua[0] * tw, ua[1] * th), (ub[0] * tw, ub[1] * th), (uc[0] * tw, uc[1] * th)) for (a, b, c, ua, ub, uc) in tris]
        extra = glow_level(len(levels) + 1, gpage, int(tw), int(th), verts, tris, [])
    else:
        extra = glow_level(len(levels) + 1, gpage, 0, 0, verts, tris, [])
    write_pie(path, head, levels, extra)
    print("   %s: %d Leucht-Dreiecke (%d Scheiben-Pixel)" % (model, len(tris), int(m.sum())))
    n_lab += 1

# ---------------------------------------------------------------- 3) Kommando-Turm: das rote "Auge" leuchtet, pulsiert, Lichtstrahlen
# (Wunsch 23.11. 04:23 "Kommandoturm 'Auge' leuchtet, pulsiert und hat Godrays"): trlcmd1.pie (Command Turret) traegt vorn die rote
# Linse (page-17, Mitte etwa bei 477/862 auf der 1024er Seite). Leucht-Ebene = ein kleines Viereck in der Ebene der Frontplatte genau
# um die Linse (Lage aus der UV-Abbildung der Frontflaeche), Seite page-1416-glowlvl-eyecmd.png = die Linse aufgehellt + weicher Hof.
# Engine (modglowlevel.cpp, "eyecmd"): pulsiert langsam, rotes Licht auf die Umgebung, Lichthof mit Strahlen nach vorn (nur von vorn).
n_cmd = 0
CMD_UV = (477.5 / 1024, 862.5 / 1024); CMD_R = 17.0 / 1024
for d in (os.path.join(OUT, "components", "weapons"), os.path.join(BASE, "components", "weapons")):
    cpath = os.path.join(d, "trlcmd1.pie")
    if os.path.exists(cpath): break
else:
    cpath = None
if cpath:
    text = open(cpath, encoding="latin-1").read()
    if "glowlvl" not in text:
        head, levels = parse_levels(text)
        ver = int(head[0].split()[1])
        tl = next(l for l in head if l.startswith("TEXTURE")).split()
        tw, th = (float(tl[3]), float(tl[4])) if len(tl) >= 5 and float(tl[3]) > 0 else (256.0, 256.0)
        P, polys = level_geom(levels[0])
        hitf = None
        for idx, uv in polys:
            U = np.array(uv) / ([tw, th] if ver == 2 else [1.0, 1.0])
            for q in range(1, len(idx) - 1):
                tri = [0, q, q + 1]; A = U[tri]
                M = np.array([[A[1, 0] - A[0, 0], A[2, 0] - A[0, 0]], [A[1, 1] - A[0, 1], A[2, 1] - A[0, 1]]])
                if abs(np.linalg.det(M)) < 1e-12: continue
                w = np.linalg.solve(M, np.array(CMD_UV) - A[0])
                if w[0] >= -1e-3 and w[1] >= -1e-3 and w.sum() <= 1 + 1e-3:
                    hitf = (P[[idx[t] for t in tri]], A, M); break
            if hitf: break
        if hitf is None:
            print("   Kommando-Auge: Linse nicht gefunden")
        else:
            Q, A, M = hitf
            Mi = np.linalg.inv(M)
            def to3d(u, v):
                w = Mi @ (np.array([u, v]) - A[0]); return Q[0] + w[0] * (Q[1] - Q[0]) + w[1] * (Q[2] - Q[0])
            nrm = face_normal(Q, (P.min(0) + P.max(0)) / 2)
            cu, cv = CMD_UV
            corners = [(cu - CMD_R, cv - CMD_R), (cu + CMD_R, cv - CMD_R), (cu + CMD_R, cv + CMD_R), (cu - CMD_R, cv + CMD_R)]
            verts = [to3d(u, v) + nrm * 0.08 for u, v in corners]
            guv = [(0.0, 0.0), (1.0, 0.0), (1.0, 1.0), (0.0, 1.0)]
            tris = [(0, 1, 2, guv[0], guv[1], guv[2]), (0, 2, 3, guv[0], guv[2], guv[3]),
                    (0, 2, 1, guv[0], guv[2], guv[1]), (0, 3, 2, guv[0], guv[3], guv[2])]   # beidseitig (Wicklung egal)
            src17 = find_page("page-17-droid-weapons.png")
            T = np.asarray(Image.open(src17).convert("RGB")).astype(float); H, W = T.shape[:2]
            x0, y0 = int((cu - CMD_R) * W), int((cv - CMD_R) * H); x1, y1 = int((cu + CMD_R) * W), int((cv + CMD_R) * H)
            crop = np.asarray(Image.fromarray(T[y0:y1, x0:x1].astype(np.uint8)).resize((64, 64), Image.BILINEAR)).astype(float)
            rr_, gg, bb = crop[..., 0], crop[..., 1], crop[..., 2]
            lens = ((rr_ > 60) & (rr_ > gg * 1.8) & (rr_ > bb * 1.8)) | ((rr_ > 200) & (gg > 200) & (bb > 200))
            yy2, xx2 = np.mgrid[0:64, 0:64]; rad = np.hypot(xx2 - 31.5, yy2 - 31.5) / 31.5
            g = np.zeros((64, 64, 3))
            g[lens] = np.clip(crop[lens] * np.array([1.7, 0.8, 0.7]) + np.array([60, 10, 5]), 0, 255)
            halo = np.clip(1 - rad, 0, 1) ** 2.4
            g = np.maximum(g, np.array([200, 30, 20])[None, None, :] * halo[..., None] * 0.55)
            CMD_PAGE = "page-1416-glowlvl-eyecmd.png"
            Image.fromarray(np.clip(g, 0, 255).astype(np.uint8), "RGB").save(os.path.join(TP, CMD_PAGE))
            if ver == 2:
                tris = [(a, b, c, (ua[0] * tw, ua[1] * th), (ub[0] * tw, ub[1] * th), (uc[0] * tw, uc[1] * th)) for (a, b, c, ua, ub, uc) in tris]
                extra = glow_level(len(levels) + 1, CMD_PAGE, int(tw), int(th), verts, tris, [])
            else:
                extra = glow_level(len(levels) + 1, CMD_PAGE, 0, 0, verts, tris, [])
            dst = os.path.join(OUT, "components", "weapons", "trlcmd1.pie")
            os.makedirs(os.path.dirname(dst), exist_ok=True)
            write_pie(dst, head, levels, extra)
            c3 = np.mean(verts, 0)
            print("   Kommando-Auge: Linse bei (%.1f, %.1f, %.1f), Normale (%.2f, %.2f, %.2f)" % (c3[0], c3[1], c3[2], nrm[0], nrm[1], nrm[2]))
            n_cmd = 1

print("Leucht-Ebenen: rote Kollektiv-Augen in %d Modellen (+ Lichthof modeyerays.pie), Labor-Scheiben in %d Modellen, Kommando-Auge %d" % (n_eye, n_lab, n_cmd))
