"""juggernaut.py OUT - GDI-Walker-Artillerie wie der C&C3-Juggernaut (Wunsch 18.11. 19:09-19:30):
 "Es waere viel besser, wenn du den Mech aus dem WZ-Mod dazu als Basis nehmen wuerdest ... aber nimm einen anderen Rumpf ... falls es
  einen gibt, der noch naeher an die GDI-Version herankommt" und 19:30 (Bild CNCTW-Juggernaut): "Ich glaube der mittlere New-Paradigm-
  Rumpf ist von der Form her noch aehnlicher am Original" -> Scorpion (Body8MBT, drmbod08.pie) statt Python.
 - Beine: die Mech-Beine mit Laufanimation (Rumpf MechBody aus mechs.py).
 - Aufbau (dreht sich auf den Beinen): Scorpion-Rumpf mit WZ-Textur, 1,5-fach (die Mech-Beine sind gut doppelt so hoch wie ein Panzer).
 - Turm: der Turm der mittleren WZ-Panzerkanone (gleicher Massstab), die Engine zeichnet ihn ohne Neigung (modgdiart).
 - Drei Rohre der mittleren Panzerkanone nebeneinander (gleicher Massstab, 1,2-fach lang), vorn die etwas dickere blaue Muendung; sie
   schwenken beim Verankern in den Steilfeuer-Winkel.
 - Stuetzen (Bild 19:23: "sie klappen hinten vom Bein runter"): die Engine klappt je Bein eine Hydraulikstuetze von hinten am Bein nach
   unten und setzt sie schraeg hinter dem Bein auf (Modelle modgdistrut_* aus gdiart.py).
 - Waffe MechGDIArtillery (Steilfeuer wie die GDI-Artillerie, staerker), Vorlage "GDI Juggernaut" in der Cyborg-Fabrik wie die anderen
   Mechs. Ersetzt den GDI-Artillerie-Cyborg (dessen Vorlage entfaellt).
 - (19:23 "und dann noch eine Haubitzen-Version mit kuerzeren Stummeln", Bild Tiberian Twilight): MechGDIHowitzer, gleicher Aufbau, drei
   kurze dicke Rohre mit breiter Muendung; schwerere Granaten, langsamer.
Laeuft NACH mechs.py und gdiart.py.   juggernaut.py OUT"""
import sys, os, json, copy, math

OUT = sys.argv[1]
ST = os.path.join(OUT, "stats")
BD = os.path.join(OUT, "components", "bodies"); WD = os.path.join(OUT, "components", "weapons")
J = lambda n: json.load(open(os.path.join(ST, n + ".json"), encoding="utf-8"))
def Wj(n, d): json.dump(d, open(os.path.join(ST, n + ".json"), "w", encoding="utf-8"), indent="\t", sort_keys=True)

K = 1.5                      # Rumpf, Turm und Rohre (Verhaeltnis wie am Panzer)
BARREL_LEN = 1.2             # Rohre etwas laenger (C&C3: lange Rohre)
DX = 5.4                     # Rohrabstand (vor dem Massstab)


def read_pie(path):
    L = open(path, encoding="latin-1").read().replace("\r", "").split("\n")
    head = L[:2]
    tex = [l for l in L if l.startswith("TEXTURE")][0].split()
    ver = int(L[0].split()[1])
    tw, th = (float(tex[3]), float(tex[4])) if ver < 3 and len(tex) >= 5 and float(tex[3]) > 0 else (1.0, 1.0)
    ip = next(k for k, l in enumerate(L) if l.startswith("POINTS")); n = int(L[ip].split()[1])
    pts = [tuple(float(v) for v in L[ip + 1 + k].split()[:3]) for k in range(n)]
    iq = next(k for k, l in enumerate(L) if l.startswith("POLYGONS")); m = int(L[iq].split()[1])
    pols = []
    for k in range(m):
        t = L[iq + 1 + k].split(); c = int(t[1]); idx = [int(x) for x in t[2:2 + c]]
        uv = [float(v) for v in t[2 + c:2 + 3 * c]]
        pols.append((idx, [(uv[2 * j] / tw, uv[2 * j + 1] / th) for j in range(c)]))
    con = []
    if any(l.startswith("CONNECTORS") for l in L):
        ic = next(k for k, l in enumerate(L) if l.startswith("CONNECTORS")); nc = int(L[ic].split()[1])
        con = [tuple(float(v) for v in L[ic + 1 + k].split()[:3]) for k in range(nc)]
    return tex[2], pts, pols, con


def write_pie(path, page, parts, connectors=()):
    pts, pols = [], []
    for P, Q in parts:
        b = len(pts); pts += P
        for idx, uv in Q:
            pols.append("\t200 %d %s %s" % (len(idx), " ".join(str(b + i) for i in idx), " ".join("%.6f %.6f" % t for t in uv)))
    txt = ["PIE 3", "TYPE 10200", "TEXTURE 0 %s 0 0" % page, "LEVELS 1", "LEVEL 1", "POINTS %d" % len(pts)]
    txt += ["\t%.3f %.3f %.3f" % p for p in pts] + ["POLYGONS %d" % len(pols)] + pols
    if connectors:
        txt += ["CONNECTORS %d" % len(connectors)] + ["\t%d %d %d" % tuple(round(v) for v in c) for c in connectors]
    open(path, "w", encoding="latin-1", newline="\n").write("\n".join(txt + [""]))


