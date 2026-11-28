"""tutorial.py OUT - (Wunsch 22.11. 18:27 "Tutorial"): Herausforderung "Tutorial: Warzone modernized" auf der Testkarte Wuestenland
(Sk-Wuestenland-T1, liegt als 4c-Wuestenland.wz in Benutzerdaten\\maps). Die Engine (modtutorial) zeigt in dieser Herausforderung ein
Fenster mit den Schritten und hakt sie aus dem Spielzustand ab. Gegner: drei Computergegner "Super Easy" in einem Team, hohe Energie,
Basen, keine Plunderer.   tutorial.py OUT"""
import sys, os, json

OUT = sys.argv[1]
D = os.path.join(OUT, "challenges")
os.makedirs(D, exist_ok=True)
C = {
    "challenge": {
        "name": "Tutorial: Warzone modernized",
        "description": "Gefuehrte Einfuehrung in die Mod-Systeme: Oelkreislauf, Strom, Befestigung, Schlachtplan, Tunnel, Untergrund, Eisenbahn und Bruecken.",
        "difficulty": "Easy", "map": "Sk-Wuestenland-T1", "maxPlayers": 4, "bases": 1, "powerLevel": 2, "scavengers": 0,
        "techLevel": 1, "version": 2,
    },
    "locked": {"position": "true"},
    "player_0": {"team": 0, "position": 0},
}
for i in (1, 2, 3):
    C["player_%d" % i] = {"ai": "multiplay/skirmish/nb_generic.js", "difficulty": "Super Easy", "team": 1, "position": i}
json.dump(C, open(os.path.join(D, "tutorial_modernized.json"), "w", encoding="utf-8"), indent="\t", sort_keys=True)
print("Tutorial-Herausforderung: challenges/tutorial_modernized.json (Karte Sk-Wuestenland-T1)")
