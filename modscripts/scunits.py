"""scunits.py OUT - (Wunsch 27.11. 19:27 "saemtliche 3d Einheiten, Modelle von SupCom in den SupCom-Ordner in der Hull Forge bringen"):
bringt die von scunits_prep.py EINMAL umgewandelten Supreme-Commander-Einheiten (nur lokal: w/supcom_local/scunits/) ins Paket:
 - Modelle sc_<code>.pie -> components/bodies, Texturen sc_<code>*.png -> texpages
 - je Einheit ein Rumpf "SC_<CODE>" in stats/body.json (nicht im normalen Designer: designable 0) - die Engine (modcompbody classify)
   sortiert sie im Rumpf-Baukasten und im Einheiten-Designer unter "SupCom" nach Fraktion und Art: "UEF - Land", "Aeon - Air",
   "Cybran - Naval", "Campaign - ..." usw.
 - Werte nach einem WZ-Rumpf gleicher Groesse (leicht/mittel/schwer/ueberschwer nach Laenge), Lebenspunkte aus SupCom (gedaempft),
   Gewicht/Leistung/Kosten mit der Groesse; keine WZ-Laufwerke (die SupCom-Modelle haben Ketten/Beine/Rumpf schon im Modell).
 - Die UEF-Transporter UEA0104/UEA0107 gibt es schon (supcomtrans.py) - nicht doppelt.
 - (Wunsch 27.11. 20:38 "so, dass sie im WZ-Vergleich immer noch sehr gross sind, aber nicht SupCom-Groesse"): alles bis 200 Einheiten
   (gut 1,5 Felder, groesste Ausdehnung) bleibt; groessere werden gestaucht: neu = 200 * Wurzel(alt / 200). CZAR x0,37 (11,5 -> 4,2 Felder),
   Atlantis x0,42, Fatboy x0,65 (3,7 -> 2,4), Monkeylord x0,73, Galactic Colossus x0,71, Schlachtschiffe etwa x0,5.
Laeuft NACH supcomtrans.py.   scunits.py OUT"""
import sys, os, json, copy, shutil

OUT = sys.argv[1]
SRC = "/home/claude/w/supcom_local/scunits"
ST = os.path.join(OUT, "stats")
if not os.path.exists(os.path.join(SRC, "catalog.json")):
    print("SupCom-Einheiten: nicht umgewandelt (supcom_local/scunits fehlt) - uebersprungen"); sys.exit(0)
cat = json.load(open(os.path.join(SRC, "catalog.json")))
B = json.load(open(os.path.join(ST, "body.json"), encoding="utf-8"))
SKIP = {"UEA0104", "UEA0107"}
TMPL = [(70, "LIGHT", "Body4ABT"), (150, "MEDIUM", "Body5REC"), (300, "HEAVY", "Body11ABT"), (1e9, "SUPER HEAVY", "Body14SUP")]
BD = os.path.join(OUT, "components", "bodies"); TP = os.path.join(OUT, "texpages")
T = 200.0


def shrink(c):
    m = max(float(c.get("len", 0)), float(c.get("height", 0)))
    return 1.0 if m <= T else (T * (m / T) ** 0.5) / m


def scaled_pie(src, dst, f):
    """Eckpunkte und Anschluesse mit f strecken (Normalen bleiben)"""
    lines = open(src, encoding="latin-1").read().split("\n")
    if f < 0.999:
        i = 0
        while i < len(lines):
            t = lines[i].split()
            if t and t[0] in ("POINTS", "CONNECTORS") and len(t) >= 2:
                n = int(t[1])
                for k in range(i + 1, min(len(lines), i + 1 + n)):
                    v = [float(x) * f for x in lines[k].split()[:3]]
                    lines[k] = ("\t%.3f %.3f %.3f" % tuple(v)) if t[0] == "POINTS" else ("\t%d %d %d" % tuple(int(round(x)) for x in v))
                i += n
            i += 1
    open(dst, "w", encoding="latin-1", newline="\n").write("\n".join(lines))


n = 0
for code, c in sorted(cat.items()):
    if code in SKIP:
        continue
    lo = code.lower()
    pie = os.path.join(SRC, "pies", "sc_%s.pie" % lo)
    if not os.path.exists(pie):
        continue
    sf = shrink(c)
    scaled_pie(pie, os.path.join(BD, "sc_%s.pie" % lo), sf)
    for suf in ("", "_tcmask", "_nm", "_sm"):
        tf = os.path.join(SRC, "tex", "sc_%s%s.png" % (lo, suf))
        if os.path.exists(tf):
            shutil.copyfile(tf, os.path.join(TP, "sc_%s%s.png" % (lo, suf)))
    L = float(c.get("len", 50)) * sf
    size, tid = next((s, t) for lim, s, t in TMPL if L < lim)
    if tid not in B:
        tid = next(iter(B))
    b = copy.deepcopy(B[tid])
    for k in ("propulsionExtraModels", "weaponSlots", "designable", "usageClass"):
        b.pop(k, None)
    f = min(12.0, max(0.6, (L / 50.0) ** 1.2))
    hp = float(c.get("hp") or 0)
    if hp > 0:
        hpv = int(round(130 * (hp / 300.0) ** 0.6))
    else:
        hpv = int(round(b.get("hitpoints", 150) * f ** 0.7))
    b.update({"id": "SC_" + code, "name": c["name"], "model": "sc_%s.pie" % lo, "size": size, "designable": 0, "weaponSlots": 1,
              "hitpoints": max(40, min(9000, hpv))})
    for k in ("weight", "powerOutput", "buildPower", "buildPoints"):
        if isinstance(b.get(k), (int, float)):
            b[k] = int(round(b[k] * f))
    B["SC_" + code] = b
    n += 1
json.dump(B, open(os.path.join(ST, "body.json"), "w", encoding="utf-8"), indent="\t", sort_keys=True)
print("SupCom-Einheiten: %d Rumpfe (SC_*) fuer Rumpf-Baukasten und Einheiten-Designer" % n)
