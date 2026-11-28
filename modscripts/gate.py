"""gate.py OUT - Wunsch 16.11. 19:54/19:55: Scav-Mauer-Tor. Ein Klick (mit gewaehltem Baufahrzeug) auf einen geraden Scav-Mauerabschnitt baut
dort ein Tor (Engine modbuild::gateFromWall, die Mauer wird ersetzt). Modell: zwei Backstein-Pfosten (Textur der Scav-Mauer) und dazwischen
ein Tor aus Wellblech (gleiche Texturseite wie die Mauer). Fuer Ecken/T-Stuecke/Kreuzungen nimmt das Tor die Formen der Scav-Mauer.
Wie jedes WZ-Tor senkt es sich zum Durchfahren eigener Einheiten in den Boden."""
import sys, os, json
OUT = sys.argv[1]
ST = os.path.join(OUT, "stats")

def box(x0, x1, y0, y1, z0, z1, uv, pts, polys, ends=None, rot=False):
    """Quader. uv = (u0, v0, u1, v1) fuer Vorder-/Rueckseite: u laeuft entlang der Breite, v von oben (v0) nach unten (v1);
    rot=True: wie die Scav-Mauer - v entlang der Breite, u entlang der Hoehe. ends = uv fuer Stirnseiten/Deckel."""
    b = len(pts)
    pts += [(x0, y0, z0), (x1, y0, z0), (x1, y1, z0), (x0, y1, z0), (x0, y0, z1), (x1, y0, z1), (x1, y1, z1), (x0, y1, z1)]
    def face(i0, i1, i2, i3, q):
        # i0 unten-links, i1 unten-rechts, i2 oben-rechts, i3 oben-links (von aussen gesehen)
        u0, v0, u1, v1 = q
        if rot:
            t = {i0: (u0, v0), i1: (u0, v1), i2: (u1, v1), i3: (u1, v0)}
        else:
            t = {i0: (u0, v1), i1: (u1, v1), i2: (u1, v0), i3: (u0, v0)}
        polys.append((i0, i2, i1, t[i0], t[i2], t[i1]))
        polys.append((i0, i3, i2, t[i0], t[i3], t[i2]))
    e = ends or uv
    face(b + 0, b + 1, b + 2, b + 3, uv)    # vorn (z0)
    face(b + 5, b + 4, b + 7, b + 6, uv)    # hinten (z1)
    face(b + 4, b + 0, b + 3, b + 7, e)     # links
    face(b + 1, b + 5, b + 6, b + 2, e)     # rechts
    face(b + 3, b + 2, b + 6, b + 7, e)     # oben

pts, polys = [], []
BRICK = (158, 1, 162, 36)          # Backsteinstreifen der Scav-Mauer (wie dort gedreht aufgetragen)
BRICK_TOP = (224, 0, 228, 20)
GRILLE = (163, 29, 181, 41)        # Eisengitter auf braunem Rahmen (Scav-Seite 7)
METAL = (167, 93, 197, 125)        # graues Wellblech (senkrechte Rippen)
box(-64, -48, 0, 46, -10, 10, BRICK, pts, polys, BRICK_TOP, rot=True)   # Pfosten links (hoeher als die Mauer)
box(48, 64, 0, 46, -10, 10, BRICK, pts, polys, BRICK_TOP, rot=True)     # Pfosten rechts
box(-48, 0, 2, 36, -4, 4, GRILLE, pts, polys, METAL)                    # linker Torfluegel (Gitter)
box(0, 48, 2, 36, -4, 4, GRILLE, pts, polys, METAL)                     # rechter Torfluegel
box(-48, 48, 34, 39, -5, 5, METAL, pts, polys)                          # Querriegel oben (Wellblech)
L = ["PIE 2", "TYPE 200", "TEXTURE 0 page-7-barbarians-arizona.png 256 256", "LEVELS 1", "LEVEL 1", "POINTS %d" % len(pts)]
L += ["\t%d %d %d" % p for p in pts]
L += ["POLYGONS %d" % len(polys)]
for a, b, c, ua, ub, uc in polys:
    L.append("\t200 3 %d %d %d %d %d %d %d %d %d" % (a, b, c, ua[0], ua[1], ub[0], ub[1], uc[0], uc[1]))
os.makedirs(os.path.join(OUT, "structs"), exist_ok=True)
open(os.path.join(OUT, "structs", "scavgate.pie"), "w", newline="").write("\n".join(L) + "\n")

S = json.load(open(os.path.join(ST, "structure.json"), encoding="utf-8"))
w = S["A0BaBaHorizontalWall"]
g = dict(w)
g.update({"id": "A0BaBaGate", "name": "Scavenger Gate", "type": "GATE", "hitpoints": int(w.get("hitpoints", 100) * 1.3),
          "buildPoints": int(w.get("buildPoints", 10) * 2), "buildPower": int(w.get("buildPower", 10) * 2),
          "structureModel": ["scavgate.pie", "blbrbwlx.pie", "blbrbwlt.pie", "blbrbwll.pie"]})
S["A0BaBaGate"] = g
json.dump(S, open(os.path.join(ST, "structure.json"), "w", encoding="utf-8"), indent="\t", sort_keys=True)
R = json.load(open(os.path.join(ST, "research.json"), encoding="utf-8"))
n = 0
for k, v in R.items():
    if "A0BaBaHorizontalWall" in v.get("resultStructures", []) and "A0BaBaGate" not in v["resultStructures"]:
        v["resultStructures"].append("A0BaBaGate"); n += 1
json.dump(R, open(os.path.join(ST, "research.json"), "w", encoding="utf-8"), indent="\t", sort_keys=True)
# Name im Spiel (Uebersetzungsdatei, falls vorhanden)
print("Scav-Tor: A0BaBaGate (%d Punkte, %d Flaechen), freigeschaltet in %d Forschung(en)" % (len(pts), len(polys), n))
