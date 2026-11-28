"""roads.py OUT - (Wunsch 22.11. 20:50 "Strassen baubar machen ... sollen auch von Kratern zerstoert werden koennen"): Bauwerk A0Road
(Engine modroad): 1 Feld, passierbar, ziehbar wie Gleise/Mauern, auch als Feld (Strg + Ziehen), ab Spielbeginn. Waehrend des Baus zeigt es
den Erdstreifen der Gleise (modrail_earth_hub.pie); fertig wird es zur Vanilla-Strassenkachel des Kartensatzes (Bodenart Strasse ->
Raeder 150 %, Halbketten 135 %, Ketten 120 % Tempo). NACH trains.py und modsetup.py.   roads.py OUT"""
import sys, os, json

OUT = sys.argv[1]
sp = os.path.join(OUT, "stats", "structure.json"); S = json.load(open(sp, encoding="utf-8"))
r = dict(S["A0RailTrack"])
r.update({"id": "A0Road", "name": "Road", "structureModel": ["modrail_earth_hub.pie"], "passable": True, "hitpoints": 150, "armour": 5,
          "thermal": 5, "buildPower": 3, "buildPoints": 12, "strength": "MEDIUM", "height": 0})
S["A0Road"] = r
# (Wunsch 23.11. 18:38 "Das Vorschau- und UI-Bild fuer die Strasse ist falsch"): Knopfbild, Bauvorschau und Bauzustand zeigen jetzt ein Stueck
# Strasse (die Vanilla-Strassenkachel 59 der Wueste als flache Platte) statt des Erdstreifens der Gleise
from PIL import Image
tile = "/tmp/claude-0/cmp/base/texpages/tertilesc1hw-128/tile-59.png"
if os.path.exists(tile):
    Image.open(tile).convert("RGB").resize((256, 256), Image.LANCZOS).save(os.path.join(OUT, "texpages", "page-1495-modroad.png"), optimize=True)
    h = 60.0
    pie = ["PIE 3", "TYPE 200", "TEXTURE 0 page-1495-modroad.png 0 0", "LEVELS 1", "LEVEL 1", "POINTS 4",
           "\t%.1f 1.0 %.1f" % (-h, -h), "\t%.1f 1.0 %.1f" % (h, -h), "\t%.1f 1.0 %.1f" % (h, h), "\t%.1f 1.0 %.1f" % (-h, h),
           "POLYGONS 4", "\t200 3 0 1 2 0.0 0.0 1.0 0.0 1.0 1.0", "\t200 3 0 2 3 0.0 0.0 1.0 1.0 0.0 1.0",
           "\t200 3 2 1 0 1.0 1.0 1.0 0.0 0.0 0.0", "\t200 3 3 2 0 0.0 1.0 1.0 1.0 0.0 0.0", ""]   # beidseitig (Umlaufsinn egal)
    open(os.path.join(OUT, "structs", "modroad_preview.pie"), "w", encoding="latin-1", newline="").write("\n".join(pie))
    r["structureModel"] = ["modroad_preview.pie"]
json.dump(S, open(sp, "w", encoding="utf-8"), indent="\t", sort_keys=True)
M = os.path.join(OUT, "script", "modsetup.js")
js = open(M, encoding="utf-8").read()
if '"A0Road"' not in js:
    js = js.replace("function modSetupPlayer(P)\n{\n", "function modSetupPlayer(P)\n{\n\ttry { enableStructure(\"A0Road\", P); } catch (e) {}   // Strassen (22.11.)\n", 1)
    open(M, "w", encoding="utf-8").write(js)
print("Strassen: A0Road (wird fertig zur Strassenkachel des Kartensatzes)")
