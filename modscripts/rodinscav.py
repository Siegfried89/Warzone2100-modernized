"""rodinscav.py OUT [--preview DIR] - Scavenger aus dem Rodin-Modell (Wunsch 21.11. 21:07: "Ultrahaesslich dein fetter Scavenger ...
Du kannst die Generation auf diesen 3D-Generator auslagern ... https://hyper3d.ai/workspace/rodin  Bitte nutze das.")

Quelle: rodin_in/lod.fbx (Rodin Gen-2.5, 5 LOD-Stufen, A-Pose, Meter, z oben, Vorderseite -y) + shaded.png (2048, Licht/AO eingebacken).
NUR lokal (rodin_in liegt nicht im oeffentlichen Repo).

Ablauf:
  1. LOD4 (62 500 Dreiecke) laden, in starre Glieder zerlegen (Rumpf mit Kopf/Haaren, Ober-/Unterarme, Ober-/Unterschenkel, Fuesse).
  2. Jedes Glied fuer sich mit Quadrik-Fehlermass (QEM) verkleinern; Schnittkanten bleiben fest (beide Seiten passen genau) und
     bekommen einen Deckel, damit beim Beugen keine Loecher aufgehen.
  3. Eigene UV-Inseln (ebene Projektion, Regal-Packung) auf einer 1024er Seite, Farbe aus dem Rodin-Modell (naechster Punkt
     auf LOD2 mit passender Normale -> shaded.png) eingebacken.
  4. Gewehr (schwarz) + Muendungsfeuer wie bei spritescav, Skelett aus dem Modell, IK fuer Haende (am Gewehr) und Fuesse (am Boden).
  5. exbloke3d / runanim3d / fireknee3d (-aim: Gewehr in Kopfhoehe, -kneel) schreiben.
Laeuft NACH infscale.py (Endgroesse), VOR impostors.py."""
import sys, os, math, heapq, hashlib, re
import numpy as np
from PIL import Image, ImageFilter
from scipy.spatial import cKDTree

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
from animpose import matrix_to_frame

OUT = sys.argv[1] if len(sys.argv) > 1 and not sys.argv[1].startswith("--") else None
PREVIEW = sys.argv[sys.argv.index("--preview") + 1] if "--preview" in sys.argv else None
CHAR = sys.argv[sys.argv.index("--char") + 1] if "--char" in sys.argv else "scav"
TW = TH = 1024

# ============================================================================ Figuren (Wunsch 21.11. 23:56: dasselbe Geruest fuer die Fraktionen)
# je Figur: Rodin-Ordner, LOD fuer Netz/Backen, Gelenke (Rodin-Raum, "L" = +x), Texturseite, Dateinamen Gewehr/RPG, Koerper
CHARS = {
    "scav": {"src": "rodin_in", "cache": "cache_rodinscav", "lods": (4, 1), "page": "page-1382-rodinscav.png",
             "rifle": ("exbloke3d", "runanim3d", "fireknee3d"), "rpg": ("exbloke3drpg", "runanim3drpg", "fireknee3drpg"),
             "rifle_bodies": [], "rpg_bodies": ["B1BaBaScavRPG01"], "new": None, "title": "Rodin-Scavenger", "punk": True,
             "J0": {"pelvis": (0.0, 0.03, 0.86), "neck": (0.0, 0.05, 1.45), "head": (0.0, 0.02, 1.62),
                    "shoL": (0.27, 0.04, 1.30), "elbL": (0.355, 0.07, 1.04), "wriL": (0.35, 0.00, 0.86), "fstL": (0.345, -0.04, 0.78),
                    "hipL": (0.11, 0.02, 0.85), "kneL": (0.16, 0.02, 0.48), "ankL": (0.21, 0.07, 0.12), "toeL": (0.23, -0.17, 0.05)}},
    # New Paradigm: Wuestentarn, Weste, Helm mit Brille (Rodin aaadb8d9) - ersetzt die NP-Soldaten (exbloke3dpa/-pab)
    "np": {"src": "rodin_np", "cache": "cache_rodinscav/np", "lods": (3, 0), "page": "page-1383-rodinnp.png",
           "rifle": ("exbloke3dpa", "runanim3dpa", "fireknee3dpa"), "rpg": ("exbloke3dpab", "runanim3dpab", "fireknee3dpab"),
           "rifle_bodies": ["B1NPSoldier01"], "rpg_bodies": ["B1NPSoldierB01"], "new": None, "title": "NP-Soldat (Rodin)",
           "J0": {"pelvis": (0.0, 0.02, 0.90), "neck": (0.0, 0.02, 1.56), "head": (0.0, 0.0, 1.70),
                  "shoL": (0.205, 0.02, 1.44), "elbL": (0.47, 0.02, 1.20), "wriL": (0.58, -0.03, 1.04), "fstL": (0.625, -0.05, 0.96),
                  "hipL": (0.12, 0.02, 0.86), "kneL": (0.17, 0.0, 0.54), "ankL": (0.245, 0.06, 0.12), "toeL": (0.255, -0.17, 0.04)}},
    # Projekt: Sci-Fi-Helm mit Visier, olivgruene Weste, nackte Arme, Handschuhe (Rodin a533bc6f) - neue Infanterie
    "project": {"src": "rodin_project", "cache": "cache_rodinscav/project", "lods": (3, 0), "page": "page-1384-rodinprj.png",
                "rifle": ("exbloke3dprj", "runanim3dprj", "fireknee3dprj"), "rpg": ("exbloke3dprjb", "runanim3dprjb", "fireknee3dprjb"),
                "rifle_bodies": [], "rpg_bodies": [], "title": "Projekt-Soldat (Rodin)",
                "new": {"name": "Project Trooper", "tpl": "ProjectTrooper", "bodies": ("B1ProjectTrooper01", "B1ProjectTrooperB01")},
                "J0": {"pelvis": (0.0, 0.02, 0.90), "neck": (0.0, 0.03, 1.58), "head": (0.0, 0.01, 1.72),
                       "shoL": (0.23, 0.03, 1.43), "elbL": (0.44, 0.03, 1.255), "wriL": (0.545, -0.02, 1.13), "fstL": (0.64, -0.06, 1.02),
                       "fstR": (-0.635, -0.06, 1.02),
                       "hipL": (0.125, 0.02, 0.86), "kneL": (0.20, 0.0, 0.545), "ankL": (0.275, 0.06, 0.12), "toeL": (0.285, -0.17, 0.04),
                       "hipR": (-0.12, 0.02, 0.86), "kneR": (-0.156, 0.0, 0.545), "ankR": (-0.235, 0.06, 0.12), "toeR": (-0.24, -0.17, 0.04)}},
    # Kollektiv: Schaedel-Cyborg, Chrom-Panzerung, rote Schoesse (Rodin 84ee5b29) - neue Infanterie
    "coll": {"src": "rodin_coll", "cache": "cache_rodinscav/coll", "lods": (3, 0), "page": "page-1385-rodincol.png",
             "rifle": ("exbloke3dcol", "runanim3dcol", "fireknee3dcol"), "rpg": ("exbloke3dcolb", "runanim3dcolb", "fireknee3dcolb"),
             "rifle_bodies": [], "rpg_bodies": [], "title": "Kollektiv-Krieger (Rodin)",
             "new": {"name": "Collective Warrior", "tpl": "CollectiveWarrior", "bodies": ("B1CollectiveWarrior01", "B1CollectiveWarriorB01")},
             "J0": {"pelvis": (0.0, 0.02, 0.92), "neck": (0.0, 0.03, 1.60), "head": (0.0, 0.0, 1.72),
                    "shoL": (0.25, 0.03, 1.42), "elbL": (0.415, 0.03, 1.22), "wriL": (0.59, -0.01, 1.01), "fstL": (0.678, -0.04, 0.91),
                    "hipL": (0.13, 0.02, 0.88), "kneL": (0.20, 0.0, 0.59), "ankL": (0.285, 0.06, 0.12), "toeL": (0.29, -0.18, 0.04),
                    "hipR": (-0.13, 0.02, 0.88), "kneR": (-0.167, 0.0, 0.59), "ankR": (-0.256, 0.06, 0.12), "toeR": (-0.26, -0.18, 0.04)}},
    # Nexus: schwarze taktische Ausruestung, Vollvisier-Helm (Rodin bc6c6b6c) - neue Infanterie
    "nexus": {"src": "rodin_nexus", "cache": "cache_rodinscav/nexus", "lods": (3, 0), "page": "page-1386-rodinnex.png", "tint": (0.30, 0.31, 0.34),
              "rifle": ("exbloke3dnex", "runanim3dnex", "fireknee3dnex"), "rpg": ("exbloke3dnexb", "runanim3dnexb", "fireknee3dnexb"),
              "rifle_bodies": [], "rpg_bodies": [], "title": "Nexus-Soldat (Rodin)",
              "new": {"name": "Nexus Trooper", "tpl": "NexusTrooper", "bodies": ("B1NexusTrooper01", "B1NexusTrooperB01")},
              "J0": {"pelvis": (0.0, 0.02, 0.90), "neck": (0.0, 0.03, 1.57), "head": (0.0, 0.01, 1.72),
                     "shoL": (0.21, 0.03, 1.43), "elbL": (0.415, 0.02, 1.19), "wriL": (0.556, -0.03, 1.067), "fstL": (0.61, -0.07, 0.955),
                     "hipL": (0.12, 0.02, 0.86), "kneL": (0.167, 0.0, 0.556), "ankL": (0.244, 0.06, 0.12), "toeL": (0.25, -0.19, 0.04),
                     "hipR": (-0.115, 0.02, 0.86), "kneR": (-0.156, 0.0, 0.556), "ankR": (-0.233, 0.06, 0.12), "toeR": (-0.24, -0.19, 0.04)}},
}
CFG = CHARS[CHAR]
SRC = os.path.join(HERE, CFG["src"])
CACHE = os.path.join(HERE, CFG["cache"])
PAGE = CFG["page"]
LOD_PROC, LOD_BAKE = CFG["lods"]
# (Wunsch 22.11. 18:36 "erstelle eine deutlich geringere Low-Poly-Variante unserer neuen Infanteristen"): --lp schreibt dieselben Modelle mit
# ~650 statt ~3000 Dreiecken als <name>_lp.pie auf einer halb so grossen Texturseite (512er, gleiche UV). Die Engine (modlod) zeichnet sie,
# sobald ein Infanterist klein im Bild ist; nah bleibt das volle Modell. Koerper/Vorlagen werden dabei nicht angefasst.
LP = "--lp" in sys.argv
LP_SUFFIX = "_lp" if LP else ""
if LP:
    _m = re.match(r"page-(\d+)-(.+)\.png", PAGE)
    PAGE = "page-%d-%slp.png" % (int(_m.group(1)) + 10, _m.group(2))

# ============================================================================ Masse
H = 25.6                        # Entwurfsmass: Haarspitze 25,6 (Sprite); Rodin: 1,899 m. Alle Posen in diesem Mass.
S = H / 1.899                   # Einheiten je Meter
OUT_SCALE = 29.0 / 25.6         # Ausgabe: Haarspitze 29 (Schaedel ~25,7) wie die uebrige 3D-Infanterie nach infscale (NP-Soldat 27,8 mit Helm,
                                # alter 3D-Scav 29,3 mit Irokese) - Punkte und Verschiebungen werden beim Schreiben gleichmaessig gestreckt


def to_game(p):
    """Rodin (x = linke Koerperseite, y hinten, z oben, Meter) -> Spiel (X rechte Koerperseite, Y oben, Vorderseite -Z).
    X=-x, Y=z, Z=y ist eine echte Drehung (keine Spiegelung) - die Umlaufrichtung der Dreiecke bleibt."""
    p = np.asarray(p, float)
    return np.stack([-p[..., 0], p[..., 2], p[..., 1]], -1) * S


# Gelenke im Rodin-Raum (aus Vorder-/Seitenansicht gemessen); "L" = linke Koerperseite (+x). Rechts = gespiegelt, ausser eigens angegeben
J0 = {}
for _k, _v in CFG["J0"].items():
    J0[_k] = np.array(_v, float)
    if _k.endswith("L"):
        _r = _k[:-1] + "R"
        J0[_r] = np.array(CFG["J0"].get(_r, (-_v[0], _v[1], _v[2])), float)

LABELS = ["trunk", "armUL", "armFL", "thighL", "shinL", "armUR", "armFR", "thighR", "shinR", "footL", "footR"]
LID = {n: i for i, n in enumerate(LABELS)}


# ============================================================================ Laden
def load_lod(i):
    d = np.load(os.path.join(SRC, "lod%d.npz" % i))
    return d["V"].astype(float), d["F"].astype(np.int64), d["UV"].astype(float)


def ensure_npz():
    if all(os.path.exists(os.path.join(SRC, "lod%d.npz" % i)) for i in (LOD_BAKE, LOD_PROC)):
        return
    import fbxread
    doc = fbxread.parse(os.path.join(SRC, "lod.fbx"))
    objs = fbxread.find(doc["nodes"], "Objects")[0]
    for i, g in enumerate(fbxread.find(objs["kids"], "Geometry")):
        if i not in (LOD_BAKE, LOD_PROC):
            continue
        V = np.asarray(fbxread.child(g, "Vertices")["props"][0], float).reshape(-1, 3)
        idx = np.asarray(fbxread.child(g, "PolygonVertexIndex")["props"][0], np.int64)
        F = np.where(idx < 0, -idx - 1, idx).reshape(-1, 3)
        uvl = fbxread.child(g, "LayerElementUV")
        uv = np.asarray(fbxread.child(uvl, "UV")["props"][0], float).reshape(-1, 2)
        uvi = np.asarray(fbxread.child(uvl, "UVIndex")["props"][0], np.int64).reshape(-1, 3)
        np.savez(os.path.join(SRC, "lod%d.npz" % i), V=V, F=F, UV=uv[uvi])


def face_normals(V, F):
    n = np.cross(V[F[:, 1]] - V[F[:, 0]], V[F[:, 2]] - V[F[:, 0]])
    a = np.linalg.norm(n, axis=1)
    return n / np.maximum(a, 1e-12)[:, None], a * 0.5


def face_adjacency(F):
    """je Dreieck die (bis zu) 3 Nachbarn ueber gemeinsame Kanten"""
    e = np.concatenate([F[:, [0, 1]], F[:, [1, 2]], F[:, [2, 0]]])
    fi = np.tile(np.arange(len(F)), 3)
    key = np.sort(e, 1)
    k = key[:, 0] * (int(key.max()) + 1) + key[:, 1]
    o = np.argsort(k, kind="stable")
    ks, fs = k[o], fi[o]
    adj = [[] for _ in range(len(F))]
    same = np.nonzero(ks[1:] == ks[:-1])[0]
    for s in same:
        a, b = fs[s], fs[s + 1]
        if a != b:
            adj[a].append(b); adj[b].append(a)
    return adj


# ============================================================================ 1. Zerlegen
def seg_dist(P, a, b):
    ab = b - a
    t = np.clip(((P - a) @ ab) / max(1e-12, ab @ ab), 0, 1)
    return np.linalg.norm(P - (a + t[:, None] * ab), axis=1), t


