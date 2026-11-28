"""defrange.py OUT - (Wunsch 27.11. 22:05 "Reichweite von Verteidigungsanlagen wieder erhoehen, falls verringert. (die Scav-Bunker
und so haben eine viel zu kurze Reichweite)"):
Der Mod halbiert ALLE Reichweiten (wz_scale.py --range-factor 0.5, passend zu den halb so grossen Einheiten) - Bauten und Fahrzeuge
gleich, der Scav-Bunker (MG3-Tower) hat damit 496 = 3,9 Felder wie der Projekt-HMG-Bunker.
Jetzt: Verteidigungsanlagen (DEFENSE, FORTRESS) mit Direktfeuer-Waffen schiessen x1,5 so weit (= 75 % der Vanilla-Reichweite) und damit
weiter als dieselbe Waffe auf einem Fahrzeug. Steilfeuer-Artillerie (Moerser-/Haubitzen-Stellungen ...) bleibt wie sie ist.
 - Waffen, die auch Fahrzeuge/Cyborgs/Vorlagen/Skripte nutzen, bekommen fuer die Bauten eine Kopie "<id>-Def" (nicht im Designer);
   reine Bauwerkswaffen werden direkt geaendert.
 - Sicht: diese Bauten bekommen statt des Standard-Sensors (DefaultSensor1Mk1 512, BaBaSensor 320) eine Kopie mit x1,5 Sichtweite,
   damit sie die neue Reichweite auch ohne fremde Augen nutzen.
Laeuft NACH kanon.py/loadfix.py (kanon setzt sonst Werte zurueck), VOR clean.py."""
import sys, os, json, glob, re, copy

OUT = sys.argv[1]
F = 1.5
ST = os.path.join(OUT, "stats")
SENSORS = ("DefaultSensor1Mk1", "BaBaSensor")


def load(n):
    return json.load(open(os.path.join(ST, n + ".json"), encoding="utf-8"))


def save(n, d):
    json.dump(d, open(os.path.join(ST, n + ".json"), "w", encoding="utf-8"), indent="\t", sort_keys=True)


S = load("structure"); W = load("weapons"); SE = load("sensor"); T = load("templates")
DEFT = ("DEFENSE", "FORTRESS")


def direct(w):
    return "INDIRECT" not in str(W.get(w, {}).get("movementModel", "DIRECT")).upper()


# wer nutzt die Waffe ausser Verteidigungsbauten?
other = set()
for t in T.values():
    if isinstance(t, dict):
        other.update(t.get("weapons") or [])
for k, s in S.items():
    if isinstance(s, dict) and s.get("type") not in DEFT:
        other.update(s.get("weapons") or [])
for k, w in W.items():
    if isinstance(w, dict) and w.get("designable"):
        other.add(k)
js = ""
for p in glob.glob(os.path.join(OUT, "**", "*.js"), recursive=True) + \
        glob.glob("/home/claude/warzone2100-modernized/data/**/*.js", recursive=True):
    try:
        js += open(p, encoding="utf-8", errors="ignore").read()
    except OSError:
        pass
used_js = set(re.findall(r"[\"']([A-Za-z0-9_\-]+)[\"']", js))

remap = {}; n_s = 0; n_sens = 0; changed = []
for k, s in sorted(S.items()):
    if not isinstance(s, dict) or s.get("type") not in DEFT:
        continue
    ws = s.get("weapons") or []
    if not any(w in W and direct(w) for w in ws):
        continue
    nw = []
    for w in ws:
        if w not in W or not direct(w):
            nw.append(w); continue
        if w not in remap:
            if w in other or w in used_js:
                c = w + "-Def"
                if c not in W:
                    W[c] = copy.deepcopy(W[w]); W[c]["id"] = c; W[c]["designable"] = 0
                    W[c].pop("usageClass", None)
                    tgt = W[c]
                else:
                    tgt = None
            else:
                c = w; tgt = W[w]
            if tgt is not None:
                for key in ("longRange", "shortRange"):
                    if isinstance(tgt.get(key), (int, float)) and tgt[key]:
                        tgt[key] = int(round(tgt[key] * F))
                changed.append((w, c, tgt.get("longRange")))
            remap[w] = c
        nw.append(remap[w])
    s["weapons"] = nw
    sid = s.get("sensorID")
    if sid in SENSORS and sid in SE:
        c = sid + "-Def"
        if c not in SE:
            SE[c] = copy.deepcopy(SE[sid]); SE[c]["id"] = c
            SE[c]["range"] = int(round(SE[sid]["range"] * F)); SE[c].pop("designable", None)
        s["sensorID"] = c; n_sens += 1
    n_s += 1
save("structure", S); save("weapons", W); save("sensor", SE)
print("Verteidigungs-Reichweite x%.1f: %d Bauten, %d Waffen (%d Kopien -Def), %d Bauten mit weiterer Sicht"
      % (F, n_s, len(changed), sum(1 for a, b, _ in changed if a != b), n_sens))
for a, b, lr in changed:
    if a in ("MG3-Tower", "BabaTowerMG", "BabaNestMG", "BabaPitRocket", "BabaCannon", "MG2-Tower", "Rocket-LtA-T"):
        print("   %s -> %s longRange %s" % (a, b, lr))
