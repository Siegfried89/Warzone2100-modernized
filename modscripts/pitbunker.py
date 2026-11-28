"""pitbunker.py OUT - (Wunsch 24.11. 15:33) "Die Moeglichkeit in eine bereits vorhandene oktagonale Sandsackstellung einen Beton-Bunker
(Scav-Upgrade) zu bauen. Und in eine quadratische Sandsackstellung einen Scav-Wellblech-Bunker."
(24.11. 16:27 "Man muss sie selbst hineinbauen koennen. Evtl. Modulfunktion verwenden"): Man baut den GEWOEHNLICHEN Bunker aus dem
Baumenue in die eigene, fertige Stellung hinein (oder klickt die Stellung mit einem Bau-Lkw an, wie beim Modul) - die Engine
(modupgrade, stats/structcombine.json) macht daraus beim Baubeginn das Ergebnis-Bauwerk, das die Stellung ersetzt:
 - Betonbunker (A0BaBaBunkerConcrete, nach R-Defense-BunkerConcrete) in die Sechseck-Stellung (A0BaBaPitHex) -> A0BaBaBunkerPitHex
 - Scav-Bunker (A0BaBaBunker, ab Start) in die quadratische Sandsack-Stellung (A0BaBaPitSquare)            -> A0BaBaBunkerPitSquare
(29.11.) Die Ergebnis-Bauwerke stehen jetzt AUCH im Baumenue (ab Start). stats/structupgrades.json: Ergebnis -> Stellung (ersetzt sie).
Modell: PIE 4 mit zwei Ebenen (Textur je Ebene) - Ebene 1 die Stellung unveraendert, Ebene 2 der Bunker, etwas verkleinert und in die
Mitte des Sandsack-Rings gerueckt (der Eingangsgraben der Stellung bleibt frei). Werte: Bunker etwas zaeher (Sandsaecke drumherum),
Bau etwas guenstiger (die Stellung steht schon). NACH bunkermine.py.   pitbunker.py OUT"""
import sys, os, json

OUT = sys.argv[1]
SD = os.path.join(OUT, "structs")
ST = os.path.join(OUT, "stats")


def find(name):
    # (29.11.) auch in den Vanilla-Daten suchen: beim vollen bu2-Lauf liegt blpilbox.pie an dieser Stelle noch nicht in OUT/structs - darum
    # fehlten die Bunker-in-Stellung-Bauwerke seit Paket 266 ganz (SystemExit ohne Traceback)
    here = os.path.dirname(os.path.abspath(__file__))
    for d in (SD, "/tmp/claude-0/cmp/base/structs", os.path.join(here, "base", "structs"), os.path.join(here, "extra", "structs")):
        if not os.path.isdir(d):
            continue
        for f in os.listdir(d):
            if f.lower() == name.lower():
                return os.path.join(d, f)
    raise SystemExit("pitbunker: Modell fehlt: " + name)


def parse(path):
    """-> (Kopfzeilen der Ebene [TEXTURE/NORMALMAP/SPECULARMAP/TCMASK], TYPE, Punkte, Polygone (UV normiert), Anschluesse)"""
    L = open(path, encoding="latin-1").read().replace("\r", "").split("\n")
    ver = int(L[0].split()[1])
    typ = next(l.split()[1] for l in L if l.startswith("TYPE"))
    tex = [l.strip() for l in L if l.split()[:1] and l.split()[0] in ("TEXTURE", "NORMALMAP", "SPECULARMAP", "TCMASK")]
    tw = th = 1.0
    for l in tex:
        p = l.split()
        if p[0] == "TEXTURE" and ver == 2 and len(p) >= 5:
            tw, th = float(p[3]) or 256.0, float(p[4]) or 256.0
    # in PIE 4 haben die Texturzeilen keine Groesse
    tex = [(" ".join(l.split()[:3]) + " 0 0") if l.startswith("TEXTURE") else l for l in tex]
    li = next(k for k, l in enumerate(L) if l.startswith("LEVEL 1"))
    pi = next(k for k in range(li, len(L)) if L[k].startswith("POINTS"))
    n = int(L[pi].split()[1])
    pts = [list(map(float, L[pi + 1 + q].split()[:3])) for q in range(n)]
    qi = next(k for k in range(pi, len(L)) if L[k].startswith("POLYGONS"))
    m = int(L[qi].split()[1])
    pol = []
    for q in range(m):
        p = L[qi + 1 + q].split()
        c = int(p[1])
        uv = list(map(float, p[2 + c:2 + c + 2 * c]))
        if ver == 2:
            uv = [u / tw if k % 2 == 0 else u / th for k, u in enumerate(uv)]
        pol.append((p[0], [int(v) for v in p[2:2 + c]], uv))
    conn = []
    for k in range(qi, len(L)):
        if L[k].startswith("CONNECTORS"):
            conn = [list(map(float, L[k + 1 + q].split()[:3])) for q in range(int(L[k].split()[1]))]
            break
        if L[k].startswith("LEVEL "):
            break
    return typ, tex, pts, pol, conn


def level(typ, tex, pts, pol, conn=None):
    out = ["TYPE %s" % typ] + tex + ["POINTS %d" % len(pts)]
    out += ["\t%s %s %s" % tuple(("%.4f" % v).rstrip("0").rstrip(".") for v in p) for p in pts]
    out += ["POLYGONS %d" % len(pol)]
    for flags, idx, uv in pol:
        out.append("\t%s %d %s %s" % (flags, len(idx), " ".join(str(i) for i in idx), " ".join("%.6f" % u for u in uv)))
    if conn:
        out += ["CONNECTORS %d" % len(conn)] + ["\t%s %s %s" % tuple(("%.2f" % v).rstrip("0").rstrip(".") for v in c) for c in conn]
    return out