class Seg:
    """Zerlegung als stetige Felder: Grobgruppe (Rumpf / Arm / Bein) nach Abstand zur Knochenachse im Verhaeltnis zum Gliedradius,
    darin Ebenen an Ellbogen, Huefte (schraeg, innen tiefer), Knie und Knoechel. Weil alles stetig ist, kann jedes Dreieck genau an der
    Grenze (Nullstelle der Trennfunktion) geteilt werden -> glatte Schnittringe statt Saegezahn."""

    def __init__(self, J):
        self.J = J
        self.bones = {"trunk": [(J["pelvis"] + (0, 0, -0.06), J["neck"], 0.20), (J["neck"], J["head"] + (0, 0, 0.30), 0.16)]}
        for s in "LR":
            self.bones["arm" + s] = [(J["sho" + s], J["elb" + s], 0.08), (J["elb" + s], J["fst" + s] + (0, 0, -0.05), 0.065)]
            self.bones["leg" + s] = [(J["hip" + s], J["kne" + s], 0.13), (J["kne" + s], J["ank" + s], 0.12),
                                     (J["ank" + s] + (0, 0.10, 0), J["toe" + s], 0.10)]
        self.groups = list(self.bones)
        self.planes = {}
        for s, sx in (("L", 1), ("R", -1)):
            du = J["elb" + s] - J["sho" + s]; dl = J["fst" + s] - J["elb" + s]
            n = du / np.linalg.norm(du) + dl / np.linalg.norm(dl)
            self.planes["elb" + s] = (J["elb" + s], n / np.linalg.norm(n))
            hn = np.array([sx * 0.45, 0.0, -1.0]); hn /= np.linalg.norm(hn)          # zeigt ins Bein
            self.planes["hip" + s] = (J["hip" + s] + (0, 0, -0.02), hn)
            dt = J["kne" + s] - J["hip" + s]; ds = J["ank" + s] - J["kne" + s]
            n = dt / np.linalg.norm(dt) + ds / np.linalg.norm(ds)
            self.planes["kne" + s] = (J["kne" + s], n / np.linalg.norm(n))
            self.planes["ank" + s] = (J["ank" + s] + (0, 0, 0.05), np.array([0, 0, -1.0]))

    def gdist(self, P, g):
        D = np.full(len(P), 1e9)
        for a, b, r in self.bones[g]:
            d, _ = seg_dist(P, a, b)
            D = np.minimum(D, d / r)
        return D

    def plane(self, P, k):
        o, n = self.planes[k]
        return (P - o) @ n

    def labels(self, P):
        D = np.stack([self.gdist(P, g) for g in self.groups])
        grp = np.array(self.groups)[np.argmin(D, 0)]
        # Beine gegen Rumpf nur ueber die Hueftebenen (glatte Naht im Schritt), links/rechts ueber x
        notarm = ~np.char.startswith(grp.astype(str), "arm")
        grp = np.where(notarm, "trunk", grp)
        grp = np.where(notarm & (P[:, 0] >= 0) & (self.plane(P, "hipL") > 0), "legL", grp)
        grp = np.where(notarm & (P[:, 0] < 0) & (self.plane(P, "hipR") > 0), "legR", grp)
        lab = np.full(len(P), LID["trunk"])
        for s in "LR":
            m = grp == "arm" + s
            fore = self.plane(P, "elb" + s) > 0
            lab[m & ~fore] = LID["armU" + s]
            lab[m & fore] = LID["armF" + s]
            m = grp == "leg" + s
            leg = np.ones(len(P), bool)
            shin = self.plane(P, "kne" + s) > 0
            foot = self.plane(P, "ank" + s) > 0
            lab[m & leg & ~shin] = LID["thigh" + s]
            lab[m & leg & shin & ~foot] = LID["shin" + s]
            lab[m & leg & shin & foot] = LID["foot" + s]
        return lab

    def disc(self, a, b, P):
        """Trennfunktion zwischen Glied a und b (positiv = Seite b)"""
        na, nb = LABELS[a], LABELS[b]
        if {na, nb} == {"thighL", "thighR"}:
            return -P[:, 0] if nb == "thighR" else P[:, 0]
        for x, y, key, sg in (("armU", "armF", "elb", 1), ("trunk", "thigh", "hip", 1), ("thigh", "shin", "kne", 1),
                              ("shin", "foot", "ank", 1)):
            for s in "LR":
                X, Y = (x if x == "trunk" else x + s), y + s
                if (na, nb) == (X, Y):
                    return sg * self.plane(P, key + s)
                if (na, nb) == (Y, X):
                    return -sg * self.plane(P, key + s)
        grp = lambda nm: "trunk" if nm == "trunk" else ("arm" if nm.startswith("arm") else "leg") + nm[-1]
        return self.gdist(P, grp(na)) - self.gdist(P, grp(nb))


def segment_split(V, F, J):
    """Eckpunkte einordnen, Dreiecke mit zwei Gliedern an der Grenze teilen. -> V2, F2, Glied je Dreieck"""
    sg = Seg(J)
    lv = sg.labels(V)
    Vl = list(V); lvl = list(lv)
    newv = {}

    def cut_point(u, w, a, b):
        key = (min(u, w), max(u, w))
        if key in newv:
            return newv[key]
        P = np.array([V[u], V[w]])
        d = sg.disc(a, b, P) if lv[u] == a else sg.disc(b, a, P)
        # d[0] < 0 (Seite von u), d[1] > 0 erwartet
        t = d[0] / (d[0] - d[1]) if (d[0] - d[1]) != 0 and d[0] * d[1] < 0 else 0.5
        t = min(0.92, max(0.08, t))
        Vl.append(V[u] + (V[w] - V[u]) * t); lvl.append(-1)
        newv[key] = len(Vl) - 1
        return newv[key]

    Fo, Lo = [], []
    for (i, j, k) in F:
        L = (lv[i], lv[j], lv[k])
        ls = set(L)
        if len(ls) == 1:
            Fo.append((i, j, k)); Lo.append(L[0]); continue
        if len(ls) == 3:
            Fo.append((i, j, k)); Lo.append(max(ls, key=L.count) if False else L[0]); continue
        # einsamer Eckpunkt
        tri = [i, j, k]
        for r in range(3):
            if L[r] != L[(r + 1) % 3] and L[r] != L[(r + 2) % 3]:
                break
        a = tri[r]; b = tri[(r + 1) % 3]; c = tri[(r + 2) % 3]
        la, lo = L[r], L[(r + 1) % 3]
        pab = cut_point(a, b, la, lo)
        pac = cut_point(a, c, la, lo)
        Fo.append((a, pab, pac)); Lo.append(la)
        Fo.append((pab, b, c)); Lo.append(lo)
        Fo.append((pab, c, pac)); Lo.append(lo)
    return np.array(Vl), np.array(Fo, np.int64), np.array(Lo)


def smooth_labels(F, lab, adj, it=4):
    lab = lab.copy()
    for _ in range(it):
        new = lab.copy()
        for f in range(len(F)):
            nb = [lab[g] for g in adj[f]]
            if len(nb) >= 2 and nb.count(nb[0]) == len(nb) and nb[0] != lab[f]:
                new[f] = nb[0]
            elif len(nb) == 3 and lab[f] not in nb:
                new[f] = max(set(nb), key=nb.count)
        lab = new
    # je Glied nur das groesste zusammenhaengende Stueck behalten, Inseln an den Nachbarn
    for L in range(len(LABELS)):
        idx = np.nonzero(lab == L)[0]
        if len(idx) == 0:
            continue
        seen = np.zeros(len(F), bool); comps = []
        for f0 in idx:
            if seen[f0]:
                continue
            st = [f0]; seen[f0] = True; comp = []
            while st:
                f = st.pop(); comp.append(f)
                for g in adj[f]:
                    if not seen[g] and lab[g] == L:
                        seen[g] = True; st.append(g)
            comps.append(comp)
        comps.sort(key=len, reverse=True)
        for comp in comps[1:]:
            for _ in range(30):
                changed = False
                for f in comp:
                    if lab[f] != L:
                        continue
                    nb = [lab[g] for g in adj[f] if lab[g] != L]
                    if nb:
                        lab[f] = max(set(nb), key=nb.count); changed = True
                if not changed:
                    break
    return lab


# ============================================================================ 2. Verkleinern (QEM, ganzes Netz, Schnittkanten nur entlang des Schnitts)
CUT_W = 1.0


def decimate(V, F, lab, target, weight=None):
    """Kantenzusammenlegung nach Garland/Heckbert. Ein Eckpunkt auf einem Schnitt (Dreiecke verschiedener Glieder) darf nur entlang
    einer Schnittkante wandern, Ecken mit 3+ Gliedern bleiben fest - so passen die Teile nach dem Trennen genau aneinander."""
    V = V.copy(); F = F.copy(); n = len(V)
    N, A = face_normals(V, F)
    dvec = -(N * V[F[:, 0]]).sum(1)
    planes = np.column_stack([N, dvec])
    Qf = np.einsum("fi,fj->fij", planes, planes) * A[:, None, None]
    if weight is not None:
        Qf *= weight[:, None, None]
    Q = np.zeros((n, 4, 4))
    for k in range(3):
        np.add.at(Q, F[:, k], Qf)
    vf = [set() for _ in range(n)]
    for f, (a, b, c) in enumerate(F):
        vf[a].add(f); vf[b].add(f); vf[c].add(f)
    vlabs = [set(lab[list(s)]) for s in vf]
    # Schnittkanten: Kante zwischen zwei Dreiecken verschiedener Glieder (bzw. Rand)
    edge_faces = {}
    for f, (a, b, c) in enumerate(F):
        for u, v in ((a, b), (b, c), (c, a)):
            edge_faces.setdefault((min(u, v), max(u, v)), []).append(f)
    cut = set()
    for e, fs in edge_faces.items():
        if len(fs) != 2 or lab[fs[0]] != lab[fs[1]]:
            cut.add(e)
            # Randebene (senkrecht zur Flaeche durch die Kante) haelt den Schnittverlauf
            f = fs[0]
            ed = V[e[1]] - V[e[0]]
            pn = np.cross(ed, N[f]); ln = np.linalg.norm(pn)
            if ln < 1e-12:
                continue
            pn /= ln
            pl = np.append(pn, -pn @ V[e[0]])
            q = np.outer(pl, pl) * (ed @ ed) * CUT_W
            Q[e[0]] += q; Q[e[1]] += q
    oncut = np.array([len(s) > 1 for s in vlabs])
    locked = np.array([len(s) > 2 for s in vlabs])
    alive_f = np.ones(len(F), bool); alive_v = np.ones(n, bool)
    ver = np.zeros(n, int)
    nf = len(F)

    def allowed(r, k):
        """darf r in k aufgehen?"""
        if locked[r]:
            return False
        if oncut[r]:
            if not oncut[k] or (min(r, k), max(r, k)) not in cut:
                return False
            return vlabs[r] <= vlabs[k]
        return True

    def cost(u, v):
        best = None
        Qs = Q[u] + Q[v]
        for r, k in ((u, v), (v, u)):
            if not allowed(r, k):
                continue
            if oncut[r] or locked[k]:
                cands = [V[k]]                       # auf dem Schnitt: genau auf den Nachbarpunkt
            else:
                cands = [V[k], (V[u] + V[v]) * 0.5]
                if not oncut[k]:
                    cands.append(V[r])
                    Am = Qs[:3, :3]
                    if abs(np.linalg.det(Am)) > 1e-14:
                        p = np.linalg.solve(Am, -Qs[:3, 3])
                        if np.linalg.norm(p - (V[u] + V[v]) * 0.5) < 2.0 * np.linalg.norm(V[u] - V[v]) + 1e-9:
                            cands.append(p)
            for p in cands:
                h = np.append(p, 1.0)
                c = float(h @ Qs @ h)
                if best is None or c < best[0]:
                    best = (c, r, k, p)
        return best

    heap = []

    def push(u, v):
        b = cost(u, v)
        if b is not None:
            heapq.heappush(heap, (b[0], u, v, ver[u], ver[v]))

    for (u, v) in edge_faces:
        push(u, v)

    def nbrs(x):
        s = set()
        for f in vf[x]:
            s.update(F[f])
        s.discard(x)
        return s

    while nf > target and heap:
        c, u, v, vu, vv = heapq.heappop(heap)
        if not (alive_v[u] and alive_v[v]) or ver[u] != vu or ver[v] != vv:
            continue
        b = cost(u, v)
        if b is None:
            continue
        if b[0] > c * 1.0001 + 1e-15:
            heapq.heappush(heap, (b[0], u, v, ver[u], ver[v])); continue
        _, r, k, p = b
        shared = vf[r] & vf[k]
        if len(shared) == 0:
            continue
        # Mannigfaltigkeit: gemeinsame Nachbarn = Zahl der gemeinsamen Dreiecke
        if len(nbrs(r) & nbrs(k)) != len(shared):
            continue
        # keine Umklapper / Nadeln
        ok = True
        for f in (vf[r] | vf[k]) - shared:
            tri = [p if (x == r or x == k) else V[x] for x in F[f]]
            n0 = np.cross(V[F[f][1]] - V[F[f][0]], V[F[f][2]] - V[F[f][0]])
            n1 = np.cross(tri[1] - tri[0], tri[2] - tri[0])
            l1 = np.linalg.norm(n1)
            if l1 < 1e-12 or n0 @ n1 < 0.2 * np.linalg.norm(n0) * l1:
                ok = False; break
            # Seitenverhaeltnis: keine extrem spitzen Dreiecke
            e2 = max(np.sum((tri[0] - tri[1]) ** 2), np.sum((tri[1] - tri[2]) ** 2), np.sum((tri[2] - tri[0]) ** 2))
            if l1 / e2 < 0.02:
                ok = False; break
        if not ok:
            continue
        for w in nbrs(r):                                  # Schnittkanten wandern mit
            e = (min(r, w), max(r, w))
            if e in cut:
                cut.discard(e)
                if w != k:
                    cut.add((min(k, w), max(k, w)))
        for f in shared:
            alive_f[f] = False; nf -= 1
            for x in F[f]:
                vf[x].discard(f)
        for f in list(vf[r]):
            F[f] = [k if x == r else x for x in F[f]]
            vf[k].add(f)
        vf[r] = set(); alive_v[r] = False
        V[k] = p; Q[k] = Q[r] + Q[k]; ver[k] += 1
        for w in nbrs(k):
            push(k, w)
    keep = np.nonzero(alive_f)[0]
    F2 = F[keep]
    used = np.unique(F2)
    remap = -np.ones(n, np.int64); remap[used] = np.arange(len(used))
    return V[used], remap[F2], lab[keep]


