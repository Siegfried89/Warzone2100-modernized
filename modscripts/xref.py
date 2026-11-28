"""xref.py OUT - Querverweis-Pruefung des Mod-Pakets (18.11., "alles perfekt"): findet Verweise ins Leere, bevor das Spiel sie als
Ladefehler, unsichtbares Modell oder stummen Ton zeigt.
 - Stats: Modelle (Rumpf, Antrieb, Waffe, Sensor, Bauturm, Reparatur, ECM, Bauwerk, Merkmal) vorhanden?
 - Vorlagen: Teile vorhanden? Forschung: Ergebnisse und Voraussetzungen vorhanden?
 - Waffen-Toene (weaponWav/explosionWav) vorhanden?
 - jedes Modell: Texturseite vorhanden?
Gesucht wird im Paket und in den Original-Daten (base, mp), wie im Spiel. Ausgabe: Liste der Fehler (nur melden, nichts aendern)."""
import sys, os, json, re

OUT = sys.argv[1]
ROOTS = [OUT, "/tmp/claude-0/cmp/mp", "/tmp/claude-0/cmp/base"]

files = {}
paths = set()   # (27.11.) relative Pfade, fuer Modelle zaehlt der Ordner
for r in ROOTS:
    for root, _, fs in os.walk(r):
        for f in fs:
            files.setdefault(f.lower(), os.path.join(root, f))
            paths.add(os.path.relpath(os.path.join(root, f), r).replace(os.sep, "/").lower())

# (27.11., Log "Could not find: modsearchlamp.pie"): die Engine sucht Modelle nur in diesen Ordnern (imdload.cpp modelGet) -
# ein Modell in einem anderen Ordner (z. B. components/sensors/) gilt im Spiel als fehlend
MODEL_DIRS = ("structs/", "misc/", "effects/", "components/prop/", "components/weapons/", "components/bodies/", "features/",
              "misc/micnum/", "misc/minum/", "misc/mivnum/", "misc/researchimds/")


def has(name):
    if name is None:
        return False
    n = name.lower()
    if n.endswith(".pie"):
        return any(d + n in paths for d in MODEL_DIRS)
    # (22.11.) Texturseiten duerfen als .ktx2 vorliegen (ktx2pack.py) - die Engine sucht zu "x.png" auch "x.ktx2"
    return n in files or (n.endswith(".png") and n[:-4] + ".ktx2" in files)


def J(n):
    p = os.path.join(OUT, "stats", n + ".json")
    if not os.path.exists(p):
        for r in ROOTS[1:]:
            q = os.path.join(r, "stats", n + ".json")
            if os.path.exists(q): p = q; break
    return json.load(open(p, encoding="utf-8")) if os.path.exists(p) else {}


err = []
def chk(kind, obj, key, name):
    if isinstance(name, str) and name and name != "0" and not has(name):
        err.append("%s %s: %s fehlt (%s)" % (kind, obj, key, name))

B, P, W, S, F = J("body"), J("propulsion"), J("weapons"), J("structure"), J("features")
SE, EC, CO, RE = J("sensor"), J("ecm"), J("construction"), J("repair")
T, R = J("templates"), J("research")
for k, v in B.items():
    if isinstance(v, dict): chk("Rumpf", k, "model", v.get("model"))
for k, v in P.items():
    if isinstance(v, dict): chk("Antrieb", k, "model", v.get("model"))
for k, v in W.items():
    if not isinstance(v, dict): continue
    for key in ("model", "mountModel", "muzzleGfx", "flightGfx", "hitGfx", "missGfx", "waterGfx", "trailGfx"):
        chk("Waffe", k, key, v.get(key))
    for key in ("weaponWav", "explosionWav"):
        nm = v.get(key)
        if isinstance(nm, str) and nm not in ("-1", "") and not has(nm): err.append("Waffe %s: Ton %s fehlt (%s)" % (k, key, nm))
for D, kind in ((SE, "Sensor"), (EC, "ECM"), (CO, "Bauturm"), (RE, "Reparatur")):
    for k, v in D.items():
        if not isinstance(v, dict): continue
        for key in ("sensorModel", "mountModel", "model"):
            chk(kind, k, key, v.get(key))
for k, v in S.items():
    if not isinstance(v, dict): continue
    for m in v.get("structureModel", []) or []: chk("Bauwerk", k, "structureModel", m)
    chk("Bauwerk", k, "baseModel", v.get("baseModel"))
    for w in v.get("weapons", []) or []:
        if w not in W: err.append("Bauwerk %s: Waffe %s unbekannt" % (k, w))
    for key, D in (("sensorID", SE), ("ecmID", EC)):
        if v.get(key) and v[key] not in D: err.append("Bauwerk %s: %s %s unbekannt" % (k, key, v[key]))
for k, v in F.items():
    if isinstance(v, dict): chk("Merkmal", k, "model", v.get("model"))
comp = {"body": B, "propulsion": P, "construct": CO, "repair": RE, "sensor": SE, "ecm": EC}
for k, v in T.items():
    if not isinstance(v, dict): continue
    for key, D in comp.items():
        if v.get(key) and v[key] not in D and v[key] not in ("ZNULL" + key.upper(),):
            if not str(v[key]).startswith("ZNULL"): err.append("Vorlage %s: %s %s unbekannt" % (k, key, v[key]))
    for w in v.get("weapons", []) or []:
        if w not in W: err.append("Vorlage %s: Waffe %s unbekannt" % (k, w))
allcomp = set(B) | set(P) | set(W) | set(SE) | set(EC) | set(CO) | set(RE) | set(J("brain"))
for k, v in R.items():
    if not isinstance(v, dict): continue
    for s in v.get("resultStructures", []) or []:
        if s not in S: err.append("Forschung %s: Bauwerk %s unbekannt" % (k, s))
    for c in v.get("resultComponents", []) or []:
        if c not in allcomp: err.append("Forschung %s: Teil %s unbekannt" % (k, c))
    for q in v.get("requiredResearch", []) or []:
        if q not in R: err.append("Forschung %s: Voraussetzung %s unbekannt" % (k, q))
# Texturseiten der Modelle im Paket
for root, _, fs in os.walk(OUT):
    for f in fs:
        if not f.lower().endswith(".pie"): continue
        p = os.path.join(root, f)
        for l in open(p, encoding="latin-1").read().split("\n")[:6]:
            t = l.split()
            if t and t[0] == "TEXTURE" and len(t) >= 3 and not has(t[2]):
                err.append("Modell %s: Texturseite %s fehlt" % (os.path.relpath(p, OUT), t[2]))
            if t and t[0] in ("NORMALMAP", "SPECULARMAP") and len(t) >= 3 and not has(t[2]):
                err.append("Modell %s: %s %s fehlt" % (os.path.relpath(p, OUT), t[0], t[2]))
# (27.11.) Modelle im Paket, die in keinem Suchordner der Engine liegen
for root, _, fs in os.walk(OUT):
    for f in fs:
        if f.lower().endswith(".pie"):
            rel = os.path.relpath(os.path.join(root, f), OUT).replace(os.sep, "/").lower()
            if not any(rel == d + f.lower() for d in MODEL_DIRS):
                err.append("Modell %s: liegt in keinem Ordner, den das Spiel durchsucht" % rel)
seen = set(); out = []
for e in err:
    if e not in seen: seen.add(e); out.append(e)
print("Querverweise: %d Fehler" % len(out))
for e in out[:400]: print("  " + e)