def build(pit, bunker, outname, scale, dz):
    ptyp, ptex, ppts, ppol, pconn = parse(find(pit))
    btyp, btex, bpts, bpol, bconn = parse(find(bunker))
    # Bunker: verkleinern, auf die Mitte des Sandsack-Rings ruecken (PIE: x, y hoch, z)
    bpts = [[x * scale, y * scale, z * scale + dz] for x, y, z in bpts]
    # Anschluesse in der Datei: x, Tiefe, Hoehe (die Engine dreht sie als xzy) - wie beim Bunker (keiner = keiner, wie beim Scav-Bunker);
    # in Ebene 1, dort liest die Engine die Waffenanschluesse
    bconn = [[x * scale, y * scale + dz, z * scale] for x, y, z in bconn]
    out = ["PIE 4", "TYPE %s" % ptyp] + ptex + ["LEVELS 2", "LEVEL 1"] + level(ptyp, ptex, ppts, ppol, bconn)
    out += ["LEVEL 2"] + level(btyp, btex, bpts, bpol)
    out.append("")
    open(os.path.join(SD, outname), "w", encoding="latin-1", newline="").write("\n".join(out))
    return len(ppol), len(bpol)


sp = os.path.join(ST, "structure.json")
S = json.load(open(sp, encoding="utf-8"))
if "A0BaBaPitHex" not in S or "A0BaBaBunkerConcrete" not in S or "A0BaBaPitSquare" not in S or "A0BaBaBunker" not in S:
    raise SystemExit("pitbunker: Grundbauwerke fehlen")

n1 = build("pithx.pie", S["A0BaBaBunkerConcrete"]["structureModel"][0], "pithx_bunker.pie", 0.86, 5.0)
n2 = build("pitsq.pie", S["A0BaBaBunker"]["structureModel"][0], "pitsq_bunker.pie", 0.88, 5.0)

e = dict(S["A0BaBaBunkerConcrete"])
e.update({"id": "A0BaBaBunkerPitHex", "name": "Concrete Bunker (in Hex Pit)", "structureModel": ["pithx_bunker.pie"],
          "hitpoints": int(e.get("hitpoints", 500) * 1.15), "armour": int(e.get("armour", 20)) + 2,
          "buildPower": int(e.get("buildPower", 340) * 0.85), "buildPoints": int(e.get("buildPoints", 800) * 0.85)})
S["A0BaBaBunkerPitHex"] = e
e = dict(S["A0BaBaBunker"])
e.update({"id": "A0BaBaBunkerPitSquare", "name": "Scavenger Bunker (in Sandbag Pit)", "structureModel": ["pitsq_bunker.pie"],
          "hitpoints": int(e.get("hitpoints", 300) * 1.15), "armour": int(e.get("armour", 10)) + 2,
          "buildPower": max(10, int(e.get("buildPower", 100) * 0.85)), "buildPoints": max(5, int(e.get("buildPoints", 10) * 0.85))})
S["A0BaBaBunkerPitSquare"] = e
json.dump(S, open(sp, "w", encoding="utf-8"), indent="\t", sort_keys=True)

rp = os.path.join(ST, "research.json")
R = json.load(open(rp, encoding="utf-8"))
for r in R.values():
    if isinstance(r, dict) and isinstance(r.get("resultStructures"), list):
        r["resultStructures"] = [x for x in r["resultStructures"] if x not in ("A0BaBaBunkerPitHex", "A0BaBaBunkerPitSquare")]
# (Wunsch 29.11. 00:29 "Beide Bunker ... sollen am anfang baubar sein. nicht NUR als upgrade"): zusaetzlich ab Start im Baumenue
# (Start-Forschung R-Sys-Spade1Mk1); hineinbauen in die eigene Stellung geht weiter (structcombine/structupgrades)
sp1 = R.get("R-Sys-Spade1Mk1")
if isinstance(sp1, dict):
    lst = sp1.setdefault("resultStructures", [])
    for x in ("A0BaBaBunkerPitHex", "A0BaBaBunkerPitSquare"):
        if x not in lst: lst.append(x)
json.dump(R, open(rp, "w", encoding="utf-8"), indent="\t", sort_keys=True)
cp = os.path.join(ST, "structcombine.json")
C = json.load(open(cp, encoding="utf-8")) if os.path.exists(cp) else {}
C.setdefault("A0BaBaPitHex", {})["A0BaBaBunkerConcrete"] = "A0BaBaBunkerPitHex"
C.setdefault("A0BaBaPitSquare", {})["A0BaBaBunker"] = "A0BaBaBunkerPitSquare"
json.dump(C, open(cp, "w", encoding="utf-8"), indent="\t")

up = os.path.join(ST, "structupgrades.json")
U = json.load(open(up, encoding="utf-8")) if os.path.exists(up) else {}
U["A0BaBaBunkerPitHex"] = "A0BaBaPitHex"
U["A0BaBaBunkerPitSquare"] = "A0BaBaPitSquare"
json.dump(U, open(up, "w", encoding="utf-8"), indent="\t")
print("Bunker in Stellungen: Betonbunker in Sechseck-Stellung (%d+%d Flaechen), Scav-Bunker in Sandsack-Stellung (%d+%d Flaechen)" % (n1 + n2))
