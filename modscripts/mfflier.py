"""MF-Flieger: die 8 gefluegelten MF-Modelle (MFV23/24/26-31, aus 3DVehicles.tbd, schon als mfveh*.pie konvertiert) als schwebende Kampfflieger.
Antrieb MFJet (alwaysFlying + hoverHeight: zaehlt immer als Flieger, Wegfindung wie Flieger), drei unsichtbare Flugzeugwaffen
(MG, Lenkrakete, Kanone; alle "ShootAir" = treffen Boden- UND Luftziele, damit Luftkampf moeglich ist), 16 Fabrik-Vorlagen "Hoverjet NN Gun/Missile".
Die alten Boden-Vorlagen MFV23.. mit diesen Modellen werden ausgeblendet.   mfflier.py OUT"""
import sys, os, json, copy

OUT = sys.argv[1]
ST = os.path.join(OUT, "stats")
def J(n): return json.load(open(os.path.join(ST, n + ".json"), encoding="utf-8"))
def W(n, d): json.dump(d, open(os.path.join(ST, n + ".json"), "w", encoding="utf-8"), indent="\t", sort_keys=True)
Bd, Pr, Wp, Tp = J("body"), J("propulsion"), J("weapons"), J("templates")

HOVER = 150
# Modell -> (Rolle, Groesse, Trefferpunkte, Panzerung kinetisch, Panzerung Hitze, Waffenplaetze, Gewicht)
FL = {
    23: ("Fighter", "MEDIUM", 240, 10, 8, 1, 200),
    24: ("Fighter", "MEDIUM", 260, 11, 8, 1, 210),
    26: ("Interceptor", "LIGHT", 150, 6, 5, 1, 110),
    27: ("Interceptor", "LIGHT", 140, 6, 5, 1, 100),
    28: ("Interceptor", "LIGHT", 140, 6, 5, 1, 100),
    29: ("Bomber", "HEAVY", 420, 16, 12, 2, 320),
    30: ("Gunship", "HEAVY", 380, 14, 11, 2, 300),
    31: ("Strike Fighter", "MEDIUM", 280, 12, 9, 1, 220),
}

# ---------------- Antrieb ----------------
Pr["MFJet"] = {"id": "MFJet", "name": "Hover Jet", "model": "znulltracks.pie", "type": "Hover", "speed": 430, "weight": 50, "hitpointPctOfBody": 0,
               "buildPoints": 80, "buildPower": 40, "designable": 0, "skidDeceleration": 260, "acceleration": 260, "deceleration": 260,
               "turnSpeed": 150, "spinSpeed": 200, "alwaysFlying": True, "hoverHeight": HOVER}

# ---------------- Waffen (unsichtbar am Rumpf; nur Muendungsfeuer, Geschoss, Einschlag) ----------------
def strip(w):
    for k in ("model", "mountModel", "rotate", "recoilValue"):
        w.pop(k, None)
    w.update({"designable": 0, "flags": "ShootAir", "minElevation": -90, "maxElevation": 90})
    return w

gun = strip(copy.deepcopy(Wp["MG3Mk1"]))
gun.update({"id": "MFJetGun", "name": "Jet Cannon", "damage": 24, "firePause": 6, "shortRange": 576, "longRange": 832, "shortHit": 80, "longHit": 60,
            "weight": 80, "buildPoints": 200, "buildPower": 60, "hitpoints": 100})
mis = strip(copy.deepcopy(Wp["Rocket-VTOL-LtA-T"]))
for k in ("numAttackRuns",):
    mis.pop(k, None)
mis.update({"id": "MFJetMissile", "name": "Jet Missile", "damage": 150, "firePause": 14, "numRounds": 2, "reloadTime": 40, "shortRange": 640, "longRange": 960,
            "shortHit": 85, "longHit": 70, "flightSpeed": 760, "movement": "HOMING-DIRECT", "weight": 120, "buildPoints": 300, "buildPower": 90, "hitpoints": 60})
can = strip(copy.deepcopy(Wp["Cannon375mm-VTOL"]))
can.pop("numAttackRuns", None)
can.update({"id": "MFJetBomb", "name": "Jet Heavy Cannon", "damage": 130, "firePause": 24, "shortRange": 448, "longRange": 704, "shortHit": 75, "longHit": 60,
            "weight": 200, "buildPoints": 400, "buildPower": 120, "hitpoints": 80})
Wp["MFJetGun"], Wp["MFJetMissile"], Wp["MFJetBomb"] = gun, mis, can

# Ebenen-Sonderwaffen (MF): Orbitalbombe feuert aus dem Orbit auf die Oberflaeche, Tektonik-Torpedo von der Oberflaeche in den Untergrund.
# Ziel nur per Boden-Feuer (Strg + Rechtsklick), weil Objekte anderer Ebenen nicht anvisierbar sind; die Waffe wirkt in der Zielebene (Flag ToSurface/ToUnderground).
def special(base, wid, name, flag, **kw):
    w = strip(copy.deepcopy(Wp[base]))
    w.update({"id": wid, "name": name, "flags": flag, "minElevation": -90, "maxElevation": 90})
    w.update(kw)
    return w
