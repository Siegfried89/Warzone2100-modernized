"""houses.py OUT  -> besetzbare Haeuser/Hochhaeuser (Wunsch 24): Feature-Eintraege bekommen infantryPassable und mehr Trefferpunkte.
Die Engine laesst Infanterie (Beine) auf diese Felder, die Besatzung schiesst durch die Fenster, hat Deckung (45 % Schaden) und stirbt mit dem Haus."""
import json, os, sys, re
OUT = sys.argv[1]
fp = os.path.join(OUT, "stats", "features.json"); F = json.load(open(fp, encoding="utf-8"))
yes = re.compile(r"^(building\d+|WaterBuilding\d*|WreckedBuilding\d+|BarbHUT|BarbWarehouse\d|LogCabin\d|OldFactory|BarbTechRuin|\w+lab)$", re.I)
no = {"Landfill4", "Landfill6", "Landfill9", "Landfill16", "Landfill30", "Landfill49", "Crane", "Pylon", "OilTower", "WaterTower"}
n = 0
for fid, v in F.items():
    if fid in no or not yes.match(fid):
        continue
    if v.get("type") not in ("BUILDING", "SKYSCRAPER"):
        continue
    v["infantryPassable"] = True
    v["hitpoints"] = int(max(v.get("hitpoints", 100), 50) * 10)   # Haeuser halten viel mehr aus, damit die Besatzung wirklich schuetzt
    v["armour"] = max(int(v.get("armour") or 0), 10)
    v["damageable"] = 1
    n += 1
json.dump(F, open(fp, "w", encoding="utf-8"), indent="\t", sort_keys=True)
print("Haeuser besetzbar: %d Features" % n)
