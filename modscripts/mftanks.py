"""mftanks.py OUT - MF-Kampfpanzer und MF-Artillerie der drei Konzerne als Ausnahme von "nur Combots".
Wunsch 16.11. 22:00: "Die 3 schweren Panzermodelle der drei Fraktionen von MF als Ausnahme wieder ausbildbar machen."
Wunsch 16.11. 22:16: "das ist glaube ich die Artillerie, nicht die Kampfpanzer. Die kannst du auch drinlassen. Aber die Panzer sollen
auch noch kommen. Die Mil-Agro- und Rimtech-Panzer haben z. B. Ketten."
3DVehicles.tbd (je Gruppe Rimtech, Mil-Agro, Neuropa - Reihenfolge wie bei den Combots, Mil-Agro-Hoernerlogo auf dem 2.):
  Kampfpanzer = Rumpf + drehbarer Turm (Turm im MF-Modell 80 Einheiten hoch abgelegt, Anschluss -80):
     Rimtech  Obj 1 + Turm 2 (geknickte Kanone)      Ketten
     Mil-Agro Obj 4 + Turm 5 (Doppelkanone)          Ketten
     Neuropa  Obj 7 + Turm 8 (vier Schwebekufen)     Schweben
  Artillerie = Rumpf + lange Kanone (+ Muendungsblitz):
     Rimtech Obj 26 + 28, Mil-Agro Obj 30 + 32, Neuropa Obj 34 + 36 (Flossen, Schweben)
Je Fahrzeug: Rumpf als Koerper (feine Textur in den Konzernfarben wie die Combots, Glanzkarte), Anschlusspunkt fuer den Turm,
Turm/Kanone als Waffenmodell mit Drehpunkt im Ursprung und Muendung vorne; eigener Antrieb ohne WZ-Modell (Ketten/Duesen sind
im MF-Rumpf). MF schaut entlang -Y, WZ entlang -Z: daher 180 Grad gedreht.   mftanks.py OUT"""
import sys, os, json, copy
sys.path.insert(0, "/home/claude/w/mf_src"); sys.path.insert(0, "/home/claude/w")
import numpy as np
import tbd, pieout, hdtex

OUT = sys.argv[1]
ST = os.path.join(OUT, "stats"); TP = os.path.join(OUT, "texpages")
BD = os.path.join(OUT, "components", "bodies"); WD = os.path.join(OUT, "components", "weapons")
os.makedirs(BD, exist_ok=True); os.makedirs(WD, exist_ok=True)
J = lambda n: json.load(open(os.path.join(ST, n + ".json"), encoding="utf-8"))
def W(n, d): json.dump(d, open(os.path.join(ST, n + ".json"), "w", encoding="utf-8"), indent="\t", sort_keys=True)

SC = 4.2            # MF-Einheiten -> WZ (Rumpf ~30 x 50, wie ein schwerer WZ-Koerper)
pieout.TS = 96
data, T = tbd.load("/home/claude/w/mf_src/3DVehicles.tbd"); O = tbd.objects(data, T); PALS = tbd.palettes()
CORP = {"Rimtech": 6, "MilAgro": 15, "Neuropa": 24}
NAME = {"Rimtech": "Rimtech", "MilAgro": "Mil-Agro", "Neuropa": "Neuropa"}

def raw(k):
    return np.array([v[:3] for x in O[k]["meshes"] for v in x["V"]], float)

# Turm-Lage: Turm-Rohdaten + Versatz (MF-Anschluss); Drehpunkt/Muendung in Turm-Rohkoordinaten
def tank(tag, hull, tur, off, pivot, muzzle, prop):
    return dict(kind="Tank", tag=tag, hull=hull, tur=tur, off=off, pivot=pivot, muzzle=muzzle, prop=prop)
def arty(tag, hull, gun, prop):
    top = raw(hull)[:, 2].max() - 0.35
    return dict(kind="Arty", tag=tag, hull=hull, tur=gun, off=(0.0, 1.0, top), pivot=(0.0, 0.0, 0.0), muzzle=(0.0, raw(gun)[:, 1].min(), 0.16), prop=prop)

VEH = [
    tank("Rimtech", 1, 2, (0.0, 0.0, -80.0), (0.0, 1.6, 82.63), (0.0, -5.49, 83.7), "tracked01"),
    tank("MilAgro", 4, 5, (0.0, 0.0, -80.0), (0.0, 0.9, 83.23), (0.0, -6.96, 84.1), "tracked01"),
    tank("Neuropa", 7, 8, (0.0, -3.275, -80.4), (0.0, 2.45, 84.37), (0.0, -3.86, 85.2), "hover01"),
    arty("Rimtech", 26, 28, "tracked01"),
    arty("MilAgro", 30, 32, "tracked01"),
    arty("Neuropa", 34, 36, "hover01"),
]

def with_spec(txt, page):
    return txt.replace("LEVELS 1", "SPECULARMAP 0 %s\nLEVELS 1" % page.replace(".png", "_sm.png"), 1)

