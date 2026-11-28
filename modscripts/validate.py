"""validate.py OUT - letzte Pruefung jedes Mod-Pakets (Wunsch 17.11. 21:47: Kampagne 1 liess sich nicht starten - "Failed to load level
data or map"). Ursache: Teamfarben-Masken (*_tcmask.png) mit 3 Farbkanaelen (RGB/Palette) - die Engine verlangt 1 oder 4 Kanaele und bricht
das Laden der ganzen Karte ab. Dazu kaputte Texturanimations-Polygone (Flag 4000 ohne die 4 Zusatzwerte).
 - jede *_tcmask.png wird zu einer einkanaligen Graustufen-Maske (RGBA: Alpha-Kanal; Graustufe+Alpha: Alpha, falls benutzt)
 - jedes Modell (.pie) wird geprueft: Anzahl der Werte je Polygon (mit/ohne Texturanimation), Punkt-Indizes, POINTS/POLYGONS-Zaehler;
   Fehler werden gemeldet (und das Paket bricht ab, damit nie wieder ein kaputtes Paket installiert wird)
 - Merkmale (features.json) mit unbekanntem Typ (z. B. GENERIC) werden auf "BUILDING" gesetzt"""
import sys, os, json
from PIL import Image

OUT = sys.argv[1]
fixed_masks, errors = [], []

for root, _, files in os.walk(os.path.join(OUT, "texpages")):
    for f in files:
        if not f.endswith("_tcmask.png"): continue
        p = os.path.join(root, f)
        im = Image.open(p)
        if im.mode in ("L", "RGBA"): continue
        if im.mode == "LA":
            a = im.getchannel("A")
            out = a if a.getextrema() != (255, 255) else im.getchannel("L")
        elif im.mode in ("P", "PA"):
            rgba = im.convert("RGBA")
            a = rgba.getchannel("A")
            out = a if a.getextrema() != (255, 255) else rgba.convert("L")
        else:
            out = im.convert("L")
        out.save(p)
        fixed_masks.append(f + " (" + im.mode + ")")

FEAT_TYPES = {"BUILDING", "GENERIC ARTEFACT", "OIL RESOURCE", "BOULDER", "VEHICLE", "OIL DRUM", "TREE", "SKYSCRAPER", "TANK WRECK"}
fp = os.path.join(OUT, "stats", "features.json")
if os.path.exists(fp):
    F = json.load(open(fp, encoding="utf-8")); ch = []
    for k, v in F.items():
        if isinstance(v, dict) and v.get("type") not in FEAT_TYPES:
            ch.append("%s (%s)" % (k, v.get("type"))); v["type"] = "BUILDING"
    if ch:
        json.dump(F, open(fp, "w", encoding="utf-8"), indent="\t", sort_keys=True)
        print("Merkmale mit unbekanntem Typ -> BUILDING:", ", ".join(ch))

# (18.11. 12:10, Log: "_imd_load_connectors: file corrupt" -> modtelbody.pie fehlte im Spiel) Die Engine liest Anschluesse entweder als
# drei ganze Zahlen ODER als drei Zahlen mit Nachkommastellen - gemischt ("0 72.7 18.5") ist die Datei kaputt. Solche Zeilen werden hier
# auf ganze Zahlen gerundet (die Engine schneidet die Nachkommastellen ohnehin ab).
import re as _re
conn_fixed = []
for root, _, files in os.walk(OUT):
    for f in files:
        if not f.lower().endswith(".pie"): continue
        p = os.path.join(root, f)
        txt = open(p, encoding="latin-1", newline="").read()
        L = txt.split("\n"); ch = False
        for i, l in enumerate(L):
            m = _re.match(r"\s*CONNECTORS\s+(\d+)", l)
            if not m: continue
            for k in range(int(m.group(1))):
                j = i + 1 + k
                if j >= len(L): break
                parts = L[j].replace("\r", "").split()
                s = " ".join(parts)
                ok_int = _re.fullmatch(r"-?\d+ -?\d+ -?\d+", s) is not None
                ok_dec = len(parts) == 3 and all(_re.fullmatch(r"-?\d+\.[0-9.]+", x) for x in parts)
                if ok_int or ok_dec: continue
                try:
                    v = [int(round(float(x))) for x in parts[:3]]
                except ValueError:
                    errors.append("%s: unlesbarer Anschluss '%s'" % (p, s)); continue
                L[j] = "\t%d %d %d" % tuple(v) + ("\r" if L[j].endswith("\r") else ""); ch = True
        if ch:
            open(p, "w", encoding="latin-1", newline="").write("\n".join(L)); conn_fixed.append(f)
