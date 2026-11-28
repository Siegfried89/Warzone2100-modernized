"""excavator.py OUT - Wunsch 16.11. 18:44 / 19:07: Der gelbe Bagger (Koerper B2crane2, Arm cranearm2) hatte zwei klobige, starre
Kettenkaesten (cranebody2.pie aus Ultimate Scavengers). Es gibt aber das zweite Baggermodell (B2crane1 = cranebody1.pie, Original-WZ-Scav-Kran)
mit guten, detaillierten Ketten (Laufraeder, Kettenglieder). Der gelbe Bagger bekommt dieses Fahrwerk: cranebody1 auf die Mitte gesetzt
(es war 8,5 Einheiten nach vorn versetzt) -> cranebody2t.pie.  Das WZ-Panzerlaufwerk (erster Versuch) ist wieder raus.   excavator.py OUT"""
import sys, os, json
import numpy as np

OUT = sys.argv[1]
BD = os.path.join(OUT, "components", "bodies")

L = open(os.path.join(BD, "cranebody1.pie"), encoding="latin-1").read().replace("\r", "").split("\n")
i = next(k for k, l in enumerate(L) if l.startswith("POINTS")); n = int(L[i].split()[1])
P = np.array([[float(x) for x in l.split()[:3]] for l in L[i + 1:i + 1 + n]])
dz = -(P[:, 2].min() + P[:, 2].max()) / 2.0
P[:, 2] += dz
out = L[:i + 1] + ["\t%.3f %.3f %.3f" % tuple(p) for p in P] + L[i + 1 + n:]
open(os.path.join(BD, "cranebody2t.pie"), "w", encoding="latin-1", newline="").write("\n".join(out))

sp = os.path.join(OUT, "stats", "body.json"); B = json.load(open(sp, encoding="utf-8"))
B["B2crane2"]["model"] = "cranebody2t.pie"
B["B2crane2"].pop("propulsionExtraModels", None)
json.dump(B, open(sp, "w", encoding="utf-8"), indent="\t", sort_keys=True)
print("Bagger: gelber Bagger (B2crane2) faehrt jetzt auf den Ketten des Scav-Krans (cranebody1, um %.1f zentriert)" % dz)

# (19:10) Farbe wie auf dem Referenzbild (CASE-Bagger): sauberes Baumaschinen-Gelb statt Rost-Flecken
import subprocess
subprocess.run([sys.executable, "-I", "/home/claude/w/recolor_case.py", os.path.join(OUT, "texpages", "page-411-scavcrane.png")], check=True)

# (Wunsch 22.11. 16:01 "Bagger sollen eine kleinere Kollisionsbox haben, damit sie nicht sehr schnell von Gebaeuden eingeklemmt werden"):
# Ausweichradius 26 statt 40 (leichter Rumpf) - schlank genug fuer eine Feldluecke, auch in der Viertel-Fassung (64er-Felder)
B = json.load(open(sp, encoding="utf-8"))
for k in B:
    if k.startswith("B2crane"):
        B[k]["collisionRadius"] = 26
json.dump(B, open(sp, "w", encoding="utf-8"), indent="\t", sort_keys=True)
print("Bagger: Kollisionsradius 26 fuer", ", ".join(k for k in B if k.startswith("B2crane")))
