"""scavcampaign.py OUT - (Wunsch 22.11. 16:22 "konnte das neue Scavenger-Modell nicht sehen. Nur den Sprite vom Vanilla-Scav-Infanterie.")
Ursache: Die Scavenger auf den Kampagnenkarten (vorplatziert, z. B. Alpha 1) haben den Rumpf B1BaBaPerson01 - und der zeigte noch das
alte Sprite (exbloke.pie). Das Rodin-Modell (exbloke3d.pie, rodinscav.py) kam nur ueber die Modell-Leiter in der Fabrik (Engine
modvariant: Wurf nach Gewicht) - und dort nur bei etwa jedem neunten Scav. Jetzt: B1BaBaPerson01 (und die Ultimate-Fassung) zeigen das
Rodin-Modell; das alte Sprite bleibt als eigene, seltenere Variante B1BaBaPersonS01 in der Leiter (Modelle wechseln sich ab, nichts
ueberschreibt das Alte). Werte (Lebenspunkte, Panzerung) unveraendert wie im Original. Am Ende von bu2.sh."""
import sys, os, json, copy

OUT = sys.argv[1]
sp = os.path.join(OUT, "stats", "body.json")
B = json.load(open(sp, encoding="utf-8"))
if os.path.exists(os.path.join(OUT, "components", "bodies", "exbloke3d.pie")):
    base = B.get("B1BaBaPerson01")
    if base is not None and "B1BaBaPersonS01" not in B:
        spr = copy.deepcopy(base)
        spr.update({"id": "B1BaBaPersonS01", "model": "exbloke.pie", "variantRoll": False, "variantWeight": 22, "variantRank": 0})
        B["B1BaBaPersonS01"] = spr
    for k in ("B1BaBaPerson01", "B1BaBaPerson01-Ultimate"):
        if k in B and B[k].get("model") == "exbloke.pie":
            B[k]["model"] = "exbloke3d.pie"
    json.dump(B, open(sp, "w", encoding="utf-8"), indent="\t", sort_keys=True)
    print("Scav-Modell: B1BaBaPerson01 = Rodin-Scav (exbloke3d.pie), altes Sprite als Variante B1BaBaPersonS01")
else:
    print("Scav-Modell: exbloke3d.pie fehlt - nichts geaendert")
