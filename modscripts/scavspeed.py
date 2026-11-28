"""scavspeed.py OUT - (Wunsch 22.11. 16:18 "Warum sind Panzer (z. B. Python Ketten schwere Kanone) jetzt ploetzlich so wahnsinnig schnell?
... die sollten genauso langsam sein wie vanilla"): Im Konstrukteur sind nur die Scav-Fassungen der Antriebe waehlbar (tracked0x-Scav usw.,
Werte aus Ultimate Scavengers: doppelte Hoechstgeschwindigkeit, weniger als ein Drittel des Gewichts) - ein Python mit schwerer Kanone raste
damit. Ketten und Halbketten der Scav-Fassung bekommen Tempo und Gewicht der normalen Fassung (wie Vanilla, im halben Massstab).
(18:17) jetzt ALLE Scav-Antriebe, dazu Schiffe einheitlich halbes Tempo. Am Ende von bu2.sh (nach allen Antriebs-Aenderungen)."""
import sys, os, json

OUT = sys.argv[1]
sp = os.path.join(OUT, "stats", "propulsion.json")
P = json.load(open(sp, encoding="utf-8"))
ch = []
for k, v in P.items():
    # (Wunsch 22.11. 18:17 "Tempo halbiert ... sollte das dann nicht uniform fuer alle gelten?"): ALLE Scav-Fassungen (auch Raeder,
    # Luftkissen, Cyborg-Beine) laufen wie ihre normale Fassung - vorher waren nur Ketten/Halbketten angeglichen, die uebrigen fuhren mit
    # vollem Original-Tempo (doppelt so schnell wie alles andere im halben Massstab)
    if not k.endswith("-Scav"): continue
    base = P.get(k[:-5])
    if base is None: continue
    for f in ("speed", "weight"):
        if f in base: v[f] = base[f]
    ch.append("%s %s/%s" % (k, v.get("speed"), v.get("weight")))
# Schiffe: einheitlich halbes Mehrspieler-Tempo wie alle Antriebe (vorher 85 statt 150)
if "Naval" in P and P["Naval"].get("speed") != 150:
    P["Naval"]["speed"] = 150; ch.append("Naval 150")
json.dump(P, open(sp, "w", encoding="utf-8"), indent="\t", sort_keys=True)
print("Scav-Ketten wie Vanilla:", ", ".join(ch))