# ============================================================================ Vorschau-Rasterer (Spielraum: Y oben, Vorderseite -Z)
def raster(img, zb, P, F, shade_fn, yaw, pitch, scale, cy, light=(0.3, 0.8, -0.5)):
    size_h, size_w = img.shape[:2]
    cyw, syw = math.cos(math.radians(yaw)), math.sin(math.radians(yaw))
    cp, sp = math.cos(math.radians(pitch)), math.sin(math.radians(pitch))
    Ry = np.array([[cyw, 0, syw], [0, 1, 0], [-syw, 0, cyw]]); Rx = np.array([[1, 0, 0], [0, cp, -sp], [0, sp, cp]])
    Vw = Rx @ Ry
    Lt = np.array(light, float); Lt /= np.linalg.norm(Lt)
    Q = (Vw @ (P - np.array([0, cy, 0])).T).T
    X = Q[:, 0] * scale + size_w / 2; Y = size_h / 2 - Q[:, 1] * scale; Z = Q[:, 2]
    Nw = np.cross(P[F[:, 1]] - P[F[:, 0]], P[F[:, 2]] - P[F[:, 0]])
    Nw /= np.maximum(np.linalg.norm(Nw, axis=1), 1e-12)[:, None]
    for ti, (a, b, c) in enumerate(F):
        vx = np.array([X[a], X[b], X[c]]); vy = np.array([Y[a], Y[b], Y[c]]); vz = np.array([Z[a], Z[b], Z[c]])
        x0, x1 = int(max(0, vx.min())), int(min(size_w - 1, vx.max() + 1))
        y0, y1 = int(max(0, vy.min())), int(min(size_h - 1, vy.max() + 1))
        if x1 < x0 or y1 < y0:
            continue
        den = (vy[1] - vy[2]) * (vx[0] - vx[2]) + (vx[2] - vx[1]) * (vy[0] - vy[2])
        if abs(den) < 1e-9:
            continue
        gx, gy = np.meshgrid(np.arange(x0, x1 + 1) + 0.5, np.arange(y0, y1 + 1) + 0.5)
        w0 = ((vy[1] - vy[2]) * (gx - vx[2]) + (vx[2] - vx[1]) * (gy - vy[2])) / den
        w1 = ((vy[2] - vy[0]) * (gx - vx[2]) + (vx[0] - vx[2]) * (gy - vy[2])) / den
        w2 = 1 - w0 - w1
        m = (w0 >= -1e-4) & (w1 >= -1e-4) & (w2 >= -1e-4)
        if not m.any():
            continue
        z = w0 * vz[0] + w1 * vz[1] + w2 * vz[2]
        ok = m & (z < zb[y0:y1 + 1, x0:x1 + 1])
        if not ok.any():
            continue
        col = shade_fn(ti, w0[ok], w1[ok], w2[ok])
        vis = ~np.isnan(col[:, 0])
        if not vis.all():
            ok2 = ok.copy(); ok2[ok] = vis; ok = ok2; col = col[vis]
        lit = 0.80 + 0.30 * max(0.0, float(Nw[ti] @ Lt))
        sub = img[y0:y1 + 1, x0:x1 + 1]
        sub[ok] = np.clip(col * lit, 0, 255)
        zb[y0:y1 + 1, x0:x1 + 1][ok] = z[ok]


def drop_islands(F, L, small=6):
    """Splitter eines Glieds (z.B. ein Dreieck, das Faust und Hose verbindet) dem umgebenden Glied geben"""
    adj = face_adjacency(F)
    L = L.copy()
    for li in range(len(LABELS)):
        idx = set(np.nonzero(L == li)[0].tolist()); comps = []
        while idx:
            f0 = idx.pop(); st = [f0]; comp = [f0]
            while st:
                f = st.pop()
                for g in adj[f]:
                    if g in idx:
                        idx.discard(g); st.append(g); comp.append(g)
            comps.append(comp)
        comps.sort(key=len, reverse=True)
        for comp in comps[1:]:
            if len(comp) > small:
                continue
            nb = [L[g] for f in comp for g in adj[f] if L[g] != li]
            if nb:
                L[comp] = max(set(nb), key=nb.count)
    return L


# ============================================================================ 3. Teile + Deckel
PARENT = {"armU": "trunk", "armF": "armU", "thigh": "trunk", "shin": "thigh", "foot": "shin"}


def vertex_normals(V, F):
    n = np.cross(V[F[:, 1]] - V[F[:, 0]], V[F[:, 2]] - V[F[:, 0]])
    vn = np.zeros_like(V)
    for k in range(3):
        np.add.at(vn, F[:, k], n)
    return vn / np.maximum(np.linalg.norm(vn, axis=1), 1e-12)[:, None]


def boundary_loops(F):
    E = set()
    for a, b, c in F:
        E.update(((a, b), (b, c), (c, a)))
    bnd = [(u, v) for (u, v) in E if (v, u) not in E]
    nxt = {}
    for u, v in bnd:
        nxt.setdefault(u, []).append(v)
    loops, used = [], set()
    for u0, v0 in bnd:
        if (u0, v0) in used:
            continue
        loop = [u0]; used.add((u0, v0)); x = v0
        while x != u0:
            loop.append(x)
            cand = [w for w in nxt.get(x, []) if (x, w) not in used]
            if not cand:
                break
            used.add((x, cand[0])); x = cand[0]
        loops.append(loop)
    return loops


def build_parts(V, F, L):
    """-> {name: dict(V, F, VN, cap = Liste Dreiecke (lokal) die Deckel sind)} im Rodin-Raum"""
    VN = vertex_normals(V, F)
    vlab = [set() for _ in range(len(V))]
    for f, (a, b, c) in enumerate(F):
        for x in (a, b, c):
            vlab[x].add(L[f])
    parts = {}
    for li, name in enumerate(LABELS):
        fi = np.nonzero(L == li)[0]
        if len(fi) == 0:
            continue
        Fl = F[fi]
        used = np.unique(Fl)
        remap = -np.ones(len(V), np.int64); remap[used] = np.arange(len(used))
        Pv = list(V[used]); Pn = list(VN[used]); Ff = [tuple(remap[t]) for t in Fl]
        caps = []
        base = name[:-1] if name != "trunk" else "trunk"
        cen = V[used].mean(0)
        for loop in boundary_loops(np.array(Ff)):
            if len(loop) < 3:
                continue
            gl = used[loop]
            others = set().union(*[vlab[g] for g in gl]) - {li}
            other = LABELS[max(others, key=lambda o: sum(o in vlab[g] for g in gl))] if others else None
            lp = np.array([Pv[i] for i in loop])
            c = lp.mean(0)
            # Ebene des Rings: kleinste Hauptachse, nach aussen (weg von der Teilmitte)
            w, U = np.linalg.eigh(np.cov((lp - c).T))
            ax = U[:, 0]
            if ax @ (c - cen) < 0:
                ax = -ax
            r = np.linalg.norm(lp - c, axis=1).mean()
            dome = other is not None and base in PARENT and other.rstrip("LR") == PARENT[base]
            apex = c + ax * (0.55 * r if dome else 0.0)
            ai = len(Pv); Pv.append(apex); Pn.append(ax)
            for k in range(len(loop)):
                u, v = loop[k], loop[(k + 1) % len(loop)]
                caps.append(len(Ff)); Ff.append((v, u, ai))
        parts[name] = {"V": np.array(Pv), "F": np.array(Ff, np.int64), "VN": np.array(Pn), "cap": set(caps)}
    return parts


# ============================================================================ 4. UV-Inseln + Packen
CHART_THR = ((0.42, 0.20), (0.62, 0.40), (0.82, 0.65))


def make_charts(P, F, sel=None, level=0, s_est=200.0):
    """Inseln wachsen lassen (Normalenkegel), eben projizieren; ueberlappt eine Insel, mit engerem Kegel neu teilen"""
    from collections import deque
    N, A = face_normals(P, F)
    adj = face_adjacency(F)
    sel = np.arange(len(F)) if sel is None else np.asarray(sel)
    insel = np.zeros(len(F), bool); insel[sel] = True
    t1, t2 = CHART_THR[min(level, len(CHART_THR) - 1)]
    chart = -np.ones(len(F), np.int64)
    charts = []
    for f0 in sel[np.argsort(-A[sel])]:
        if chart[f0] >= 0:
            continue
        cid = len(charts); chart[f0] = cid; mem = [f0]; ns = N[f0] * A[f0]
        q = deque([f0])
        while q:
            f = q.popleft()
            for g in adj[f]:
                if chart[g] >= 0 or not insel[g]:
                    continue
                nc = ns / max(1e-12, np.linalg.norm(ns))
                if N[g] @ nc > t1 and N[g] @ N[f0] > t2:
                    chart[g] = cid; mem.append(g); ns = ns + N[g] * A[g]; q.append(g)
        charts.append(mem)
    out = []
    for mem in charts:
        nc = (N[mem] * A[mem][:, None]).sum(0); nc /= max(1e-12, np.linalg.norm(nc))
        up = np.array([0, 0, 1.0]) if abs(nc[2]) < 0.9 else np.array([1.0, 0, 0])
        u = np.cross(up, nc); u /= np.linalg.norm(u); v = np.cross(nc, u)
        T = P[F[mem]]
        uv2 = np.stack([T @ u, T @ v], -1)
        flip = any(N[m] @ nc <= 0.05 for m in mem)
        if len(mem) > 1 and (flip or tri_overlap(uv2, s_est)):
            if level + 1 < len(CHART_THR):
                out += make_charts(P, F, mem, level + 1, s_est)
            else:
                out += [([m], uv2[i:i + 1]) for i, m in enumerate(mem)]
        else:
            out.append((mem, uv2))
    return out


def tri_overlap(UV2, scale):
    """True, wenn sich Dreiecke einer Insel in der Projektion ueberdecken (grobe Rasterprobe)"""
    X = UV2 * scale
    mn = X.reshape(-1, 2).min(0)
    X = X - mn
    W = int(X[..., 0].max()) + 2; Hh = int(X[..., 1].max()) + 2
    if W * Hh > 4_000_000:
        return False
    cnt = np.zeros((Hh, W), np.int16)
    for t in X:
        x0, y0 = np.floor(t.min(0)).astype(int); x1, y1 = np.ceil(t.max(0)).astype(int)
        gx, gy = np.meshgrid(np.arange(x0, x1 + 1) + 0.5, np.arange(y0, y1 + 1) + 0.5)
        (ax, ay), (bx, by), (cx, cy) = t
        den = (by - cy) * (ax - cx) + (cx - bx) * (ay - cy)
        if abs(den) < 1e-12:
            continue
        w0 = ((by - cy) * (gx - cx) + (cx - bx) * (gy - cy)) / den
        w1 = ((cy - ay) * (gx - cx) + (ax - cx) * (gy - cy)) / den
        w2 = 1 - w0 - w1
        m = (w0 > 0.03) & (w1 > 0.03) & (w2 > 0.03)
        cnt[y0:y1 + 1, x0:x1 + 1][m] += 1
    return bool((cnt > 1).any())


def shelf_pack(sizes, W, Hh):
    """sizes [(w,h)] -> Positionen oder None"""
    order = sorted(range(len(sizes)), key=lambda i: -sizes[i][1])
    pos = [None] * len(sizes)
    x = y = 0; rowh = 0
    for i in order:
        w, h = sizes[i]
        if w > W:
            return None
        if x + w > W:
            y += rowh; x = 0; rowh = 0
        if y + h > Hh:
            return None
        pos[i] = (x, y); x += w; rowh = max(rowh, h)
    return pos


def layout(parts, W, Hh, pad=2):
    """UV je Dreiecksecke fuer alle Teile (Pixel), plus Inselliste fuer das Backen"""
    items = []        # (part, faces, uv2 (n,3,2) in Metern)
    total = 0.0
    for name, p in parts.items():
        P, F = p["V"], p["F"]
        nonc = [f for f in range(len(F)) if f not in p["cap"]]
        sub = F[nonc]
        for mem, uv2 in make_charts(P, sub):
            items.append([name, [nonc[m] for m in mem], uv2])
        groups = {}
        for f in sorted(p["cap"]):                             # Deckel: je Ring eine Insel (Faecher um die Spitze)
            groups.setdefault(int(F[f][2]), []).append(f)
        for fl in groups.values():
            T = P[F[fl]]
            Nc, Ac = face_normals(P, F[fl])
            n = (Nc * Ac[:, None]).sum(0); n /= max(1e-12, np.linalg.norm(n))
            up = np.array([0, 0, 1.0]) if abs(n[2]) < 0.9 else np.array([1.0, 0, 0])
            u = np.cross(up, n); u /= np.linalg.norm(u); v = np.cross(n, u)
            items.append([name, fl, np.stack([T @ u, T @ v], -1)])
        _, A = face_normals(P, F)
        total += A.sum()
    s_est = math.sqrt(0.55 * W * Hh / total)
    out = items
    nsplit = sum(1 for it in items if len(it[1]) == 1)
    lo, hi = s_est * 0.5, s_est * 1.6
    best = None
    for _ in range(22):
        s = (lo + hi) / 2
        sizes = [(int(math.ceil((uv[..., 0].max() - uv[..., 0].min()) * s)) + 2 * pad,
                  int(math.ceil((uv[..., 1].max() - uv[..., 1].min()) * s)) + 2 * pad) for _, _, uv in out]
        pos = shelf_pack(sizes, W, Hh)
        if pos is None:
            hi = s
        else:
            lo = s; best = (s, pos)
    s, pos = best
    uvpx = {name: np.zeros((len(p["F"]), 3, 2)) for name, p in parts.items()}
    for (name, fl, uv), (x, y) in zip(out, pos):
        mn = uv.reshape(-1, 2).min(0)
        px = (uv - mn) * s + np.array([x + pad, y + pad])
        uvpx[name][fl] = px
    print("  UV: %d Inseln (%d Einzeldreiecke), %.0f Pixel je Meter" % (len(out), nsplit, s))
    return uvpx, s


# ============================================================================ 5. Backen
def closest_on_tris(Q, A, B, C):
    """naechster Punkt auf Dreiecken (je Zeile), -> Abstand, Baryzentrik (n,3)"""
    ab, ac = B - A, C - A
    n = np.cross(ab, ac)
    nn = np.maximum((n * n).sum(-1), 1e-30)
    ap = Q - A
    # Projektion in die Ebene: P' = A + u2*ab + v*ac
    v = (np.cross(ab, ap) * n).sum(-1) / nn       # Anteil C
    u2 = (np.cross(ap, ac) * n).sum(-1) / nn      # Anteil B
    bary = np.stack([1 - u2 - v, u2, v], -1)
    inside = (bary >= 0).all(-1)
    P = A + ab * u2[..., None] + ac * v[..., None]
    best_d = np.where(inside, np.linalg.norm(Q - P, axis=-1), np.inf)
    best_b = np.where(inside[..., None], bary, 0)
    for (X, Y, ix, iy) in ((A, B, 0, 1), (B, C, 1, 2), (C, A, 2, 0)):
        e = Y - X
        t = np.clip(((Q - X) * e).sum(-1) / np.maximum((e * e).sum(-1), 1e-30), 0, 1)
        Pe = X + e * t[..., None]
        d = np.linalg.norm(Q - Pe, axis=-1)
        better = d < best_d
        bb = np.zeros_like(bary)
        bb[..., ix] = 1 - t; bb[..., iy] = t
        best_d = np.where(better, d, best_d)
        best_b = np.where(better[..., None], bb, best_b)
    return best_d, best_b