Wp["MFJetOrbital"] = special("Howitzer105Mk1", "MFJetOrbital", "Orbital Bomb", "ToSurface", damage=220, radiusDamage=280, radius=160, firePause=140,
                             shortRange=1280, longRange=3200, shortHit=75, longHit=65, weight=400, buildPoints=700, buildPower=260, hitpoints=80,
                             flightSpeed=900, effectSize=300)
Wp["MFJetTectonic"] = special("Howitzer105Mk1", "MFJetTectonic", "Tectonic Torpedo", "ToUnderground", damage=200, radiusDamage=240, radius=128, firePause=120,
                              shortRange=960, longRange=2240, shortHit=75, longHit=65, weight=380, buildPoints=650, buildPower=240, hitpoints=80,
                              flightSpeed=700, effectSize=250)

# ---------------- Rumpf + Vorlagen ----------------
base_b = {"class": "Droids"}   # (26.11.) frueher Kopie des Balldrohnen-Rumpfs - alle Werte setzt die Schleife ohnehin selbst
ids = []
nt = 0
for n, (role, size, hp, ak, ah, slots, wt) in FL.items():
    bid = "B3MFJet%02d" % n
    b = copy.deepcopy(base_b)
    b.update({"id": bid, "name": "Hoverjet %d" % n, "model": "mfveh%02d.pie" % n, "class": "Droids", "size": size, "weaponSlots": slots,
              "hitpoints": hp, "armourKinetic": ak, "armourHeat": ah, "powerOutput": 6500, "weight": wt, "buildPoints": 150 + hp // 2,
              "buildPower": 90 + hp // 3, "designable": 0, "shieldEnergy": 0, "shieldMech": 0})
    Bd[bid] = b
    ids.append(bid)
    if "MFV%02d" % n in Tp:
        Tp["MFV%02d" % n]["available"] = False            # die Boden-Fassung mit Fluegelmodell passt nicht
    for tag, label, weps in (("G", "Gun", ["MFJetGun", "MFJetGun"]), ("M", "Missile", ["MFJetMissile", "MFJetBomb"])):
        tid = "MFJet%02d%s" % (n, tag)
        Tp[tid] = {"available": True, "body": bid, "id": tid, "name": "Hoverjet %d %s" % (n, label), "propulsion": "MFJet", "type": "DROID",
                   "weapons": weps[:slots]}
        ids.append(tid)
        nt += 1
    # Sonderwaffen-Fassungen: Bomber 29 = Orbitalbombe (im Orbit einsetzen), Kanonenboot 30 = Tektonik-Torpedo (von der Oberflaeche in den Untergrund)
    if n in (29, 30):
        sp, sl, sw = ("O", "Orbital", "MFJetOrbital") if n == 29 else ("T", "Tectonic", "MFJetTectonic")
        tid = "MFJet%02d%s" % (n, sp)
        Tp[tid] = {"available": True, "body": bid, "id": tid, "name": "Hoverjet %d %s" % (n, sl), "propulsion": "MFJet", "type": "DROID",
                   "weapons": [sw, "MFJetGun"][:slots]}
        ids.append(tid)
        nt += 1
# Schwebe-Truck (MF "Hover Truck"): ein Baufahrzeug, das als Flieger in den Orbit steigen und dort auf den Inseln bauen kann
Tp["MFJetTruck"] = {"available": True, "body": "B3MFJet26", "construct": "Spade1Mk1", "id": "MFJetTruck", "name": "Hoverjet Truck", "propulsion": "MFJet", "type": "CONSTRUCT"}
ids.append("MFJetTruck")
W("body", Bd); W("propulsion", Pr); W("weapons", Wp); W("templates", Tp)

# ---------------- Bauteile freischalten ----------------
comps = ["MFJet", "MFJetGun", "MFJetMissile", "MFJetBomb", "MFJetOrbital", "MFJetTectonic"] + [i for i in ids if i.startswith("B3")]
js = "".join("\n\t\ttry { makeComponentAvailable(\"%s\", playnum); } catch (e) {}" % c for c in comps)
js2 = "".join("\n\ttry { makeComponentAvailable(\"%s\", selectedPlayer); } catch (e) {}" % c for c in comps)
for rel, anchor in (("multiplay/script/rules/events/gameinit.js", "\t\tsetupBase(playnum);"), ("script/rules.js", None)):
    f = os.path.join(OUT, *rel.split("/"))
    if not os.path.exists(f): continue
    t = open(f, encoding="utf-8").read()
    # je Bauteil pruefen (die Skripte koennen schon aeltere Eintraege tragen)
    todo = [c for c in comps if 'makeComponentAvailable("%s"' % c not in t]
    if not todo: continue
    jsx = "".join("\n\t\ttry { makeComponentAvailable(\"%s\", playnum); } catch (e) {}" % c for c in todo)
    js2x = "".join("\n\ttry { makeComponentAvailable(\"%s\", selectedPlayer); } catch (e) {}" % c for c in todo)
    if anchor and anchor in t:
        t = t.replace(anchor, anchor + jsx, 1)
    elif not anchor:
        a = "function eventGameInit()\n{"
        if a in t: t = t.replace(a, a + js2x, 1)
    open(f, "w", encoding="utf-8").write(t)
print("MF-Flieger: %d Rumpfe, %d Vorlagen, Antrieb MFJet (Schwebehoehe %d), 5 Waffen" % (len(FL), nt, HOVER))