if conn_fixed:
    print("Anschluesse auf ganze Zahlen gesetzt:", ", ".join(conn_fixed))

npie = 0
for root, _, files in os.walk(OUT):
    for f in files:
        if not f.lower().endswith(".pie"): continue
        p = os.path.join(root, f); npie += 1
        try:
            L = open(p, encoding="latin-1").read().replace("\r", "").split("\n")
        except Exception as e:
            errors.append("%s: nicht lesbar (%s)" % (p, e)); continue
        i, npts = 0, 0
        while i < len(L):
            t = L[i].split()
            if not t: i += 1; continue
            if t[0] == "POINTS":
                npts = int(t[1]); i += npts + 1; continue
            if t[0] == "POLYGONS":
                m = int(t[1])
                for k in range(m):
                    if i + 1 + k >= len(L):
                        errors.append("%s: Zeile %d: POLYGONS %d, aber Datei zu Ende" % (p, i + 1, m)); break
                    q = L[i + 1 + k].split()
                    try:
                        fl = int(q[0], 16); c = int(q[1])
                        need = 2 + c + (4 if fl & 0x4000 else 0) + 2 * c
                        if len(q) != need:
                            errors.append("%s: Zeile %d: %d Werte statt %d (Flag %s)" % (p, i + 2 + k, len(q), need, q[0])); continue
                        if any(int(x) < 0 or int(x) >= npts for x in q[2:2 + c]):
                            errors.append("%s: Zeile %d: Punkt-Index ausserhalb (POINTS %d)" % (p, i + 2 + k, npts))
                        [float(x) for x in q[2 + c:]]
                    except (ValueError, IndexError):
                        errors.append("%s: Zeile %d: unlesbares Polygon" % (p, i + 2 + k))
                i += m + 1; continue
            i += 1

# (22.11.) Die Engine speichert die Bauteil-Nummer einer Einheit in DROID::asBits - bis Engine c6bf262 ein Byte (256), danach 16 Bit
# (Wunsch 22.11. 20:26 "Body-Limit erhoehen ... am besten auf 500"): Grenze des Mods 500 je Bauteilart (Paket nur mit Engine ab dem 16-Bit-Stand)
for _n in ("body", "propulsion", "sensor", "ecm", "repair", "construction", "brain"):
    _f = os.path.join(OUT, "stats", _n + ".json")
    if os.path.exists(_f):
        _c = len(json.load(open(_f, encoding="utf-8")))
        # (27.11. 22:40) mit den SupCom-Rumpfen (Wunsch 19:27 "saemtliche SupCom-Modelle in die Hull Forge") ueber 500 Rumpfe: die Engine
        # zaehlt die Bauteile mit 16 Bit (asParts/Netz/Spielstand), Grenze darum 2000
        if _c > 2000: errors.append("stats/%s.json: %d Eintraege - mehr als die Grenze des Mods je Bauteilart (2000)" % (_n, _c))
        elif _c > 1900: print("WARNUNG: stats/%s.json hat %d Eintraege (Grenze 2000)" % (_n, _c))
print("Pruefung: %d Modelle, %d Teamfarben-Masken repariert%s" % (npie, len(fixed_masks), (": " + ", ".join(fixed_masks)) if fixed_masks else ""))
if errors:
    print("FEHLER in Modellen (%d):" % len(errors))
    for e in errors[:60]: print("  " + e)
    sys.exit(1)
print("Pruefung bestanden")
