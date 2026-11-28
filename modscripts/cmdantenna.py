"""cmdantenna.py OUT - (Wunsch 23.11. 04:23) "Antennen machen (von Kommandozentralen oben auf dem Dach). Elektrische Animation, das Rot soll
leuchten und ab und zu blinken ... Jedes Fahrzeug in einer Commander-gefuehrten Gruppe braucht eine Antenne hinten."
 - components/weapons/modcmdantenna.pie: eine der vier Dach-Antennen der Vanilla-Kommandozentrale (blhq.pie, Seite page-34-buildings,
   Original-Geometrie und -Textur), Fuss auf y = 0, Mitte auf x/z = 0. Die Engine (modcmdantenna.cpp) setzt sie verkleinert hinten auf
   jedes Fahrzeug, das einem Kommandeur zugeteilt ist.
 - zweite Ebene = Leucht-Ebene (TYPE 202, Seite page-1415-glowlvl-blink-red.png): die roten Lampen der Antenne noch einmal, hauchduenn
   davor; die Seite ist page-34 mit NUR den roten Stellen (aufgehellt), sonst schwarz. Engine (modglowlevel.cpp, "blink"): leuchtet ruhig
   rot und blinkt alle paar Sekunden zweimal hell auf; dabei knistert ein kleiner elektrischer Funke an der Spitze.
PIE 4 (Ebenen-Einstellungen). VOR ktx2pack.py.   cmdantenna.py OUT"""
import sys, os
import numpy as np
from PIL import Image, ImageFilter

OUT = sys.argv[1]
BASE = "/tmp/claude-0/cmp/base"
CW = os.path.join(OUT, "components", "weapons"); TP = os.path.join(OUT, "texpages")
os.makedirs(CW, exist_ok=True); os.makedirs(TP, exist_ok=True)

src = None
for d in (os.path.join(OUT, "structs"), os.path.join(BASE, "structs")):
    p = os.path.join(d, "blhq.pie")
    if os.path.exists(p): src = p; break
if src is None: raise SystemExit("cmdantenna.py: blhq.pie fehlt")
L = open(src, encoding="latin-1").read().replace("\r", "").split("\n")
ver = int(L[0].split()[1])
tex = next(l for l in L if l.startswith("TEXTURE")).split()
page = tex[2]; tw, th = (float(tex[3]), float(tex[4])) if len(tex) >= 5 and float(tex[3]) > 0 else (256.0, 256.0)
tcm = next((l.strip() for l in L if l.startswith("TCMASK")), None)
i = next(k for k, l in enumerate(L) if l.startswith("POINTS")); n = int(L[i].split()[1])
P = np.array([[float(v) for v in L[i + 1 + k].split()[:3]] for k in range(n)])
j = next(k for k, l in enumerate(L) if l.startswith("POLYGONS")); m = int(L[j].split()[1])
pols = []
for k in range(m):
    t = L[j + 1 + k].split(); fl = int(t[0], 16); nv = int(t[1]); idx = [int(x) for x in t[2:2 + nv]]; r = t[2 + nv:]
    if fl & 0x4000: r = r[4:]
    uv = [(float(r[2 * q]), float(r[2 * q + 1])) for q in range(nv)]
    if ver == 2: uv = [(u / tw, v / th) for u, v in uv]
    pols.append((idx, uv))

ROOF = 227.0
# Antenne hinten rechts (x > 0, z > 0): alle Flaechen ueber dem Dach in diesem Viertel
sel = [(idx, uv) for idx, uv in pols if P[idx][:, 1].min() >= ROOF - 1e-3 and not np.all(np.abs(P[idx][:, 1] - ROOF) < 1e-3)
       and P[idx][:, 0].mean() > 0 and P[idx][:, 2].mean() > 0]
keep = sorted(set(q for idx, _ in sel for q in idx))
remap = {o: k for k, o in enumerate(keep)}
A = P[keep].copy()
cx, cz = (A[:, 0].min() + A[:, 0].max()) / 2, (A[:, 2].min() + A[:, 2].max()) / 2
A[:, 0] -= cx; A[:, 2] -= cz; A[:, 1] -= ROOF
apol = [([remap[q] for q in idx], uv) for idx, uv in sel]

