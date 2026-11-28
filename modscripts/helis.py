"""helis.py OUT -> Hubschrauber aus Ultimate Scavengers fuer Spieler baubar (Wunsch 18.11. 13:39 "Nexus-Kopf, Hubschrauber (Ultimate
Scavengers) und das Schildsystem"). Die Engine kennt die Hubschrauber schon (Antrieb "Helicopter", Ruempfe ScavengerChopper/HeavyChopper,
Waffen MG1-VTOL-SCAVS / Rocket-VTOL-Pod-SCAVS, Scav-Hubschrauberfabrik und -Landeplatz) - bisher nur fuer die Scav-KI.
Neu: Forschung "Scavenger Chopper Factory" (nach Halbketten) bringt Fabrik, Landeplatz, leichten Chopper; "Heavy Chopper" danach den
schweren Chopper mit Raketen. Fertige Vorlagen fuer beide. Farbvarianten folgen nach der Auswahl des Nutzers (hubschrauber_varianten.png)."""
import sys, os, json

OUT = sys.argv[1]
ST = os.path.join(OUT, "stats")
J = lambda n: json.load(open(os.path.join(ST, n + ".json"), encoding="utf-8"))
def W(n, d): json.dump(d, open(os.path.join(ST, n + ".json"), "w", encoding="utf-8"), indent="\t", sort_keys=True)
R, T, P, B, S = J("research"), J("templates"), J("propulsion"), J("body"), J("structure")

P["Helicopter"]["designable"] = 1
for b in ("ScavengerChopper", "HeavyChopper"):
    B[b]["designable"] = 1
pre = [x for x in ("R-Vehicle-Prop-Halftracks",) if x in R]
R["R-Struc-ScavChopper"] = {"id": "R-Struc-ScavChopper", "name": "Scavenger Chopper Factory", "iconID": "IMAGE_RES_STRUCTURETECH",
                            "requiredResearch": pre, "researchPoints": 2400, "researchPower": 120, "statID": "A0BaBaVtolFactory",
                            "resultStructures": ["A0BaBaVtolFactory", "A0BaBaVtolPad"],
                            "resultComponents": ["ScavengerChopper", "Helicopter", "MG1-VTOL-SCAVS"]}
pre2 = ["R-Struc-ScavChopper"] + [x for x in ("R-Wpn-Rocket05-MiniPod",) if x in R]
R["R-Vehicle-Body-HeavyChopper"] = {"id": "R-Vehicle-Body-HeavyChopper", "name": "Heavy Chopper", "iconID": "IMAGE_RES_DROIDTECH",
                                    "requiredResearch": pre2, "researchPoints": 4800, "researchPower": 240, "statID": "HeavyChopper",
                                    "resultComponents": ["HeavyChopper", "Rocket-VTOL-Pod-SCAVS"]}
T["ScavChopperMG"] = {"id": "ScavChopperMG", "name": "Scavenger Chopper", "body": "ScavengerChopper", "propulsion": "Helicopter",
                      "type": "WEAPON", "weapons": ["MG1-VTOL-SCAVS"], "available": True}
T["HeavyChopperRkt"] = {"id": "HeavyChopperRkt", "name": "Heavy Chopper", "body": "HeavyChopper", "propulsion": "Helicopter",
                        "type": "WEAPON", "weapons": ["Rocket-VTOL-Pod-SCAVS"], "available": True}
S["A0BaBaVtolPad"]["name"] = "Scavenger Helipad"

# Farbvarianten (Vorschau hubschrauber_varianten.png): solange der Nutzer nichts anderes waehlt, wuerfelt die Fabrik je Hubschrauber eine
# der Farben (Engine modvariant: Koerper derselben variantGroup, Gewicht 1, Stufe 0 = kein Wechsel beim Aufsteigen).
# A = leichter Scav-Chopper (Original gelb, Rot-Schwarz, Petrol-Blau), B = schwerer Chopper (Original dunkel, Scav-Rost, Wueste, Oliv).
import shutil
HERE = os.path.dirname(os.path.abspath(__file__))
VAR = os.path.join(HERE, "chopvariants")
VARIANTS = {"ScavengerChopper": ("scavchop.pie", "scavchopper", [("Rot", "page-7-scavchop-rot.png"), ("Blau", "page-7-scavchop-blau.png")]),
            "HeavyChopper": ("hvychop.pie", "heavychopper", [("Rost", "page-403-chopper-rost.png"), ("Wueste", "page-403-chopper-wueste.png"),
                                                              ("Oliv", "page-403-chopper-oliv.png")])}
CB = os.path.join(OUT, "components", "bodies")
os.makedirs(os.path.join(OUT, "texpages"), exist_ok=True)
nvar = 0
for bid, (model, group, cols) in VARIANTS.items():
    src = os.path.join(CB, model)
    if bid not in B or not os.path.exists(src):
        print("  WARNUNG: %s / %s fehlt - keine Farbvarianten" % (bid, model)); continue
    txt = open(src, encoding="latin-1").read()
    B[bid].update({"variantGroup": group, "variantWeight": 1, "variantRank": 0, "variantRoll": True})
    for tag, page in cols:
        if not os.path.exists(os.path.join(VAR, page)):
            print("  WARNUNG: Textur %s fehlt" % page); continue
        shutil.copyfile(os.path.join(VAR, page), os.path.join(OUT, "texpages", page))
        vm = model.replace(".pie", "_%s.pie" % tag.lower())
        lines = txt.split("\n")
        lines = [("TEXTURE 0 %s 0 0" % page) if l.startswith("TEXTURE") else l for l in lines]
        open(os.path.join(CB, vm), "w", encoding="latin-1").write("\n".join(lines))
        vb = dict(B[bid]); vb.update({"id": bid + tag, "model": vm, "designable": 0, "variantRoll": False})
        B[bid + tag] = vb
        nvar += 1
W("research", R); W("templates", T); W("propulsion", P); W("body", B); W("structure", S)
print("  Farbvarianten:", nvar)
print("Hubschrauber: Forschung R-Struc-ScavChopper / R-Vehicle-Body-HeavyChopper, Vorlagen ScavChopperMG / HeavyChopperRkt")
