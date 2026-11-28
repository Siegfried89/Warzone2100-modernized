"""trapfix.py OUT - (Wunsch 20.11. 02:13) "Die Beton-Panzersperren sind nicht mehr da ... Die sollen wieder rein!" und "Die Sprite-
Version der Hedgehogs wieder rausnehmen":
 - Beton-Panzersperren (A0TankTrapHeavy, Modell tank-traps.pie = Betonpyramiden) sind ab Spielbeginn baubar (wie die anderen Scav-
   Befestigungen ueber R-Sys-Spade1Mk1; vorher erst nach Hartbeton-Forschung -> im Baumenue nie zu sehen)
 - die alten WZ-Panzersperren (A0TankTrap, MITRAP2 = flache Stahligel-"Sprites") und ihr Eckstueck TankTrapC kommen aus keiner
   Forschung mehr -> nicht mehr im Baumenue (die Bauwerk-Daten bleiben fuer Karten, auf denen sie schon stehen)
Die 3D-Igel (A0BaBaHedgehog) bleiben. Laeuft am Ende (vor clean.py)."""
import sys, os, json
OUT = sys.argv[1]
f = os.path.join(OUT, "stats", "research.json")
R = json.load(open(f, encoding="utf-8"))
gone = 0
for k, r in R.items():
    if not isinstance(r, dict):
        continue
    rs = r.get("resultStructures")
    if isinstance(rs, list):
        new = [x for x in rs if x not in ("A0TankTrap", "TankTrapC")]
        gone += len(rs) - len(new)
        if k == "R-Sys-Spade1Mk1" and "A0TankTrapHeavy" not in new:
            new.append("A0TankTrapHeavy")
        # (24.11. 15:33 Artillerie-Feuerbasis "Kanonen-Ecktuerme an jeder Mauerecke"): der Scav-Kanonenturm (Kampagne) ab Start baubar
        if k == "R-Sys-Spade1Mk1" and "A0CannonTower" not in new:
            new.append("A0CannonTower")
        r["resultStructures"] = new
    # (Wunsch 24.11. 15:33) "Die Betonpanzersperren sind KEIN Ersatz fuer die Hedgehogs ... kein Ueberschreiben. Ebenso beim Sensorturm":
    # keine Forschung macht Igel, Beton-Panzersperren oder einen Sensorturm ueberfluessig (alle bleiben nebeneinander baubar)
    red = r.get("redStructures")
    if isinstance(red, list):
        keep = [x for x in red if x not in ("A0BaBaHedgehog", "A0TankTrapHeavy", "Sys-SensoTower01", "Sys-SensoTower02", "Sys-SensoTowerWS", "A0BaBaLookout")]
        if keep != red:
            gone += len(red) - len(keep)
            if keep: r["redStructures"] = keep
            else: del r["redStructures"]
json.dump(R, open(f, "w", encoding="utf-8"), indent="\t", sort_keys=True)
print("Panzersperren: Beton ab Start baubar, alte Sprite-Igel aus %d Forschungs-Eintraegen genommen" % gone)
