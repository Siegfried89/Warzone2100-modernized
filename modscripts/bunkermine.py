"""bunkermine.py OUT - Wuensche 17.11. 18:02 / 18:13 / 18:18:
 1. "Der normale Vanilla-Beton-MG-Bunker (der weisse Standardbunker) ist das Upgrade (wird wie ein Modul verwendet) fuer den Scavenger-
    Bunker. Muss aber erforscht werden."
    -> Bauwerk "A0BaBaBunkerConcrete" (Concrete Bunker: Original-Modell blpilbox.pie, schweres MG wie der HMG-Bunker), Forschung
       "R-Defense-BunkerConcrete" (nach Hardcrete). stats/structupgrades.json sagt der Engine (modupgrade): darf NUR auf einen eigenen,
       fertigen Scav-Bunker gesetzt werden und ersetzt ihn dann (wie ein Modul).
 2. "Bitte entwerfe ein Minenmodell. Ausgehend vom weissen Betonbunker, aber kleiner und in der Erde versunken."
    -> structs/modmine.pie: der Betonbunker auf 30 % verkleinert und so tief in den Boden gesetzt, dass nur die Kuppe herausschaut;
       Bauwerk "A0Mine" (Mine): ueberfahrbar ("passable", Engine), fuer Gegner unsichtbar und explodiert unter feindlichen Boden-
       einheiten (Engine modmines); von Anfang an baubar (auch Infanterie mit Spaten) - fuer den Minenfeld-Marker.
 3. "Drei Varianten von Landezonen-Leuchtsignalen: Rot = nicht sicher, Blau = etwas sicher, Gruen = sicher (wie die Reparaturstation)"
    -> effects/modlzbeacon_red.pie / modlzbeacon_blue.pie (Gruen = modrallybeacon.pie der Reparaturstation), gleicher Aufbau.
bunkermine.py OUT"""
import sys, os, json, copy, glob
import numpy as np
from PIL import Image

OUT = sys.argv[1]
ST = os.path.join(OUT, "stats")
J = lambda n: json.load(open(os.path.join(ST, n + ".json"), encoding="utf-8"))
def W(n, d): json.dump(d, open(os.path.join(ST, n + ".json"), "w", encoding="utf-8"), indent="\t", sort_keys=True)
BASE = [os.path.join(OUT, "structs"), "/tmp/claude-0/cmp/base/structs", os.path.join(os.path.dirname(os.path.abspath(__file__)), "base", "structs")]

S, R = J("structure"), J("research")

# ---------------------------------------------------------------- 1. Betonbunker als Ausbau des Scav-Bunkers
src = S.get("PillBox1-Orig") or S.get("PillBox1")
cb = copy.deepcopy(src)
cb.update({"id": "A0BaBaBunkerConcrete", "name": "Concrete Bunker", "structureModel": ["blpilbox.pie"]})
cb.pop("combinesWithWall", None)
S["A0BaBaBunkerConcrete"] = cb
R["R-Defense-BunkerConcrete"] = {
    "iconID": "IMAGE_RES_DEFENCE", "id": "R-Defense-BunkerConcrete", "name": "Concrete Bunker",
    "requiredResearch": ["R-Defense-HardcreteWall"] if "R-Defense-HardcreteWall" in R else [],
    "researchPoints": 900, "researchPower": 30, "resultStructures": ["A0BaBaBunkerConcrete"], "statID": "A0BaBaBunkerConcrete"}
_up = os.path.join(ST, "structupgrades.json")
_ups = json.load(open(_up, encoding="utf-8")) if os.path.exists(_up) else {}   # andere Ausbauten (z. B. Atomkraftwerk) behalten
_ups["A0BaBaBunkerConcrete"] = "A0BaBaBunker"
json.dump(_ups, open(_up, "w", encoding="utf-8"), indent="\t")

# ---------------------------------------------------------------- 2. Mine
def find_struct(name):
    for d in BASE:
        if not os.path.isdir(d): continue
        for f in os.listdir(d):
            if f.lower() == name.lower(): return os.path.join(d, f)
    raise SystemExit("Modell %s nicht gefunden" % name)

L = open(find_struct("blpilbox.pie"), encoding="latin-1").read().replace("\r", "").split("\n")
# (17.11. 18:37/18:48) ohne Ausguckschlitze; Groesse "die Haelfte haette gereicht" = halb so gross wie der Bunker, tief im Boden;
# die Seitenwaende bekommen statt des Bildausschnitts mit dem Sehschlitz (u 16..59, v 193..208) das glatte Betonband darueber (v 194..197)
SC, SINK = 0.50, 9.0
def wall_uv(v):
    u = [float(x) for x in v]
    if all(16 <= u[k] <= 59 and 193 <= u[k + 1] <= 208 for k in range(0, len(u), 2)):
        for k in range(0, len(u), 2):
            u[k] = 18 + (u[k] - 16) * (57 - 18) / (59 - 16)
            u[k + 1] = 194 + (u[k + 1] - 193) * (197 - 194) / (208 - 193)
    return ["%g" % x for x in u]
