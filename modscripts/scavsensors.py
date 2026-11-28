"""scavsensors.py OUT - (Wunsch 26.11. 17:31) "ein Sensorturm (nicht nur der Scavenger Tier-0-Spaehturm). Uebrigens BEIDE von Anfang an
baubar machen fuer Scavenger": Scavenger-Spieler (Fraktion 0, wie die Huette) koennen ab Spielbeginn den Scav-Spaehturm (A0BaBaLookout)
UND den richtigen Sensorturm (Sys-SensoTower01) bauen. NACH modsetup.py.   scavsensors.py OUT"""
import sys, os
OUT = sys.argv[1]
M = os.path.join(OUT, "script", "modsetup.js")
js = open(M, encoding="utf-8").read()
TAG = "// Sensortuerme fuer Scavengers (26.11.)"
if TAG not in js:
    add = ('\ttry { var fSe = 0; try { fSe = playerData[P].faction; } catch (e2) {} if (!fSe) { ["A0BaBaLookout", "Sys-SensoTower01"].forEach('
           'function (s) { try { enableStructure(s, P); } catch (e3) {} }); } } catch (e) {}   ' + TAG + '\n')
    a = "function modSetupPlayer(P)\n{\n"
    assert a in js
    js = js.replace(a, a + add, 1)
    open(M, "w", encoding="utf-8").write(js)
print("Scavengers: Spaehturm + Sensorturm ab Start baubar")
