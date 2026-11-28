"""conceptarms.py OUT - Wunsch (Desktop-Datei "spaeter einfuegen.txt", 14.11.; freigegeben 17.11. 15:46): "langes Breitschwert Combot-Waffen
und rundes Energieschild (wie auf den Concept Arts)".
Zwei neue Combot-Arme je Konzern und Seite (wie die MF-Arme: drei Glieder, gleiche Animation, Beute-Teil zum Bergen):
 - BroadSword_A0..A5 "Broadsword Arm": aus dem Katana-Arm; die Klinge (Teile jenseits des Griffs) ist 1,5x so lang und 1,7x so breit -
   ein langes, breites Zweihand-Schwert; Schaden 125 statt 90, etwas langsamer.
 - RoundShield_A0..A5 "Round Energy Shield Arm": aus dem Energieschild-Arm; statt der langen Platte ein runder, leuchtender Schild
   (effects/mfroundshield.pie, Textur page-479-roundshield.png: Ringe + Wabenmuster, lila-blau), Block 45 statt 35.
Daten: mfmodular/parts.json, weapons.json (MFA_*), features.json (MFP_*, Beute), Freischaltliste in modsetup.js (_mf).
Laeuft NACH mfparts.py, eyeglow.py, modsetup.py.   conceptarms.py OUT"""
import sys, os, json, copy, re, shutil, math
import numpy as np
from PIL import Image

OUT = sys.argv[1]
MD = os.path.join(OUT, "mfmodular"); BD = os.path.join(OUT, "components", "bodies"); FD = os.path.join(OUT, "features")
ST = os.path.join(OUT, "stats"); TP = os.path.join(OUT, "texpages"); EF = os.path.join(OUT, "effects")
J = lambda n: json.load(open(os.path.join(ST, n + ".json"), encoding="utf-8"))
def W(n, d): json.dump(d, open(os.path.join(ST, n + ".json"), "w", encoding="utf-8"), indent="\t", sort_keys=True)


def pie_points(text):
    t = text.split("\n")
    i = next(k for k, l in enumerate(t) if l.startswith("POINTS"))
    n = int(t[i].split()[1])
    return t, i, n


def stretch_blade(text, hilt=8.0, along=1.5, wide=1.7):
    """Klinge = Punkte jenseits des Griffs (z > hilt): laenger (z) und breiter (x um die Klingenmitte)"""
    t, i, n = pie_points(text)
    P = np.array([[float(x) for x in t[i + 1 + k].split()[:3]] for k in range(n)])
    blade = P[:, 2] > hilt
    if not blade.any():
        return text
    cx = (P[blade, 0].min() + P[blade, 0].max()) / 2.0
    for k in range(n):
        x, y, z = P[k]
        if z > hilt:
            z = hilt + (z - hilt) * along
            x = cx + (x - cx) * wide
        t[i + 1 + k] = "\t%.3f %.3f %.3f" % (x, y, z)
    return "\n".join(t)


# ---------------------------------------------------------------- runder Schild (Textur + Modell)
SPAGE = "page-479-roundshield.png"
S = 128
yy, xx = np.mgrid[0:S, 0:S].astype(float)
dx = (xx + 0.5 - S / 2) / (S / 2); dy = (yy + 0.5 - S / 2) / (S / 2)
r = np.hypot(dx, dy)
rim = np.exp(-((r - 0.93) / 0.05) ** 2)
ring2 = 0.55 * np.exp(-((r - 0.62) / 0.03) ** 2)
# Waben (Sechseck-Raster) schwach im Inneren
hx = (dx * 7.0); hy = (dy * 7.0 / math.sqrt(3) * 2)
cell = np.abs(np.sin(hx * math.pi) * np.sin((hy + (np.floor(hx) % 2) * 0.5) * math.pi))
honey = (1 - np.clip(cell * 3.2, 0, 1)) * 0.28
fill = 0.18 + 0.22 * (1 - r)
inten = np.clip((fill + honey + ring2) * (r < 0.98) + rim, 0, 1.4)
col = np.array((150, 120, 255), float)[None, None, :] * inten[..., None] + np.array((80, 90, 60), float)[None, None, :] * (rim ** 2)[..., None]
Image.fromarray(np.clip(col, 0, 255).astype(np.uint8), "RGB").save(os.path.join(TP, SPAGE))
R = 15.0
N = 24
pts = [(0.0, 0.0, 0.0)] + [(0.0, R * math.sin(2 * math.pi * k / N), R * math.cos(2 * math.pi * k / N)) for k in range(N)]
uv = [(0.5, 0.5)] + [(0.5 + 0.5 * math.cos(2 * math.pi * k / N), 0.5 - 0.5 * math.sin(2 * math.pi * k / N)) for k in range(N)]
pol = []
for k in range(N):
    a, b = 1 + k, 1 + (k + 1) % N
    pol.append((0, a, b)); pol.append((0, b, a))     # beidseitig
o = ["PIE 3", "TYPE 202", "TEXTURE 0 %s 0 0" % SPAGE, "LEVELS 1", "LEVEL 1", "POINTS %d" % len(pts)]
o += ["\t%.3f %.3f %.3f" % p for p in pts]
o.append("POLYGONS %d" % len(pol))
for a, b, c in pol:
    o.append("\t200 3 %d %d %d %.5f %.5f %.5f %.5f %.5f %.5f" % (a, b, c, uv[a][0], uv[a][1], uv[b][0], uv[b][1], uv[c][0], uv[c][1]))
