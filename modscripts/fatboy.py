"""fatboy.py OUT [preview.png] - Wunsch 18.11. 16:24: "Versuche aus nur WZ Teilen den Fatboy aus Supreme Commander nachzubauen.
(4 getrennte Kettensysteme, viele Flak und Geschuetze darauf etc.) Und eine Fabrikenfunktion wie in SupCom hinzufuegen. Die Texturen
bitte immer alle von WZ nehmen, damit es nach WZ aussieht."

Nur WZ-Teile, nur WZ-Texturen:
 - Rumpf components/bodies/modfatboy.pie: aus Python-Rumpfen (drhbod11, Texturseite page-14-droid-hubs wie alle WZ-Rumpfe)
   zusammengesetzt - breiter, flacher Hauptrumpf, abgeschraegter Bug, Fabrik-Aufbau hinten mit Ausfahrt (Rampe) nach hinten,
   Kommandostand vorn, Seitenkaesten fuer die Flak. 8 Waffenplaetze (Anschluesse): 4 x Schwere Kanone an den Ecken des Decks,
   4 x Cyclone-Flak (zwei an den Seiten, zwei oben auf der Fabrik).
 - Laufwerk components/prop/modfatboy_trk.pie: VIER getrennte Kettenlaufwerke (je zwei Python-Ketten prhltrk3/prhrtrk3, laenger und
   hoeher) an den vier Ecken - mit der laufenden Kettentextur aus tracksanim.py (Flaechen samt Animation uebernommen).
 - Schildkuppel wie der UEF-Schild in Supreme Commander (modshield): eingebauter Schild-Sensor "FatboyShield".
 - Fabrik (Engine modmobilefactory): Fabrik-Kern A0FatboyFactory (structure.json "mobileFactoryCore": 1) - Klick auf den Fatboy
   oeffnet seine Bauliste; die Einheiten rollen hinten heraus, der Sammelpunkt faehrt mit. Baut Boden-Fahrzeuge (keine Cyborgs,
   keine Flieger, keinen weiteren Fatboy) - wie in SupCom.
 - Forschung "Experimental Mobile Factory - Fatboy" (nach Tiger-Rumpf, Schwerer Kanone, Cyclone-Flak).
Laeuft NACH tracksanim.py (uebernimmt die Kettenanimation).   fatboy.py OUT"""
import sys, os, json, math, copy
import numpy as np

OUT = sys.argv[1]
PREVIEW = sys.argv[2] if len(sys.argv) > 2 else None
ST = os.path.join(OUT, "stats")
BODIES = os.path.join(OUT, "components", "bodies")
PROP = os.path.join(OUT, "components", "prop")
STRUCTS = os.path.join(OUT, "structs")


def J(n):
    return json.load(open(os.path.join(ST, n + ".json"), encoding="utf-8"))


def W(n, d):
    json.dump(d, open(os.path.join(ST, n + ".json"), "w", encoding="utf-8"), indent="\t", sort_keys=True)


# ------------------------------------------------------------------------------------------------ PIE lesen/schreiben
class Mesh:
    def __init__(self):
        self.P = np.zeros((0, 3))
        self.F = []          # (flags_hex_str, [idx...], [(u,v)...], anim) anim = (frames, rate, w, h) oder None

    def add(self, other):
        off = len(self.P)
        self.P = np.vstack([self.P, other.P]) if len(self.P) else other.P.copy()
        for fl, idx, uv, an in other.F:
            self.F.append((fl, [i + off for i in idx], list(uv), an))
        return self


