"""wz2120bodies.py OUT - Wunsch 17.11. 20:12/20:16 ("diesen Body auch reinnehmen", WZ2120-Mod) + 22:42 ("alles, was sonst noch offen ist,
selbstaendig machen"): alle 31 neuen WZ2120-Ruempfe (22:51 "alle diese Ruempfe uebernehmen"); die WZ2120-Fassungen
von Viper/Cobra/Python/Bug/Scorpion/Mantis/Leopard/Panther/Tiger/Dragon heissen "... II", damit es keine doppelten Namen gibt.
 - Modelle aus /home/claude/ext/wz2120/x (vom Nutzer geladen), halbe Groesse wie alle Bauteile, als PIE 3 (UV 0..1), eigene Texturseiten
   page-1340.. (keine Namensgleichheit mit unseren Seiten)
 - Werte aus WZ2120 (Lebenspunkte, Gewicht, Kosten, Panzerung), Anbauteile der Antriebe von unserem Rumpf derselben Groesse
 - Forschung "Alternative Hulls I" (leichte, nach Cobra) und "Alternative Hulls II" (schwere, nach Python); in der Kampagne freigegeben."""
import sys, os, json, copy, shutil

OUT = sys.argv[1]
SRC = "/home/claude/ext/wz2120/x"
BD = os.path.join(OUT, "components", "bodies"); TP = os.path.join(OUT, "texpages"); ST = os.path.join(OUT, "stats")
SCALE = 0.5
PICK = {   # id: (neuer Name, Stufe) - (22:51) "alle diese Ruempfe in den Mod uebernehmen"; doppelte Namen bekommen "II"
    "Body1UPG": ("Resurgence", 1), "Body18REC": ("Viper II", 1), "Body19REC": ("Cobra II", 1), "Body20ABT": ("Python II", 1),
    "Body15ABT": ("Bug II", 1), "Body16MBT": ("Scorpion II", 1), "Body17SUP": ("Mantis II", 1), "Body21SUP": ("Leopard II", 1),
    "Body22SUPP": ("Panther II", 1), "Body23REC": ("Tiger II", 1), "Body24DKL": ("Dark Lizard", 1), "Body3ALT": ("Wyrmling", 1),
    "Body4UPG": ("Stingray", 1), "Body15ABTT": ("BumbleBee", 1), "Body3SUP": ("Shark", 1),
    "Body7ALT": ("Salamander", 1), "Body8UPG": ("MantisB", 1), "Body16MBTT": ("Dolichovespula", 1), "Body7SUPP": ("HammerHead", 1),
    "Body25DKD": ("Nightmare Drake", 2), "Body11UPG": ("Armageddon", 2), "Body26SUP": ("Titanium Diamond", 2), "Body27SUP": ("Mass Hornet", 2),
    "Body28SUP": ("Revenge", 2), "GunshipBody": ("Gunship", 2), "Body13ABT": ("Dragon II", 2), "Body10ALT": ("Komodo Dragon", 2),
    "Body12UPG": ("Raymantis", 2), "Body17SUUP": ("GiGaHornet", 2), "Body10REC": ("SharkWhale", 2), "Body12SUPP": ("BlueWhale", 2)}
ALIAS = {"page-10-labratories.png": "page-10-laboratories.png"}   # Tippfehler im WZ2120-Modell (Dragon)
TEMPLATE = {"LIGHT": "Body1REC", "MEDIUM": "Body5REC", "HEAVY": "Body11ABT", "SUPER HEAVY": "Body13SUP"}

def find_ci(folder, name):
    for f in os.listdir(folder):
        if f.lower() == name.lower(): return os.path.join(folder, f)
    return None

def opaque_page(path):
    """(19.11. 15:17 "Der Einheiteneditor funktioniert grafisch nicht richtig") Die WZ2120-Seiten haben leere Bereiche mit Alpha 0.
    Die Engine verwirft Bildpunkte mit Alpha <= 0.5 (alphaTest) - an den Raendern der UV-Inseln mischt die Filterung (Mipmaps) diese
    leeren Texel hinein, dadurch bekamen die Ruempfe ausgefranste, treppenartige Loecher (Bug II, Viper II). Seite deckend machen und
    die Farben der Inseln in die leeren Bereiche hineinziehen (naechster deckender Texel), damit auch kleine Mipmaps keine schwarzen
    Raender bekommen."""
    import numpy as np
    from PIL import Image
    from scipy import ndimage as ndi
    im = Image.open(path)
    if im.mode not in ("RGBA", "LA", "P"):
        return
    a = np.array(im.convert("RGBA"))
    holes = a[..., 3] <= 127
    if not holes.any():
        return
    _, (iy, ix) = ndi.distance_transform_edt(holes, return_indices=True)
    a[..., :3] = a[iy, ix, :3]
    a[..., 3] = 255
    Image.fromarray(a, "RGBA").save(path)


page_map = {}
next_no = [1340]
def map_page(name):
    if name in page_map: return page_map[name]
    src = find_ci(os.path.join(SRC, "texpages"), name)
    if src is None and name in ALIAS:
        src = find_ci("/home/claude/w/tex/texpages", ALIAS[name]) or find_ci(os.path.join(SRC, "texpages"), ALIAS[name])
    if src is None: return None
    new = "page-%d-w2-%s" % (next_no[0], name[5:] if name.startswith("page-") else name)
    next_no[0] += 1
    shutil.copyfile(src, os.path.join(TP, new))
    opaque_page(os.path.join(TP, new))
    base = os.path.splitext(name)[0]
    for suf in ("_tcmask.png", "_nm.png", "_sm.png"):
        extra = find_ci(os.path.join(SRC, "texpages"), base + suf)
        if extra: shutil.copyfile(extra, os.path.join(TP, os.path.splitext(new)[0] + suf))
    page_map[name] = new
    return new

