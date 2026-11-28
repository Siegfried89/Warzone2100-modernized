"""compbodies.py OUT - (Wunsch 23.11. 01:35) Rumpf-Baukasten / Verbundrumpfe: Vorlagen und Mech-Beine als Laufwerk.
 - composites/Mechbauprojekt_1.json: "Mechbauprojekt 1" (00:58, Variante B): Vengeance, Tiger oben hinten buendig, Python senkrecht als
   Rueckenplatte, zwei Viper links/rechts nach vorn; zwei Waffenplaetze an den Viper-Waffenpunkten (fuer 2x Heavy Rocket Array).
 - composites/Mechbauprojekt_2.json: "Mechbauprojekt 2" (01:23): Panther quer als Torso (Fahrgestell, Ursprung = Huefte), darauf der Kopf
   aus Projekt 1 ohne Python-Platte, abgesenkt bis die Viper auf der niedrigsten Panther-Oberseite liegen (Vengeance clippt gewollt).
   Gedacht fuer das Laufwerk "Mech Legs".
 - Laufwerk "MechWalker" ("Mech Legs"): die Mech-Beine mit Huehnergang (bmech_std.pie + Lauf-Animation bmech_run.pie, Gang wie MechBody);
   die Engine zeichnet die Beine und setzt den Rumpf auf die Huefte (walkerModel). Fahrverhalten wie Ketten. Fuer alle ab Spielbeginn.
 Die Engine meldet die Bauplaene beim Laden als Rumpfe an (modcompbody); eigene Entwuerfe aus dem Baukasten liegen im Benutzerordner.
NACH mechwhite.py.   compbodies.py OUT"""
import sys, os, json

OUT = sys.argv[1]
ST = os.path.join(OUT, "stats")
CD = os.path.join(OUT, "composites")
os.makedirs(CD, exist_ok=True)

MECH1 = {"id": "CompBody_Mechbauprojekt_1", "name": "Mechbauprojekt 1", "version": 1,
         "parts": [{"body": "Body10MBT", "pos": [0, 0, 0], "rot": [0, 0, 0]},
                   {"body": "Body9REC", "pos": [0.0, 8.5, 1.5], "rot": [0, 0, 0]},
                   {"body": "Body11ABT", "pos": [0.0, 38.5, 20.0], "rot": [0, 90, 0]},
                   {"body": "Body1REC", "pos": [-17.0, 8.5, 11.0], "rot": [0, 0, 0]},
                   {"body": "Body1REC", "pos": [17.5, 8.5, 11.0], "rot": [0, 0, 0]}],
         "mounts": [[-17.0, 20.5, 16.0], [17.5, 20.5, 16.0]]}
MECH2 = {"id": "CompBody_Mechbauprojekt_2", "name": "Mechbauprojekt 2", "version": 1,
         "parts": [{"body": "Body6SUPP", "pos": [1.25, -3.5, 0.0], "rot": [90, 0, 0]},
                   {"body": "Body10MBT", "pos": [0.0, -4.0, 0.0], "rot": [0, 0, 0]},
                   {"body": "Body9REC", "pos": [0.0, 4.5, 1.5], "rot": [0, 0, 0]},
                   {"body": "Body1REC", "pos": [-17.0, 4.5, 11.0], "rot": [0, 0, 0]},
                   {"body": "Body1REC", "pos": [17.5, 4.5, 11.0], "rot": [0, 0, 0]}],
         "mounts": [[-17.0, 16.5, 16.0], [17.5, 16.5, 16.0]]}

B = json.load(open(os.path.join(ST, "body.json"), encoding="utf-8"))
for d in (MECH1, MECH2):
    missing = [p["body"] for p in d["parts"] if p["body"] not in B]
    if missing:
        print("Verbundrumpf %s: Rumpfe fehlen %s - uebersprungen" % (d["id"], missing)); continue
    json.dump(d, open(os.path.join(CD, d["id"].replace("CompBody_", "") + ".json"), "w", encoding="utf-8"), indent="\t")

P = json.load(open(os.path.join(ST, "propulsion.json"), encoding="utf-8"))
MB = B.get("MechBody", {})
w = {"id": "MechWalker", "name": "Mech Legs", "type": "Tracked", "designable": 1, "model": "bmech_std.pie",
     "walkerModel": "bmech_std.pie", "gaitStride": int(MB.get("gaitStride", 40)), "gaitRunStride": int(MB.get("gaitRunStride", 60)),
     "gaitBlends": int(MB.get("gaitBlends", 4)), "speed": 75, "spinAngle": 65, "weight": 800, "hitpointPctOfBody": 250,
     "buildPower": 150, "buildPoints": 150}
for k in ("acceleration", "deceleration", "skidDeceleration", "turnSpeed", "spinSpeed"):
    if k in P.get("tracked01", {}): w[k] = P["tracked01"][k]
P["MechWalker"] = w
# (Wunsch 28.11. 17:34 "Own Legs"): unsichtbarer Antrieb fuer Verbundrumpfe mit Lauf-Animation (Hull Forge) - der Rumpf laeuft auf seinen
# eigenen Beinen, Werte wie die Mech-Beine; die Engine zeigt ihn nur bei Rumpfen mit Lauf-Animation und stellt die Fuesse auf den Boden
ol = {k: v for k, v in w.items() if k not in ("model", "walkerModel", "gaitStride", "gaitRunStride", "gaitBlends")}
ol.update({"id": "OwnLegs", "name": "Own Legs", "ownLegs": 1})
P["OwnLegs"] = ol
json.dump(P, open(os.path.join(ST, "propulsion.json"), "w", encoding="utf-8"), indent="\t", sort_keys=True)
M = os.path.join(OUT, "script", "modsetup.js")
js = open(M, encoding="utf-8").read()
if "OwnLegs" not in js:
    js = js.replace("function modSetupPlayer(P)\n{\n", "function modSetupPlayer(P)\n{\n" +
                    '\ttry { if (playerData[P] && playerData[P].isHuman) { makeComponentAvailable("OwnLegs", P); } } catch (e) {}   // (28.11.) eigene Beine der Verbundrumpfe (unsichtbarer Antrieb) - nur Menschen (die KI wuerde ihn sonst unter normale Rumpfe setzen)\n', 1)
if "MechWalker" not in js:
    js = js.replace("function modSetupPlayer(P)\n{\n", "function modSetupPlayer(P)\n{\n" +
                    '\ttry { makeComponentAvailable("MechWalker", P); } catch (e) {}   // Mech-Beine als Laufwerk fuer Verbundrumpfe (23.11. 01:35)\n', 1)
open(M, "w", encoding="utf-8").write(js)
print("Verbundrumpfe: Vorlagen %s, Laufwerk MechWalker (Mech-Beine, bmech_std.pie), Antrieb OwnLegs (unsichtbar)" % ", ".join(sorted(os.listdir(CD))))