def read_pie(path):
    t = open(path, encoding="latin-1").read().replace("\r", "").split("\n")
    ver = 3; tw = th = 1.0
    m = Mesh(); conn = []
    i = 0
    lvl = 0
    while i < len(t):
        w = t[i].split()
        if not w:
            i += 1; continue
        if w[0] == "PIE":
            ver = int(w[1])
        elif w[0] == "TEXTURE":
            tw, th = float(w[3]), float(w[4])
        elif w[0] == "LEVEL":
            lvl += 1
        elif w[0] == "POINTS" and lvl == 1:
            n = int(w[1])
            m.P = np.array([[float(v) for v in t[i + 1 + k].split()[:3]] for k in range(n)])
            i += n
        elif w[0] == "POLYGONS" and lvl == 1:
            n = int(w[1])
            for k in range(n):
                v = t[i + 1 + k].split()
                fl = v[0]; nv = int(v[1]); idx = [int(x) for x in v[2:2 + nv]]
                rest = v[2 + nv:]
                an = None
                if int(fl, 16) & 0x4000:
                    an = tuple(rest[:4]); rest = rest[4:]
                uv = [(float(rest[2 * j]), float(rest[2 * j + 1])) for j in range(nv)]
                if ver < 3:
                    uv = [(a / tw, b / th) for a, b in uv]
                m.F.append((fl, idx, uv, an))
            i += n
        elif w[0] == "CONNECTORS" and lvl == 1:
            n = int(w[1])
            conn = [[float(x) for x in t[i + 1 + k].split()[:3]] for k in range(n)]
            i += n
        i += 1
    return m, conn


def xform(m, scale=(1, 1, 1), rot=0.0, move=(0, 0, 0), mirror_x=False):
    """skalieren, um die Hochachse drehen (Grad), verschieben; mirror_x spiegelt (Flaechen werden umgedreht)"""
    r = Mesh()
    P = m.P * np.array(scale, float)
    if mirror_x:
        P[:, 0] *= -1
    a = math.radians(rot)
    c, s = math.cos(a), math.sin(a)
    x = P[:, 0] * c + P[:, 2] * s
    z = -P[:, 0] * s + P[:, 2] * c
    P = np.stack([x, P[:, 1], z], 1) + np.array(move, float)
    r.P = P
    flip = mirror_x != (np.prod(scale) < 0)
    for fl, idx, uv, an in m.F:
        if flip:
            idx = idx[::-1]; uv = uv[::-1]
        r.F.append((fl, list(idx), list(uv), an))
    return r


def write_pie(path, m, page, spec=None, conn=None, extra_type="10200"):
    out = ["PIE 3", "TYPE %s" % extra_type, "TEXTURE 0 %s 0 0" % page]
    if spec:
        out.append("SPECULARMAP 0 %s" % spec)
    out += ["LEVELS 1", "LEVEL 1", "POINTS %d" % len(m.P)]
    out += ["\t%.2f %.2f %.2f" % tuple(p) for p in m.P]
    out.append("POLYGONS %d" % len(m.F))
    for fl, idx, uv, an in m.F:
        s = "\t%s %d %s" % (fl, len(idx), " ".join(str(i) for i in idx))
        if an:
            s += " " + " ".join(an)
        s += " " + " ".join("%.6f %.6f" % (u, v) for u, v in uv)
        out.append(s)
    if conn:
        out.append("CONNECTORS %d" % len(conn))
        out += ["\t%.1f %.1f %.1f" % tuple(c) for c in conn]
    open(path, "w", encoding="latin-1").write("\n".join(out) + "\n")


def split_x(m):
    """Netz an x = 0 in zwei Teile zerlegen (Flaechen nach der Lage ihrer Punkte)"""
    parts = []
    for side in (1, -1):
        r = Mesh()
        used = {}
        for fl, idx, uv, an in m.F:
            if all(m.P[i, 0] * side > 0 for i in idx):
                nidx = []
                for i in idx:
                    if i not in used:
                        used[i] = len(used)
                    nidx.append(used[i])
                r.F.append((fl, nidx, list(uv), an))
        r.P = np.zeros((len(used), 3))
        for old, new in used.items():
            r.P[new] = m.P[old]
        parts.append(r)
    return parts[0], parts[1]


def bbox(m):
    return m.P.min(0), m.P.max(0)


def fit(m, lo, hi):
    """Teil genau in den Quader lo..hi (x, y, z) einpassen"""
    a, b = bbox(m)
    sc = (np.array(hi, float) - np.array(lo, float)) / np.maximum(b - a, 1e-6)
    r = xform(m, scale=tuple(sc))
    a2, _ = bbox(r)
    return xform(r, move=tuple(np.array(lo, float) - a2))


