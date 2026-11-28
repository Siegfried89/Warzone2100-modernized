"""apc.py OUT - Wunsch 17.11. 21:01: "WW2-Style Halbkettenfahrzeug, vor allem der Teil oben, wo an den Seiten noch Metallplatten sind. Als
Militaertransporter. Nur Scav-Grafik und Scav-Modelle benutzen, veraendern, die es schon gibt. Oben offen. Mit Infanterie beladbar, 8 Mann."
 - components/bodies/scavapc.pie: Kitbash aus dem Scav-Pickup (scavpick.pie: Fahrerhaus, Motorhaube, Vorderraeder) und den Ketten des
   Scav-Nexus-Kettenfahrzeugs (nextrack.pie) hinten; dazwischen ein offener Laderaum mit schraegen Seitenpanzerplatten, Riffelblechboden,
   Heckklappe und MG-Lafette vorn (Waffenanschluss). Textur: page-2-crane + page-0-scav nebeneinander (page-1327-scavapc.png).
 - Rumpf "ScavAPC" (Halftrack APC), Vorlage "ScavAPC" mit Scav-MG; Engine modapc: 8 Infanteristen steigen ein (auf den Transporter
   klicken), Absitzen per Rosetten-Knopf.
Laeuft NACH den Scav-Fahrzeug-Skripten (braucht components/bodies/scavpick.pie und nextrack.pie in OUT)."""
import sys, os, json, copy
import numpy as np
from PIL import Image

OUT = sys.argv[1]
BD = os.path.join(OUT, "components", "bodies"); TP = os.path.join(OUT, "texpages"); ST = os.path.join(OUT, "stats")
TEXSRC = [os.path.join(OUT, "texpages"), "/home/claude/w/tex/texpages"]
PAGE = "page-1327-scavapc.png"

def texpath(n):
    for d in TEXSRC:
        p = os.path.join(d, n)
        if os.path.exists(p): return p
    raise SystemExit("Textur fehlt: " + n)

def load(path):
    L = open(path, encoding="latin-1").read().split("\n")
    pts, polys, conn, page, mode = [], [], [], None, 0
    for l in L:
        t = l.split()
        if not t: continue
        if t[0] == "TEXTURE": page = t[2]
        if t[0] == "POINTS": mode = 1; continue
        if t[0] == "POLYGONS": mode = 2; continue
        if t[0] == "CONNECTORS": mode = 3; continue
        if t[0] in ("LEVEL", "LEVELS", "NORMALS", "ANIMOBJECT"): mode = 0
        if mode == 1 and len(t) == 3: pts.append([float(x) for x in t])
        elif mode == 2:
            fl = int(t[0], 16); n = int(t[1]); idx = [int(x) for x in t[2:2 + n]]; rest = t[2 + n:]
            if fl & 0x4000: rest = rest[4:]
            uv = [(float(rest[2 * k]), float(rest[2 * k + 1])) for k in range(n)]
            polys.append((idx, uv))
        elif mode == 3 and len(t) == 3: conn.append([float(x) for x in t])
    return np.array(pts), polys, conn, page

pick, pickP, pickC, pickPage = load(os.path.join(BD, "scavpick.pie"))
trk, trkP, _, trkPage = load(os.path.join(BD, "nextrack.pie"))

# ---------------------------------------------------------------- Textur: beide Scav-Seiten nebeneinander (512 x 256)
A = Image.open(texpath(pickPage)).convert("RGB").resize((256, 256))
Bm = Image.open(texpath(trkPage)).convert("RGB").resize((256, 256))
page = Image.new("RGB", (512, 256)); page.paste(A, (0, 0)); page.paste(Bm, (256, 0))
page.save(os.path.join(TP, PAGE))
def uvA(u, v): return (u * 0.5, v)
def uvB(u, v): return (0.5 + u * 0.5, v)

pts, polys = [], []
def P(p):
    pts.append(tuple(float(x) for x in p)); return len(pts) - 1
