"""combotsonly.py OUT - Wunsch 16.11. 21:25: "Entferne fuers erste alle Land- und Lufteinheiten, die nicht zu den Combots gehoeren" und
"Ich kann in der Scav-Fabrik keine Infanterie ausbilden".
 1. Die zusaetzlichen MF-Fahrzeuge (MFV..) und MF-Flieger (Hoverjets inkl. Hoverjet Truck) sind vorerst nicht mehr baubar:
    Vorlagen nicht verfuegbar, keine Freischaltung ihrer Koerper/Antriebe/Waffen. Die Daten bleiben (spaeter wieder einschaltbar).
    Normale WZ-Einheiten (Lkw usw.) bleiben, sonst laeuft die Kampagne nicht.
 2. Scav-Infanterie (Dreadhawk, Punk, Marauder, ...) ist fuer den Spieler von Anfang an baubar: Koerper, Beine und Waffen werden
    in modSetupPlayer freigeschaltet (die Engine laesst die Scav-Fabrik auch Infanterie/Cyborgs bauen).
Laeuft NACH modsetup.py.   combotsonly.py OUT"""
import sys, os, json, re

OUT = sys.argv[1]
ST = os.path.join(OUT, "stats")
J = lambda n: json.load(open(os.path.join(ST, n + ".json"), encoding="utf-8"))
def W(n, d): json.dump(d, open(os.path.join(ST, n + ".json"), "w", encoding="utf-8"), indent="\t", sort_keys=True)

Tp = J("templates")
off = []
# (Wunsch 17.11. 15:46, Punkt 9) MF-Flieger und MF-Fahrzeuge sind WIEDER baubar ("vorerst aus" vom 16.11. 21:25 aufgehoben) -
# MF_BACK = False stellt den alten Zustand her.
# (Wunsch 18.11. 12:58 "all diese MF Einheiten sind immer noch drin") - wieder aus: MF-Fahrzeuge, Hoverjets UND die MF-Panzer/-Artillerie
# (Daten bleiben; MF_BACK = True / MF_TANKS = True schaltet sie wieder ein). Combots bleiben.
# (Wunsch 18.11. 13:37 "wie gesagt, die schweren PANZER bleiben") - die drei schweren MF-Panzer sind wieder baubar.
MF_BACK = False
MF_TANKS = True
for k, t in Tp.items():
    if not isinstance(t, dict):
        continue
    body, prop = t.get("body", ""), t.get("propulsion", "")
    if k.startswith(("MFV", "MFJet")) or body.startswith(("B3MFV", "B3MFJet")) or prop == "MFJet":
        if MF_BACK:
            continue
        if t.get("available"):
            t["available"] = False
            off.append(k)
# (Wunsch 16.11. 21:25/21:41) die drei Konzern-Combots wie auf den MF-Bildern, je mit den Teilen und Farben ihres Konzerns:
#   Rimtech (blau/creme): gerades Einhandschwert rechts + langer Energieschild links
#   Mil-Agro (rot/grau): Flugtornister-Rumpf (Fluegel), Axt rechts + Gatling links
#   Neuropa "Hedoth" (lila-grau/oliv, lila Auge): Elektro-Greifer rechts + Klingenarm links
W_ = J("weapons"); B_ = J("body"); P_ = J("propulsion")
# (Wunsch 19.11. 15:17/15:24 "3 Combots ... so nah wie moeglich an diesem Bild ... die Bewaffnung aus dem ersten Bild (mit den Inseln im
# Hintergrund)"): Rimtech blau mit Laserschwert (blaue Energieklinge) rechts und Raketen-Greifhand links, Mil-Agro rot mit Gatling
# rechts und Axt links (der fliegende Mil-Agro im Bild: Flugtornister-Rumpf), Neuropa lila mit Elektro-Greifer rechts und Klauen links.
# Vorher stammten Arme aus fremden Konzernen (z. B. Rimtech mit Mil-Agro-Schild) -> falsche Farben. Jetzt alles vom selben Konzern
# (Teilnummer: siehe mfmodular/parts.json, corp 0/1/2, side +1 rechts / -1 links).
CORP = [
    ("MFP_Rimtech", "Rimtech Combot", "MFT_Basic_T0", "MFL_Basic_L0", ["MFA_LaserSword_A1", "MFA_HomingMissile_A1"]),
    ("MFP_MilAgro", "Mil-Agro Combot", "MFT_JetPack_T1", "MFL_Basic_L1", ["MFA_GattlingGun_A3", "MFA_Axe_A3"]),
    ("MFP_Neuropa", "Neuropa Hedoth", "MFT_Basic_T2", "MFL_Basic_L2", ["MFA_ElectroGrip_A4", "MFA_BladeArm_A5"]),
]
corp_parts = set()
for tid, name, body, prop, weps in CORP:
    weps = [w for w in weps if w in W_]
    if body not in B_ or prop not in P_ or not weps:
        print("Konzern-Combot %s: Teile fehlen - uebersprungen" % tid); continue
    Tp[tid] = {"available": True, "body": body, "id": tid, "name": name, "propulsion": prop, "type": "DROID", "weapons": weps}
    corp_parts |= {body, prop, *weps}