# ------------------------------------------------------------------------------------------------ Modell
# Waffenplaetze (x, Tiefe (vorn negativ), Hoehe): 0-3 Schwere Kanone (Deckecken), 4-7 Flak (Seitenkaesten, Fabrikdach)
CONN = [
    (-27, -55, 32), (27, -55, 32),       # vorn links/rechts
    (-30, 52, 32), (30, 52, 32),         # hinten links/rechts (neben dem Fabrik-Aufbau)
    (-43, -6, 30), (43, -6, 30),         # Flak an den Seiten
    (-13, 22, 52), (13, 22, 52),         # Flak auf dem Fabrikdach
]
# eigene Fatboy-Waffen = WZ-Modelle groesser (die Turmgeschuetze eines Riesenpanzers), Werte wie das Original
WEAPON_KINDS = [
    {"id": "FatboyCannon", "base": "Cannon375mmMk1", "name": "Fatboy Heavy Cannon", "mount": "trhcan.pie", "gun": "gnhcan.pie", "scale": 1.5},
    {"id": "FatboyFlak", "base": "AAGun2Mk1", "name": "Fatboy Flak Cannon", "mount": "trhair.pie", "gun": "gnhair.pie", "scale": 1.3},
]

# Abmessungen (Mod-Massstab: Python 20 x 51, Dragon 50 x 63): Fatboy 110 breit, 160 lang - der groesste Panzer im Spiel.
L, Wd = 160.0, 110.0


def build():
    py, _ = read_pie(os.path.join(BODIES, "drhbod11.pie"))         # Python
    # Python-Ketten (prhtrk3 = beide Ketten; tracksanim.py hat dort die laufenden Kettenglieder eingetragen) - in links/rechts zerlegen
    both, _ = read_pie(os.path.join(PROP, "prhtrk3.pie"))
    trkL, trkR = split_x(both)

    body = Mesh()
    # Hauptrumpf: zwei Python-Rumpfe nebeneinander (breit, flach, lang), Bug vorn abgeschraegt (Python-Bug)
    body.add(fit(py, (-40, 14, -78), (0.5, 32, 72)))
    body.add(fit(py, (-0.5, 14, -78), (40, 32, 72)))
    # Unterbau zwischen den Ketten (Wanne)
    body.add(fit(py, (-30, 8, -60), (30, 16, 60)))
    # Fabrik-Aufbau hinten: grosser Python-Block, umgedreht -> die Schraege zeigt nach hinten (Ausfahrt/Rampe)
    fab = xform(py, rot=180)
    body.add(fit(fab, (-26, 31, -6), (26, 52, 70)))
    # Kommandostand vorn auf dem Deck
    body.add(fit(py, (-13, 31, -50), (13, 41, -20)))
    # Seitenkaesten (Flak-Plattformen) links/rechts in der Mitte
    body.add(fit(py, (-50, 18, -22), (-36, 30, 10)))
    body.add(fit(py, (36, 18, -22), (50, 30, 10)))

    # vier getrennte Kettenlaufwerke an den Ecken (Python-Ketten, hoeher und laenger)
    prop = Mesh()
    for zc in (-48.0, 46.0):
        prop.add(fit(trkL, (37, 0, zc - 30), (55, 26, zc + 30)))
        prop.add(fit(trkR, (-55, 0, zc - 30), (-37, 26, zc + 30)))

    # Waffenplaetze (PIE-Anschluss: x, Tiefe, Hoehe): 0-3 Schwere Kanone (Deckecken), 4-7 Flak (Seitenkaesten, Fabrikdach)
    return body, prop, [(x, d, h) for x, d, h in CONN]