def convert(model):
    src = find_ci(os.path.join(SRC, "components", "bodies"), model)
    if src is None: return None
    L = open(src, encoding="latin-1").read().replace("\r", "").split("\n")
    ver, tw, th, page = 3, 256.0, 256.0, None
    out, mode = [], 0
    for l in L:
        t = l.split()
        if not t: continue
        if t[0] == "PIE": ver = int(t[1]); out.append("PIE 3"); continue
        if t[0] == "TEXTURE":
            page = map_page(t[2])
            if page is None: return None
            if len(t) >= 5 and float(t[3]) > 0: tw, th = float(t[3]), float(t[4])
            out.append("TEXTURE 0 %s 0 0" % page); continue
        if t[0] in ("TCMASK", "NORMALMAP", "SPECULARMAP"): continue   # Masken folgen dem Seitennamen
        if t[0] == "POINTS": mode = 1; out.append(l.strip()); continue
        if t[0] == "POLYGONS": mode = 2; out.append(l.strip()); continue
        if t[0] == "CONNECTORS": mode = 3; out.append(l.strip()); continue
        if t[0] in ("LEVEL", "LEVELS", "TYPE", "INTERPOLATE", "NORMALS", "ANIMOBJECT"):
            mode = 0 if t[0] != "LEVEL" else 0
            out.append(l.strip()); continue
        if mode == 1 and len(t) == 3:
            out.append("\t%.3f %.3f %.3f" % tuple(float(v) * SCALE for v in t)); continue
        if mode == 3 and len(t) == 3:
            out.append("\t%.3f %.3f %.3f" % tuple(float(v) * SCALE for v in t)); continue
        if mode == 2:
            fl = int(t[0], 16); n = int(t[1]); rest = t[2 + n:]
            anim = []
            if fl & 0x4000: anim, rest = rest[:4], rest[4:]
            uv = [float(x) for x in rest[:2 * n]]
            if ver < 3:
                uv = [uv[k] / (tw if k % 2 == 0 else th) for k in range(len(uv))]
                if anim: anim = [anim[0], anim[1], "%.6f" % (float(anim[2]) / tw), "%.6f" % (float(anim[3]) / th)]
            out.append("\t" + " ".join(t[:2 + n] + anim + ["%.6f" % x for x in uv])); continue
        out.append(l.strip())
    name = "w2_" + model.lower()
    open(os.path.join(BD, name), "w", encoding="latin-1", newline="\n").write("\n".join(out) + "\n")
    return name

J = lambda n: json.load(open(os.path.join(ST, n + ".json"), encoding="utf-8"))
def W(n, d): json.dump(d, open(os.path.join(ST, n + ".json"), "w", encoding="utf-8"), indent="\t", sort_keys=True)
B, R = J("body"), J("research")
WB = json.load(open(os.path.join(SRC, "stats", "body.json"), encoding="utf-8"))
made = {1: [], 2: []}
for bid, (nm, tier) in PICK.items():
    if bid not in WB or bid in B: continue
    w = WB[bid]
    mdl = convert(w["model"])
    if mdl is None:
        print("  fehlt:", bid, w.get("model")); continue
    size = w.get("size", "LIGHT")
    base = copy.deepcopy(B.get(TEMPLATE.get(size, "Body5REC"), B["Body5REC"]))
    for k in ("hitpoints", "weight", "buildPower", "buildPoints", "armourKinetic", "armourHeat", "powerOutput", "weaponSlots", "size"):
        if k in w: base[k] = w[k]
    base.update({"id": bid, "name": nm, "model": mdl, "designable": 1})
    B[bid] = base
    made[tier].append(bid)
pre1 = [x for x in ("R-Vehicle-Body05", "R-Vehicle-Body01") if x in R][:1]
pre2 = [x for x in ("R-Vehicle-Body11", "R-Vehicle-Body05") if x in R][:1]
R["R-Vehicle-AltHulls1"] = {"iconID": "IMAGE_RES_DROIDTECH", "id": "R-Vehicle-AltHulls1", "name": "Alternative Hulls I", "requiredResearch": pre1,
                            "researchPoints": 1800, "researchPower": 120, "resultComponents": made[1], "statID": made[1][0] if made[1] else ""}
R["R-Vehicle-AltHulls2"] = {"iconID": "IMAGE_RES_DROIDTECH", "id": "R-Vehicle-AltHulls2", "name": "Alternative Hulls II", "requiredResearch": pre2,
                            "researchPoints": 4200, "researchPower": 300, "resultComponents": made[2], "statID": made[2][0] if made[2] else ""}
W("body", B); W("research", R)
M = os.path.join(OUT, "script", "modsetup.js")
js = open(M, encoding="utf-8").read()
add = "".join('\ttry { enableResearch("%s", P); } catch (e) {}   // WZ2120-Ruempfe (17.11.)\n' % r for r in ("R-Vehicle-AltHulls1", "R-Vehicle-AltHulls2"))
js = js.replace("function modSetupPlayer(P)\n{\n", "function modSetupPlayer(P)\n{\n" + add, 1)
open(M, "w", encoding="utf-8").write(js)
print("WZ2120-Ruempfe: %d leichte/mittlere (%s), %d schwere (%s); Texturseiten %s" % (len(made[1]), ", ".join(made[1]), len(made[2]), ", ".join(made[2]), ", ".join(sorted(page_map.values()))))
