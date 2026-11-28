"""cryofarm.py OUT -> Kryo-Farm A0CryoFarm: das ORIGINAL-MF-Modell (3DStructuresX, Rimtech, nur das Gebaeude) auf 1x1 Feld (ca. 100 Einheiten
breit) skaliert, Werte aus MF-Werte.csv (Trefferpunkte, Bauzeit, Kosten); ab Spielstart baubar. barracks.py macht daraus danach die Kaserne.
(27.11.) Hiess frueher crew.py und legte auch das MF-Besatzungskonto an (crewProvide/crewStart, Besatzungskosten der Gebaeude und MF-Ruempfe) -
auf Wunsch komplett gestrichen; uebrig ist nur das Gebaeude.   cryofarm.py OUT"""
import sys, os, json, copy

OUT = sys.argv[1]

# (16.11. 18:31) "selbstgebaute Riesengebaeude loeschen und durch MF ersetzen, Groesse mit unserer halbierten WZ-Groesse abstimmen"
def mf_cryo_pie():
    sys.path.insert(0, "/home/claude/w/mf_src"); sys.path.insert(0, "/home/claude/w")
    import tbd, pieout
    import numpy as _np
    Pal = tbd.palettes("/home/claude/w/mf_src/GobjectPalettes.tbd")[7]
    data, T = tbd.load("/home/claude/w/mf_src/3DStructuresX.tbd"); O = tbd.objects(data, T)
    for k in list(O):
        if O[k]["bpp"] != 8: del O[k]
    G = []; cur = None
    for k, (h, o) in enumerate(T):
        if h == 3642917960: cur = [k]; G.append(cur)
        elif h == 3557481044 and cur is not None: cur.append(k)
    g = [gg for gg in G if [k for k in gg[1:] if k in O]][0]          # erste Gruppe = Cryo Farm (siehe mfstruct.py: MFS_X1)
    use = [k for k in g[1:] if k in O and _np.abs(_np.array([v[:3] for x in O[k]["meshes"] for v in x["V"]])[:, :2]).max() < 60]
    objs = {k: O[k] for k in use}; im, pos, H = pieout.atlas(objs, Pal, use)
    page = "page-1190-mfcryo.png"; os.makedirs(os.path.join(OUT, "texpages"), exist_ok=True); im.save(os.path.join(OUT, "texpages", page))
    V = _np.array([v[:3] for k in use for x in O[k]["meshes"] for v in x["V"]]); mn, mx = V.min(0), V.max(0)
    ext = max(mx[0] - mn[0], mx[1] - mn[1])
    txt, W = pieout.pie_parts([(O[k], k, (0, 0, 0), False) for k in use], pos, H, page, 100.0 / ext, origin=((mn[0] + mx[0]) / 2, (mn[1] + mx[1]) / 2, mn[2]))
    return txt
open(os.path.join(OUT, "structs", "mfcryo.pie"), "w", encoding="latin-1", newline="").write(mf_cryo_pie())

sp = os.path.join(OUT, "stats", "structure.json"); S = json.load(open(sp, encoding="utf-8"))
base = copy.deepcopy(S.get("A0SolarPanel") or S["A0PowerPole"])
base.update({"id": "A0CryoFarm", "name": "Cryo Farm", "type": "GENERIC", "structureModel": ["mfcryo.pie"], "width": 1, "breadth": 1, "hitpoints": 700,
             "buildPoints": 160, "buildPower": 300, "armour": 6, "thermal": 6, "height": 2})
base.pop("requiresPower", None); base.pop("incomeProvide", None); base.pop("storageProvide", None)   # Kopie des Solarpaneels: dessen Wirkung nicht erben
S["A0CryoFarm"] = base
nfarm = 0
for k, v in S.items():   # die MF-Modelle "Cryo Farm" (MFS_X1/Y1/Z1): Werte aus MF-Werte.csv
    if isinstance(v, dict) and k.startswith("MFS_") and v.get("name", "").rsplit(" ", 1)[0] == "Cryo Farm":
        v.update({"type": "GENERIC", "hitpoints": 700, "buildPoints": 160, "buildPower": 300}); v.pop("requiresPower", None); nfarm += 1
json.dump(S, open(sp, "w", encoding="utf-8"), indent="\t", sort_keys=True)

rp = os.path.join(OUT, "stats", "research.json"); R = json.load(open(rp, encoding="utf-8"))
rs = R["R-Sys-Spade1Mk1"].setdefault("resultStructures", [])
if "A0CryoFarm" not in rs: rs.append("A0CryoFarm")
json.dump(R, open(rp, "w", encoding="utf-8"), indent="\t", sort_keys=True)
print("Kryo-Farm A0CryoFarm (MF-Modell), MF-Kryo-Farmen: %d" % nfarm)