def preview(body, prop, path):
    sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
    import pieview
    from PIL import Image
    tmp = "/tmp/claude-0/fatboy_prev"
    os.makedirs(tmp, exist_ok=True)
    allm = Mesh(); allm.add(body)
    # Ketten auf der Laufwerks-Seite: fuer die Vorschau getrennt rendern ist zu umstaendlich - beide Teile mit eigener Textur
    pb = os.path.join(tmp, "b.pie"); pp = os.path.join(tmp, "p.pie")
    write_pie(pb, body, "page-14-droid-hubs.png")
    write_pie(pp, prop, "page-16-droid-drives.png")
    pv = "/tmp/claude-0/-home-claude/1c8660c5-3dac-580f-a12d-a5b3caf5a113/scratchpad/fb/pv"
    # Waffen fuer die Vorschau an die Anschluesse setzen (Halterung + Rohr, wie die Engine sie zeichnet)
    wm = Mesh()
    WD = os.path.join(OUT, "components", "weapons")
    for k, (cx, cd, ch) in enumerate(CONN):
        kind = WEAPON_KINDS[0] if k < 4 else WEAPON_KINDS[1]
        mnt, _ = read_pie(os.path.join(WD, kind["mount"]))
        gun, gc = read_pie(os.path.join(WD, kind["gun"]))
        sc = kind["scale"]
        yaw0 = 0 if cd < 0 else 180
        wm.add(xform(mnt, scale=(sc, sc, sc), rot=yaw0, move=(cx, ch, cd)))
        wm.add(xform(gun, scale=(sc, sc, sc), rot=yaw0, move=(cx, ch + 3 * sc, cd)))
    pw = os.path.join(tmp, "w.pie")
    write_pie(pw, wm, "page-17-droid-weapons.png")
    tiles = []
    for yaw, pitch in ((35, -28), (200, -25), (90, -5), (0, -80)):
        pts1, pol1, tex1, _ = pieview.load_pie(pv, pb)
        pts2, pol2, tex2, _ = pieview.load_pie(pv, pp)
        pts3, pol3, tex3, _ = pieview.load_pie(pv, pw)
        # gemeinsamer Massstab: beide Netze zusammen projizieren, je Teil eigene Textur -> zwei Durchgaenge mit gemeinsamer Tiefe
        im = render2(pieview, [(pts1, pol1, tex1), (pts2, pol2, tex2), (pts3, pol3, tex3)], yaw, pitch, 420)
        tiles.append(im)
    Wd2 = Image.new("RGB", (420 * len(tiles), 420))
    for k, im in enumerate(tiles):
        Wd2.paste(im, (420 * k, 0))
    Wd2.save(path)


def render2(pv, parts, yaw, pitch, size):
    """mehrere Netze mit eigener Textur in einem Bild (gemeinsamer Z-Puffer)"""
    import math as m_
    from PIL import Image
    pts = np.vstack([p for p, _, _ in parts])
    cy, sy = m_.cos(m_.radians(yaw)), m_.sin(m_.radians(yaw))
    cp, sp = m_.cos(m_.radians(pitch)), m_.sin(m_.radians(pitch))
    Ry = np.array([[cy, 0, sy], [0, 1, 0], [-sy, 0, cy]])
    Rx = np.array([[1, 0, 0], [0, cp, -sp], [0, sp, cp]])
    Pall = (Rx @ Ry @ pts.T).T
    mn = Pall[:, :2].min(0); mx = Pall[:, :2].max(0)
    sc = 0.86 * size / max(mx[0] - mn[0], mx[1] - mn[1], 1e-6)
    ctr = (mn + mx) / 2
    img = np.zeros((size, size, 3), np.uint8); img[:] = (40, 44, 70)
    zb = np.full((size, size), 1e9)
    for p, polys, tex in parts:
        P = (Rx @ Ry @ p.T).T
        X = (P[:, 0] - ctr[0]) * sc + size / 2; Y = size / 2 - (P[:, 1] - ctr[1]) * sc; Z = P[:, 2]
        # einfache Beleuchtung: Flaechennormale gegen Licht
        for idx, uv in polys:
            for a in range(1, len(idx) - 1):
                tri = [0, a, a + 1]
                vx = np.array([X[idx[j]] for j in tri]); vy = np.array([Y[idx[j]] for j in tri]); vz = np.array([Z[idx[j]] for j in tri])
                p3 = np.array([P[idx[j]] for j in tri])
                nrm = np.cross(p3[1] - p3[0], p3[2] - p3[0]); nl = np.linalg.norm(nrm)
                shade = 0.55 + 0.45 * abs(nrm @ np.array([0.3, 0.8, -0.5]) / (nl * 1.0 + 1e-9)) if nl > 0 else 1.0
                u = np.array([uv[j][0] for j in tri]); v = np.array([uv[j][1] for j in tri])
                x0, x1 = int(max(0, np.floor(vx.min()))), int(min(size - 1, np.ceil(vx.max())))
                y0, y1 = int(max(0, np.floor(vy.min()))), int(min(size - 1, np.ceil(vy.max())))
                if x1 < x0 or y1 < y0: continue
                den = (vy[1] - vy[2]) * (vx[0] - vx[2]) + (vx[2] - vx[1]) * (vy[0] - vy[2])
                if abs(den) < 1e-9: continue
                gx, gy = np.meshgrid(np.arange(x0, x1 + 1) + 0.5, np.arange(y0, y1 + 1) + 0.5)
                w0 = ((vy[1] - vy[2]) * (gx - vx[2]) + (vx[2] - vx[1]) * (gy - vy[2])) / den
                w1 = ((vy[2] - vy[0]) * (gx - vx[2]) + (vx[0] - vx[2]) * (gy - vy[2])) / den
                w2 = 1 - w0 - w1
                msk = (w0 >= -1e-4) & (w1 >= -1e-4) & (w2 >= -1e-4)
                if not msk.any(): continue
                z = w0 * vz[0] + w1 * vz[1] + w2 * vz[2]
                uu = w0 * u[0] + w1 * u[1] + w2 * u[2]; vv = w0 * v[0] + w1 * v[1] + w2 * v[2]
                h, w = tex.shape[:2]
                tx = np.clip((uu * w).astype(int), 0, w - 1); ty = np.clip((vv * h).astype(int), 0, h - 1)
                col = tex[ty, tx]
                sub = zb[y0:y1 + 1, x0:x1 + 1]
                ok = msk & (z < sub) & (col[..., 3] > 40)
                sub[ok] = z[ok]
                im = img[y0:y1 + 1, x0:x1 + 1]
                im[ok] = np.clip(col[..., :3][ok] * shade, 0, 255).astype(np.uint8)
    return Image.fromarray(img)


