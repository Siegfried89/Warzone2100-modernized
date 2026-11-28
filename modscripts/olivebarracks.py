"""olivebarracks.py OUT - (Wunsch 26.11. 17:31) "Mache eine olivgruene Version der Baracken, aber ohne die Form der Schattierungen zu
beeintraechtigen (dunkle Stellen auf der Textur geben ihr die typische Form)."
 - Neue Kaserne A0CryoFarmOlive ("Barracks (Olive)") = A0CryoFarm mit gleichen Werten, gleichem Modell (mfcryo_olive.pie), eigene Farbseite
   page-1424-mfcryo-olive.png. Normalen- und Glanzkarte bleiben die der Kaserne (gleiche Flaechen).
 - Umfaerben: jedes unbunte Pixel (Weiss, Grau, Silber, Schwarz) bekommt Oliv als Farbton bei GLEICHEM Helligkeitsverlauf: die neue Helligkeit
   ist exakt 0,62 x die alte (alle Hell-Dunkel-Verhaeltnisse, also die Schattierungsform, bleiben genau erhalten; Oliv ist nur etwas dunkler
   als blankes Silber). Bunte Stellen (blaue Lampen) bleiben unveraendert.
 - Ab Spielstart baubar wie die Kaserne (R-Sys-Spade1Mk1 + modsetup.js).
NACH barracks.py und modsetup.py, VOR mfstructsnd.py und ktx2pack.py.   olivebarracks.py OUT"""
import sys, os, json
import numpy as np
from PIL import Image

OUT = sys.argv[1]
HERE = os.path.dirname(os.path.abspath(__file__))
TP = os.path.join(OUT, "texpages"); SD = os.path.join(OUT, "structs"); ST = os.path.join(OUT, "stats")
SRC = "page-1190-mfcryo.png"
PAGE = "page-1424-mfcryo-olive.png"

src = os.path.join(TP, SRC)
if not os.path.exists(src):
    src = os.path.join(HERE, "archiv", SRC)          # nach ktx2pack liegt nur noch das KTX2 im Paket - Original-PNG aus dem Archiv
im = np.asarray(Image.open(src).convert("RGB")).astype(np.float64) / 255.0
W = np.array([0.299, 0.587, 0.114])
L = im @ W
mx, mn = im.max(2), im.min(2)
sat = (mx - mn) / np.maximum(mx, 1e-6)
OLIVE = np.array([92, 100, 62]) / 255.0               # Oliv (Farbton), Helligkeit wird unten genau eingestellt
target = 0.62 * L                                     # neue Helligkeit: feste Verhaeltnisse zur alten
col = OLIVE[None, None, :] * (target / (OLIVE @ W))[..., None]
# wo ein Kanal ueber 1 ginge (nur fast weisse Lichter), Rest der Helligkeit gleichmaessig verteilen - Helligkeit bleibt exakt
over = np.clip(col - 1.0, 0, None)
col = np.minimum(col, 1.0)
need = target - col @ W
room = 1.0 - col
col = col + room * np.clip(need / np.maximum(room @ W, 1e-6), 0, 1)[..., None]
w = np.clip((0.30 - sat) / 0.15, 0.0, 1.0)[..., None]   # nur unbunte Pixel umfaerben
out = w * col + (1.0 - w) * im
Image.fromarray(np.clip(np.round(out * 255.0), 0, 255).astype(np.uint8)).save(os.path.join(TP, PAGE))
chk = (np.clip(np.round(out * 255.0), 0, 255) / 255.0) @ W
m = (w[..., 0] > 0.99) & (L > 0.05)
print("Oliv-Kaserne: Helligkeit neu/alt = %.3f (Abweichung max %.3f)" % (np.median(chk[m] / np.maximum(L[m], 1e-3)), np.abs(chk[m] - 0.62 * L[m]).max()))

# Modell
mdl = None
for f in os.listdir(SD):
    if f.lower() == "mfcryo.pie":
        mdl = os.path.join(SD, f)
txt = open(mdl, encoding="latin-1").read()
lines = txt.split("\n")
for i, l in enumerate(lines):
    p = l.split()
    if len(p) >= 3 and p[0] == "TEXTURE":
        lines[i] = " ".join([p[0], p[1], PAGE] + p[3:])
        break
open(os.path.join(SD, "mfcryo_olive.pie"), "w", encoding="latin-1", newline="").write("\n".join(lines))

# Bauwerk
sp = os.path.join(ST, "structure.json"); S = json.load(open(sp, encoding="utf-8"))
e = json.loads(json.dumps(S["A0CryoFarm"]))
e.update({"id": "A0CryoFarmOlive", "name": "Barracks (Olive)", "structureModel": ["mfcryo_olive.pie"]})
S["A0CryoFarmOlive"] = e
json.dump(S, open(sp, "w", encoding="utf-8"), indent="\t", sort_keys=True)
rp = os.path.join(ST, "research.json"); R = json.load(open(rp, encoding="utf-8"))
rs = R["R-Sys-Spade1Mk1"].setdefault("resultStructures", [])
if "A0CryoFarmOlive" not in rs:
    rs.insert(rs.index("A0CryoFarm") + 1 if "A0CryoFarm" in rs else len(rs), "A0CryoFarmOlive")
json.dump(R, open(rp, "w", encoding="utf-8"), indent="\t", sort_keys=True)
M = os.path.join(OUT, "script", "modsetup.js")
if os.path.exists(M):
    js = open(M, encoding="utf-8").read()
    if '"A0CryoFarmOlive"' not in js:
        a = '\ttry { enableStructure("A0CryoFarm", P); } catch (e) {}\n'
        add = '\ttry { enableStructure("A0CryoFarmOlive", P); } catch (e) {}   // olivgruene Kaserne (26.11.)\n'
        js = js.replace(a, a + add, 1) if a in js else js.replace("function modSetupPlayer(P)\n{\n", "function modSetupPlayer(P)\n{\n" + add, 1)
        open(M, "w", encoding="utf-8").write(js)
print("Oliv-Kaserne A0CryoFarmOlive (mfcryo_olive.pie, %s), ab Start baubar" % PAGE)