class Source:
    def __init__(self):
        V, F, UV = load_lod(LOD_BAKE)
        self.V, self.F, self.UV = V, F, UV
        self.N, _ = face_normals(V, F)
        self.tree = cKDTree(V[F].mean(1))
        tex = np.asarray(Image.open(os.path.join(SRC, "shaded.png")).convert("RGB")).astype(np.float32)
        dfile = os.path.join(SRC, "texture_diffuse.png")
        if os.path.exists(dfile):
            dif = np.asarray(Image.open(dfile).convert("RGB")).astype(np.float32)
            self.tex = tex * 0.8 + dif * 0.2              # eingebackenes Licht (Muskeln), etwas weicher
        else:
            self.tex = tex
        if CFG.get("tint"):                              # z. B. Nexus: Rodin-"Schwarz" ist im eingebackenen Licht nur Mittelgrau
            self.tex = self.tex * np.array(CFG["tint"], np.float32)
        self.th, self.tw = tex.shape[:2]

    def sample(self, Q, Nq, k=12):
        cols = np.zeros((len(Q), 3), np.float32)
        for s in range(0, len(Q), 40000):
            q = Q[s:s + 40000]; nq = Nq[s:s + 40000]
            _, idx = self.tree.query(q, k=k)
            T = self.V[self.F[idx]]                                     # (m,k,3,3)
            d, b = closest_on_tris(q[:, None, :], T[:, :, 0], T[:, :, 1], T[:, :, 2])
            dot = (self.N[idx] * nq[:, None, :]).sum(-1)
            pen = d + 0.004 * np.clip(0.3 - dot, 0, None) / 1.3 + np.where(dot < -0.2, 0.02, 0.0)
            j = np.argmin(pen, 1)
            r = np.arange(len(q))
            uv = (b[r, j][:, :, None] * self.UV[idx[r, j]]).sum(1)
            x = np.clip(uv[:, 0] * self.tw - 0.5, 0, self.tw - 1.001); y = np.clip((1 - uv[:, 1]) * self.th - 0.5, 0, self.th - 1.001)
            x0 = x.astype(int); y0 = y.astype(int); fx = (x - x0)[:, None]; fy = (y - y0)[:, None]
            t = self.tex
            c = (t[y0, x0] * (1 - fx) * (1 - fy) + t[y0, x0 + 1] * fx * (1 - fy) + t[y0 + 1, x0] * (1 - fx) * fy +
                 t[y0 + 1, x0 + 1] * fx * fy)
            cols[s:s + len(q)] = c
        return cols


def bake(parts, uvpx, W, Hh, src):
    page = np.zeros((Hh, W, 3), np.float32)
    have = np.zeros((Hh, W), bool)
    QP, QN, QX, QY = [], [], [], []
    for name, p in parts.items():
        P, F, VN = p["V"], p["F"], p["VN"]
        Nf, _ = face_normals(P, F)
        for f in range(len(F)):
            t = uvpx[name][f]
            x0, y0 = np.floor(t.min(0) - 1).astype(int); x1, y1 = np.ceil(t.max(0) + 1).astype(int)
            x0 = max(x0, 0); y0 = max(y0, 0); x1 = min(x1, W - 1); y1 = min(y1, Hh - 1)
            gx, gy = np.meshgrid(np.arange(x0, x1 + 1) + 0.5, np.arange(y0, y1 + 1) + 0.5)
            (ax, ay), (bx, by), (cx, cy) = t
            den = (by - cy) * (ax - cx) + (cx - bx) * (ay - cy)
            if abs(den) < 1e-9:
                continue
            w0 = ((by - cy) * (gx - cx) + (cx - bx) * (gy - cy)) / den
            w1 = ((cy - ay) * (gx - cx) + (ax - cx) * (gy - cy)) / den
            w2 = 1 - w0 - w1
            # Rand um ~0,8 Pixel erweitern (keine Luecken an Inselkanten)
            e = [np.hypot(bx - cx, by - cy), np.hypot(cx - ax, cy - ay), np.hypot(ax - bx, ay - by)]
            hgt = [abs(den) / max(1e-9, e[0]), abs(den) / max(1e-9, e[1]), abs(den) / max(1e-9, e[2])]
            m = (w0 >= -0.8 / hgt[0]) & (w1 >= -0.8 / hgt[1]) & (w2 >= -0.8 / hgt[2])
            if not m.any():
                continue
            W3 = np.clip(np.stack([w0[m], w1[m], w2[m]], -1), 0, None)
            W3 /= W3.sum(-1, keepdims=True)
            tri = P[F[f]]
            QP.append(W3 @ tri)
            nrm = W3 @ VN[F[f]] if f not in p["cap"] else np.repeat(Nf[f][None], len(W3), 0)
            QN.append(nrm / np.maximum(np.linalg.norm(nrm, axis=1), 1e-12)[:, None])
            QX.append(gx[m].astype(int)); QY.append(gy[m].astype(int))
    QP = np.concatenate(QP); QN = np.concatenate(QN); QX = np.concatenate(QX); QY = np.concatenate(QY)
    cols = src.sample(QP, QN)
    page[QY, QX] = cols; have[QY, QX] = True
    print("  gebacken: %d Texel" % len(QP))
    return page, have


def fill_nearest(page, have):
    """jede leere Stelle bekommt die Farbe des naechsten gebackenen Texels (keine schwarzen Raender in den Mip-Stufen)"""
    from scipy.ndimage import distance_transform_edt
    _, (iy, ix) = distance_transform_edt(~have, return_indices=True)
    return page[iy, ix]


def dilate(page, have, n=8):
    img = page.copy(); m = have.copy()
    for _ in range(n):
        acc = np.zeros_like(img); cnt = np.zeros(m.shape, np.float32)
        for dy, dx in ((0, 1), (0, -1), (1, 0), (-1, 0), (1, 1), (-1, -1), (1, -1), (-1, 1)):
            sm = np.roll(np.roll(m, dy, 0), dx, 1)
            si = np.roll(np.roll(img, dy, 0), dx, 1)
            acc += si * sm[..., None]; cnt += sm
        fill = (~m) & (cnt > 0)
        img[fill] = acc[fill] / cnt[fill][:, None]
        m = m | fill
    return img


# ============================================================================ 6. Gewehr + Muendungsfeuer (Spielraum, eigene Farbflecken unten auf der Seite)
STRIP_Y = 960                          # darunter: Gewehrfarben + Feuer
GUN_COL = {"gun": (22, 22, 26), "gunhi": (52, 52, 58), "metal": (92, 92, 100),
           "tube": (56, 62, 48), "warhead": (92, 102, 62), "wood": (122, 72, 34), "steel": (40, 40, 44)}
GUN_UV = {"gun": (8, 968), "gunhi": (24, 968), "metal": (40, 968),      # Mitte eines 16er Flecks
          "tube": (152, 968), "warhead": (168, 968), "wood": (184, 968), "steel": (200, 968)}
R_FLASH = (64, 962, 128, 1022)
GS = 1.2                               # Gewehr etwas groesser (der Kerl ist gross)


class Mesh:
    def __init__(self):
        self.V, self.F, self.UV, self.flat = [], [], [], True

    def tri(self, a, b, c, uv):
        i = len(self.V); self.V += [a, b, c]; self.F.append((i, i + 1, i + 2)); self.UV.append(uv)


def gun_box(m, x0, x1, y0, y1, z0, z1, mat, sc=None):
    sc = GS if sc is None else sc
    P = np.array([(x0, y0, z0), (x1, y0, z0), (x1, y1, z0), (x0, y1, z0), (x0, y0, z1), (x1, y0, z1), (x1, y1, z1), (x0, y1, z1)]) * sc
    c = P.mean(0)
    u = GUN_UV[mat]; uv = [u, u, u]
    for f in ((0, 3, 2, 1), (4, 5, 6, 7), (0, 1, 5, 4), (3, 7, 6, 2), (0, 4, 7, 3), (1, 2, 6, 5)):
        q = [P[i] for i in f]
        for a, b, cc in ((q[0], q[1], q[2]), (q[0], q[2], q[3])):
            n = np.cross(b - a, cc - a)
            if n @ (a - c) < 0:
                b, cc = cc, b
            m.tri(a, b, cc, uv)


def gun_cyl(m, a, b, r, seg, mat, sc=None, r1=None, caps=True):
    """Zylinder bzw. Kegelstumpf (r am Anfang, r1 am Ende)"""
    sc = GS if sc is None else sc
    a = np.array(a, float) * sc; b = np.array(b, float) * sc; r *= sc
    r1 = r if r1 is None else r1 * sc
    ax = b - a; ax /= np.linalg.norm(ax)
    s1 = np.cross(ax, [1.0, 0, 0] if abs(ax[0]) < 0.9 else [0, 1.0, 0]); s1 /= np.linalg.norm(s1); s2 = np.cross(ax, s1)
    u = GUN_UV[mat]; uv = [u, u, u]
    dirs = [s1 * math.cos(2 * math.pi * k / seg) + s2 * math.sin(2 * math.pi * k / seg) for k in range(seg)]
    for k in range(seg):
        d0, d1 = dirs[k], dirs[(k + 1) % seg]
        tris = [((a + d0 * r, b + d0 * r1, b + d1 * r1), (d0 + d1)), ((a + d0 * r, b + d1 * r1, a + d1 * r), (d0 + d1))]
        if caps:
            if r > 1e-6:
                tris.append(((a, a + d1 * r, a + d0 * r), -ax))
            if r1 > 1e-6:
                tris.append(((b, b + d0 * r1, b + d1 * r1), ax))
        for (x, y, z), out in tris:
            n = np.cross(y - x, z - x)
            if n @ out < 0:
                y, z = z, y
            if np.linalg.norm(n) > 1e-9:
                m.tri(x, y, z, uv)


def make_gun():
    """Griff (rechte Hand) im Ursprung, Lauf nach -Z (wie spritescav, x1,2)"""
    m = Mesh()
    gun_box(m, -0.36, 0.36, -1.25, 0.05, -0.4, 0.4, "gun")          # Pistolengriff
    gun_box(m, -0.56, 0.56, 0.0, 1.3, -2.7, 1.0, "gun")             # Gehaeuse
    gun_box(m, -0.42, 0.42, 1.3, 1.6, -2.2, 0.3, "gunhi")           # Deckel
    gun_box(m, -0.4, 0.4, -0.2, 1.0, 1.0, 1.75, "gun")              # kurzer Schaft (der Kerl ist breit)
    gun_box(m, -0.44, 0.44, -0.5, 1.05, 1.75, 2.05, "gunhi")        # Schaftkappe
    gun_box(m, -0.36, 0.36, -1.9, 0.0, -2.3, -1.3, "gun")           # Magazin
    gun_box(m, -0.5, 0.5, 0.12, 1.02, -4.2, -2.7, "gunhi")          # Handschutz
    gun_cyl(m, (0, 0.62, -4.2), (0, 0.62, -5.7), 0.3, 8, "metal")   # Lauf
    gun_cyl(m, (0, 0.62, -5.7), (0, 0.62, -6.05), 0.38, 8, "gunhi")
    return m


GUN_FOREGRIP = np.array([0.0, -0.1, -2.05]) * GS    # linke Hand vorn am Magazinschacht (kurze Arme, breite Schultern)
GUN_MUZZLE = np.array([0.0, 0.62, -6.1]) * GS
GUN_BUTT = np.array([0.0, 0.25, 2.05]) * GS
GUN_MAGWELL = np.array([0.0, -0.9, -1.55]) * GS     # linke Hand am Magazin (Ueber-Kopf-Haltung, kuerzere Reichweite)


def make_flash(m=None, mz=None, d=(0, 0, -1.0), L=3.6, w=1.3):
    """zwei gekreuzte Feuer-Flaechen ab mz in Richtung d (beidseitig)"""
    m = Mesh() if m is None else m
    mz = GUN_MUZZLE if mz is None else np.asarray(mz, float)
    d = np.asarray(d, float); d /= np.linalg.norm(d)
    s1 = np.cross(d, [0, 1.0, 0] if abs(d[1]) < 0.9 else [1.0, 0, 0]); s1 /= np.linalg.norm(s1); s2 = np.cross(d, s1)
    x0, y0, x1, y1 = R_FLASH
    uvA = [(x0, y1), (x1, y1), (x1, y0)]; uvB = [(x0, y1), (x1, y0), (x0, y0)]
    for s in (s1, s2):
        a, b, c, e = mz - s * w, mz + s * w, mz + s * w + d * L, mz - s * w + d * L
        m.tri(a, b, c, uvA); m.tri(a, c, e, uvB)
        m.tri(c, b, a, [uvA[2], uvA[1], uvA[0]]); m.tri(e, c, a, [uvB[2], uvB[1], uvB[0]])
    return m


# ---------------------------------------------------------------- Bunker Buster (Rohr des bisherigen Scav-RPG-Modells exbloke3dyb.pie,
# Ebene 10, an das neue Modell angepasst) - Wunsch 21.11. 23:56 "es soll wie bisher der Bunker Buster sein"
RPG_TUBE_Y = 2.2                        # Rohrachse ueber der rechten Hand (Ursprung)
RPG_FRONTGRIP = np.array([0.0, 0.45, -3.3])      # linke Hand (unter dem Rohr)
RPG_SHOULDER = np.array([0.0, RPG_TUBE_Y, 1.9])  # hier liegt das Rohr auf der Schulter
RPG_MUZZLE = np.array([0.0, RPG_TUBE_Y, -9.4])
RPG_EXHAUST = np.array([0.0, RPG_TUBE_Y, 6.3])
BB_SRC = ("exbloke3dyb.pie", 9, "page-32-punk-sun-bb.png")     # Modell, Ebene (0-basiert), Textur
BB_DST = (224, 962, 1.3)                                         # Platz auf unserer Seite (x, y, Vergroesserung)
BB_SCALE = 1.08 / OUT_SCALE                                      # alte Groesse im Spiel, etwas kraeftiger (der Kerl ist breiter)


def bunker_buster(src_root):
    """Rohr aus dem alten RPG-Modell: Punkte/Dreiecke/UV; Textur-Ausschnitt fuer unsere Seite. -> (Mesh, Bild-Ausschnitt RGBA, Ziel)"""
    import animpose
    pie_f = os.path.join(src_root, "components", "bodies", BB_SRC[0])
    tex_f = os.path.join(src_root, "texpages", BB_SRC[2])
    lv = animpose.levels(open(pie_f, encoding="latin-1").read())[BB_SRC[1]]
    P = lv["points"]
    src = np.asarray(Image.open(tex_f).convert("RGBA"))
    sh, sw = src.shape[:2]
    polys = []
    for l in lv["polys"]:
        t = l.split(); c = int(t[1])
        idx = [int(x) for x in t[2:2 + c]]; uv = [float(x) for x in t[-2 * c:]]
        for k in range(1, c - 1):
            polys.append(((idx[0], idx[k], idx[k + 1]), [(uv[0], uv[1]), (uv[2 * k], uv[2 * k + 1]), (uv[2 * k + 2], uv[2 * k + 3])]))
    allu = np.array([u for _, uvs in polys for u in uvs])
    x0 = max(0, int(math.floor(allu[:, 0].min() * sw)) - 1); x1 = min(sw, int(math.ceil(allu[:, 0].max() * sw)) + 1)
    y0 = max(0, int(math.floor(allu[:, 1].min() * sh)) - 1); y1 = min(sh, int(math.ceil(allu[:, 1].max() * sh)) + 1)
    dx, dy, k = BB_DST
    crop = Image.fromarray(src[y0:y1, x0:x1]).resize((int(round((x1 - x0) * k)), int(round((y1 - y0) * k))), Image.BICUBIC)
    # Rohrachse = laengste Ausdehnung (alt: y) -> bei uns -Z, Querschnitt (x, z) -> (X, Y); Drehung um X (keine Spiegelung)
    c = (P.min(0) + P.max(0)) / 2
    Q = (P - c) * BB_SCALE
    L = (P[:, 1].max() - P[:, 1].min()) * BB_SCALE
    zc = (RPG_EXHAUST[2] + RPG_MUZZLE[2]) / 2
    V = np.stack([Q[:, 0], Q[:, 2] + RPG_TUBE_Y, -Q[:, 1] * ((RPG_EXHAUST[2] - RPG_MUZZLE[2]) / max(1e-6, L)) + zc], -1)
    m = Mesh()
    for (a, b, cc), uvs in polys:
        uvp = [(dx + (u * sw - x0) * k, dy + (v * sh - y0) * k) for u, v in uvs]
        m.tri(V[a], V[b], V[cc], uvp)
    return m, np.asarray(crop), (dx, dy)