def install(body, prop, conn):
    # --- Modelle
    write_pie(os.path.join(BODIES, "modfatboy.pie"), body, "page-14-droid-hubs.png", "page-14-droid-hubs_sm.png",
              [(x, d, h) for x, d, h in conn])
    write_pie(os.path.join(PROP, "modfatboy_trk.pie"), prop, "page-16-droid-drives.png")
    os.makedirs(STRUCTS, exist_ok=True)
    write_pie(os.path.join(STRUCTS, "modfatboy_core.pie"), body, "page-14-droid-hubs.png", "page-14-droid-hubs_sm.png")   # Bild in der Bauliste
    WD = os.path.join(OUT, "components", "weapons")
    for k in WEAPON_KINDS:
        sc = k["scale"]
        for key in ("mount", "gun"):
            m, c = read_pie(os.path.join(WD, k[key]))
            r = xform(m, scale=(sc, sc, sc))
            name = k[key].replace(".pie", "_fb.pie")
            write_pie(os.path.join(WD, name), r, "page-17-droid-weapons.png", None, [(a * sc, b * sc, z * sc) for a, b, z in c] if c else None)
            k[key + "_fb"] = name

    # --- Werte
    B, Wp, Sn, T, S, R, P = J("body"), J("weapons"), J("sensor"), J("templates"), J("structure"), J("research"), J("propulsion")
    fb = copy.deepcopy(B["Body14SUP"])
    fb.update({"id": "FatboyBody", "name": "Fatboy", "model": "modfatboy.pie", "designable": 0, "size": "SUPER HEAVY",
               "weaponSlots": 8, "hitpoints": 1400, "armourKinetic": 40, "armourHeat": 35, "weight": 6000, "powerOutput": 42000,
               "buildPower": 1200, "buildPoints": 8000,
               "mobileFactory": "A0FatboyFactory",       # Engine modmobilefactory: Fabrik-Kern
               "collisionRadius": 105,                   # Engine: Ausweichradius (der Fatboy ist gut 1 Feld lang)
               "propulsionExtraModels": {"tracked01": {"left": "modfatboy_trk.pie"}}})
    for k in ("variantGroup", "variantWeight", "variantRank", "variantRoll"):
        fb.pop(k, None)
    B["FatboyBody"] = fb
    for k in WEAPON_KINDS:
        w = copy.deepcopy(Wp[k["base"]])
        w.update({"id": k["id"], "name": k["name"], "model": k["gun_fb"], "mountModel": k["mount_fb"], "designable": 0})
        Wp[k["id"]] = w
    sh = copy.deepcopy(Sn["ZNULLSENSOR"])
    sh.update({"id": "FatboyShield", "name": "Fatboy Shield Generator", "location": "DEFAULT", "type": "STANDARD", "range": 640, "designable": 0,
               # Schildkuppel wie die fahrenden UEF-Schildgeneratoren (modshield), groesser und staerker (Fatboy-Schild in SupCom)
               "shieldRadius": 700, "shieldHP": 3600, "shieldRegen": 0, "shieldRecharge": 18000, "shieldRegenDelay": 10000, "shieldDrop": 375})
    Sn["FatboyShield"] = sh
    T["Fatboy"] = {"id": "Fatboy", "name": "Fatboy", "body": "FatboyBody", "propulsion": "tracked01", "type": "WEAPON",
                   "sensor": "FatboyShield", "weapons": [WEAPON_KINDS[0]["id"]] * 4 + [WEAPON_KINDS[1]["id"]] * 4, "available": True}
    core = copy.deepcopy(S["A0LightFactory"])
    for k in ("baseModel", "requiresPower", "alternativeModels", "alternativeWeights", "modelWeight"):
        core.pop(k, None)
    core.update({"id": "A0FatboyFactory", "name": "Fatboy", "type": "FACTORY", "mobileFactoryCore": 1, "width": 1, "breadth": 1,
                 "structureModel": ["modfatboy_core.pie"], "buildPoints": 1, "buildPower": 0, "hitpoints": 1000,
                 "productionPoints": 20, "moduleProductionPoints": 10, "sensorID": "ZNULLSENSOR", "ecmID": "ZNULLECM", "height": 1})
    S["A0FatboyFactory"] = core
    pre = [x for x in ("R-Vehicle-Body09", "R-Vehicle-Prop-Tracks", "R-Wpn-Cannon3Mk1", "R-Wpn-AAGun01") if x in R]
    R["R-Vehicle-Body-Fatboy"] = {"id": "R-Vehicle-Body-Fatboy", "name": "Experimental Mobile Factory - Fatboy", "iconID": "IMAGE_RES_DROIDTECH",
                                  "requiredResearch": pre, "researchPoints": 14400, "researchPower": 900, "statID": "FatboyBody",
                                  "resultComponents": ["FatboyBody", "FatboyShield"] + [k["id"] for k in WEAPON_KINDS]}
    W("body", B); W("weapons", Wp); W("sensor", Sn); W("templates", T); W("structure", S); W("research", R)
    # Kampagne: Forschung freigeben (wie die anderen Mod-Forschungen)
    M = os.path.join(OUT, "script", "modsetup.js")
    if os.path.exists(M):
        js = open(M, encoding="utf-8").read()
        line = '\ttry { enableResearch("R-Vehicle-Body-Fatboy", P); } catch (e) {}   // Fatboy (18.11.)\n'
        if "R-Vehicle-Body-Fatboy" not in js:
            js = js.replace("function modSetupPlayer(P)\n{\n", "function modSetupPlayer(P)\n{\n" + line, 1)
            open(M, "w", encoding="utf-8").write(js)
    print("Fatboy: Rumpf %d Punkte / %d Flaechen, 4 Kettenlaufwerke, 4 Schwere Kanonen + 4 Flak, Schild r=700, Fabrik-Kern A0FatboyFactory, "
          "Forschung nach %s" % (len(body.P), len(body.F), ", ".join(pre)))


if __name__ == "__main__":
    body, prop, conn = build()
    if PREVIEW:
        preview(body, prop, PREVIEW)
        print("Vorschau", PREVIEW, "Punkte", len(body.P), len(prop.P))
        sys.exit(0)
    install(body, prop, conn)