# ---------------------------------------------------------------- Aufbau: Scorpion-Rumpf (auf dem Huefte-Anschluss der Mech-Beine)
HULL_PIE = "drmbod08.pie"                          # Scorpion = mittlerer New-Paradigm-Rumpf (19:30)
page_h, hp, hpol, hcon = read_pie(os.path.join(BD, HULL_PIE))
miny = min(p[1] for p in hp)
def hull_xf(p):   # Rumpf-Koordinaten -> Aufbau-Koordinaten (Ursprung = Anschluss an den Beinen)
    return (p[0] * K, 3.0 + (p[1] - miny - 1.5) * K, p[2] * K)
hull_pts = [hull_xf(p) for p in hp]
tc = hcon[0]                                       # Turm-Anschluss des Python (Datei: x, Tiefe, Hoehe)
turret_base = hull_xf((tc[0], tc[2], tc[1]))
TRUNNION_LOCAL = (0.0, 3.5, -8.0)                  # Rohrachse an der Turmfront (Koordinaten des Turms der mittleren Kanone)
trunnion = (turret_base[0] + TRUNNION_LOCAL[0] * K, turret_base[1] + TRUNNION_LOCAL[1] * K, turret_base[2] + TRUNNION_LOCAL[2] * K)
# Anschluss fuer die Waffe = Drehpunkt der Rohre (Datei-Reihenfolge x, Tiefe, Hoehe)
write_pie(os.path.join(WD, "mech_gdihull.pie"), page_h, [(hull_pts, hpol)], [(trunnion[0], trunnion[2], trunnion[1])])

# ---------------------------------------------------------------- Turm (ohne Neigung, um den Drehpunkt herum)
page_t, tp, tpol, _ = read_pie(os.path.join(WD, "trmcan.pie"))
write_pie(os.path.join(WD, "mech_gditurret.pie"), page_t,
          [([((x - TRUNNION_LOCAL[0]) * K, (y - TRUNNION_LOCAL[1]) * K, (z - TRUNNION_LOCAL[2]) * K) for (x, y, z) in tp], tpol)])

