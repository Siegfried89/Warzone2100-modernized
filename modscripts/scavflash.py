"""scavflash.py OUT - (Wunsch 26.11.)
 1. "Es gibt bei manchen Scavenger-Einheiten (Trike zum Beispiel) kein sichtbares Muendungsfeuer. Alle ueberpruefen."
    Trike, Buggy und Jeep haben ihr MG im Rumpfmodell eingebaut (Waffe ohne eigenes Modell) und ihre Vanilla-Rumpfmodelle keinen
    Anschluss - die Engine zeichnete darum weder Waffe noch Muendungsfeuer. Hier bekommen extrike.pie, exbuggy.pie und exjeep.pie
    (Kopie des Vanilla-Modells) einen Anschluss genau an der Laufmuendung; die Engine (component.cpp, seit 26.11.) zeichnet fuer
    eingebaute Waffen das Muendungsfeuer an diesem Anschluss (auch Van, Schienenbus, Schuetzenpanzer, MG-Flachwagen).
 2. "Die Scav-Busse und Feuerwehren haben Darstellungsprobleme mit ihren Waffen (kleine Kanonen zum Beispiel). Sie sehen gar nicht
    lang aus wie bei der Projekt-Fraktion." Die Bus-Kanone (BabaBusCannon, Bus und Feuerwehr) zeigte das halb so grosse Mod-Modell
    GNLCAN.pie (fuer die verkleinerten Mod-Panzer) auf dem Vanilla-grossen Bus. Jetzt das Vanilla-grosse gnlcan_scav.pie (wie
    "BusCannon"). Ebenso das MG des Scav-Hubschraubers (MG1-VTOL-SCAVS): Vanilla-grosses gnlmg1_scav.pie.
 3. (27.11.) Alle Rumpfe mit diesen drei Modellen (auch die Scav-Fassungen Body1REC/2SUP/3MBT/4ABT-Scav) bekommen "hiddenWeapons":
    kein sichtbares MG mehr (die Engine zeichnete es am neuen Anschluss), nur das Muendungsfeuer.
NACH allen Waffen-Skripten (vor arty.py egal - die Bus-Kanone hat keine Steilfeuer-Fassung)."""
import sys, os, json, shutil

OUT = sys.argv[1]
HERE = os.path.dirname(os.path.abspath(__file__))
VAN = [os.path.join(HERE, "base"), os.path.join(HERE, "mp"), "/tmp/claude-0/cmp/base"]
BD = os.path.join(OUT, "components", "bodies")
WD = os.path.join(OUT, "components", "weapons")

# Muendung je Rumpf (Anschluss im PIE-Dateiformat: x, Tiefe (vorn negativ), Hoehe) - aus den Modellpunkten (Laufspitze vorn oben)
MUZZLE = {
    "extrike.pie": (0, -4, 22),
    "exbuggy.pie": (0, -5, 20),
    "exjeep.pie": (0, -9, 30),
}


def vanilla(sub, name):
    for b in VAN:
        d = os.path.join(b, "components", sub)
        if not os.path.isdir(d):
            continue
        for f in os.listdir(d):
            if f.lower() == name.lower():
                return os.path.join(d, f)
    raise SystemExit("scavflash: Vanilla-Modell fehlt: " + name)


def existing(d, name):
    if os.path.isdir(d):
        for f in os.listdir(d):
            if f.lower() == name.lower():
                return os.path.join(d, f)
    return None


n = 0
for name, (x, y, z) in MUZZLE.items():
    src = existing(BD, name) or vanilla("bodies", name)
    L = open(src, encoding="latin-1").read().replace("\r", "").split("\n")
    # alte Anschluesse (falls schon vorhanden) ersetzen
    out = []
    skip = 0
    for l in L:
        if skip:
            skip -= 1
            continue
        if l.startswith("CONNECTORS"):
            skip = int(l.split()[1])
            continue
        out.append(l)
    while out and out[-1].strip() == "":
        out.pop()
    out += ["CONNECTORS 1", "\t%d %d %d" % (x, y, z), ""]
    dst = os.path.join(BD, name)
    if existing(BD, name) and existing(BD, name) != dst:
        os.remove(existing(BD, name))
    open(dst, "w", encoding="latin-1", newline="").write("\n".join(out))
    n += 1

# (Wunsch 27.11. "die Scav Fahrzeuge haben sichtbare MGs.... das war nie so. warum jetzt? weg damit"): dieselben Modelle tragen auch die
# Scav-Fassungen der Spieler-Rumpfe (sc_pre.py: Body1REC-Scav = Buggy, Body2SUP/3MBT-Scav = Jeep, Body4ABT-Scav = Trike) - deren
# Waffen (z. B. MG1Mk1) haben ein eigenes Modell, das die Engine seit dem neuen Anschluss dort zeichnete. "hiddenWeapons": die Engine
# zeichnet auf diesen Rumpfen nie ein Waffen-/Halterungsmodell, nur das Muendungsfeuer am Anschluss (wie vorher: Waffe unsichtbar).
bp = os.path.join(OUT, "stats", "body.json")
Bd = json.load(open(bp, encoding="utf-8"))
nh = 0
for k, v in Bd.items():
    if isinstance(v, dict) and str(v.get("model", "")).lower() in MUZZLE:
        v["hiddenWeapons"] = True
        nh += 1
json.dump(Bd, open(bp, "w", encoding="utf-8"), indent=4, sort_keys=True, ensure_ascii=False)
print("Eingebaute Waffen: %d Rumpfe zeigen kein Waffenmodell (hiddenWeapons)" % nh)

wp = os.path.join(OUT, "stats", "weapons.json")
W = json.load(open(wp, encoding="utf-8"))
if "BabaBusCannon" in W:
    W["BabaBusCannon"]["model"] = "GNLCAN_scav.pie"
if "MG1-VTOL-SCAVS" in W:
    if existing(WD, "gnlmg1_scav.pie") is None:
        shutil.copy(vanilla("weapons", "gnlmg1.pie"), os.path.join(WD, "gnlmg1_scav.pie"))
    W["MG1-VTOL-SCAVS"]["model"] = "gnlmg1_scav.pie"
if existing(WD, "gnlcan_scav.pie") is None:
    shutil.copy(vanilla("weapons", "gnlcan.pie"), os.path.join(WD, "gnlcan_scav.pie"))
json.dump(W, open(wp, "w", encoding="utf-8"), indent=4, sort_keys=True, ensure_ascii=False)
print("Muendungsfeuer: %d Rumpfmodelle mit Anschluss an der Laufmuendung; Bus-Kanone und Scav-Hubschrauber-MG in Vanilla-Groesse" % n)
