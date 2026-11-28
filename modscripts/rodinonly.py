"""rodinonly.py OUT - (Wunsch 23.11. 23:24 "Die Scav-Infanterie (MG) ist jetzt wieder die mit Schulterplatten? Bitte NUR noch die neuen
Rodin-Modelle nehmen. Die alten sind RAUS. Die haben wir nur noch fuer die Animationen gebraucht. Die Frisur noch als Referenz erinnern,
speichern musst du die aber nicht mehr."):
 - Alle Scavenger-Infanterie-Koerper (B1BaBa*) zeigen das Rodin-Modell: Gewehr = exbloke3d.pie, Panzerfaust = exbloke3drpg.pie. Die
   Modell-Leiter der Fabrik (Punk, Wildmane, Sunpunk, Marauder, Spikeguard, Dread ...) wuerfelt weiter Rang und Namen, aber kein altes
   Modell mehr; alle "alternativeModels" (zufaellige alte Modelle je Einheit) fallen weg.
 - Die alten Infanterie-Modelle mit ihren Lauf-/Schuss-Animationen und die Texturseiten, auf die sonst nichts mehr verweist, fliegen aus
   dem Paket (auch ihre Fern-Sprites in stats/impostors.json). Vorher landet eine Kopie als Referenz (Frisuren, Schulterplatten) in
   /home/claude/w/archiv/alte_scavs/ - nur lokal, nicht im Paket.
GANZ AM ENDE (nach scavcampaign.py und lowpolydefault.py, vor scavfactory.py/clean.py).   rodinonly.py OUT"""
import sys, os, re, json, glob, shutil

OUT = sys.argv[1]
REF = "/home/claude/w/archiv/alte_scavs"
BD = os.path.join(OUT, "components", "bodies")
TP = os.path.join(OUT, "texpages")
RIFLE, RPG = "exbloke3d.pie", "exbloke3drpg.pie"
KEEP_BODIES = {"B1BaBaScav01", "B1BaBaScavRPG01"}   # schon Rodin

bp = os.path.join(OUT, "stats", "body.json")
B = json.load(open(bp, encoding="utf-8"))
T = json.load(open(os.path.join(OUT, "stats", "templates.json"), encoding="utf-8"))
rpg_bodies = {t.get("body") for t in T.values() if isinstance(t, dict) and any(w in ("BabaBB", "BabaRPG") for w in t.get("weapons", []))}
changed = []
for k, v in B.items():
    if not k.startswith("B1BaBa") or not isinstance(v, dict):
        continue
    if v.pop("alternativeModels", None) is not None:
        changed.append(k + " (ohne Zufallsmodelle)")
    if k in KEEP_BODIES:
        continue
    want = RPG if (k in rpg_bodies or re.search(r"(DreadB|SunB|VestSB|RPG)", k)) else RIFLE
    if v.get("model") != want:
        v["model"] = want
        changed.append(k)
json.dump(B, open(bp, "w", encoding="utf-8"), indent="\t", sort_keys=True)

# alles, worauf Werte und Modelle noch verweisen
refs = set()
for f in glob.glob(os.path.join(OUT, "stats", "*.json")):
    if os.path.basename(f) == "impostors.json":
        continue
    refs |= {m.lower() for m in re.findall(r'"([^"]+\.pie)"', open(f, encoding="utf-8").read())}
DIRS = [os.path.join(OUT, d) for d in ("components/bodies", "components/weapons", "components/prop", "structs", "features", "effects", "misc")]
for s in glob.glob(os.path.join(OUT, "script", "**", "*.js"), recursive=True) + glob.glob(os.path.join(OUT, "multiplay", "**", "*.js"), recursive=True):
    refs |= {m.lower() for m in re.findall(r'["\']([A-Za-z0-9_\-]+\.pie)["\']', open(s, encoding="utf-8", errors="replace").read())}


