"""manta.py OUT - Nurfluegel-Bomber "Manta" (eigener Entwurf statt Ace-Combat-Nachbau, Wunsch 18.11. 00:41; autonom eingebaut 18.11. 03:10).
- Modell: flyingwing.py (components/bodies/modflywing.pie, Textur page-1347-wing.png) - laeuft vorher.
- Rumpf Body-Manta: schwerer Senkrechtstarter-Rumpf (Werte zwischen Tiger und Vengeance), zwei Waffenplaetze (Bombenschaechte links/rechts),
  KEINE angesetzten VTOL-Gondeln (der Fluegel ist selbst der Flieger). Engine: Body-Manta nur mit Senkrechtstarter-Antrieb gueltig.
- Forschung R-Vehicle-Body-Manta nach Tiger-Rumpf + VTOL-Antrieb; Vorlage "Manta Bomber" (2x schwere Sprengbombe).
Laeuft NACH flyingwing.py und VOR impostors.py.   manta.py OUT"""
import sys, os, json, copy

OUT = sys.argv[1]
ST = os.path.join(OUT, "stats")
J = lambda n: json.load(open(os.path.join(ST, n + ".json"), encoding="utf-8"))
def Wj(n, d): json.dump(d, open(os.path.join(ST, n + ".json"), "w", encoding="utf-8"), indent="\t", sort_keys=True)

if not os.path.exists(os.path.join(OUT, "components", "bodies", "modflywing.pie")):
    sys.exit("manta.py: modflywing.pie fehlt (flyingwing.py zuerst)")
B, T, R, Wp = J("body"), J("templates"), J("research"), J("weapons")
src = B.get("Body9REC") or next(v for v in B.values() if isinstance(v, dict) and v.get("size") == "HEAVY")
b = copy.deepcopy(src)
b.pop("propulsionExtraModels", None)   # keine Gondeln, kein Abgas-Modell, keine Raeder: der Fluegel traegt sich selbst
b.update({"id": "Body-Manta", "name": "Manta", "model": "modflywing.pie", "size": "HEAVY", "weaponSlots": 2, "designable": 1,
          "hitpoints": int(src.get("hitpoints", 225) * 1.35), "armourKinetic": int(src.get("armourKinetic", 22)) + 2,
          "armourHeat": int(src.get("armourHeat", 15)) + 3, "buildPoints": int(src.get("buildPoints", 420) * 1.8),
          "buildPower": int(src.get("buildPower", 80) * 2.0), "weight": int(src.get("weight", 3300) * 0.85),
          "powerOutput": int(src.get("powerOutput", 18000) * 1.15)})
B["Body-Manta"] = b

pre = [x for x in ("R-Vehicle-Body09", "R-Vehicle-Prop-VTOL") if x in R]
base_r = R.get("R-Vehicle-Body09", {})
R["R-Vehicle-Body-Manta"] = {"iconID": base_r.get("iconID", "IMAGE_RES_DROIDTECH"), "id": "R-Vehicle-Body-Manta", "name": "Manta Flying Wing",
                             "requiredResearch": pre, "researchPoints": int(base_r.get("researchPoints", 10800) * 0.8),
                             "researchPower": int(base_r.get("researchPower", 337) * 1.2), "resultComponents": ["Body-Manta"],
                             "statID": "Body-Manta"}
bomb = next((w for w in ("Bomb2-VTOL-HvHE", "Bomb1-VTOL-LtHE") if w in Wp), None)
vtol = "V-Tol" if "V-Tol" in J("propulsion") else None
if bomb and vtol:
    T["MantaBomber"] = {"available": True, "body": "Body-Manta", "id": "MantaBomber", "name": "Manta Bomber", "propulsion": vtol,
                        "type": "WEAPON", "weapons": [bomb, bomb]}
Wj("body", B); Wj("research", R); Wj("templates", T)

M = os.path.join(OUT, "script", "modsetup.js")
if os.path.exists(M):
    js = open(M, encoding="utf-8").read()
    if "R-Vehicle-Body-Manta" not in js:
        js = js.replace("function modSetupPlayer(P)\n{\n", "function modSetupPlayer(P)\n{\n\ttry { enableResearch(\"R-Vehicle-Body-Manta\", P); } catch (e) {}   // Nurfluegler Manta (18.11.)\n", 1)
        open(M, "w", encoding="utf-8").write(js)
print("Nurfluegler Manta: Rumpf Body-Manta (schwer, 2 Bombenschaechte, nur Senkrechtstarter), Forschung R-Vehicle-Body-Manta nach %s, Vorlage %s"
      % ("+".join(pre), "MantaBomber" if bomb and vtol else "-"))