def face(vs, uvs, outward=None, twosided=False):
    a, b, c = (np.array(pts[i]) for i in vs[:3])
    n = np.cross(b - a, c - a)
    if outward is not None and np.dot(n, outward) < 0: vs = vs[::-1]; uvs = uvs[::-1]
    for v_, u_ in [(vs, uvs)] + ([(vs[::-1], uvs[::-1])] if twosided else []):
        for t in ((0, 1, 2), (0, 2, 3)) if len(v_) == 4 else ((0, 1, 2),):
            polys.append(([v_[k] for k in t], [u_[k] for k in t]))

# ---------------------------------------------------------------- Vorderteil: Fahrerhaus, Haube, Vorderraeder (alles vor z = -47)
ZC = -47.0
SHIFT = 40.0          # neue Mitte: Fahrzeug von z -94..+? -> etwa -54..+40
uvCab, uvBed = [], []
for idx, uv in pickP:
    cz = pick[idx, 2].mean(); cy = pick[idx, 1].mean()
    if cz < ZC:
        base = len(pts)
        for i in idx: P(pick[i] + np.array([0, 0, SHIFT]))
        polys.append((list(range(base, base + len(idx))), [uvA(*u) for u in uv]))
        uvCab += [u for u in uv]
    elif cy > 12 and cy < 20 and -45 < cz < -5:
        uvBed += [u for u in uv]                    # Riffelblech der Ladeflaeche (fuer den Boden des Laderaums)
uvCab = np.array(uvCab); uvBed = np.array(uvBed) if uvBed else uvCab
def bbox(a):
    lo, hi = a.min(0), a.max(0); return (lo[0], hi[0], lo[1], hi[1])
R_FLOOR = (0.650, 0.750, 0.03, 0.44)          # Riffelblech der Pickup-Ladeflaeche (page-2-crane)
# gelbes Rostblech: haeufigster UV-Bereich am Fahrerhaus (Mitte der Fahrerhaus-UVs, kleiner Ausschnitt)
med = np.median(uvCab, 0)
R_PLATE = (med[0] - 0.04, med[0] + 0.04, med[1] - 0.04, med[1] + 0.04)
def quv(r, ab=uvA):
    u0, u1, v0, v1 = r
    return [ab(u0, v1), ab(u1, v1), ab(u1, v0), ab(u0, v0)]

# ---------------------------------------------------------------- Ketten hinten (aus nextrack.pie: nur die beiden Kettenlaeufe |x| > 12)
Z0, Z1 = ZC + SHIFT, 44.0       # Laderaum / Ketten von z = -7 .. 44
tz0, tz1 = trk[:, 2].min(), trk[:, 2].max()
sz = (Z1 - Z0 + 6) / (tz1 - tz0); sy = 0.8; sx = 0.78
for idx, uv in trkP:
    cx = trk[idx, 0].mean()
    if abs(cx) < 12: continue
    base = len(pts)
    for i in idx:
        x, y, z = trk[i]
        P((x * sx, y * sy, Z0 - 3 + (z - tz0) * sz))
    polys.append((list(range(base, base + len(idx))), [uvB(*u) for u in uv]))

# ---------------------------------------------------------------- offener Laderaum mit schraegen Seitenplatten
YF, YT = 13.0, 30.0               # Boden, Oberkante
XB, XT = 16.0, 20.5               # halbe Breite unten / oben (Platten nach aussen geneigt)
ZF, ZR = Z0 - 2, Z1               # vorn / hinten
fl = [P((-XB, YF, ZF)), P((XB, YF, ZF)), P((XB, YF, ZR)), P((-XB, YF, ZR))]
face(fl, quv(R_FLOOR), outward=np.array((0, 1.0, 0)))
for sx_ in (-1, 1):                                                    # Seitenplatten (aussen + innen)
    lo0, lo1 = P((sx_ * XB, YF - 4, ZF)), P((sx_ * XB, YF - 4, ZR))
    hi0, hi1 = P((sx_ * XT, YT, ZF + 3)), P((sx_ * XT, YT, ZR - 2))
    face([lo0, lo1, hi1, hi0], quv(R_PLATE), outward=np.array((sx_, 0.3, 0)), twosided=True)