# rote Lampen: Flaechen, deren Texturstelle ueberwiegend kraeftig rot ist
T = np.asarray(Image.open(os.path.join(BASE, "texpages", page) if not os.path.exists(os.path.join(TP, page)) else os.path.join(TP, page)).convert("RGBA")).astype(float)
H, W = T.shape[:2]
red = (T[..., 0] > 110) & (T[..., 1] < T[..., 0] * 0.45) & (T[..., 2] < T[..., 0] * 0.45)


def red_share(uv):
    U = np.array(uv) * [W, H]
    x0, y0 = np.floor(U.min(0)).astype(int); x1, y1 = np.ceil(U.max(0)).astype(int)
    x0, y0 = max(0, x0), max(0, y0); x1, y1 = min(W, max(x1, x0 + 1)), min(H, max(y1, y0 + 1))
    return float(red[y0:y1, x0:x1].mean())


gl = [(idx, uv) for idx, uv in apol if red_share(uv) > 0.05]   # die Leucht-Seite ist ausser den roten Stellen schwarz
# Leucht-Seite: nur die roten Stellen, aufgehellt und leicht weichgezeichnet
glow = np.zeros((H, W, 3))
glow[red] = np.clip(T[red][:, :3] * np.array([1.5, 0.9, 0.8]) + np.array([70, 20, 10]), 0, 255)
soft = np.asarray(Image.fromarray(glow.astype(np.uint8), "RGB").filter(ImageFilter.GaussianBlur(0.8))).astype(float)
glow = np.maximum(glow, soft * 0.9)
GPAGE = "page-1415-glowlvl-blink-red.png"
Image.fromarray(np.clip(glow, 0, 255).astype(np.uint8), "RGB").save(os.path.join(TP, GPAGE))

# Leucht-Ebene: rote Flaechen hauchduenn nach aussen versetzt
gv, gp = [], []
cen = np.array([0.0, A[:, 1].mean(), 0.0])
for idx, uv in gl:
    Q = A[idx]; nrm = np.cross(Q[1] - Q[0], Q[2] - Q[0]); ln = np.linalg.norm(nrm)
    nrm = nrm / ln if ln > 1e-9 else np.zeros(3)
    if np.dot(nrm, Q.mean(0) - cen) < 0: nrm = -nrm
    b = len(gv)
    for q in Q: gv.append(q + nrm * 0.12)
    gp.append((list(range(b, b + len(idx))), uv))


def level(num, typ, pg, tcmask, V, PP):
    o = ["LEVEL %d" % num, "TYPE %s" % typ, "TEXTURE 0 %s 0 0" % pg]
    if tcmask: o.append(tcmask)
    o.append("POINTS %d" % len(V))
    o += ["\t%.3f %.3f %.3f" % tuple(q) for q in V]
    o.append("POLYGONS %d" % len(PP))
    for idx, uv in PP:
        o.append("\t200 %d %s %s" % (len(idx), " ".join(str(q) for q in idx), " ".join("%.6f %.6f" % t for t in uv)))
    return o


o = ["PIE 4", "TYPE 200", "TEXTURE 0 %s 0 0" % page]
if tcm: o.append(tcm)
o.append("LEVELS %d" % (2 if gp else 1))
o += level(1, "200", page, tcm, A, apol)
if gp: o += level(2, "202", GPAGE, None, np.array(gv), gp)
open(os.path.join(CW, "modcmdantenna.pie"), "w", encoding="latin-1", newline="").write("\n".join(o) + "\n")
print("Kommandeurs-Antenne: modcmdantenna.pie (%d Punkte, %d Flaechen, %.0f x %.0f x %.0f), rote Lampen %d Flaechen -> %s"
      % (len(A), len(apol), np.ptp(A[:, 0]), np.ptp(A[:, 1]), np.ptp(A[:, 2]), len(gp), GPAGE))
