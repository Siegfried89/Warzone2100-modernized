"""arty.py OUT - Steilfeuermodus (Wunsch 14.11., Punkt 21; 19.11. 19:43 / 20:14 / 22:33): zu jeder geeigneten Bodenwaffe eine zweite
Fassung "<ID>_ARTY". Die Engine (src/modarty.cpp) tauscht im Steilfeuermodus die Waffe gegen diese Fassung: Bogenschuss (indirekt), Rohr
steil, sehr grosse Reichweite, stark verminderte Feuerfolge, mehr Streuung; die Einheit steht dabei still. Gleiches Modell, gleiche
sichtbare Geschosse.

(22:33 "eine prozentuale Erhoehung fuer den Feuermodus generell ... die prozentuale Erhoehung des Panzers ist gut. Diesen Prozentanteil
fuer alle"): die Reichweite ist jetzt fuer ALLE Waffen Grundreichweite x ARTY_FACTOR - der Faktor der Panzer-Kanone (leichte/mittlere
Kanone: 480 -> 12544 = 98 Felder wie die Archangel, also 2613 %). Und der Modus gibt es fuer alle bodengebundenen Einheiten mit Waffe
(Panzer, Battle Mechs, Cyborgs, Infanterie, Schiffe) - ausser bei Waffen, mit denen ein Bogenschuss keinen Sinn ergibt:
Flammenwerfer, reine Flak, Flieger-Waffen, Bomben, Laser-Satellit, Nexus-/Befehls-Waffen, Atomraketen; echte Artillerie (schon im
Bogen mit grosser Reichweite: Moerser, Haubitzen, indirekte Waffen ab 1100) bleibt wie sie ist. Laeuft NACH allen Waffen-Skripten (auch Mechs, Schiffe, Infanterie)."""
import sys, os, json, copy
OUT = sys.argv[1]
ST = os.path.join(OUT, "stats")
P = os.path.join(ST, "weapons.json")
w = json.load(open(P, encoding="utf-8"))

ARTY_FACTOR = 12544.0 / 480.0          # Prozentsatz der Panzer-Kanone (Wunsch 20:14: 98 Felder wie die Archangel)
MAX_RANGE = 32000                       # Sicherheitsgrenze (grosse Karten haben 250 Felder)
SKIP_SUBCLASS = {"FLAME", "LAS_SAT", "ELECTRONIC", "COMMAND", "BOMB", "MORTARS", "HOWITZERS"}   # Moerser/Haubitzen sind schon Artillerie
SKIP_ID = ("Nuke", "LasSat", "_ARTY")


def load(name):
    try:
        return json.load(open(os.path.join(ST, name), encoding="utf-8"))
    except Exception:
        return {}


# Waffen, die nur auf Gebaeuden sitzen (Stellungen, Tuerme), brauchen keine Fassung
used_by_units = set()
for t in load("templates.json").values():
    for x in (t.get("weapons") or []):
        used_by_units.add(x)
used_by_structs = set()
for st in load("structure.json").values():
    for x in (st.get("weapons") or []):
        used_by_structs.add(x)


def flags_of(v):
    f = v.get("flags", [])
    return set(f if isinstance(f, list) else [f]) if f else set()


n = 0
skipped = 0
for k in sorted(list(w.keys())):
    v = w[k]
    if any(s in k for s in SKIP_ID):
        continue
    mv = v.get("movement", "DIRECT")
    sub = v.get("weaponSubClass", "")
    lr = int(v.get("longRange", 0) or 0)
    if lr <= 0 or sub in SKIP_SUBCLASS or "AirOnly" in flags_of(v) or int(v.get("numAttackRuns", 0) or 0) > 0:
        skipped += 1
        continue
    # (Wunsch 26.11. "Steilfeuermodus sollte NUR fuer Panzer mit grosser Kanone und alle Raketenartillerie sein"):
    #  - grosse Kanone: Kanone mit Gewicht ab 10000 (Schwere Kanone, Fatboy-, Mammut-, MF-Panzerkanonen, Plasmakanone)
    #  - Raketenartillerie: Raketen/Lenkraketen im Bogen (Mini-Raketenartillerie, schwere Raketenbatterie, Mech-Raketenbatterie,
    #    Scav-Raketen, MF-Raketenarme, Angel/Archangel) - die schon weitreichenden (ab 1100) bekommen nur x1,5
    big_cannon = sub == "CANNON" and int(v.get("weight", 0) or 0) >= 10000 and k != "CannonSuper"
    rocket_arty = sub in ("ROCKET", "MISSILE") and mv in ("INDIRECT", "HOMING-INDIRECT") and "Nuke" not in k
    if not (big_cannon or rocket_arty):
        skipped += 1
        continue
    if k in used_by_structs and k not in used_by_units and not int(v.get("designable", 0) or 0):
        skipped += 1
        continue
    a = copy.deepcopy(v)
    a["id"] = k + "_ARTY"
    a["designable"] = 0
    a["movement"] = "HOMING-INDIRECT" if mv.startswith("HOMING") else "INDIRECT"
    # Den steilen Bogen (steiler als ein Moerser) setzt die Engine (modarty::shotAngle).
    a["longRange"] = min(MAX_RANGE, int(round(lr * (1.5 if lr >= 1100 else ARTY_FACTOR))))
    a["shortRange"] = a["longRange"] // 3
    a["minRange"] = max(int(v.get("minRange", 0) or 0), 256)            # 2 Felder: zu nah kann ein steiles Rohr nicht treffen
    if int(v.get("numRounds", 1) or 1) > 1 and v.get("reloadTime"):
        a["reloadTime"] = int(round(v["reloadTime"] * 4))               # Salve: Nachladen viermal so lange
    else:
        a["firePause"] = int(round(v.get("firePause", 20) * 4))         # stark verminderte Feuerrate
    a["longHit"] = max(8, int(round(v.get("longHit", 50) * 0.4)))       # Streuung wie Artillerie, schlechter
    a["shortHit"] = max(10, int(round(v.get("shortHit", v.get("longHit", 50)) * 0.5)))
    a["fireOnMove"] = 0
    a["maxElevation"] = 90
    f = flags_of(v) - {"ShootAir", "AirOnly"}                            # Granaten im Bogen treffen keine Flieger
    if f:
        a["flags"] = sorted(f) if len(f) > 1 else next(iter(f))
    else:
        a.pop("flags", None)
    w[a["id"]] = a
    n += 1
json.dump(w, open(P, "w", encoding="utf-8"), indent=4, sort_keys=True, ensure_ascii=False)
print("Steilfeuer-Fassungen: %d (Reichweite x %.2f = %d %%), ohne Fassung: %d" % (n, ARTY_FACTOR, round(ARTY_FACTOR * 100), skipped))