def make_rpg():
    root = OUT if OUT and os.path.exists(os.path.join(OUT, "components", "bodies", BB_SRC[0])) else os.environ.get("RODIN_BB_ROOT", os.path.join(HERE, "out_u"))
    return bunker_buster(root)[0]


def make_rpg_flash():
    m = make_flash(None, RPG_MUZZLE, (0, 0, -1.0), L=3.0, w=1.2)
    make_flash(m, RPG_EXHAUST, (0, 0, 1.0), L=5.0, w=1.8)                            # Rueckstrahl
    return m


def paint_strip(page, alpha):
    try:
        root = OUT if OUT and os.path.exists(os.path.join(OUT, "components", "bodies", BB_SRC[0])) else os.environ.get("RODIN_BB_ROOT", os.path.join(HERE, "out_u"))
        _, crop, (dx, dy) = bunker_buster(root)
        h, w = crop.shape[:2]
        page[dy:dy + h, dx:dx + w] = crop[..., :3]
        alpha[dy:dy + h, dx:dx + w] = 255
    except Exception as e:
        print("  Bunker Buster: Textur fehlt (%s)" % e)
    for mat, (cx, cy) in GUN_UV.items():
        page[cy - 8:cy + 8, cx - 8:cx + 8] = GUN_COL[mat]
        alpha[cy - 8:cy + 8, cx - 8:cx + 8] = 255
    x0, y0, x1, y1 = R_FLASH
    Wf, Hf = x1 - x0, y1 - y0
    for yy in range(y0, y1):
        for xx in range(x0, x1):
            u = (xx - x0 + 0.5) / Wf; v = (yy - y0 + 0.5) / Hf             # v = 1 an der Muendung
            dx = (u - 0.5) * 2; along = 1.0 - v
            width = (0.85 - 0.75 * along) * (0.75 + 0.25 * math.cos(along * 18.0))
            a = max(0.0, 1.0 - abs(dx) / max(0.05, width)) * (1.0 - along ** 1.6)
            core = max(0.0, 1.0 - abs(dx) / max(0.03, width * 0.4))
            page[yy, xx] = (255, 150 + 90 * core, 40 + 180 * core)
            alpha[yy, xx] = int(255 * min(1.0, a * 1.4)) if a > 0.08 else 0


# ============================================================================ 7. Skelett, IK, Posen (Spielraum)
def rot(axis, deg):
    a = math.radians(deg); c, s = math.cos(a), math.sin(a)
    if axis == "x":
        return np.array([[1, 0, 0], [0, c, -s], [0, s, c]])
    if axis == "y":
        return np.array([[c, 0, s], [0, 1, 0], [-s, 0, c]])
    return np.array([[c, -s, 0], [s, c, 0], [0, 0, 1]])


def M4(R=None, t=None):
    M = np.eye(4)
    if R is not None:
        M[:3, :3] = R
    if t is not None:
        M[:3, 3] = t
    return M


def T(t):
    return M4(None, np.array(t, float))


def xf(M, p):
    return M[:3, :3] @ np.array(p, float) + M[:3, 3]


def ik2(root, target, l1, l2, pole):
    d = target - root
    L = np.linalg.norm(d)
    L = min(max(L, abs(l1 - l2) + 1e-3), l1 + l2 - 1e-3)
    dn = d / max(1e-6, np.linalg.norm(d))
    a = (l1 * l1 - l2 * l2 + L * L) / (2 * L)
    h = math.sqrt(max(0.0, l1 * l1 - a * a))
    pv = pole - root
    pv = pv - dn * np.dot(pv, dn)
    pv /= max(1e-6, np.linalg.norm(pv))
    return root + dn * a + pv * h, root + dn * L


def frame(d, back):
    y = -d / np.linalg.norm(d)
    z = back - y * (back @ y)
    if np.linalg.norm(z) < 1e-6:
        z = np.array([0, 0, 1.0]) - y * y[2]
    z /= np.linalg.norm(z)
    return np.column_stack([np.cross(y, z), y, z])


class Rig:
    def __init__(self, J):
        G = {k: to_game(v) for k, v in J.items()}
        self.G = G
        self.HIP_C = G["pelvis"]
        self.len = {}
        for s in "LR":
            self.len["armU" + s] = np.linalg.norm(G["elb" + s] - G["sho" + s])
            self.len["armF" + s] = np.linalg.norm(G["fst" + s] - G["elb" + s])
            self.len["thigh" + s] = np.linalg.norm(G["kne" + s] - G["hip" + s])
            self.len["shin" + s] = np.linalg.norm(G["ank" + s] - G["kne" + s])
        BACK = np.array([0, 0, 1.0])
        self.rest = {}
        for s in "LR":
            self.rest["armU" + s] = (G["sho" + s], frame(G["elb" + s] - G["sho" + s], BACK))
            self.rest["armF" + s] = (G["elb" + s], frame(G["fst" + s] - G["elb" + s], BACK))
            self.rest["thigh" + s] = (G["hip" + s], frame(G["kne" + s] - G["hip" + s], BACK))
            self.rest["shin" + s] = (G["kne" + s], frame(G["ank" + s] - G["kne" + s], BACK))
        self.ANKLE_Y = 0.5 * (G["ankL"][1] + G["ankR"][1])

    def bone(self, key, p0, p1, back):
        r0, R0 = self.rest[key]
        return T(p0) @ M4(frame(p1 - p0, back) @ R0.T) @ T(-r0)

    def solve(self, pose):
        G = self.G
        out = {}
        tr = rot("y", pose.get("yaw", 0)) @ rot("x", -pose.get("lean", 0)) @ rot("z", pose.get("roll", 0))
        hipc = self.HIP_C + np.array(pose.get("hip", (0, 0, 0)), float)
        Mt = T(hipc) @ M4(tr) @ T(-self.HIP_C)
        out["trunk"] = Mt
        gR = rot("y", pose.get("gyaw", 0)) @ rot("x", pose.get("gpitch", 0)) @ rot("z", pose.get("groll", 0))
        if "gripw" in pose:                     # Waffe in Weltlage (unabhaengig von Drehung/Neigung des Rumpfes)
            Mg = T(pose["gripw"]) @ M4(gR)
        else:
            Mg = Mt @ T(pose["grip"]) @ M4(gR)
        out["gun"] = Mg; out["flash"] = Mg
        bodyR = Mt[:3, :3]
        reach = {}
        for s, sx in (("L", -1), ("R", 1)):
            sh = xf(Mt, G["sho" + s])
            if s == "L" and "lhandw" in pose:   # linke Hand frei (Panzerfaust einhaendig auf der Schulter)
                hand = np.array(pose["lhandw"], float)
            else:
                hand = xf(Mg, (0, 0, 0)) if s == "R" else xf(Mg, pose.get("lhand", GUN_FOREGRIP))
            ed = bodyR @ np.array(pose.get("elbow" + s, (sx * 1.0, -0.9, 0.7)), float)
            e, h = ik2(sh, hand, self.len["armU" + s], self.len["armF" + s], sh + ed * 3)
            out["armU" + s] = self.bone("armU" + s, sh, e, ed)
            out["armF" + s] = self.bone("armF" + s, e, h, ed)
            reach[s] = np.linalg.norm(hand - sh) / (self.len["armU" + s] + self.len["armF" + s])
        pose["_reach"] = reach
        yawR = rot("y", pose.get("yaw", 0))
        for s, sx in (("L", -1), ("R", 1)):
            hp = xf(Mt, G["hip" + s])
            ft = pose["feet"][s]
            ank = np.array(ft[0], float)
            kd = yawR @ np.array(ft[3] if len(ft) > 3 else (sx * 0.2, 0.0, -1.0))
            k, a = ik2(hp, ank, self.len["thigh" + s], self.len["shin" + s], hp + kd * 4 + np.array([0, -2.0, 0]))
            out["thigh" + s] = self.bone("thigh" + s, hp, k, -kd)
            out["shin" + s] = self.bone("shin" + s, k, a, -kd)
            fR = rot("y", pose.get("yaw", 0) + ft[1]) @ rot("x", ft[2])
            out["foot" + s] = T(a) @ M4(fR) @ T(-G["ank" + s])
        return out


# ---------------------------------------------------------------- Posen (wie die Sprites: Stand / Laufen / Schiessen / Zielen / Knien)
def lerp(a, b, f):
    return a + (b - a) * f


def ease(f):
    return 0.5 - 0.5 * math.cos(math.pi * f)


# (Wunsch 22.11. 17:03 "Saemtliche neue Infanterie hat die falschen Laufanimationen. Die alten waren sehr gut. Nicht die neuen von den
# Rodin-Einheiten verwenden. Nur die Bewegungsanimationen."): Das Laufen kommt jetzt aus der alten Laufanimation (cache_prebody/
# runanim3d.pie, 40 Bilder) - Fussbahnen (Schrittlaenge, Anheben, laengere Standphase), Hueftwippen und Takt werden auf das Rodin-Skelett
# uebertragen (Massstab = Beinlaenge). Die Schuss-/Zielposen bleiben die neuen.
OLDWALK_PIE = "/home/claude/w/cache_prebody/runanim3d.pie"


def _oldwalk():
    if not os.path.exists(OLDWALK_PIE):
        return None
    L = open(OLDWALK_PIE, encoding="latin-1").read().replace("\r", "").split("\n")
    levels, i = [], 0
    while i < len(L):
        t = L[i].split()
        if t and t[0] == "LEVEL":
            levels.append({"pts": None, "frames": []})
        elif t and t[0] == "POINTS":
            n = int(t[1]); levels[-1]["pts"] = np.array([[float(x) for x in L[i + 1 + k].split()[:3]] for k in range(n)]); i += n
        elif t and t[0] == "ANIMOBJECT":
            nf = int(t[3])
            levels[-1]["frames"] = [[float(x) for x in L[i + 1 + k].split()] for k in range(nf)]; i += nf
        i += 1
    if len(levels) < 9 or not levels[4]["frames"]:
        return None

    def xform(fr, pts):
        x, y, z, rx, ry, rz = fr[1:7]
        pos = np.array([x, z, y]) / 1000.0
        a, b, c = math.radians(-rx / 1000.0), math.radians(-rz / 1000.0), math.radians(-ry / 1000.0)
        Rx_ = np.array([[1, 0, 0], [0, math.cos(a), -math.sin(a)], [0, math.sin(a), math.cos(a)]])
        Ry_ = np.array([[math.cos(b), 0, math.sin(b)], [0, 1, 0], [-math.sin(b), 0, math.cos(b)]])
        Rz_ = np.array([[math.cos(c), -math.sin(c), 0], [math.sin(c), math.cos(c), 0], [0, 0, 1]])
        return pts @ (Rx_ @ Ry_ @ Rz_).T + pos

    def group(li, low):
        P = levels[li]["pts"]; y = P[:, 1]
        return P[y <= y.min() + (y.max() - y.min()) * 0.3] if low else P[y >= y.max() - (y.max() - y.min()) * 0.3]
    nf = len(levels[4]["frames"])
    # Ebenen der alten Figur: 5/9 = Schienbein rechts/links (Fuss unten), 4/8 = Oberschenkel rechts/links
    fR = np.array([xform(levels[4]["frames"][f], group(4, True)).mean(0) for f in range(nf)])
    fL = np.array([xform(levels[8]["frames"][f], group(8, True)).mean(0) for f in range(nf)])
    hp = np.array([0.5 * (xform(levels[3]["frames"][f], group(3, False)).mean(0) + xform(levels[7]["frames"][f], group(7, False)).mean(0)) for f in range(nf)])
    ground = min(fR[:, 1].min(), fL[:, 1].min())
    leg = hp[:, 1].mean() - ground
    # (Wunsch 23.11. 18:38, 2. Fassung) Gelenkwinkel der alten Figur je Bild: Oberschenkel (Huefte -> Knie) und Schienbein
    # (Knie -> Knoechel) als Winkel zur Senkrechten (+ = nach hinten, +z), dazu der seitliche Fussabstand je Beinlaenge
    ang = lambda v: math.degrees(math.atan2(v[2], -v[1]))
    aT, aS, side = {}, {}, {}
    for s, (lt, ls) in (("R", (3, 4)), ("L", (7, 8))):
        th, sh, sx = [], [], []
        for f in range(nf):
            h0 = xform(levels[lt]["frames"][f], group(lt, False)).mean(0)
            k0 = xform(levels[lt]["frames"][f], group(lt, True)).mean(0)
            k1 = xform(levels[ls]["frames"][f], group(ls, False)).mean(0)
            a0 = xform(levels[ls]["frames"][f], group(ls, True)).mean(0)
            th.append(ang(k0 - h0)); sh.append(ang(a0 - k1))
            sx.append((a0[0] - h0[0]) / (np.linalg.norm(k0 - h0) + np.linalg.norm(a0 - k1)))
        aT[s], aS[s], side[s] = np.array(th), np.array(sh), float(np.mean(sx))
    return {"R": fR, "L": fL, "hip": hp, "ground": ground, "leg": leg, "n": nf, "aT": aT, "aS": aS, "side": side}


OLDWALK = _oldwalk()


