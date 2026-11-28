"""availfix.py OUT - macht die Bauteile der fertigen MF-Fahrzeug-Vorlagen (MFV01..) fuer den Spieler verfuegbar.
mfveh.py legt die Vorlagen an, sagt aber nirgends, dass ihre Teile (Rumpf B3MFVnn, Antrieb, Waffe) baubar sind - ohne diesen Schritt
bleiben sie in der Fabrik unsichtbar.   NACH mfveh.py und mfflier.py, VOR cryofarm.py.   availfix.py OUT"""
import sys, os, json, re
OUT = sys.argv[1]
T = json.load(open(os.path.join(OUT, "stats", "templates.json"), encoding="utf-8"))
comps = []
for k, t in T.items():
    if not re.match(r"^MFV\d+$", k) or t.get("available") is False: continue
    for c in [t["body"], t["propulsion"]] + list(t.get("weapons", [])):
        if c not in comps: comps.append(c)
# (Wunsch 20.11. 16:42 "Ausserdem sind sie [die Baubagger] nicht baubar - bitte von Anfang an baubar machen"): Rumpf B2crane2, Bagger-Arm
# scavCrane2 und Scav-Raeder waren nirgends freigeschaltet (weder Forschung noch Spielstart) - die Vorlage "Bagger" (ConstructorDroid)
# erschien deshalb nie in der Fabrik. Gleicher Rumpf: Abriss-Fahrzeug (WreckerTruck, Scav-Ketten).
for c in ("B2crane2", "scavCrane2", "wheeled01-Scav", "tracked01-Scav"):
    if c not in comps: comps.append(c)
BP = os.path.join(OUT, "stats", "body.json")
bd = json.load(open(BP, encoding="utf-8"))
if "B2crane2" in bd and not bd["B2crane2"].get("designable"):
    bd["B2crane2"]["designable"] = 1   # auch im Konstrukteur waehlbar
    json.dump(bd, open(BP, "w", encoding="utf-8"), indent="\t", sort_keys=True)
js = "".join("\n\t\ttry { makeComponentAvailable(\"%s\", playnum); } catch (e) {}" % c for c in comps)
js2 = "".join("\n\ttry { makeComponentAvailable(\"%s\", selectedPlayer); } catch (e) {}" % c for c in comps)
for rel, anchor in (("multiplay/script/rules/events/gameinit.js", "\t\tsetupBase(playnum);"), ("script/rules.js", None)):
    f = os.path.join(OUT, *rel.split("/"))
    if not os.path.exists(f): continue
    t = open(f, encoding="utf-8").read()
    if comps and "makeComponentAvailable(\"%s\"" % comps[0] in t and "MFVAVAIL" in t: continue
    if anchor and anchor in t:
        t = t.replace(anchor, anchor + "\n\t\t// MFVAVAIL" + js, 1)
    elif not anchor:
        a = "function eventGameInit()\n{"
        if a in t: t = t.replace(a, a + "\n\t// MFVAVAIL" + js2, 1)
    open(f, "w", encoding="utf-8").write(t)
print("MF-Fahrzeuge: %d Bauteile verfuegbar gemacht" % len(comps))
