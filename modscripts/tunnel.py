"""tunnel.py OUT - Tunnelmund (Wunsch 22.11. 01:11, Engine src/modtunnel.cpp): "Bohrer kann einen Tunnel von der Oberflaeche bis zu einem
beliebigen Austrittspunkt graben (aehnlich den Nydus-Kanaelen aus StarCraft) ... Diese Ein- und Ausgaenge koennen aber leicht zerstoert werden."
 - A0TunnelMouth: Erdloch mit aufgeworfenem Erdwall, Holzrahmen (Stollen-Abstuetzung) und ein paar Felsbrocken; leicht zu zerstoeren
   (300 Trefferpunkte, weiche Bauweise). Baut nur das Bohrfahrzeug (Engine: modbuild::mayBuild) - es graebt vom Standort bis zur Zielstelle.
 - Modell modtunnel.pie (prozedural) mit eigener kleiner Texturseite page-1390-modtunnel.png.
 - Von Spielbeginn an im Baumenue des Bohrfahrzeugs (modsetup.js). Laeuft NACH modsetup.py."""
import sys, os, json, math
import numpy as np
from PIL import Image, ImageDraw, ImageFilter

OUT = sys.argv[1]
PAGE = "page-1390-modtunnel.png"
TW = TH = 256

# ------------------------------------------------------------------ Texturseite (Erde | Loch | Holz | Fels)
rng = np.random.default_rng(1390)
tex = np.zeros((TH, TW, 3), np.float32)
# Erde (0..127, 0..127): braun mit Kruemeln
n = rng.random((TH // 2, TW // 2))
n = np.asarray(Image.fromarray((n * 255).astype(np.uint8)).filter(ImageFilter.GaussianBlur(1.2)), np.float32) / 255.0
base = np.array([112, 84, 56], np.float32)
tex[0:128, 0:128] = base * (0.72 + 0.5 * n[..., None])
crumbs = rng.random((128, 128)) > 0.93
tex[0:128, 0:128][crumbs] *= 0.65
# Loch (128..255, 0..127): von dunkelbraun (oben = Rand) nach schwarz (unten = Tiefe)
for y in range(128):
    f = y / 127.0
    col = np.array([58, 42, 28], np.float32) * (1.0 - f) ** 1.6 + np.array([6, 5, 4], np.float32) * f
    tex[y, 128:256] = col * (0.9 + 0.2 * rng.random((128, 1)))
# Holz (0..255, 128..191): Bohlen mit Maserung
for x in range(256):
    g = 0.85 + 0.15 * math.sin(x * 0.55) + 0.08 * math.sin(x * 2.3)
    tex[128:192, x] = np.array([120, 86, 52], np.float32) * g
for y in range(128, 192, 16):
    tex[y:y + 2, :] *= 0.55   # Fugen
tex[128:192] *= (0.9 + 0.2 * rng.random((64, 256, 1)))
# Fels (0..255, 192..255): grau, fleckig
m = rng.random((64, 256))
m = np.asarray(Image.fromarray((m * 255).astype(np.uint8)).filter(ImageFilter.GaussianBlur(2.0)), np.float32) / 255.0
tex[192:256] = np.array([118, 112, 104], np.float32) * (0.7 + 0.6 * m[..., None])
tex = np.clip(tex, 0, 255).astype(np.uint8)
os.makedirs(os.path.join(OUT, "texpages"), exist_ok=True)
Image.fromarray(tex).save(os.path.join(OUT, "texpages", PAGE))

# ------------------------------------------------------------------ Modell
V, F = [], []   # F: (a, b, c, (u,v)*3)


def vid(p):
    V.append(tuple(float(x) for x in p)); return len(V) - 1


def tri(a, b, c, ua, ub, uc, both=True):
    F.append((a, b, c, ua, ub, uc))
    if both: F.append((a, c, b, ua, uc, ub))


def quad(a, b, c, d, ua, ub, uc, ud):
    tri(a, b, c, ua, ub, uc); tri(a, c, d, ua, uc, ud)


EARTH = lambda u, v: (0.02 + 0.46 * u, 0.02 + 0.46 * v)
HOLE = lambda u, v: (0.52 + 0.46 * u, 0.02 + 0.46 * v)
WOOD = lambda u, v: (0.01 + 0.98 * u, 0.51 + 0.23 * v)
ROCK = lambda u, v: (0.01 + 0.98 * u, 0.76 + 0.23 * v)

N = 20
R_OUT, R_CREST, R_IN = 74.0, 52.0, 34.0
H_CREST = 20.0
DEPTH = -34.0
ring_out, ring_crest, ring_in, ring_deep = [], [], [], []
for k in range(N):
    a = 2 * math.pi * k / N
    wob = 1.0 + 0.08 * math.sin(3 * a + 0.7) + 0.05 * math.sin(7 * a)
    c, s = math.cos(a), math.sin(a)
    ring_out.append(vid((c * R_OUT * wob, -2.0, s * R_OUT * wob)))
    ring_crest.append(vid((c * R_CREST * wob, H_CREST * (0.85 + 0.3 * abs(math.sin(2 * a + 1))), s * R_CREST * wob)))
    ring_in.append(vid((c * R_IN * wob, 4.0, s * R_IN * wob)))
    ring_deep.append(vid((c * R_IN * 0.8, DEPTH, s * R_IN * 0.8)))
bottom = vid((0.0, DEPTH - 4.0, 0.0))
for k in range(N):
    j = (k + 1) % N
    u0, u1 = k / N, (k + 1) / N
    # Erdwall aussen und innen
    quad(ring_out[k], ring_out[j], ring_crest[j], ring_crest[k], EARTH(u0, 1.0), EARTH(u1, 1.0), EARTH(u1, 0.45), EARTH(u0, 0.45))
    quad(ring_crest[k], ring_crest[j], ring_in[j], ring_in[k], EARTH(u0, 0.45), EARTH(u1, 0.45), EARTH(u1, 0.0), EARTH(u0, 0.0))
    # Schacht (dunkel) und Boden
    quad(ring_in[k], ring_in[j], ring_deep[j], ring_deep[k], HOLE(u0, 0.0), HOLE(u1, 0.0), HOLE(u1, 0.9), HOLE(u0, 0.9))
    tri(ring_deep[k], ring_deep[j], bottom, HOLE(u0, 0.9), HOLE(u1, 0.9), HOLE(0.5, 1.0))


def box(cx, cy, cz, sx, sy, sz, uvf, yaw=0.0):
    """Quader (Mitte, halbe Masse), um die Hochachse gedreht"""
    c, s = math.cos(yaw), math.sin(yaw)
    P = []
    for dy in (-1, 1):
        for dz in (-1, 1):
            for dx in (-1, 1):
                x, z = dx * sx, dz * sz
                P.append(vid((cx + c * x - s * z, cy + dy * sy, cz + s * x + c * z)))
    # Indizes: (dy, dz, dx) -> 0..7
    idx = lambda dy, dz, dx: P[(dy > 0) * 4 + (dz > 0) * 2 + (dx > 0)]
    faces = [
        (idx(-1, -1, -1), idx(-1, -1, 1), idx(1, -1, 1), idx(1, -1, -1)),
        (idx(-1, 1, -1), idx(-1, 1, 1), idx(1, 1, 1), idx(1, 1, -1)),
        (idx(-1, -1, -1), idx(-1, 1, -1), idx(1, 1, -1), idx(1, -1, -1)),
        (idx(-1, -1, 1), idx(-1, 1, 1), idx(1, 1, 1), idx(1, -1, 1)),
        (idx(1, -1, -1), idx(1, -1, 1), idx(1, 1, 1), idx(1, 1, -1)),
        (idx(-1, -1, -1), idx(-1, -1, 1), idx(-1, 1, 1), idx(-1, 1, -1)),
    ]
    for a, b, cc, d in faces:
        quad(a, b, cc, d, uvf(0, 0), uvf(1, 0), uvf(1, 1), uvf(0, 1))


# Stollen-Rahmen ueber dem Loch: zwei schraege Pfosten, ein Querbalken, zwei Streben
box(-30, 22, 0, 4.0, 24, 4.0, WOOD, 0.0)
box(30, 22, 0, 4.0, 24, 4.0, WOOD, 0.0)
box(0, 47, 0, 38, 4.0, 5.0, WOOD, 0.0)
box(0, 30, -30, 3.0, 16, 3.0, WOOD, 0.0)
box(0, 30, 30, 3.0, 16, 3.0, WOOD, 0.0)
box(0, 44, -16, 3.0, 3.0, 17, WOOD, 0.0)
box(0, 44, 16, 3.0, 3.0, 17, WOOD, 0.0)
# Felsbrocken auf dem Wall
for k, (a, r, sz) in enumerate(((0.6, 60, 9), (2.1, 58, 7), (3.5, 62, 11), (4.6, 57, 8), (5.7, 61, 6))):
    box(math.cos(a) * r, 10 + sz * 0.5, math.sin(a) * r, sz, sz * 0.7, sz * 0.9, ROCK, a * 1.7)

lines = ["PIE 3", "TYPE 200", "TEXTURE 0 %s 0 0" % PAGE, "LEVELS 1", "LEVEL 1", "POINTS %d" % len(V)]
lines += ["\t%.3f %.3f %.3f" % v for v in V]
lines.append("POLYGONS %d" % len(F))
for a, b, c, ua, ub, uc in F:
    lines.append("\t200 3 %d %d %d %.5f %.5f %.5f %.5f %.5f %.5f" % (a, b, c, ua[0], ua[1], ub[0], ub[1], uc[0], uc[1]))
os.makedirs(os.path.join(OUT, "structs"), exist_ok=True)
open(os.path.join(OUT, "structs", "modtunnel.pie"), "w", encoding="latin-1", newline="\n").write("\n".join(lines) + "\n")

# ------------------------------------------------------------------ Bauwerk
sp = os.path.join(OUT, "stats", "structure.json"); S = json.load(open(sp, encoding="utf-8"))
S["A0TunnelMouth"] = {
    "id": "A0TunnelMouth", "name": "Tunnel Mouth", "type": "GENERIC", "width": 1, "breadth": 1, "height": 1,
    "armour": 4, "thermal": 4, "hitpoints": 300, "resistance": 100, "strength": "SOFT",
    "buildPoints": 60, "buildPower": 150, "structureModel": ["modtunnel.pie"], "combinesWithWall": False,
}
json.dump(S, open(sp, "w", encoding="utf-8"), indent=1, sort_keys=True, ensure_ascii=False)
mp = os.path.join(OUT, "script", "modsetup.js"); m = open(mp, encoding="utf-8").read()
line = '\ttry { enableStructure("A0TunnelMouth", P); } catch (e) {}   // Tunnel (nur Bohrfahrzeug, 22.11.)\n'
if 'enableStructure("A0TunnelMouth"' not in m:
    k = m.index("function modSetupPlayer(P)\n{\n") + len("function modSetupPlayer(P)\n{\n")
    m = m[:k] + line + m[k:]; open(mp, "w", encoding="utf-8").write(m)
print("Tunnel: Tunnelmund A0TunnelMouth (%d Punkte, %d Dreiecke)" % (len(V), len(F)))