class Poses:
    def __init__(self, rig):
        self.AY = rig.ANKLE_Y
        AY = self.AY
        self.GRIP_PORT = (1.6, 13.2, -2.9)
        self.FEET_STAND = {"L": [(-3.7, AY, -1.4), -14, 0], "R": [(3.6, AY, 2.0), 16, 0]}
        self.FEET_COVER = {"L": [(-3.2, AY, -2.4), 14, 0, (-0.2, 0.0, -1.0)], "R": [(3.4, AY, 2.2), 30, 0, (0.4, 0.0, -1.0)]}
        self.rig = rig
        # (23.11. 18:38) Fussabstand beim Laufen: wie die alte Figur knapp ausserhalb der Hueftgelenke
        self.FOOT_X = max(1.0, 1.1 * 0.5 * abs(float(rig.G["hipL"][0]) - float(rig.G["hipR"][0])))

    def idle(self, f, n):
        ph = 2 * math.pi * f / n
        g = self.GRIP_PORT
        return {"hip": (0, -0.6 + 0.06 * math.sin(ph), 0), "lean": 4 + 0.6 * math.sin(ph), "yaw": 6, "roll": 0,
                "grip": (g[0], g[1] + 0.07 * math.sin(ph + 0.6), g[2]),
                "gpitch": 40 + 1.0 * math.sin(ph), "gyaw": 48, "groll": -20, "feet": self.FEET_STAND}

    def run(self, f, n):
        if OLDWALK is not None:
            return self.run_angles(f, n)
        return self.run_ik(f, n)

    def run_angles(self, f, n):
        """(Wunsch 23.11. 18:38 "die Laufanimation von unseren ersten Scavs ... NUR die Laufanimation") - die alte Laufanimation
        Bild fuer Bild: dieselben Oberschenkel- und Schienbeinwinkel wie die alte Figur (hohes Knie, Fersenschwung), der Oberkoerper
        steht wie dort fest (8 Grad vorgeneigt, kein Drehen/Kippen), die Huefte wippt so, dass der tiefere Fuss den Boden beruehrt.
        Nur die Segmentlaengen sind die der Rodin-Figur."""
        W = OLDWALK
        rig = self.rig
        t = (f / n) * W["n"]
        i0 = int(math.floor(t)) % W["n"]; i1 = (i0 + 1) % W["n"]; a = t - math.floor(t)
        li = lambda A: A[i0] * (1 - a) + A[i1] * a
        lean = 8.0
        tr = rot("y", 0) @ rot("x", -lean) @ rot("z", 0)
        hipz = -0.2
        geo = {}
        for s in "LR":
            at, as_ = math.radians(li(W["aT"][s])), math.radians(li(W["aS"][s]))
            lt, ls = rig.len["thigh" + s], rig.len["shin" + s]
            drop = lt * math.cos(at) + ls * math.cos(as_)
            fwd = lt * math.sin(at) + ls * math.sin(as_)
            r = tr @ (rig.G["hip" + s] - rig.HIP_C)
            geo[s] = (drop, fwd, r, lt + ls, as_)
        # Huefte so hoch, dass der tiefere Fuss (Knoechel) genau auf Knoechelhoehe AY steht
        hy = self.AY + max(geo[s][0] - geo[s][2][1] for s in "LR") - rig.HIP_C[1]
        hipc = rig.HIP_C + np.array([0.0, hy, hipz])
        feet = {}
        for s in "LR":
            drop, fwd, r, L, as_ = geo[s]
            hp = hipc + r
            ank = (hp[0] + W["side"][s] * L, hp[1] - drop, hp[2] + fwd)
            lift = ank[1] - self.AY
            # Fuss fest am Schienbein wie bei der alten Figur (Spitze folgt dem Unterschenkel), am Boden flach gehalten
            pitch = -math.degrees(as_)
            pitch = max(-18.0, min(6.0, pitch)) if lift < 0.35 else max(-40.0, min(14.0, pitch))
            feet[s] = [ank, 0, pitch]
        g = self.GRIP_PORT
        return {"hip": (0, hy, hipz), "lean": lean, "yaw": 0.0, "roll": 0.0,
                "grip": (g[0] - 0.05, g[1], g[2] - 0.1),
                "gpitch": 37, "gyaw": 46, "groll": -20, "feet": feet}

    def run_old(self, f, n):
        """alte Laufanimation auf das Rodin-Skelett: Fussbahnen relativ zur Huefte, im Verhaeltnis der Beinlaengen"""
        W = OLDWALK
        AY = self.AY
        rig = self.rig
        legR = rig.HIP_C[1] - AY                      # Rodin: Huefte ueber dem Knoechel
        k = legR / W["leg"]
        t = (f / n) * W["n"]
        i0 = int(math.floor(t)) % W["n"]; i1 = (i0 + 1) % W["n"]; a = t - math.floor(t)
        lerp3 = lambda A: A[i0] * (1 - a) + A[i1] * a
        hip = lerp3(W["hip"])
        hip_mean = W["hip"][:, 1].mean()
        feet = {}
        for s, sx in (("L", -1), ("R", 1)):
            p = lerp3(W[s])
            p_next = W[s][(i0 + 2) % W["n"]]
            lift = max(0.0, p[1] - W["ground"])
            z = (p[2] - hip[2]) * k
            y = AY + lift * k
            # Fussneigung: am Boden flach bis Abdruck (Ferse hoch), in der Luft Spitze erst unten, vor dem Aufsetzen hoch
            vz = p_next[2] - p[2]                     # < 0: Fuss schwingt nach vorn (-z)
            grounded = lift < 0.55
            if grounded:
                pitch = max(-18.0, min(6.0, -(p[2] - hip[2]) * 2.2))
            else:
                pitch = -26.0 if vz > -0.4 else lerp(-26.0, 10.0, min(1.0, max(0.0, (hip[2] - p[2]) / 5.0)))
            feet[s] = [(sx * self.FOOT_X, y, z), sx * -4, pitch]
        bob = (hip[1] - hip_mean) * k
        g = self.GRIP_PORT
        ph = f / n
        # (Wunsch 23.11. 18:38 "die Laufanimation ist immer noch die falsche haessliche ... ich wollte die Animation unserer ersten Scavs"):
        # wie die alte Figur - Fuesse fast unter den Hueftgelenken (vorher 2,7 seitlich: breitbeinig, O-Beine), Huefte fast in voller
        # Beinhoehe (vorher 0,55 tiefer: geduckter Ausfallschritt), Oberkoerper aufrechter
        return {"hip": (0, -0.15 + bob, -0.2), "lean": 6, "yaw": 5 * math.sin(2 * math.pi * ph),
                "roll": 2.5 * math.sin(2 * math.pi * ph + 0.3),
                "grip": (g[0] - 0.05, g[1] + 0.6 * bob, g[2] - 0.1),
                "gpitch": 37 + 6.0 * bob, "gyaw": 46, "groll": -20, "feet": feet}

    def run_ik(self, f, n):
        AY = self.AY
        ph = f / n
        feet = {}
        for s, sx, off in (("L", -1, 0.0), ("R", 1, 0.5)):
            q = (ph + off) % 1.0
            if q < 0.5:
                g = q / 0.5
                z = lerp(-3.4, 3.0, g); y = AY; pitch = lerp(6, -14, g)
            else:
                g = (q - 0.5) / 0.5
                z = lerp(3.0, -3.4, ease(g)); y = AY + 2.6 * math.sin(math.pi * g) ** 1.2; pitch = lerp(-30, 12, g)
            feet[s] = [(sx * 2.7, y, z), sx * -4, pitch]
        step = 2 * math.pi * ph * 2
        g = self.GRIP_PORT
        return {"hip": (0, -0.9 + 0.6 * math.cos(step - 0.6), -0.2), "lean": 10, "yaw": 7 * math.sin(2 * math.pi * ph),
                "roll": 3.0 * math.sin(2 * math.pi * ph + 0.3),
                "grip": (g[0] - 0.05, g[1] + 0.14 * math.cos(step), g[2] - 0.1),
                "gpitch": 37 + 2.5 * math.cos(step), "gyaw": 46, "groll": -20, "feet": feet}

    SHOTS = (0, 8)

    def recoil(self, f):
        k = min((f - s) % 16 for s in self.SHOTS)
        return math.exp(-k / 1.6)

    def fire(self, f, n):
        AY = self.AY
        r = self.recoil(f)
        lean = 20 - 2.0 * r
        return {"hip": (0, -2.7 - 0.05 * r, 0.4), "lean": lean, "yaw": -18, "roll": 0,
                "grip": (1.3, 15.0, -2.9 + 0.5 * r), "gpitch": lean + 3.5 * r, "gyaw": 18, "groll": 0,
                "feet": {"L": [(-2.7, AY, -3.0), -10, 0, (-0.35, 0.0, -1.0)],
                         "R": [(2.9, AY + 0.15, 2.6), 18, -8, (0.45, 0.0, -1.0)]},
                "flash": (f % 8) in (0, 1)}

    def shoulder(self, f, n):
        """Gewehr in Kopfhoehe an der Schulter (im Freien im Wechsel mit Huefte und kniend; Datei -shoulder)"""
        r = self.recoil(f)
        lean = 5 - 1.5 * r
        return {"hip": (0, -0.6, 0.1), "lean": lean, "yaw": -22, "roll": 0,
                "grip": (1.2, 18.8, -3.0 + 0.5 * r), "gpitch": lean + 3.0 * r, "gyaw": 22, "groll": 0,
                "elbowR": (1.0, -0.2, 0.5), "elbowL": (-1.0, -0.9, 0.2),
                "feet": self.FEET_STAND, "flash": (f % 8) in (0, 1)}

    def aim(self, f, n):
        """'Ueber Kopf' (Engine: in Graeben/Stellungen immer diese Animation, wie das alte Modell): Arme hoch, Gewehr ueber Augenhoehe
        vor der Stirn ueber die Deckung, Oberkoerper stark rechts gedreht (linke Schulter vor), linke Hand am Magazin"""
        r = self.recoil(f)
        return {"hip": (0, -0.4, 0.0), "lean": 2, "yaw": -36, "roll": -4, "feet": self.FEET_COVER,
                "gripw": (1.3, 21.9 + 0.15 * r, -2.5 + 0.45 * r), "gpitch": 2 + 4.0 * r, "gyaw": 0, "groll": 0,
                "lhand": GUN_MAGWELL, "elbowR": (1.0, -0.5, 0.4), "elbowL": (-1.0, -0.7, -0.1),
                "flash": (f % 8) in (0, 1)}

    # ------------------------------------------------------------ Panzerfaust (RPG-Fassung, Rohr auf der rechten Schulter)
    def trunk(self, pose):
        tr = rot("y", pose.get("yaw", 0)) @ rot("x", -pose.get("lean", 0)) @ rot("z", pose.get("roll", 0))
        hipc = self.rig.HIP_C + np.array(pose.get("hip", (0, 0, 0)), float)
        return T(hipc) @ M4(tr) @ T(-self.rig.HIP_C)

    def mount(self, pose, gpitch=0.0, gyaw=0.0, back=0.0, lift=0.0):
        """Rohr liegt auf der rechten Schulter (Trapez, etwas innen), Waffe in Weltlage"""
        Mt = self.trunk(pose)
        contact = xf(Mt, self.rig.G["shoR"]) + Mt[:3, :3] @ np.array([0.15, 2.95 + lift, 0.1 + back])
        gR = rot("y", gyaw) @ rot("x", gpitch)
        pose.update({"gripw": tuple(contact - gR @ RPG_SHOULDER), "gpitch": gpitch, "gyaw": gyaw, "groll": 0,
                     "lhand": RPG_FRONTGRIP})
        pose.setdefault("elbowR", (0.6, -1.0, 0.2))
        pose.setdefault("elbowL", (-1.0, -0.9, 0.3))
        return pose

    def rpg_idle(self, f, n):
        ph = 2 * math.pi * f / n
        p = {"hip": (0, -0.6 + 0.06 * math.sin(ph), 0), "lean": 3 + 0.5 * math.sin(ph), "yaw": -10, "roll": 0,
             "feet": self.FEET_STAND, "elbowL": (-1.0, -0.2, 0.6)}
        p = self.mount(p, gpitch=30 + 1.0 * math.sin(ph + 0.5))
        Mt = self.trunk(p)
        p["lhandw"] = tuple(xf(Mt, self.rig.G["fstL"] + np.array([-0.5, 0.4 + 0.1 * math.sin(ph), -0.3])))   # locker an der Seite
        return p

    def rpg_run(self, f, n):
        b = self.run(f, n)
        p = {"hip": b["hip"], "lean": 8, "yaw": -10 + 0.6 * b["yaw"], "roll": b["roll"] * 0.6, "feet": b["feet"],
             "elbowL": (-0.8, -0.3, 0.9)}
        step = 2 * math.pi * (f / n) * 2
        p = self.mount(p, gpitch=26 + 2.0 * math.cos(step))
        # linker Arm pendelt gegen das linke Bein (Fuss L vorn -> Arm hinten)
        sw = -b["feet"]["L"][0][2] / 3.4
        Mt = self.trunk(p)
        p["lhandw"] = tuple(xf(Mt, self.rig.G["fstL"] + np.array([-0.4, 1.6, -1.2 - 2.2 * sw])))
        return p

    def rpg_recoil(self, f):
        return math.exp(-f / 1.4)              # ein Schuss je Durchlauf (Bild 0)

    def rpg_fire(self, f, n):
        AY = self.AY
        r = self.rpg_recoil(f)
        p = {"hip": (0, -0.8, 0.2), "lean": 6 - 2.0 * r, "yaw": -32, "roll": 0,
             "feet": {"L": [(-3.0, AY, -2.8), 10, 0, (-0.3, 0.0, -1.0)], "R": [(3.4, AY, 2.4), 28, 0, (0.4, 0.0, -1.0)]},
             "flash": f == 0}
        return self.mount(p, gpitch=1 + 6.0 * r, back=0.6 * r)

    def rpg_crouch(self, f, n):
        """halb geduckt, breit, weit vorgebeugt (zweite Steh-Animation fuer den Wechsel im Freien)"""
        AY = self.AY
        r = self.rpg_recoil(f)
        p = {"hip": (0, -2.0, 0.5), "lean": 15 - 2.0 * r, "yaw": -34, "roll": 0,
             "feet": {"L": [(-3.4, AY, -3.4), 8, 0, (-0.35, 0.0, -1.0)], "R": [(3.6, AY + 0.1, 2.8), 30, -6, (0.45, 0.0, -1.0)]},
             "flash": f == 0}
        return self.mount(p, gpitch=1 + 6.0 * r, back=0.6 * r)

    def rpg_kneel(self, f, n):
        AY = self.AY
        r = self.rpg_recoil(f)
        p = {"hip": (0, -4.2, 0.8), "lean": 7 - 2.0 * r, "yaw": -28, "roll": 0,
             "feet": {"L": [(-2.6, AY, -3.4), -2, 0, (-0.3, 0.6, -1.0)], "R": [(2.8, 3.0, 5.4), 14, -52, (0.2, -1.0, -0.35)]},
             "flash": f == 0}
        return self.mount(p, gpitch=1 + 6.0 * r, back=0.6 * r)

    def rpg_over(self, f, n):
        """'Ueber Kopf' mit der Panzerfaust: Rohr hoch ueber die Deckung, beide Arme oben"""
        r = self.rpg_recoil(f)
        p = {"hip": (0, -0.4, 0.0), "lean": 2, "yaw": -38, "roll": -5, "feet": self.FEET_COVER, "flash": f == 0}
        p = self.mount(p, gpitch=3 + 6.0 * r, back=0.5 * r, lift=2.6)
        p["elbowR"] = (1.0, -0.4, 0.3); p["elbowL"] = (-1.0, -0.6, 0.0)
        return p

    def kneel(self, f, n):
        AY = self.AY
        r = self.recoil(f)
        lean = 8 - 1.5 * r
        return {"hip": (0, -4.2, 0.8), "lean": lean, "yaw": -16, "roll": 0,
                "grip": (1.3, 15.4, -2.9 + 0.5 * r), "gpitch": lean + 3.0 * r, "gyaw": 16, "groll": 0,
                "feet": {"L": [(-2.6, AY, -3.4), -8, 0, (-0.3, 0.6, -1.0)],
                         "R": [(2.6, 3.0, 5.6), 8, -52, (0.2, -1.0, -0.35)]},
                "flash": (f % 8) in (0, 1)}


# ============================================================================ 8. PIE schreiben
LEVEL_ORDER = ["trunk", "armUL", "armFL", "thighL", "shinL", "armUR", "armFR", "thighR", "shinR", "gun", "footL", "footR"]