os.makedirs(EF, exist_ok=True)
open(os.path.join(EF, "mfroundshield.pie"), "w", encoding="latin-1", newline="\n").write("\n".join(o) + "\n")

# ---------------------------------------------------------------- neue Teile
PJ = os.path.join(MD, "parts.json")
D = json.load(open(PJ, encoding="utf-8"))
Wp = J("weapons"); Fe = J("features")
new_ids = []
for src_file, dst_file, label in (("KatanaSword", "BroadSword", "Broadsword Arm"), ("EnergyShield", "RoundShield", "Round Energy Shield Arm")):
    for p in [q for q in D["parts"] if q.get("file") == src_file and q.get("kind") == "arm"]:
        sid = p["id"]; did = sid.replace(src_file, dst_file)
        if any(q["id"] == did for q in D["parts"]):
            continue
        q = copy.deepcopy(p)
        q["id"] = did; q["file"] = dst_file
        q["anim"] = p.get("anim", src_file)   # (20.11.) MF-Angriffe/Klaenge der Vorlage (Katana / Energieschild)
        corp = re.search(r"\(([^)]+)\)", p.get("name", "")); corp = corp.group(1) if corp else ""
        q["name"] = "%s (%s)" % (label, corp) if corp else label
        q["feature"] = "MFP_" + did
        newpies = []
        for k, pie in enumerate(p["pies"]):
            txt = open(os.path.join(BD, pie), encoding="latin-1").read()
            if dst_file == "BroadSword" and k == len(p["pies"]) - 1:
                txt = stretch_blade(txt)
            npie = pie.replace(src_file.lower(), dst_file.lower())
            open(os.path.join(BD, npie), "w", encoding="latin-1", newline="\n").write(txt)
            newpies.append(npie)
        q["pies"] = newpies
        if dst_file == "BroadSword":
            q["st"]["dmg"] = 125
        else:
            q["fx"]["model"] = "mfroundshield.pie"
            q["st"]["blk"] = 45
        D["parts"].append(q)
        # Waffe
        w = copy.deepcopy(Wp["MFA_" + sid]); w["id"] = "MFA_" + did; w["name"] = q["name"]
        if dst_file == "BroadSword":
            w["damage"] = int(round(w.get("damage", 90) * 125 / 90.0)); w["firePause"] = int(w.get("firePause", 30) * 1.15)
        Wp["MFA_" + did] = w
        # Beute-Teil
        if "MFP_" + sid in Fe:
            f = copy.deepcopy(Fe["MFP_" + sid]); f["id"] = "MFP_" + did; f["name"] = "Salvage " + q["name"]
            fm = f.get("model", "")
            if fm and os.path.exists(os.path.join(FD, fm)):
                nfm = fm.replace(src_file.lower(), dst_file.lower())
                shutil.copyfile(os.path.join(FD, fm), os.path.join(FD, nfm)); f["model"] = nfm
            Fe["MFP_" + did] = f
        new_ids.append("MFA_" + did)
json.dump(D, open(PJ, "w"))
W("weapons", Wp); W("features", Fe)

# Fertige Fabrik-Vorlage wie auf den Concept Arts: "Combot Paladin" (Rimtech-Rumpf/-Beine, Breitschwert rechts, runder Schild links)
Tp = J("templates")
# (20.11. 23:03) beide Arme von Rimtech wie Rumpf und Beine (vorher linkes Schwert + Mil-Agro-Schild): Schwert rechts, Schild links
def _arm(file, side): return next(("MFA_" + p["id"] for p in D["parts"] if p.get("file") == file and p.get("kind") == "arm" and p.get("corp") == 0 and p.get("side", 0) * side > 0), None)
PAL = [_arm("BroadSword", 1) or "MFA_BroadSword_A0", _arm("RoundShield", -1) or "MFA_RoundShield_A3"]
if all(x in Wp for x in PAL) and "MFT_Basic_T0" in J("body") and "MFL_Basic_L0" in J("propulsion"):
    Tp["MFP_Paladin"] = {"available": True, "body": "MFT_Basic_T0", "id": "MFP_Paladin", "name": "Combot Paladin", "propulsion": "MFL_Basic_L0",
                         "type": "DROID", "weapons": PAL}
    W("templates", Tp)
else:
    PAL = []

# Freischaltliste (_mf) in modsetup.js: wie die anderen MF-Teile (Technikstufe 1: erst durch Bergen); die Paladin-Teile sofort
M = os.path.join(OUT, "script", "modsetup.js")
js = open(M, encoding="utf-8").read()
if new_ids and "var _mf=[" in js:
    js = js.replace("var _mf=[", "var _mf=[" + "".join('"%s", ' % x for x in new_ids), 1)
add = "".join('\ttry { makeComponentAvailable("%s", P); } catch (e) {}   // Combot Paladin (Concept Art, 17.11.)\n' % x for x in PAL)
if add:
    js = js.replace("function modSetupPlayer(P)\n{\n", "function modSetupPlayer(P)\n{\n" + add, 1)
open(M, "w", encoding="utf-8").write(js)
print("Concept-Art-Arme: %d neue Teile (Breitschwert, runder Energieschild)" % len(new_ids))