def pie_refs(path):
    out = set()
    for line in open(path, encoding="latin-1"):
        t = line.split()
        if len(t) >= 3 and t[0] == "EVENT":
            out.add(t[2].lower())
    return out


# alte Infanterie-Modelle: exbloke*/runanim*/fireknee* ohne Verweis (Ereignisse der verbliebenen Modelle zaehlen mit)
pat = re.compile(r"^(exbloke|runanim|fireknee|flamfall)", re.I)
cand = {os.path.basename(p).lower(): p for p in glob.glob(os.path.join(BD, "*.pie")) if pat.match(os.path.basename(p))}
alive = {n for n in cand if n in refs}
changed_alive = True
while changed_alive:   # Ereignis-Ketten (Koerper -> Lauf-/Schuss-Animation -> Ziel-Varianten)
    changed_alive = False
    for n in list(alive):
        for r in pie_refs(cand[n]):
            if r in cand and r not in alive:
                alive.add(r); changed_alive = True
# Ziel-/Knie-/Schulter-Varianten haengen am Namen der Schuss-Animation (Engine modShapeVariant), nicht an Ereignissen
for n in list(cand):
    m = re.match(r"^(.*)-(aim|kneel|shoulder)\.pie$", n)
    if m and (m.group(1) + ".pie") in alive:
        alive.add(n)
dead = sorted(set(cand) - alive)

# Referenz-Kopie (Frisuren, Schulterplatten) vor dem Loeschen
os.makedirs(REF, exist_ok=True)
pages = set()
for n in dead:
    shutil.copyfile(cand[n], os.path.join(REF, n))
    for line in open(cand[n], encoding="latin-1"):
        t = line.split()
        if len(t) >= 3 and t[0] in ("TEXTURE", "NORMALMAP", "SPECULARMAP"):
            pages.add(t[2].lower())
for n in dead:
    os.remove(cand[n])

# Texturseiten, auf die jetzt nichts mehr verweist
used = set()
for d in DIRS:
    for f in glob.glob(os.path.join(d, "**", "*.pie"), recursive=True):
        for line in open(f, encoding="latin-1"):
            t = line.split()
            if len(t) >= 3 and t[0] in ("TEXTURE", "NORMALMAP", "SPECULARMAP", "TCMASK"):
                used.add(t[2].lower())
gone_pages = []
for pg in sorted(pages - used):
    stem = pg[:-4] if pg.endswith(".png") else pg
    for ext in (".png", ".ktx2", "_tcmask.png", "_tcmask.ktx2"):
        f = os.path.join(TP, stem + ext)
        for real in glob.glob(f) + [os.path.join(TP, x) for x in os.listdir(TP) if x.lower() == (stem + ext).lower()]:
            if os.path.exists(real):
                src = "/home/claude/w/cache_preinf/texpages/" + os.path.basename(real)
                if os.path.exists(src) and not os.path.exists(os.path.join(REF, os.path.basename(real))):
                    shutil.copyfile(src, os.path.join(REF, os.path.basename(real)))
                os.remove(real); gone_pages.append(os.path.basename(real))

# Fern-Sprites der geloeschten Modelle
ip = os.path.join(OUT, "stats", "impostors.json")
nimp = 0
if os.path.exists(ip):
    J = json.load(open(ip, encoding="utf-8"))
    units = J.get("units", {})
    for key in list(units):
        if key.split("|")[0].lower() in dead:
            imp = units[key].get("pie")
            for d in DIRS:
                f = os.path.join(d, imp) if imp else None
                if f and os.path.exists(f): os.remove(f)
            del units[key]; nimp += 1
    json.dump(J, open(ip, "w", encoding="utf-8"), indent="\t", sort_keys=True)

print("Nur Rodin-Infanterie: %d Scav-Koerper umgestellt (%s); %d alte Modelle raus, %d Texturseiten raus, %d Fern-Sprites raus; "
      "Referenz in %s" % (len(changed), ", ".join(changed), len(dead), len(gone_pages), nimp, REF))