out = []; i = 0
while i < len(L):
    t = L[i].split()
    if t and t[0] == "POINTS":
        n = int(t[1]); out.append("POINTS %d" % n)
        for k in range(n):
            x, y, z = [float(v) for v in L[i + 1 + k].split()[:3]]
            out.append("\t%.3f %.3f %.3f" % (x * SC, y * SC - SINK, z * SC))
        i += n + 1; continue
    if t and t[0] == "POLYGONS":
        n = int(t[1]); out.append(L[i])
        for k in range(n):
            v = L[i + 1 + k].split(); nv = int(v[1])
            out.append("\t" + " ".join(v[:2 + nv] + wall_uv(v[2 + nv:2 + 3 * nv])))
        i += n + 1; continue
    if t and t[0] == "CONNECTORS":
        n = int(t[1]); i += n + 1; continue        # keine Waffe
    out.append(L[i]); i += 1
os.makedirs(os.path.join(OUT, "structs"), exist_ok=True)
open(os.path.join(OUT, "structs", "modmine.pie"), "w", encoding="latin-1", newline="\n").write("\n".join(out).rstrip("\n") + "\n")
S["A0Mine"] = {"armour": 4, "breadth": 1, "buildPoints": 10, "buildPower": 15, "ecmID": "ZNULLECM", "height": 1, "hitpoints": 70,
               "id": "A0Mine", "infantryBuildable": True, "name": "Mine", "passable": True, "resistance": 50,
               "sensorID": "ZNULLSENSOR", "strength": "SOFT", "structureModel": ["modmine.pie"], "thermal": 4, "type": "DEFENSE", "width": 1}
res = R["R-Sys-Spade1Mk1"]["resultStructures"]
if "A0Mine" not in res: res.append("A0Mine")
W("structure", S); W("research", R)

# ---------------------------------------------------------------- 3. Landezonen-Lichter rot / blau (gruen = Reparaturstation)
def beacon_texture(page, col, core):
    S_ = 128
    yy, xx = np.mgrid[0:S_, 0:S_].astype(float)
    dx = (xx + 0.5 - S_ / 2) / (S_ / 2); dy = (yy + 0.5 - S_ / 2) / (S_ / 2)
    r = np.hypot(dx, dy)
    halo = np.clip(1 - r, 0, 1) ** 2.0
    c = np.clip(1 - r / 0.22, 0, 1) ** 1.5
    cross = (np.exp(-(dy / 0.045) ** 2) * np.clip(1 - np.abs(dx), 0, 1) ** 2 + np.exp(-(dx / 0.045) ** 2) * np.clip(1 - np.abs(dy), 0, 1) ** 2) * 0.55
    col = np.array(col, float); core = np.array(core, float)
    img = col[None, None, :] * np.clip(halo + cross, 0, 1)[..., None] + np.clip(core - col * 0.6, 0, 255)[None, None, :] * c[..., None]
    Image.fromarray(np.clip(img, 0, 255).astype(np.uint8), "RGB").save(os.path.join(OUT, "texpages", page))

def beacon_model(page):
    R_ = 10.0
    pts = [(-R_, -R_, 0.0), (R_, -R_, 0.0), (R_, R_, 0.0), (-R_, R_, 0.0)]
    uv = [(0.0, 1.0), (1.0, 1.0), (1.0, 0.0), (0.0, 0.0)]
    o = ["PIE 3", "TYPE 202", "TEXTURE 0 %s 0 0" % page, "LEVELS 1", "LEVEL 1", "POINTS 4"] + ["\t%.3f %.3f %.3f" % p for p in pts] + ["POLYGONS 4"]
    for a, b, c in ((0, 1, 2), (0, 2, 3), (0, 2, 1), (0, 3, 2)):
        o.append("\t200 3 %d %d %d %.5f %.5f %.5f %.5f %.5f %.5f" % (a, b, c, uv[a][0], uv[a][1], uv[b][0], uv[b][1], uv[c][0], uv[c][1]))
    return "\n".join(o) + "\n"

os.makedirs(os.path.join(OUT, "effects"), exist_ok=True)
for name, page, col, core in (("modlzbeacon_red.pie", "page-1320-lzbeaconred.png", (255, 60, 40), (255, 235, 225)),
                              ("modlzbeacon_blue.pie", "page-1321-lzbeaconblue.png", (70, 140, 255), (225, 238, 255))):
    beacon_texture(page, col, core)
    open(os.path.join(OUT, "effects", name), "w", encoding="latin-1", newline="\n").write(beacon_model(page))
print("Betonbunker-Ausbau (A0BaBaBunkerConcrete, Forschung R-Defense-BunkerConcrete), Mine A0Mine (structs/modmine.pie), Landezonen-Lichter rot/blau")