# (Wunsch 16.11. 22:00) Ausnahme: die drei schweren MF-Panzer (mftanks.py) sind baubar
for tid, t in Tp.items():
    if tid.startswith(("MFTank_", "MFArty_")) and isinstance(t, dict):
        t["available"] = MF_TANKS
        if MF_TANKS:
            corp_parts |= {t["body"], t["propulsion"], *t.get("weapons", [])}
        else:
            off.append(tid)

# Scav-Infanterie fuer den Spieler
inf = [k for k, t in Tp.items() if isinstance(t, dict) and t.get("type") == "PERSON" and t.get("available") and t.get("weapons")]
parts = set()
for k in inf:
    t = Tp[k]
    parts.add(t["body"]); parts.add(t["propulsion"])
    for w in t.get("weapons", []):
        parts.add(w)
W("templates", Tp)

# Freischaltungen in den Skripten: MF-Fahrzeug-/Flieger-Teile raus, Infanterie-Teile rein
gone = re.compile(r'^.*makeComponentAvailable\("(B3MFV\d+|B3MFJet\d+|MFJet[A-Za-z]*' + ('' if MF_TANKS else r'|B3MFTank[A-Za-z]*|B3MFArty[A-Za-z]*') + r')".*\n?', re.M)
M = os.path.join(OUT, "script", "modsetup.js")
js = open(M, encoding="utf-8").read()
n0 = len(gone.findall(js))
js = js if MF_BACK else gone.sub("", js)
add = "".join('\ttry { makeComponentAvailable("%s", P); } catch (e) {}   // Scav-Infanterie (16.11. 21:25)\n' % p for p in sorted(parts))
add += "".join('\ttry { makeComponentAvailable("%s", P); } catch (e) {}   // Konzern-Combots (16.11. 21:41) + MF-Panzer (22:00)\n' % p for p in sorted(corp_parts))
js = js.replace("function modSetupPlayer(P)\n{\n", "function modSetupPlayer(P)\n{\n" + add, 1)
assert add in js, "modSetupPlayer nicht gefunden"
open(M, "w", encoding="utf-8").write(js)
# auch in anderen Skripten (falls dort noch Freischaltungen stehen)
for root, _, files in os.walk(os.path.join(OUT, "script")):
    for fn in files:
        p = os.path.join(root, fn)
        if not fn.endswith(".js") or p == M:
            continue
        t = open(p, encoding="utf-8").read()
        t2 = t if MF_BACK else gone.sub("", t)
        if t2 != t:
            open(p, "w", encoding="utf-8").write(t2)
print("Nur Combots: %d MF-Fahrzeug-/Flieger-Vorlagen aus, %d Freischaltungen entfernt; Scav-Infanterie %d Vorlagen, Teile %s; Konzern-Combots: %s" % (len(off), n0, len(inf), ", ".join(sorted(parts)), ", ".join(sorted(corp_parts))))