def shifted(k, d):
    ob = copy.deepcopy(O[k])
    for x in ob["meshes"]:
        x["V"] = [(v[0] + d[0], v[1] + d[1], v[2] + d[2]) + tuple(v[3:]) for v in x["V"]]
    return ob

B = J("body"); Wp = J("weapons"); P = J("propulsion"); Tp = J("templates")
page_no = 460      # 449 = Energieschild, 450-458 = Wracks
made = []
for v in VEH:
    tag, kind, hull, tur = v["tag"], v["kind"], v["hull"], v["tur"]
    objs = {hull: O[hull], tur: O[tur]}
    # (20.11.) wie die Combots: Promo-Farben und saubere Bemalung (hdtex.hd_piece_clean: keine Pixeltreppen, kein Korn)
    _pal = hdtex.promo_palette(PALS[CORP[tag]], {"Rimtech": 0, "MilAgro": 1, "Neuropa": 2}[tag], hdtex.index_histogram([O[hull], O[tur]]))
    im, pos, H, sp = hdtex.atlas_hd(objs, _pal, [hull, tur], pieout.TS, clean=True)
    page = "page-%d-mf%s%s.png" % (page_no, kind.lower(), tag.lower()); page_no += 1
    im.save(os.path.join(TP, page)); sp.save(os.path.join(TP, page.replace(".png", "_sm.png")))
    # Rumpf (zentriert wie pieout.pie: x/z Mitte, Boden y=0)
    hv = raw(hull)
    body_txt = pieout.pie(O[hull], pos[hull], H, page, sc=SC, rot=180, center=True)
    ox = (-hv[:, 0].min() + -hv[:, 0].max()) / 2 * SC; oz = (hv[:, 1].min() + hv[:, 1].max()) / 2 * SC; oy = hv[:, 2].min() * SC
    pv = np.array(v["pivot"]) + np.array(v["off"])                 # Drehpunkt im Rumpf-Raum (MF)
    cx, cy, cz = -pv[0] * SC - ox, pv[2] * SC - oy, pv[1] * SC - oz  # WZ: x, Hoehe, vor/zurueck
    body_txt = with_spec(body_txt, page).rstrip("\n") + "\nCONNECTORS 1\n\t%d %d %d\n" % (round(cx), round(cz), round(cy))
    bmodel = "mf%s%s.pie" % (kind.lower(), tag.lower())
    open(os.path.join(BD, bmodel), "w", encoding="latin-1", newline="").write(body_txt)
    # Turm/Kanone: Drehpunkt im Ursprung
    gun_txt = pieout.pie(shifted(tur, -np.array(v["pivot"])), pos[tur], H, page, sc=SC, rot=180, center=False)
    m = np.array(v["muzzle"]) - np.array(v["pivot"])
    gun_txt = with_spec(gun_txt, page).rstrip("\n") + "\nCONNECTORS 1\n\t%d %d %d\n" % (round(-m[0] * SC), round(m[1] * SC), round(m[2] * SC))
    gmodel = "mf%sgun%s.pie" % (kind.lower(), tag.lower())
    open(os.path.join(WD, gmodel), "w", encoding="latin-1", newline="").write(gun_txt)
    # Werte
    if kind == "Tank":
        name = NAME[tag] + ("-Schwebepanzer" if v["prop"] == "hover01" else "-Panzer")
        bid, wid, tid, wbase, bbase = "B3MFTank" + tag, "MFTankCannon" + tag, "MFTank_" + tag, "Cannon375mmMk1", "Body11ABT"
        wname = NAME[tag] + "-Panzerkanone"
    else:
        name = NAME[tag] + "-Artillerie"
        bid, wid, tid, wbase, bbase = "B3MFArty" + tag, "MFArtyGun" + tag, "MFArty_" + tag, "Howitzer105Mk1", "Body5REC"
        wname = NAME[tag] + "-Haubitze"
    b = copy.deepcopy(B.get(bbase) or B["Body11ABT"]); b.update({"id": bid, "name": name, "model": bmodel, "designable": 0, "weaponSlots": 1})
    b.pop("propulsionExtraModels", None)
    if v["prop"] == "hover01":
        b["hitpoints"] = int(b["hitpoints"] * 0.85); b["armourHeat"] = b.get("armourHeat", 0) + 4
    B[bid] = b
    w = copy.deepcopy(Wp[wbase]); w.update({"id": wid, "name": wname, "model": gmodel, "designable": 0})
    w.pop("mountModel", None)
    Wp[wid] = w
    pid = "MFHover" if v["prop"] == "hover01" else "MFTracks"
    if pid not in P:
        p = copy.deepcopy(P[v["prop"]]); p.update({"id": pid, "designable": 0}); p.pop("model", None); P[pid] = p
    Tp[tid] = {"available": True, "body": bid, "id": tid, "name": name, "propulsion": pid, "type": "DROID", "weapons": [wid]}
    made.append(name)
W("body", B); W("weapons", Wp); W("propulsion", P); W("templates", Tp)
print("MF-Fahrzeuge (Ausnahme von nur Combots): " + ", ".join(made))
