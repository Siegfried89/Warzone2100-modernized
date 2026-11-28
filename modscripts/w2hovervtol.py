"""w2hovervtol.py OUT - (Wunsch 22.11. 20:01 "Natuerlich sollten die ihre VTOLs und Hover-Antriebe oder Modelle dafuer haben"): Die 31
WZ2120-Rumpfe (wz2120bodies.py) bekommen fuer Luftkissen (hover01) und Senkrechtstarter (V-Tol) die Anbauteile, die WZ2120 jedem Rumpf
eigens zuordnet (hover-base-*/hover-rudder-*, vtol-*) - bisher trugen sie die Teile unseres Rumpfs derselben Gewichtsklasse.
Modelle aus /home/claude/ext/wz2120/x/components/prop (vom Nutzer geladen), halbe Groesse wie alle Bauteile, als PIE 3; ihre Texturen sind
die Vanilla-Seiten page-15-droid-hubs / page-16-droid-drives (keine neuen Seiten). Teile, die es schon im Paket gibt (Vanilla-Namen),
werden unveraendert benutzt. NACH wz2120bodies.py.   w2hovervtol.py OUT"""
import sys, os, json

OUT = sys.argv[1]
SRC = "/home/claude/ext/wz2120/x"
PR = os.path.join(OUT, "components", "prop")
SCALE = 0.5
KEYS = ("hover01", "V-Tol")

def find_ci(folder, name):
    for f in os.listdir(folder):
        if f.lower() == name.lower(): return os.path.join(folder, f)
    return None

def convert(model):
    """WZ2120-Anbauteil -> components/prop/w2_<name> (PIE 3, halbe Groesse, UV 0..1)"""
    src = find_ci(os.path.join(SRC, "components", "prop"), model)
    if src is None: return None
    L = open(src, encoding="latin-1").read().replace("\r", "").split("\n")
    ver, tw, th = 3, 256.0, 256.0
    out, mode = [], 0
    for l in L:
        t = l.split()
        if not t: continue
        if t[0] == "PIE": ver = int(t[1]); out.append("PIE 3"); continue
        if t[0] == "TEXTURE":
            if not os.path.exists(os.path.join(OUT, "texpages", t[2])) and not os.path.exists(os.path.join("/tmp/claude-0/cmp/base/texpages", t[2])):
                return None
            if len(t) >= 5 and float(t[3]) > 0: tw, th = float(t[3]), float(t[4])
            out.append("TEXTURE 0 %s 0 0" % t[2]); continue
        if t[0] in ("TCMASK", "NORMALMAP", "SPECULARMAP"): continue   # Masken folgen dem Seitennamen
        if t[0] == "POINTS": mode = 1; out.append(l.strip()); continue
        if t[0] == "POLYGONS": mode = 2; out.append(l.strip()); continue
        if t[0] == "CONNECTORS": mode = 3; out.append(l.strip()); continue
        if t[0] in ("LEVEL", "LEVELS", "TYPE", "INTERPOLATE", "NORMALS", "ANIMOBJECT"):
            mode = 0; out.append(l.strip()); continue
        if mode in (1, 3) and len(t) == 3:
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
    open(os.path.join(PR, name), "w", encoding="latin-1", newline="\n").write("\n".join(out) + "\n")
    return name

sp = os.path.join(OUT, "stats", "body.json")
B = json.load(open(sp, encoding="utf-8"))
WB = json.load(open(os.path.join(SRC, "stats", "body.json"), encoding="utf-8"))
ours = {f.lower() for f in os.listdir(PR)}
cache, nb, missing = {}, 0, []
for bid in sorted(B):
    if not B[bid].get("model", "").startswith("w2_") or bid not in WB: continue
    wpm = WB[bid].get("propulsionExtraModels") or {}
    pm = B[bid].setdefault("propulsionExtraModels", {})
    changed = False
    for key in KEYS:
        if key not in wpm: continue
        slots = dict(pm.get(key) or {})   # z. B. den Duesenstrahl ("moving") der Klasse behalten, wenn WZ2120 keinen eigenen hat
        for slot, f in wpm[key].items():
            if f.lower() in ours:
                slots[slot] = f.lower()
                continue
            if f not in cache: cache[f] = convert(f)
            if cache[f] is None: missing.append(f); slots = None; break
            slots[slot] = cache[f]
        if slots:
            pm[key] = slots; changed = True
    nb += changed
json.dump(B, open(sp, "w", encoding="utf-8"), indent="\t", sort_keys=True)
print("WZ2120-Luftkissen/VTOL: %d Rumpfe, %d Modelle uebernommen%s" % (nb, sum(1 for v in cache.values() if v),
      (", fehlen: " + ", ".join(sorted(set(missing)))) if missing else ""))