def level_data(geo, key):
    """-> V (Spielraum), Dreiecke, UV je Ecke (0..1), Normalen je Ecke"""
    g = geo[key]
    return g["V"], g["F"], g["UV"], g["N"]


def write_pie(path, geo, rig, keys, poses, ftime, events=None, cycles=0, alias=None):
    if LP:   # Low-Poly: <name>_lp.pie (die Engine findet sie ueber den Modellnamen), Ereignisse zeigen auf die _lp-Fassungen
        path = path[:-4] + "_lp.pie"
        events = [(k, v if v == "bloodfall.pie" else v[:-4] + "_lp.pie") for k, v in (events or [])]
    lines = ["PIE 3", "TYPE 200", "INTERPOLATE 0", "TEXTURE 0 %s 0 0" % PAGE]
    if events:
        lines += ["EVENT %d %s" % (k, v) for k, v in events]
    lines.append("LEVELS %d" % len(keys))
    sols = [rig.solve(dict(p)) for p in poses]
    for li, key in enumerate(keys):
        V, F, UV, N = level_data(geo, (alias or {}).get(key, key))
        V = V * OUT_SCALE
        lines += ["LEVEL %d" % (li + 1), "POINTS %d" % len(V)]
        lines += ["\t%.4f %.4f %.4f" % tuple(v) for v in V]
        lines.append("NORMALS %d" % len(F))
        lines += ["\t" + " ".join("%.4f %.4f %.4f" % tuple(n) for n in nn) for nn in N]
        lines.append("POLYGONS %d" % len(F))
        for (a, b, c), uv in zip(F, UV):
            lines.append("\t200 3 %d %d %d %.5f %.5f %.5f %.5f %.5f %.5f" % (a, b, c, uv[0][0], uv[0][1], uv[1][0], uv[1][1],
                                                                             uv[2][0], uv[2][1]))
        if li == 0:
            lines += ["CONNECTORS 1", "\t0 0 21"]
        lines.append("ANIMOBJECT %d %d %d" % (ftime, cycles, len(poses)))
        for fi, (p, sol) in enumerate(zip(poses, sols)):
            M = sol[key].copy(); M[:3, 3] *= OUT_SCALE
            hide = key == "flash" and not p.get("flash")
            fr = matrix_to_frame(M, fi, (-1, -1, -1) if hide else (1, 1, 1))
            lines.append("\t%d %d %d %d %d %d %d %s %s %s" % (fr[0], fr[1], fr[2], fr[3], fr[4], fr[5], fr[6],
                                                              *[("%g" % v) for v in fr[7:10]]))
    open(path, "w", encoding="latin-1", newline="\n").write("\n".join(lines) + "\n")


def build_geo(parts, uvpx):
    geo = {}
    for name, p in parts.items():
        V = to_game(p["V"])
        N = to_game(p["VN"]) / S
        Fc = p["F"]
        Nf, _ = face_normals(V, Fc)
        Nc = np.array([[Nf[f]] * 3 if f in p["cap"] else [N[i] for i in Fc[f]] for f in range(len(Fc))])
        UV = uvpx[name] / np.array([TW, TH])
        geo[name] = {"V": V, "F": Fc, "UV": UV, "N": Nc}
    if CFG.get("punk"):   # Irokesen-Kamm gehoert zur Rumpf-Ebene (bewegt sich mit Kopf und Rumpf)
        cm = crest_mesh()
        Vc = np.array(cm.V); Fc_ = np.array(cm.F)
        Nfc, _ = face_normals(Vc, Fc_)
        t = geo["trunk"]; off = len(t["V"])
        t["V"] = np.vstack([t["V"], Vc]); t["F"] = np.vstack([t["F"], Fc_ + off])
        t["UV"] = np.concatenate([t["UV"], np.array(cm.UV, float) / np.array([TW, TH])], 0)
        t["N"] = np.concatenate([t["N"], np.repeat(Nfc[:, None], 3, 1)], 0)
    for name, m in (("gun", make_gun()), ("flash", make_flash()), ("rpg", make_rpg()), ("rpgflash", make_rpg_flash())):
        V = np.array(m.V); F = np.array(m.F)
        Nf, _ = face_normals(V, F)
        geo[name] = {"V": V, "F": F, "UV": np.array(m.UV, float) / np.array([TW, TH]), "N": np.repeat(Nf[:, None], 3, 1)}
    return geo


# ============================================================================ 9. Vorschau
def preview(geo, rig, keys, pose, tex, yaw=-35, pitch=10, size=(300, 440), scale=14.0, cy=12.8, alias=None):
    sol = rig.solve(dict(pose))
    img = np.zeros((size[1], size[0], 3), np.uint8); img[:] = (64, 72, 92)
    zb = np.full(img.shape[:2], 1e9)
    for key in keys:
        if key == "flash" and not pose.get("flash"):
            continue
        V, F, UV, N = level_data(geo, (alias or {}).get(key, key))
        M = sol[key]
        P = (M[:3, :3] @ V.T).T + M[:3, 3]

        def shade(ti, a, b, c, UV=UV):
            u = a * UV[ti, 0, 0] + b * UV[ti, 1, 0] + c * UV[ti, 2, 0]
            v = a * UV[ti, 0, 1] + b * UV[ti, 1, 1] + c * UV[ti, 2, 1]
            col = tex[np.clip((v * TH).astype(int), 0, TH - 1), np.clip((u * TW).astype(int), 0, TW - 1)].astype(float)
            col[col[:, 3] < 60, :3] = np.nan                     # Alphatest (Muendungsfeuer)
            return col[:, :3]
        raster(img, zb, P, F, shade, yaw, pitch, scale, cy)
    return img


def sprite_tile(x0, y0, w=12, h=16, scale=14.0):
    src = Image.open(os.path.join(HERE, "tex", "page-7-scavspr.png")).convert("RGBA")
    c = src.crop((x0 * 4, y0 * 4, (x0 + w) * 4, (y0 + h) * 4))
    return c.resize((int(w * 1.1 * scale), int(h * 1.6 * scale)), Image.NEAREST)


# ============================================================================ Koerper-Eintraege
def set_body_model(out, ids, model):
    """Koerper auf das neue Modell; Zufalls-Varianten (alternativeModels) der alten Modelle weg, sonst tauchen sie weiter auf"""
    import json
    f = os.path.join(out, "stats", "body.json")
    if not os.path.exists(f):
        return
    d = json.load(open(f, encoding="utf-8"))
    ch = False
    for i in ids:
        if i in d and (d[i].get("model") != model or d[i].get("alternativeModels")):
            d[i]["model"] = model; d[i].pop("alternativeModels", None); ch = True
    if ch:
        json.dump(d, open(f, "w", encoding="utf-8"), indent="\t", sort_keys=True, ensure_ascii=False)


def add_faction_units(out, new):
    """neue Fraktions-Infanterie wie npsoldier.py: Koerper (Gewehr/RPG) + Vorlagen (MG, RPG = Bunker Buster, schweres MG),
    fuer den Spieler freigeschaltet wie die NP-Soldaten (script/modsetup.js)"""
    import json, copy
    bp = os.path.join(out, "stats", "body.json"); tp_ = os.path.join(out, "stats", "templates.json")
    if not (os.path.exists(bp) and os.path.exists(tp_)):
        return
    bs = json.load(open(bp, encoding="utf-8")); tp = json.load(open(tp_, encoding="utf-8"))
    if "B1NPSoldier01" not in bs or "NPSoldier" not in tp:
        print("  (keine NP-Vorlage - Fraktions-Einheiten nicht angelegt)"); return
    rb, pb = new["bodies"]
    for bid, mdl, nm in ((rb, CFG["rifle"][0] + ".pie", new["name"]), (pb, CFG["rpg"][0] + ".pie", new["name"] + " RPG")):
        v = copy.deepcopy(bs["B1NPSoldier01"]); v.pop("alternativeModels", None)
        v.update({"id": bid, "model": mdl, "name": nm}); v.update(new.get("stats", {}))
        bs[bid] = v
    for tid, nm, body, wep in ((new["tpl"], new["name"], rb, "BabaMG"), (new["tpl"] + "RPG", new["name"] + " RPG", pb, "BabaBB"),
                               (new["tpl"] + "HMG", new["name"] + " HMG", rb, "BabaHeavyMG")):
        t = copy.deepcopy(tp["NPSoldier"]); t.update({"id": tid, "name": nm, "body": body, "weapons": [wep], "available": True}); tp[tid] = t
    json.dump(bs, open(bp, "w", encoding="utf-8"), indent="\t", sort_keys=True)
    json.dump(tp, open(tp_, "w", encoding="utf-8"), indent="\t", sort_keys=True)
    ms = os.path.join(out, "script", "modsetup.js")
    if os.path.exists(ms):
        s = open(ms, encoding="utf-8").read()
        anchor = '\ttry { makeComponentAvailable("B1NPSoldierB01", P); } catch (e) {}'
        add = "".join('\n\ttry { makeComponentAvailable("%s", P); } catch (e) {}   // %s (rodinscav.py)' % (b, new["name"]) for b in new["bodies"])
        if anchor in s and new["bodies"][0] not in s:
            i = s.index(anchor); j = s.index("\n", i)
            s = s[:j] + add + s[j:]
            open(ms, "w", encoding="utf-8").write(s)


# ============================================================================ Hauptteil
TARGET = ({"coll": 1000}.get(CHAR, 650) if LP else 3000)   # Kollektiv: kleine Fuesse verschwinden unter 1000 Dreiecken
GEO_VER = "g4"
BAKE_VER = "b4"


def sig(*parts):
    h = hashlib.sha1()
    for p in parts:
        h.update(str(p).encode())
    for f in ("lod.fbx", "shaded.png", "texture_diffuse.png"):
        if os.path.exists(os.path.join(SRC, f)):
            h.update(str(os.path.getsize(os.path.join(SRC, f))).encode())
    return h.hexdigest()[:16]


# ============================================================================ Punk-Frisur (nur Scavenger)
# (Wunsch 24.11. 17:01/17:46, 26.11. 19:32 "Die Super-Saiyajin-Frisur muss weg ... eine postapokalyptische Punkfrisur ... Sprites als
# Vorlage"): Vorlage sind AUSSCHLIESSLICH die 2D-Scav-Sprites (tex/page-7-scavspr.png): schmaler Irokese oben auf dem Kopf, leicht nach
# hinten gestrichen, magenta-rot mit orangen Straehnen und hellrosa Spitzen, die Seiten kahl. Die Rodin-Flammenhaare werden auf eine
# glatte Schaedelkappe gezogen (rasierte Kopfhaut mit Stoppeln), darauf sitzt ein neuer Kamm aus sieben spitzen Keilen.
# Die Augen leuchteten (Rodin-Glanz) - sie werden dunkel gemalt.
SKULL_C = np.array([0.0, 0.005, 1.600])       # Schaedel-Ellipsoid im Rodin-Raum (x links, y hinten, z oben, Meter)
SKULL_R = np.array([0.088, 0.116, 0.132])
CREST_UV = (300, 962, 364, 1022)              # Farbverlauf des Kamms auf der Seite (unten im Streifen, frei)


def hair_mask(V, VN):
    """Haar-Ecken des Rumpfes (gesaettigtes Rot/Orange/Gelb ueber dem Kinn) - einmal je Netz zwischengespeichert"""
    hfile = os.path.join(CACHE, "hair_%s_%d.npz" % (sig(*[float(x) for x in V[:, 2][:50]]), len(V)))
    if os.path.exists(hfile):
        return np.load(hfile)["m"]
    C = Source().sample(V, VN)
    sat = (C.max(1) - C.min(1)) / np.maximum(C.max(1), 1.0)
    m = (V[:, 2] > 1.50) & (sat > 0.50) & (C[:, 0] > 140) & (C[:, 0] > 1.5 * C[:, 2])
    np.savez(hfile, m=m)
    return m


def punk_head(parts):
    """Flammenhaar -> glatte Schaedelkappe (Haar-Ecken radial auf das Ellipsoid, Normalen = Ellipsoid-Normalen)"""
    t = parts["trunk"]
    V, VN = t["V"].copy(), t["VN"].copy()
    m = hair_mask(t["V"], t["VN"])
    # dazu alles, was oberhalb von Ohren/Brauen aus dem Schaedel ragt (dunkle Spitzen, die die Farberkennung verfehlt)
    rel = (V - SKULL_C) / SKULL_R
    m = m | ((V[:, 2] > 1.585) & (np.linalg.norm(rel, axis=1) > 1.04))
    d = (V[m] - SKULL_C) / SKULL_R
    r = np.linalg.norm(d, axis=1)
    V[m] = SKULL_C + d / np.maximum(r, 1e-6)[:, None] * SKULL_R
    n = (V[m] - SKULL_C) / SKULL_R ** 2
    VN[m] = n / np.maximum(np.linalg.norm(n, axis=1), 1e-9)[:, None]
    t["V"], t["VN"] = V, VN
    print("  Punk: %d Haar-Ecken auf die Schaedelkappe gezogen" % m.sum())


class PunkSource:
    """Farben fuer das Backen: Haar auf dem Kopf -> rasierte Kopfhaut (Stoppeln), schmaler Streifen in der Mitte -> Irokesen-Ansatz,
    Augen dunkel"""
    def __init__(self, src):
        self.src = src
        q = np.array([[0.0, -0.14, 1.25], [0.06, -0.13, 1.20], [-0.06, -0.13, 1.20]])   # Brust fuer den Hautton
        self.skin = src.sample(q, np.tile([[0.0, -1.0, 0.0]], (3, 1))).mean(0)

    def sample(self, Q, Nq, k=12):
        c = self.src.sample(Q, Nq, k)
        sat = (c.max(1) - c.min(1)) / np.maximum(c.max(1), 1.0)
        rel = (Q - SKULL_C) / SKULL_R
        near = (np.linalg.norm(rel, axis=1) < 1.35) & ((Q[:, 2] > 1.47) | ((Q[:, 1] > 0.0) & (Q[:, 2] > 1.40)))
        lum0 = c @ np.array([0.299, 0.587, 0.114])
        hair = near & (((lum0 > 200) & (Q[:, 2] > 1.58) & (Q[:, 1] > -0.06)) | ((lum0 < 70) & (Q[:, 1] > -0.05) & (Q[:, 2] > 1.50)) | ((sat > 0.45) & (c[:, 0] > 120) & (c[:, 0] > 1.4 * c[:, 2])) |
                       ((c[:, 0] > 70) & (c[:, 1] < 0.62 * c[:, 0]) & (c[:, 2] < 0.55 * c[:, 0]) & ((Q[:, 2] > 1.56) | (Q[:, 1] > 0.0))))
        # rasierte Kopfhaut: Hautton etwas dunkler, blaeulich-graue Stoppeln (fein gesprenkelt)
        rng = np.random.RandomState(5)
        h = (np.floor(Q[:, 0] * 900) * 73856093 + np.floor(Q[:, 1] * 900) * 19349663 + np.floor(Q[:, 2] * 900) * 83492791) % 1000
        speck = (h / 1000.0)[:, None]
        scalp = self.skin * (0.93 - 0.12 * speck) + np.array([40, 34, 40]) * 0.06 * speck   # rasiert: Hautton, feine dunkle Stoppeln
        top = Q[:, 2] > SKULL_C[2] + 0.02
        strip = hair & (Q[:, 2] > SKULL_C[2] + 0.075) & (Q[:, 1] > -0.07) & (np.abs(Q[:, 0]) < 0.014)
        crest = np.array([214, 24, 84]) * (0.85 + 0.3 * speck)            # Irokesen-Ansatz magenta-rot
        c = np.where(hair[:, None], scalp, c)
        c = np.where(strip[:, None], crest, c)
        # Augen: vorn, Augenhoehe, seitlich der Nasenwurzel - helles/leuchtendes wird dunkelbraun
        eye = (Q[:, 1] < -0.05) & (Q[:, 2] > 1.50) & (Q[:, 2] < 1.62) & (np.abs(Q[:, 0]) < 0.075)
        lum = c @ np.array([0.299, 0.587, 0.114])
        sat2 = (c.max(1) - c.min(1)) / np.maximum(c.max(1), 1.0)
        glow = eye & (lum > 150) & (sat2 < 0.16)          # weiss leuchtende Augen (Haut ist deutlich gesaettigter)
        c = np.where(glow[:, None], np.array([58, 40, 32]), c)
        return c