# ---------------------------------------------------------------- Drei Rohre der mittleren Panzerkanone mit dickerer Muendung
page_b, bp, bpol, _ = read_pie(os.path.join(WD, "gnmcan.pie"))
assert len(bp) == 8 and bp[0] == (0, 1, -30.5), "gnmcan.pie hat sich veraendert"
MZ_FRONT, MZ_BACK, MZ_C = -30.9, -25.3, (0.0, 3.5)
U = lambda *v: [(v[2 * j] / 256.0, v[2 * j + 1] / 256.0) for j in range(len(v) // 2)]
MZ_POL = [((3, 2, 1), U(16, 64, 12, 64, 12, 60)), ((3, 1, 0), U(16, 64, 12, 60, 16, 60)),
          ((0, 1, 5), U(6, 65, 12, 65, 12, 59)), ((0, 5, 4), U(6, 65, 12, 59, 6, 59)),
          ((1, 2, 6), U(6, 65, 12, 65, 12, 59)), ((1, 6, 5), U(6, 65, 12, 59, 6, 59)),
          ((2, 3, 7), U(6, 65, 12, 65, 12, 59)), ((2, 7, 6), U(6, 65, 12, 59, 6, 59)),
          ((3, 0, 4), U(6, 65, 12, 65, 12, 59)), ((3, 4, 7), U(6, 65, 12, 59, 6, 59)),
          ((5, 6, 7), U(6, 61, 12, 61, 12, 63)), ((4, 5, 7), U(6, 61, 12, 63, 6, 63))]


def barrels(fname, length, thick, mz_k, mz_len, dx):
    """drei Rohre nebeneinander: length = Laenge (1 = mittlere Kanone), thick = Dicke, mz_k = Muendung dicker als das Rohr,
    mz_len = Laenge der Muendung (1 = wie vorn an der mittleren Kanone)"""
    def xf(x, y, z, d):
        return ((x * thick + d) * K, (MZ_C[1] + (y - MZ_C[1]) * thick - TRUNNION_LOCAL[1]) * K, (z - TRUNNION_LOCAL[2]) * K * length)
    ring = [bp[i][:2] for i in (0, 1, 2, 3)]
    zf = MZ_FRONT
    zb = TRUNNION_LOCAL[2] + (MZ_BACK - TRUNNION_LOCAL[2]) - (MZ_BACK - MZ_FRONT) * (mz_len - 1.0)
    mz = [(MZ_C[0] + (x - MZ_C[0]) * mz_k, MZ_C[1] + (y - MZ_C[1]) * mz_k, z) for z in (zf, zb) for (x, y) in ring]
    parts = []
    for d in (-dx, 0.0, dx):
        parts.append(([xf(x, y, z, d) for (x, y, z) in bp], bpol))
        parts.append(([xf(x, y, z, d) for (x, y, z) in mz], [(list(i), uv) for i, uv in MZ_POL]))
    muzzle = xf(0, MZ_C[1], -30.5, 0)
    write_pie(os.path.join(WD, fname), page_b, parts, [(0, muzzle[2], 0)])
    return muzzle


muzzle = barrels("mech_gdiart.pie", BARREL_LEN, 1.0, 1.3, 1.0, DX)            # lange Rohre (C&C3)
muzzle_h = barrels("mech_gdihow.pie", 0.62, 1.55, 1.32, 1.6, 7.4)          # kurze dicke Haubitzen-Stummel (Tiberian Twilight)

# ---------------------------------------------------------------- Werte, Vorlage, Freischaltung
Wp = J("weapons"); Tp = J("templates")
base = "CyborgGDIArtillery" if "CyborgGDIArtillery" in Wp else "Mortar1Mk1"
w = copy.deepcopy(Wp[base])
w.update({"id": "MechGDIArtillery", "name": "Juggernaut Cannons", "model": "mech_gdiart.pie", "mountModel": "mech_gdihull.pie",
          "designable": 0, "rotate": 360, "numRounds": 3, "firePause": 140, "longRange": int(w.get("longRange", 1536) * 1.3),
          "recoilValue": 260, "weight": 900, "hitpoints": 260, "buildPower": 260, "buildPoints": 1200})
for k in ("damage", "radiusDamage"):
    if isinstance(w.get(k), (int, float)):
        w[k] = int(round(w[k] * 1.5))
Wp["MechGDIArtillery"] = w
h = copy.deepcopy(Wp[base])                        # Haubitze: schwerere Granaten, groesserer Wirkkreis, etwas weiter, langsamer
h.update({"id": "MechGDIHowitzer", "name": "Juggernaut Howitzers", "model": "mech_gdihow.pie", "mountModel": "mech_gdihull.pie",
          "designable": 0, "rotate": 360, "numRounds": 3, "firePause": 220, "longRange": int(h.get("longRange", 1536) * 1.45),
          "recoilValue": 320, "weight": 1000, "hitpoints": 280, "buildPower": 300, "buildPoints": 1400,
          "radius": int(h.get("radius", 48) * 1.35), "effectSize": int(h.get("effectSize", 75) * 1.3), "flightSpeed": 420,
          "weaponWav": Wp["Howitzer105Mk1"].get("weaponWav", h.get("weaponWav")) if "Howitzer105Mk1" in Wp else h.get("weaponWav")})
for k in ("damage", "radiusDamage"):
    if isinstance(h.get(k), (int, float)):
        h[k] = int(round(h[k] * 2.3))
Wp["MechGDIHowitzer"] = h
# (26.11. 22:35 "alte Skripte komplett bereinigen"): der Juggernaut ersetzt den GDI-Artillerie-Cyborg (19:20 "nein ... den Mech als Basis") -
# dessen Waffe war nur die Werte-Vorlage oben und wird jetzt samt Modell geloescht
Wp.pop("CyborgGDIArtillery", None)
for _d in ("components/weapons", "components/bodies"):
    _f = os.path.join(OUT, _d, "cy_gdiart.pie")
    if os.path.exists(_f): os.remove(_f)
Tp["Mech_GDIArtillery"] = {"available": True, "body": "MechBody", "id": "Mech_GDIArtillery", "name": "GDI Juggernaut",
                           "propulsion": "CyborgLegs", "type": "CYBORG_SUPER", "weapons": ["MechGDIArtillery"]}
Tp["Mech_GDIHowitzer"] = {"available": True, "body": "MechBody", "id": "Mech_GDIHowitzer", "name": "GDI Juggernaut Howitzer",
                          "propulsion": "CyborgLegs", "type": "CYBORG_SUPER", "weapons": ["MechGDIHowitzer"]}
Wj("weapons", Wp); Wj("templates", Tp)
M = os.path.join(OUT, "script", "modsetup.js")
js = open(M, encoding="utf-8").read()
for wid, note in (("MechGDIArtillery", "GDI Juggernaut (18.11.)"), ("MechGDIHowitzer", "GDI Juggernaut Haubitze (18.11.)")):
    line = '\ttry { makeComponentAvailable("%s", P); } catch (e) {}   // %s\n' % (wid, note)
    if line not in js:
        js = js.replace("function modSetupPlayer(P)\n{\n", "function modSetupPlayer(P)\n{\n" + line, 1)
        assert line in js, "modSetupPlayer nicht gefunden"
open(M, "w", encoding="utf-8").write(js)
print("GDI Juggernaut: %s x%.1f, Drehpunkt der Rohre %s, Muendung z=%.1f (Haubitze %.1f)"
      % (HULL_PIE, K, tuple(round(v, 1) for v in trunnion), muzzle[2], muzzle_h[2]))