for z, nz in ((ZF, -1), (ZR, 1)):                                      # Stirnwand vorn, Heckklappe hinten
    za = z + (3 if nz < 0 else -2)
    q = [P((-XB, YF - 4, z)), P((XB, YF - 4, z)), P((XT, YT, za)), P((-XT, YT, za))]
    face(q, quv(R_PLATE), outward=np.array((0, 0.2, nz)), twosided=True)
# Kante oben (Rohrrahmen) als duenne Leisten
for sx_ in (-1, 1):
    a, b = np.array((sx_ * XT, YT, ZF + 3)), np.array((sx_ * XT, YT, ZR - 2))
    q = [P(a), P(b), P(b + np.array((0, 1.5, 0))), P(a + np.array((0, 1.5, 0)))]
    face(q, quv(R_PLATE), twosided=True)
# Schutzschild der MG-Lafette vorn auf der Stirnwand
q = [P((-7, YT, ZF + 2)), P((7, YT, ZF + 2)), P((6, YT + 9, ZF + 1)), P((-6, YT + 9, ZF + 1))]
face(q, quv(R_PLATE), outward=np.array((0, 0, -1.0)), twosided=True)

out = ["PIE 3", "TYPE 10200", "TEXTURE 0 %s 0 0" % PAGE, "LEVELS 1", "LEVEL 1", "POINTS %d" % len(pts)]
out += ["\t%.3f %.3f %.3f" % p for p in pts]
tris = []
for idx, uv in polys:
    for a in range(1, len(idx) - 1):
        tris.append(([idx[0], idx[a], idx[a + 1]], [uv[0], uv[a], uv[a + 1]]))
out.append("POLYGONS %d" % len(tris))
for tri, uv in tris:
    out.append("\t200 3 %d %d %d %s" % (tri[0], tri[1], tri[2], " ".join("%.5f %.5f" % (u, v) for u, v in uv)))
# Waffenanschluss: MG-Lafette vorn im Laderaum (Datei: x, z, y)
out += ["CONNECTORS 1", "\t0 %d %d" % (int(ZF + 6), int(YT + 2))]
open(os.path.join(BD, "scavapc.pie"), "w", encoding="latin-1", newline="\n").write("\n".join(out) + "\n")

# ---------------------------------------------------------------- Rumpf, Vorlage, Freischaltung
J = lambda n: json.load(open(os.path.join(ST, n + ".json"), encoding="utf-8"))
def W(n, d): json.dump(d, open(os.path.join(ST, n + ".json"), "w", encoding="utf-8"), indent="\t", sort_keys=True)
B, T = J("body"), J("templates")
b = copy.deepcopy(B["Body15TRK-Scav"])
b.update({"id": "ScavAPC", "name": "Halftrack APC", "model": "scavapc.pie", "size": "MEDIUM", "weaponSlots": 1, "designable": 1})
b["hitpoints"] = int(b.get("hitpoints", 200) * 1.7)
for k in ("armourKinetic", "armourHeat"):
    if k in b: b[k] = int(b[k] * 1.5) + 2
b.pop("propulsionExtraModels", None)
B["ScavAPC"] = b
prop = "HalfTrack-Scav"
T["ScavAPC"] = {"available": True, "body": "ScavAPC", "id": "ScavAPC", "name": "Halftrack APC", "propulsion": prop, "type": "DROID", "weapons": ["BabaHeavyMG"]}
W("body", B); W("templates", T)
M = os.path.join(OUT, "script", "modsetup.js")
js = open(M, encoding="utf-8").read()
add = "".join('\ttry { makeComponentAvailable("%s", P); } catch (e) {}   // Halbketten-Schuetzenpanzer (17.11.)\n' % x for x in ("ScavAPC", prop, "BabaHeavyMG"))
js = js.replace("function modSetupPlayer(P)\n{\n", "function modSetupPlayer(P)\n{\n" + add, 1)
open(M, "w", encoding="utf-8").write(js)
print("Halbketten-Schuetzenpanzer: components/bodies/scavapc.pie (%d Punkte, %d Dreiecke), Rumpf/Vorlage ScavAPC (8 Infanteristen, Engine modapc)" % (len(pts), len(tris)))