def paint_crest(page, alpha):
    """Farbverlauf des Kamms: unten (Wurzel) magenta-rot, Mitte rot mit orangen Straehnen, Spitzen hellrosa"""
    x0, y0, x1, y1 = CREST_UV
    for yy in range(y0, y1):
        v = (yy - y0 + 0.5) / (y1 - y0)            # 0 = Spitze (oben), 1 = Wurzel
        for xx in range(x0, x1):
            u = (xx - x0 + 0.5) / (x1 - x0)
            streak = 0.5 + 0.5 * math.sin(u * 37.0 + v * 3.0)
            if v < 0.22:
                col = (255, 176, 222)                                   # Spitzen hellrosa
            elif v < 0.30:
                col = (246, 96, 160)
            else:
                base = np.array([218, 22, 86]) if v > 0.6 else np.array([232, 34, 70])
                ora = np.array([255, 108, 24])
                col = tuple(base * (1 - 0.65 * streak * (v < 0.75)) + ora * 0.65 * streak * (v < 0.75))
            page[yy, xx] = col
            alpha[yy, xx] = 255


def crest_mesh():
    """sieben spitze Keile auf der Mittellinie des Schaedels (Spielraum), von der Stirn nach hinten, nach hinten gestrichen"""
    m = Mesh(); m.flat = True
    x0, y0, x1, y1 = CREST_UV
    K = 9
    phis = np.linspace(-0.42, 1.12, K + 1)            # Winkel von oben (0) nach vorn (-) / hinten (+) im y-z-Schnitt
    heights = [0.062, 0.090, 0.110, 0.122, 0.124, 0.118, 0.106, 0.090, 0.068]
    half = [0.011, 0.013, 0.015, 0.016, 0.016, 0.016, 0.015, 0.013, 0.011]
    up_back = np.array([0.0, 0.62, 0.78]); up_back /= np.linalg.norm(up_back)   # gemeinsame Richtung: hoch und nach hinten

    def surf(phi, x=0.0):
        p = SKULL_C + np.array([x, SKULL_R[1] * math.sin(phi), SKULL_R[2] * math.cos(phi)])
        n = np.array([0.0, math.sin(phi) / SKULL_R[1], math.cos(phi) / SKULL_R[2]]); n /= np.linalg.norm(n)
        return p - n * 0.006, n                      # etwas in die Kopfhaut versenkt
    dphi = phis[1] - phis[0]
    for k in range(K):
        mid = 0.5 * (phis[k] + phis[k + 1])
        a, b = mid - 0.75 * dphi, mid + 0.75 * dphi    # Sockel ueberlappen: ein geschlossener Kamm mit gezackter Oberkante
        pa, na = surf(a); pb, nb = surf(b); pm, nm = surf(mid)
        d = 0.45 * nm + 0.55 * up_back; d /= np.linalg.norm(d)
        tip = pm + d * heights[k]
        w = half[k]
        A = [to_game(pa + np.array([s_ * w, 0, 0])) for s_ in (-1, 1)]
        B = [to_game(pb + np.array([s_ * w, 0, 0])) for s_ in (-1, 1)]
        T = to_game(tip)
        u0 = x0 + (x1 - x0) * (k + 0.2) / K; u1 = x0 + (x1 - x0) * (k + 0.8) / K; uc = 0.5 * (u0 + u1)
        uvR = lambda uu: (uu, y1 - 1)                # Wurzel
        uvT = (uc, y0 + 1)                           # Spitze
        for (p, q, u_p, u_q) in ((A[0], B[0], u0, u1), (B[1], A[1], u1, u0), (A[1], A[0], u0, u1), (B[0], B[1], u1, u0)):
            m.tri(tuple(p), tuple(q), tuple(T), (uvR(u_p), uvR(u_q), uvT))
            m.tri(tuple(q), tuple(p), tuple(T), (uvR(u_q), uvR(u_p), uvT))   # beidseitig (duenne Keile)
    return m


def main():
    os.makedirs(CACHE, exist_ok=True)
    ensure_npz()
    gsig = sig(GEO_VER, TARGET, sorted((k, tuple(v)) for k, v in J0.items()))
    gfile = os.path.join(CACHE, "mesh_%s.npz" % gsig)
    if os.path.exists(gfile):
        d = np.load(gfile); V2, F2, L2 = d["V"], d["F"], d["L"]
    else:
        V, F, _ = load_lod(LOD_PROC)
        V1, F1, L1 = segment_split(V, F, J0)
        L1 = smooth_labels(F1, L1, face_adjacency(F1), it=0)
        C = V1[F1].mean(1)
        w = np.ones(len(F1)); w[C[:, 2] > 1.45] = 4.0                    # Gesicht/Haare genauer
        V2, F2, L2 = decimate(V1, F1, L1, TARGET, w)
        np.savez(gfile, V=V2, F=F2, L=L2)
    L2 = drop_islands(F2, L2)
    parts = build_parts(V2, F2, L2)
    if CFG.get("punk"):
        punk_head(parts)
    print("  Rodin-Scav: %d Dreiecke + %d Deckel" % (len(F2), sum(len(p["cap"]) for p in parts.values())))
    bsig = sig(gsig, BAKE_VER, *([CFG["tint"]] if CFG.get("tint") else []), *(["punk6"] if CFG.get("punk") else []))
    pfile = os.path.join(CACHE, "page_%s.png" % bsig); ufile = os.path.join(CACHE, "uv_%s.npz" % bsig)
    if os.path.exists(pfile) and os.path.exists(ufile):
        tex = np.asarray(Image.open(pfile).convert("RGBA")).copy()
        d = np.load(ufile); uvpx = {k: d[k] for k in d.files}
        full = tex[..., :3].astype(np.float32); alpha = tex[..., 3].copy()
        paint_strip(full, alpha)
        if CFG.get("punk"): paint_crest(full, alpha)
        tex = np.dstack([np.clip(full, 0, 255).astype(np.uint8), alpha])
    else:
        uvpx, _ = layout(parts, TW, STRIP_Y)
        page, have = bake(parts, uvpx, TW, STRIP_Y, PunkSource(Source()) if CFG.get("punk") else Source())
        page = fill_nearest(page, have)
        full = np.zeros((TH, TW, 3), np.float32); full[:STRIP_Y] = page
        full[STRIP_Y:] = page[STRIP_Y - 1]                       # unten erst einmal fuellen
        alpha = np.full((TH, TW), 255, np.uint8)
        paint_strip(full, alpha)
        if CFG.get("punk"): paint_crest(full, alpha)
        tex = np.dstack([np.clip(full, 0, 255).astype(np.uint8), alpha])
        Image.fromarray(tex).save(pfile)
        np.savez(ufile, **uvpx)
    geo = build_geo(parts, uvpx)
    rig = Rig(J0)
    P = Poses(rig)
    idle = [P.idle(f, 20) for f in range(20)]
    NRUN, FRUN = (40, 10) if OLDWALK is not None else (36, 12)   # (23.11.) Takt der alten Laufanimation: 40 Bilder je 10
    run = [P.run(f, NRUN) for f in range(NRUN)]
    fr = [P.fire(f, 16) for f in range(16)]
    aim = [P.aim(f, 16) for f in range(16)]
    kn = [P.kneel(f, 16) for f in range(16)]
    base = LEVEL_ORDER; fire = LEVEL_ORDER + ["flash"]
    r_idle = [P.rpg_idle(f, 20) for f in range(20)]
    r_run = [P.rpg_run(f, NRUN) for f in range(NRUN)]
    r_fire = [P.rpg_fire(f, 16) for f in range(16)]
    r_over = [P.rpg_over(f, 16) for f in range(16)]
    r_kn = [P.rpg_kneel(f, 16) for f in range(16)]
    sho = [P.shoulder(f, 16) for f in range(16)]
    r_cr = [P.rpg_crouch(f, 16) for f in range(16)]
    RA = {"gun": "rpg", "flash": "rpgflash"}
    for nm, ps in (("idle", idle), ("run", run), ("fire", fr), ("shoulder", sho), ("aim", aim), ("kneel", kn), ("rpg_crouch", r_cr),
                   ("rpg_idle", r_idle), ("rpg_run", r_run), ("rpg_fire", r_fire), ("rpg_over", r_over), ("rpg_kneel", r_kn)):
        worst = 0.0
        for p in ps:
            q = dict(p); rig.solve(q); worst = max(worst, max(q["_reach"].values()))
        print("  %s: Armreichweite max %.0f %%" % (nm, worst * 100))
    if OUT:
        BD = os.path.join(OUT, "components", "bodies"); TP = os.path.join(OUT, "texpages")
        os.makedirs(BD, exist_ok=True); os.makedirs(TP, exist_ok=True)
        if LP:   # halbe Aufloesung, UV bleiben (normiert)
            Image.fromarray(tex).resize((TW // 2, TH // 2), Image.LANCZOS).save(os.path.join(TP, PAGE))
        else:
            Image.fromarray(tex).save(os.path.join(TP, PAGE))
        b, r, f = CFG["rifle"]
        write_pie(os.path.join(BD, b + ".pie"), geo, rig, base, idle, 95,
                  events=[(1, r + ".pie"), (2, f + ".pie"), (3, "bloodfall.pie")])
        write_pie(os.path.join(BD, r + ".pie"), geo, rig, base, run, FRUN)
        write_pie(os.path.join(BD, f + ".pie"), geo, rig, fire, fr, 14)
        write_pie(os.path.join(BD, f + "-aim.pie"), geo, rig, fire, aim, 14)
        write_pie(os.path.join(BD, f + "-kneel.pie"), geo, rig, fire, kn, 14)
        write_pie(os.path.join(BD, f + "-shoulder.pie"), geo, rig, fire, sho, 14)
        # RPG-Fassung (Bunker Buster auf der Schulter): ein Schuss je Durchlauf (16 x 90 ms)
        pb, pr, pf = CFG["rpg"]
        write_pie(os.path.join(BD, pb + ".pie"), geo, rig, base, r_idle, 95,
                  events=[(1, pr + ".pie"), (2, pf + ".pie"), (3, "bloodfall.pie")], alias=RA)
        write_pie(os.path.join(BD, pr + ".pie"), geo, rig, base, r_run, FRUN, alias=RA)
        write_pie(os.path.join(BD, pf + ".pie"), geo, rig, fire, r_fire, 90, alias=RA)
        write_pie(os.path.join(BD, pf + "-aim.pie"), geo, rig, fire, r_over, 90, alias=RA)
        write_pie(os.path.join(BD, pf + "-kneel.pie"), geo, rig, fire, r_kn, 90, alias=RA)
        write_pie(os.path.join(BD, pf + "-shoulder.pie"), geo, rig, fire, r_cr, 90, alias=RA)
        if LP:
            print("%s Low-Poly: %s, Modelle %s/%s/%s + RPG %s" % (CFG["title"], PAGE, b, r, f, pb))
            return
        if CFG["rifle_bodies"]:
            set_body_model(OUT, CFG["rifle_bodies"], b + ".pie")
        if CFG["rpg_bodies"]:
            set_body_model(OUT, CFG["rpg_bodies"], pb + ".pie")
        if CFG["new"]:
            add_faction_units(OUT, CFG["new"])
        print("%s: %s, Modelle %s/%s/%s (+ -shoulder/-kneel/-aim) + RPG-Fassung %s"
              % (CFG["title"], PAGE, b, r, f, pb))
    if PREVIEW:
        os.makedirs(PREVIEW, exist_ok=True)
        shots = [("idle", idle[0], fire), ("run0", run[0], base), ("run9", run[9], base), ("run18", run[18], base),
                 ("fire", fr[0], fire), ("aim", aim[3], fire), ("kneel", kn[3], fire)]
        shots += [("rpg_idle", r_idle[0], fire, RA), ("rpg_run9", r_run[9], base, RA), ("rpg_fire", r_fire[0], fire, RA),
                  ("rpg_over", r_over[0], fire, RA), ("rpg_kneel", r_kn[0], fire, RA), ("shoulder", sho[3], fire),
                  ("rpg_crouch", r_cr[0], fire, RA)]
        for sh in shots:
            nm, p, keys = sh[:3]; al = sh[3] if len(sh) > 3 else None
            row = [preview(geo, rig, keys, p, tex, yaw=y, alias=al) for y in (-90, -35, 0, 90, 180)]
            Image.fromarray(np.concatenate(row, 1)).save(os.path.join(PREVIEW, "rs_%s.png" % nm))
        # (22.11.) Laufzyklus als Bildstreifen von der Seite (alte Bewegung auf dem Rodin-Skelett pruefen)
        strip = [preview(geo, rig, base, run[k], tex, yaw=90) for k in range(0, 36, 3)]
        Image.fromarray(np.concatenate(strip, 1)).save(os.path.join(PREVIEW, "rs_walkstrip.png"))
        # Vergleich mit dem Sprite (gleicher Massstab, Fusslinie)
        size = (300, 440)
        out = Image.new("RGB", (size[0] * 3, size[1]), (64, 72, 92))
        foot_y = size[1] / 2 + 12.8 * 14.0
        t = sprite_tile(16, 146)
        out.paste(t, ((size[0] - t.size[0]) // 2, int(foot_y - t.size[1])), t)
        out.paste(Image.fromarray(preview(geo, rig, fire, idle[0], tex, yaw=-20)), (size[0], 0))
        rest = {"hip": (0, 0, 0), "grip": (0.9, 14.2, -4.0), "feet": {s: [tuple(rig.G["ank" + s]), 0, 0] for s in "LR"}}
        out.paste(Image.fromarray(preview(geo, rig, base, rest, tex, yaw=0)), (size[0] * 2, 0))
        out.save(os.path.join(PREVIEW, "rs_compare.png"))
        Image.fromarray(tex).save(os.path.join(PREVIEW, "rs_page.png"))
        # Kopf von nahem (Frisur/Augen pruefen)
        row = [preview(geo, rig, base, idle[0], tex, yaw=y, pitch=8, size=(260, 260), scale=55.0, cy=21.2) for y in (-90, -35, 0, 35, 90, 180)]
        Image.fromarray(np.concatenate(row, 1)).save(os.path.join(PREVIEW, "rs_head.png"))


if __name__ == "__main__":
    main()
