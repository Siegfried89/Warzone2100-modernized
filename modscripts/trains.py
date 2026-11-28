"""trains.py OUT - Wunsch 21.11. 00:21: "Zug-Transportsystem. Schienenbau und Zuege mit Waggons und Anhaengern, die z. B. Infanterie von einer
Basis schnell in die andere bringen, auch wenn sie weit ueber die Karte entfernt ist. Als Lokomotiven ... die Scavenger-Busse, die gelben,
und die Feuerwehrwaegen als Basis ... die Lokomotiven sowie die Waggons alle im WZ-Scavenger-Stil. Nicht zu high poly. Eher simpel wie
bestehende Scav-Fahrzeuge, aber keine Kopien. Aber dass man erkennt, was es ist, von der Form. Sie sollten auch nicht unbedingt groesser sein."

Eigene, einfache Modelle (keine Kopien der Scav-Modelle), Texturen aus der Scav-Fahrzeugseite (page-7-barbarians-arizona: Schulbus-Seite
mit Fensterreihe, Bus-Front, Feuerwehr-Seite/-Front, gelbes Blech, Wellblech, Holz, Warnstreifen, Rost) auf einer eigenen Seite
page-1371-trains.png zusammengestellt, dazu gemalte Teile (Drehgestelle, Schotter, Schwellen, Schienen, Sandsaecke, Lampen).
 - Schienenbus-Lok "TrainLocoBus": langer gelber Bus-Kasten mit Fensterreihe, Fuehrerstand an beiden Enden (Bus-Front), gewoelbtes Dach,
   Schienenraeumer mit Warnstreifen, Scheinwerfer, Auspuff; optional MG auf dem Dach.
 - Feuerwehr-Lok "TrainLocoFire": rote Fuehrerkabine vorn (Feuerwehr-Front), dahinter der Geraeteaufbau mit Rollladen-Faechern, Leiter auf
   dem Dach, Blaulicht-Balken; optional Flammenwerfer.
 - Truppenwaggon "TrainWagonTroop": offener Wagen mit Wellblech-Bordwaenden und Holzbaenken, 10 Infanteristen (Engine modapc).
 - MG-Flachwagen "TrainWagonMG": Holz-Flachwagen mit Sandsack-Ring und schwerem MG.
 - Gleisstuecke fuer die Engine (modrail zeichnet sie entlang der Verbindungen): modrail_half.pie (halbes Feld gerade), modrail_diag.pie
   (halbes Feld schraeg), modrail_hub.pie (Schotter-Mitte); Bauwerk A0RailTrack (passierbar, ziehbar wie Mauern), Modell blrailtrack.pie.
 - Lokschuppen A0RailDepot (Fabrik mit "trainDepot": true): Wellblech-Halle mit Satteldach, Gleis faehrt hinein.
(Wunsch 21.11. 15:48 "Alle Zugteile groesser ... eine Lok ist gerade mal halb so gross wie ein Scav-Bus. Bitte dieselbe Groesse"):
alle Fahrzeuge x1,8 (VS) - Bus-Lok 112 lang wie der Scav-Schulbus (117), Spur 21,6.
(Wunsch 21.11. 15:40 Gleise): Gleis steht hoeher auf einem Schotterdamm (Steine zwischen den Schwellen deutlich sichtbar), seitlich
abfallende Erde, die in den Boden auslaeuft; Schwellen in hellerem, schoenem dunklem Holz mit sichtbarer Maserung (Normalmap) und eine
Hellholz-Variante (Bauwerk A0RailTrackLight); Schienen hell wie die Panzersperren und stark spiegelnd (Glanzkarte); das Gleisende ist ein
harter, gerader Abschluss (modrail_end*.pie) statt des achteckigen Mittelstuecks (das gibt es nur noch an Kurven und Weichen).
Normal- und Glanzkarte fuer die ganze Seite: page-1371-trains_nm.png / _sm.png.
Laeuft NACH den Scav-Fahrzeug-Skripten und VOR impostors.py.   trains.py OUT"""
import sys, os, json, math
import numpy as np
from PIL import Image, ImageDraw, ImageFilter

OUT = sys.argv[1]
BD = os.path.join(OUT, "components", "bodies"); SD = os.path.join(OUT, "structs"); TP = os.path.join(OUT, "texpages"); ST = os.path.join(OUT, "stats")
PAGE = "page-1371-trains.png"
SRC = None
for d in (os.path.join(OUT, "texpages"), "/home/claude/w/tex/texpages"):
    p = os.path.join(d, "page-7-barbarians-arizona.png")
    if os.path.exists(p): SRC = p; break
if SRC is None:
    raise SystemExit("Textur fehlt: page-7-barbarians-arizona.png")

# ---------------------------------------------------------------- Texturseite 512 x 512
W = 512
H = 1024                                                     # (21.11.) doppelt hoch: neue Gleis-Texturen unten
src = Image.open(SRC).convert("RGB")
K = src.size[0] / 1024.0                                     # Quellbild 1024er (HD) oder 256er
page = Image.new("RGB", (W, H), (40, 38, 34))
SLOTS = {}
HGT = np.full((H, W), 0.5, np.float32)                       # Hoehe fuer die Normalmap (0..1)
SPEC = np.full((H, W), 34, np.uint8)                         # Glanz (0..255)


def put(name, box, rect):
    """Ausschnitt box (x0, y0, x1, y1 der 1024er Seite) in rect (x0, y0, x1, y1 auf der neuen Seite)"""
    b = tuple(int(round(v * K)) for v in box)
    im = src.crop(b).resize((rect[2] - rect[0], rect[3] - rect[1]), Image.LANCZOS)
    page.paste(im, rect[:2])
    SLOTS[name] = rect


def paint(name, rect, fn):
    w, h = rect[2] - rect[0], rect[3] - rect[1]
    im = Image.new("RGB", (w, h))
    fn(im, ImageDraw.Draw(im), w, h)
    page.paste(im, rect[:2])
    SLOTS[name] = rect


rng = np.random.RandomState(1371)


def noise(w, h, base, amp, blur=0.6):
    a = rng.randint(-amp, amp + 1, (h, w, 1)) + np.array(base)[None, None, :]
    im = Image.fromarray(np.clip(a, 0, 255).astype(np.uint8))
    return im.filter(ImageFilter.GaussianBlur(blur)) if blur else im


put("bus_win", (22, 838, 238, 862), (0, 0, 256, 64))          # Fensterreihe (gelb mit blauen Scheiben)
put("bus_low", (62, 862, 228, 890), (0, 64, 256, 128))        # gelbes Seitenblech mit Zierstreifen
put("bus_front", (782, 676, 868, 770), (256, 0, 384, 128))    # Bus-Front (Scheibe, Grill, Stossstange)
put("yellow", (372, 612, 438, 700), (384, 0, 512, 128))       # gelbes Blech (Dach)
put("fire_up", (2, 652, 198, 700), (0, 128, 256, 192))        # Feuerwehr: Leitern/weisse Leisten
put("fire_low", (2, 702, 198, 786), (0, 192, 256, 256))       # Feuerwehr: rote Faecher
put("fire_front", (752, 566, 880, 664), (256, 128, 384, 256)) # Feuerwehr-Front
put("fire_cab", (206, 652, 294, 798), (384, 128, 512, 256))   # Feuerwehr-Kabine seitlich
put("corr", (672, 356, 790, 504), (0, 256, 128, 384))         # Wellblech
def planks(im, d, w, h):
    """Holzbohlen (Boden der Wagen) - laengs, mit Fugen und Naegeln"""
    n = 8
    for k in range(n):
        y0, y1 = int(k * h / n), int((k + 1) * h / n)
        base = (118 + rng.randint(-14, 15), 82 + rng.randint(-10, 11), 50 + rng.randint(-8, 9))
        im.paste(noise(w, y1 - y0, base, 10, 0.5), (0, y0))
        d.line((0, y0, w, y0), fill=(52, 36, 22), width=1)
        for x in range(int(rng.randint(4, 20)), w, 40):
            d.point((x, y0 + 2), fill=(40, 36, 32)); d.point((x, y1 - 3), fill=(40, 36, 32))


paint("wood", (128, 256, 256, 384), planks)                     # Holzbohlen (gemalt)
put("hazard", (2, 419, 90, 437), (256, 256, 384, 288))        # Warnstreifen schwarz/gelb
put("rust", (2, 2, 98, 96), (256, 288, 384, 384))             # Rostblech
put("ladder", (392, 300, 452, 420), (384, 256, 512, 384))     # Leiter


def bogie(im, d, w, h):
    # (Wunsch 22.11. 17:49 "warum sind die Zugteile alle so dunkel???"): Drehgestell deutlich heller (vorher fast schwarz)
    im.paste(noise(w, h, (84, 80, 74), 10), (0, 0))
    for cx in (w * 0.25, w * 0.75):
        r = h * 0.40
        d.ellipse((cx - r, h * 0.52 - r, cx + r, h * 0.52 + r), fill=(58, 56, 53), outline=(138, 132, 122))
        d.ellipse((cx - r * 0.35, h * 0.52 - r * 0.35, cx + r * 0.35, h * 0.52 + r * 0.35), fill=(168, 160, 146))
    d.rectangle((0, 0, w, h * 0.16), fill=(112, 100, 84))
    d.rectangle((w * 0.42, h * 0.25, w * 0.58, h * 0.8), fill=(100, 96, 90))      # Feder / Achslager


def steel(im, d, w, h):
    # (22.11. 17:49) Stahl mittelgrau statt fast schwarz (Rahmen, Kanten, Aufbauten)
    im.paste(noise(w, h, (96, 94, 90), 9), (0, 0))
    for y in range(0, h, 16): d.line((0, y, w, y), fill=(128, 124, 116))


def ballast(im, d, w, h):
    a = rng.randint(0, 255, (h, w))
    base = np.stack([118 + a * 0.28, 110 + a * 0.26, 98 + a * 0.24], -1)
    dots = rng.rand(h, w) > 0.82
    base[dots] *= 0.62
    im.paste(Image.fromarray(np.clip(base, 0, 255).astype(np.uint8)).filter(ImageFilter.GaussianBlur(0.5)), (0, 0))


def sleeper(im, d, w, h):
    im.paste(noise(w, h, (88, 62, 40), 12, 0.4), (0, 0))
    for y in range(2, h, 5): d.line((0, y, w, y), fill=(70, 48, 30))


def rail(im, d, w, h):
    im.paste(noise(w, h, (92, 88, 84), 8, 0.4), (0, 0))
    d.rectangle((0, 0, w, h * 0.35), fill=(186, 182, 172))                   # blanke Lauffläche
    d.rectangle((0, h * 0.75, w, h), fill=(78, 58, 44))                       # Rost am Fuss


def sandbag(im, d, w, h):
    im.paste(noise(w, h, (164, 146, 104), 12, 0.6), (0, 0))
    for row in range(4):
        y0 = row * h / 4
        off = (row % 2) * w / 8
        for col in range(-1, 5):
            x0 = off + col * w / 4
            d.rounded_rectangle((x0 + 1, y0 + 1, x0 + w / 4 - 1, y0 + h / 4 - 1), radius=5, outline=(118, 102, 70), width=2)


def red(im, d, w, h):
    im.paste(noise(w, h, (176, 30, 26), 14, 0.5), (0, 0))
    d.line((0, h * 0.5, w, h * 0.5), fill=(230, 226, 214), width=3)


def lamp(im, d, w, h):
    im.paste(noise(w, h, (64, 62, 58), 8), (0, 0))
    d.ellipse((4, 4, w / 2 - 4, h - 4), fill=(255, 238, 170), outline=(120, 110, 90))
    d.rectangle((w / 2 + 4, 4, w - 4, h - 4), fill=(210, 40, 30))           # Rueck-/Blaulicht rot
    d.rectangle((w / 2 + 4, h / 2, w - 4, h - 4), fill=(60, 110, 230))


paint("bogie", (0, 384, 128, 448), bogie)
paint("steel", (128, 384, 256, 448), steel)


def roofsheet(im, d, w, h):
    """(22.11. 17:49) helles Dachblech wie das Dach des Scav-Feuerwehrwagens (Feuerwehr-Lok war oben schwarz)"""
    im.paste(noise(w, h, (176, 174, 168), 9), (0, 0))
    for x in range(0, w, 32): d.line((x, 0, x, h), fill=(132, 130, 124))
    for x in range(2, w, 32): d.line((x, 0, x, h), fill=(206, 204, 198))


paint("roof", (0, 768, 128, 832), roofsheet)
paint("ballast", (256, 384, 384, 448), ballast)
paint("sleeper", (384, 384, 512, 448), sleeper)
paint("rail", (0, 448, 128, 512), rail)
paint("sandbag", (128, 448, 256, 512), sandbag)
paint("red", (256, 448, 384, 512), red)
paint("lamp", (384, 448, 512, 512), lamp)
# ---------------------------------------------------------------- (21.11.) neue Gleis-Texturen mit Hoehe (Normalmap) und Glanz
def put_arr(name, rect, rgb, hgt, spec):
    x0, y0, x1, y1 = rect
    page.paste(Image.fromarray(np.clip(rgb, 0, 255).astype(np.uint8)), (x0, y0))
    HGT[y0:y1, x0:x1] = np.clip(hgt, 0, 1)
    SPEC[y0:y1, x0:x1] = np.clip(spec, 0, 255).astype(np.uint8)
    SLOTS[name] = rect


def wood_tex(w, h, base, dark, light, seed):
    """Schwellenholz: Maserung laengs (u = Laenge der Schwelle), wellige Jahresringe, ein paar Aeste, Risse an den Enden"""
    r = np.random.RandomState(seed)
    y = np.arange(h, dtype=np.float32)[:, None]; x = np.arange(w, dtype=np.float32)[None, :]
    ph = r.rand() * 6.28
    tt = y * 1.0 + 2.6 * np.sin(x / 31.0 + ph) + 1.1 * np.sin(x / 9.0 + ph * 1.7) + r.rand(1, w).astype(np.float32) * 0.4
    ring = 0.5 + 0.5 * np.sin(tt * 2 * np.pi / 6.5)
    lines = ring ** 4                                          # duenne dunkle Linien
    slow = 0.5 + 0.5 * np.sin(x / 47.0 + ph) * np.cos(y / 13.0)
    col = np.array(base, np.float32)[None, None, :] + (np.array(light, np.float32) - np.array(base, np.float32))[None, None, :] * (slow[..., None] * 0.55)
    col = col - (np.array(base, np.float32) - np.array(dark, np.float32))[None, None, :] * lines[..., None] * 0.85
    col += r.randint(-7, 8, (h, w, 1))
    hgt = 0.62 - 0.22 * lines + r.rand(h, w).astype(np.float32) * 0.04
    for _ in range(3):                                         # Aeste
        cx, cy, rr = r.randint(20, w - 20), r.randint(8, h - 8), r.randint(4, 8)
        d2 = ((x - cx) / rr) ** 2 + ((y - cy) / (rr * 0.6)) ** 2
        m = d2 < 1.0
        col[m] = col[m] * 0.62
        hgt[m] -= 0.12 * (1 - d2[m])
    for ex in (0, w - 1):                                      # Endrisse
        for _ in range(3):
            yy = r.randint(4, h - 4); ln = r.randint(8, 22)
            xs = slice(0, ln) if ex == 0 else slice(w - ln, w)
            col[yy, xs] *= 0.5; hgt[yy, xs] -= 0.2
    col[:2] *= 0.7; col[-2:] *= 0.7                            # Kanten
    return col, hgt, np.full((h, w), 22, np.float32)


def ballast_tex(w, h, seed):
    """Schotter: einzelne, scharf abgesetzte Steine (grau, leicht warm), dunkle Fugen dazwischen - nicht verwaschen"""
    r = np.random.RandomState(seed)
    col = np.zeros((h, w, 3), np.float32) + np.array((46, 42, 38), np.float32)
    hgt = np.zeros((h, w), np.float32) + 0.18
    yy, xx = np.mgrid[0:h, 0:w].astype(np.float32)
    for _ in range(int(w * h / 26)):
        cx, cy = r.rand() * w, r.rand() * h
        ra, rb = 2.4 + r.rand() * 3.6, 2.0 + r.rand() * 2.8
        ang = r.rand() * 3.14
        g = 104 + r.rand() * 70
        tint = np.array((g + 6, g + 2, g - 6)) * (0.9 + r.rand() * 0.2)
        x0, x1 = int(max(0, cx - 8)), int(min(w, cx + 9)); y0, y1 = int(max(0, cy - 8)), int(min(h, cy + 9))
        if x1 <= x0 or y1 <= y0: continue
        dx = xx[y0:y1, x0:x1] - cx; dy = yy[y0:y1, x0:x1] - cy
        u = (dx * np.cos(ang) + dy * np.sin(ang)) / ra; v = (-dx * np.sin(ang) + dy * np.cos(ang)) / rb
        d2 = u * u + v * v
        m = d2 < 1.0
        dome = np.sqrt(np.clip(1 - d2, 0, 1)) * (0.55 + r.rand() * 0.25) + 0.25
        sub_h = hgt[y0:y1, x0:x1]; sub_c = col[y0:y1, x0:x1]
        upd = m & (dome > sub_h)
        shade = (0.72 + 0.38 * dome - 0.10 * (dx / ra + dy / rb))[..., None]      # Licht von oben links, Kante dunkler
        sub_c[upd] = (tint[None, None, :] * shade)[upd]
        sub_h[upd] = dome[upd]
    spec = 30 + hgt * 50
    return col, hgt, spec


def rail_tex(w, h, seed):
    """Schiene wie die Panzersperren (Igel, Stahl ~90-105 grau), nur ETWAS heller (Wunsch 21.11. 16:17 "nicht strahlend weiss"):
    Steg/Fuss stahlgrau, Kopf etwas blanker; der starke Glanz kommt aus der Glanzkarte (Spiegelung), nicht aus der Farbe"""
    r = np.random.RandomState(seed)
    col = np.zeros((h, w, 3), np.float32) + np.array((116, 118, 122), np.float32) + r.randint(-5, 6, (h, w, 1))
    hgt = np.full((h, w), 0.5, np.float32)
    spec = np.full((h, w), 200, np.float32)
    top = int(h * 0.32)
    col[:top] = np.array((146, 149, 154), np.float32) + r.randint(-4, 5, (top, w, 1))
    spec[:top] = 250
    col[int(h * 0.86):] = col[int(h * 0.86):] * 0.75 + np.array((40, 26, 18)) * 0.25
    spec[int(h * 0.86):] = 110
    for yb in (top, top + 1): col[yb] *= 0.8; hgt[yb] = 0.35
    return col, hgt, spec


def earth_tex(w, h, seed):
    """Erde am Dammfuss: braun, kleine Kiesel, leicht fleckig (laeuft in den Boden aus)"""
    r = np.random.RandomState(seed)
    a = r.rand(h, w).astype(np.float32)
    blot = np.array(Image.fromarray((a * 255).astype(np.uint8)).filter(ImageFilter.GaussianBlur(6)), np.float32) / 255.0
    col = np.array((112, 86, 60), np.float32)[None, None, :] * (0.82 + 0.4 * blot[..., None]) + r.randint(-9, 10, (h, w, 1))
    peb = r.rand(h, w) > 0.965
    col[peb] = np.array((132, 124, 112), np.float32)
    hgt = 0.45 + blot * 0.15 + peb * 0.2
    return col, hgt, np.full((h, w), 14, np.float32)


put_arr("ballast2", (0, 512, 256, 640), *ballast_tex(256, 128, 11))
put_arr("sleeper_d", (256, 512, 512, 576), *wood_tex(256, 64, (128, 88, 56), (78, 50, 30), (150, 106, 68), 21))       # dunkles Holz, heller als vorher
put_arr("sleeper_l", (256, 576, 512, 640), *wood_tex(256, 64, (184, 148, 102), (132, 98, 62), (206, 172, 124), 22))   # Hellholz
put_arr("rail2", (0, 640, 128, 704), *rail_tex(128, 64, 31))
put_arr("earth", (128, 640, 384, 768), *earth_tex(256, 128, 41))


# (Wunsch 21.11. 19:35 "Poller-Endstueck fuer die Schienenendstuecke") Prellbock: rot-weisse Pufferbohle, Schutzhalt-Tafel, Puffer-Teller
def bufbeam(im, d, w, h):
    im.paste(noise(w, h, (228, 224, 214), 7, 0.5), (0, 0))
    for k in range(-w, w + h, 28):
        d.polygon([(k, h), (k + 14, h), (k + 14 + h // 2, 0), (k + h // 2, 0)], fill=(188, 30, 24))
    d.rectangle((0, 0, w - 1, h - 1), outline=(46, 42, 38), width=3)


def sh2(im, d, w, h):
    d.rectangle((0, 0, w, h), fill=(238, 234, 224))
    d.rectangle((w * 0.15, h * 0.15, w * 0.85, h * 0.85), fill=(198, 26, 22))
    d.rectangle((0, 0, w - 1, h - 1), outline=(60, 56, 50), width=2)


def bufplate(im, d, w, h):
    im.paste(noise(w, h, (64, 60, 56), 8), (0, 0))
    d.ellipse((2, 2, w - 3, h - 3), fill=(148, 144, 136), outline=(36, 34, 32), width=3)
    d.ellipse((w * 0.28, h * 0.28, w * 0.72, h * 0.72), fill=(178, 174, 166))


paint("bufbeam", (384, 640, 512, 704), bufbeam)
paint("sh2", (384, 704, 448, 768), sh2)
paint("bufplate", (448, 704, 512, 768), bufplate)
SPEC[SLOTS["bufplate"][1]:SLOTS["bufplate"][3], SLOTS["bufplate"][0]:SLOTS["bufplate"][2]] = 110
SPEC[SLOTS["steel"][1]:SLOTS["steel"][3], SLOTS["steel"][0]:SLOTS["steel"][2]] = 120
SPEC[SLOTS["roof"][1]:SLOTS["roof"][3], SLOTS["roof"][0]:SLOTS["roof"][2]] = 100
SPEC[SLOTS["lamp"][1]:SLOTS["lamp"][3], SLOTS["lamp"][0]:SLOTS["lamp"][2]] = 160
os.makedirs(TP, exist_ok=True)
page.save(os.path.join(TP, PAGE))
# Normalmap aus der Hoehe (Tangentenraum, Staerke wie die anderen Mod-Seiten) und Glanzkarte
_gy, _gx = np.gradient(HGT.astype(np.float32))
_n = np.dstack((-_gx * 6.0, -_gy * 6.0, np.ones_like(HGT)))
_n /= np.linalg.norm(_n, axis=2, keepdims=True)
Image.fromarray(((_n * 0.5 + 0.5) * 255).astype(np.uint8)).save(os.path.join(TP, PAGE.replace(".png", "_nm.png")))
Image.fromarray(SPEC).convert("RGB").save(os.path.join(TP, PAGE.replace(".png", "_sm.png")))


def uv(slot, u0=0.0, v0=0.0, u1=1.0, v1=1.0):
    """Teilbereich eines Slots (0..1 je Richtung) -> (u0, v0, u1, v1) auf der Seite (normiert, halbe Pixel Rand)"""
    x0, y0, x1, y1 = SLOTS[slot]
    pu, pv = 0.5 / W, 0.5 / H
    return ((x0 + (x1 - x0) * u0) / W + pu, (y0 + (y1 - y0) * v0) / H + pv, (x0 + (x1 - x0) * u1) / W - pu, (y0 + (y1 - y0) * v1) / H - pv)


# ---------------------------------------------------------------- Netz
class Mesh:
    def __init__(self):
        self.pts, self.tris = [], []
        self.conn = []

    def P(self, p):
        self.pts.append(tuple(float(x) for x in p)); return len(self.pts) - 1

    def quad(self, a, b, c, d, r, outward, flip_u=False):
        """Viereck a b c d (Ecken der Reihe nach), Textur r = (u0, v0, u1, v1): a = (u0, v1) unten links, b = (u1, v1), c = (u1, v0), d = (u0, v0)"""
        u0, v0, u1, v1 = r
        if flip_u: u0, u1 = u1, u0
        vs = [self.P(a), self.P(b), self.P(c), self.P(d)]
        uvs = [(u0, v1), (u1, v1), (u1, v0), (u0, v0)]
        A, B, C = (np.array(self.pts[i]) for i in vs[:3])
        n = np.cross(B - A, C - A)
        if np.dot(n, outward) < 0:
            vs = vs[::-1]; uvs = uvs[::-1]
        for t in ((0, 1, 2), (0, 2, 3)):
            self.tris.append(([vs[k] for k in t], [uvs[k] for k in t]))

    def tri(self, a, b, c, uvs, outward):
        vs = [self.P(a), self.P(b), self.P(c)]
        A, B, C = (np.array(self.pts[i]) for i in vs)
        if np.dot(np.cross(B - A, C - A), outward) < 0:
            vs = vs[::-1]; uvs = uvs[::-1]
        self.tris.append((vs, list(uvs)))

    def box(self, x0, x1, y0, y1, z0, z1, side, front=None, back=None, top=None, bottom=None, end_l=None, skip=()):
        """Quader; side = Textur der Seiten (x), front = Stirn bei z0 (vorn), back = bei z1, top/bottom, end_l = Seiten links abweichend"""
        front = front or side; back = back or front; top = top or side
        if "xp" not in skip: self.quad((x1, y0, z1), (x1, y0, z0), (x1, y1, z0), (x1, y1, z1), side, (1, 0, 0))
        if "xn" not in skip: self.quad((x0, y0, z0), (x0, y0, z1), (x0, y1, z1), (x0, y1, z0), end_l or side, (-1, 0, 0))
        if "zn" not in skip: self.quad((x1, y0, z0), (x0, y0, z0), (x0, y1, z0), (x1, y1, z0), front, (0, 0, -1))
        if "zp" not in skip: self.quad((x0, y0, z1), (x1, y0, z1), (x1, y1, z1), (x0, y1, z1), back, (0, 0, 1))
        if "yp" not in skip: self.quad((x0, y1, z0), (x0, y1, z1), (x1, y1, z1), (x1, y1, z0), top, (0, 1, 0))
        if bottom is not None and "yn" not in skip: self.quad((x0, y0, z1), (x0, y0, z0), (x1, y0, z0), (x1, y0, z1), bottom, (0, -1, 0))

    def write(self, path, tc=False, scale=1.0, yoff=0.0, page=None):
        maps = [] if page else ["NORMALMAP 0 %s" % PAGE.replace(".png", "_nm.png"), "SPECULARMAP 0 %s" % PAGE.replace(".png", "_sm.png")]
        out = ["PIE 3", "TYPE %s" % ("10200" if tc else "200"), "TEXTURE 0 %s 0 0" % (page or PAGE)] + maps + \
              ["LEVELS 1", "LEVEL 1", "POINTS %d" % len(self.pts)]
        out += ["\t%.3f %.3f %.3f" % (x * scale, y * scale + yoff, z * scale) for (x, y, z) in self.pts]
        out.append("POLYGONS %d" % len(self.tris))
        for (a, b, c), uvs in self.tris:
            out.append("\t200 3 %d %d %d %s" % (a, b, c, " ".join("%.5f %.5f" % t for t in uvs)))
        if self.conn:
            out.append("CONNECTORS %d" % len(self.conn))
            out += ["\t%d %d %d" % (round(x * scale), round(z * scale), round(y * scale + yoff)) for (x, y, z) in self.conn]      # Datei: x, z, y
        open(path, "w", encoding="latin-1", newline="\n").write("\n".join(out) + "\n")
        return len(self.tris)


# ---------------------------------------------------------------- Fahrgestell (alle Fahrzeuge)
GAUGE = 6.0           # halbe Spur (Schienen bei x = +-6)
RAIL_TOP = 2.2


def chassis(m, L, frame_y=(4.2, 6.4)):
    """Drehgestelle an beiden Enden, Rahmen, Kupplungen; Fahrzeug von z = -L/2 (vorn) bis +L/2"""
    for zc in (-L / 2 + 11, L / 2 - 11):
        m.box(-7.6, 7.6, 0.8, 4.6, zc - 7, zc + 7, uv("bogie"), front=uv("steel"), top=uv("steel"))
    m.box(-8.0, 8.0, frame_y[0], frame_y[1], -L / 2 + 1, L / 2 - 1, uv("steel", 0, 0, 1, 0.3), top=uv("steel"), bottom=uv("steel"))
    for z0, z1 in ((-L / 2 - 1.6, -L / 2 + 1), (L / 2 - 1, L / 2 + 1.6)):
        m.box(-1.2, 1.2, 3.6, 5.4, z0, z1, uv("steel"))


def cowcatcher(m, z_face, sgn):
    """Schienenraeumer (Keil mit Warnstreifen) vor der Stirn bei z_face, sgn = -1 vorn / +1 hinten"""
    zt = z_face + sgn * 0.5; zb = z_face + sgn * 4.2
    hz = uv("hazard")
    m.quad((-7.0, 6.2, zt), (7.0, 6.2, zt), (5.0, 1.4, zb), (-5.0, 1.4, zb), hz, (0, 0.6, sgn))
    m.tri((7.0, 6.2, zt), (5.0, 1.4, zb), (7.0, 1.4, zt), [(hz[0], hz[1]), (hz[2], hz[3]), (hz[0], hz[3])], (1, 0, sgn * 0.3))
    m.tri((-7.0, 6.2, zt), (-7.0, 1.4, zt), (-5.0, 1.4, zb), [(hz[0], hz[1]), (hz[0], hz[3]), (hz[2], hz[3])], (-1, 0, sgn * 0.3))


def lamps(m, z_face, y, sgn, xs=(-5.0, 5.0)):
    for x in xs:
        m.box(x - 1.3, x + 1.3, y - 1.0, y + 1.0, z_face + sgn * 0.9, z_face, uv("lamp", 0, 0, 0.5, 1), front=uv("lamp", 0, 0, 0.5, 1), back=uv("lamp", 0, 0, 0.5, 1))


# ---------------------------------------------------------------- Schienenbus-Lok
def loco_bus():
    m = Mesh(); L = 62.0
    chassis(m, L)
    x0, x1, y0, ym, yw, y1, z0, z1 = -8.4, 8.4, 6.4, 11.6, 16.8, 18.4, -27.0, 27.0
    # Seiten: unten gelbes Blech, darueber Fensterreihe, Dachkante
    for sx in (-1, 1):
        x = sx * 8.4; o = (sx, 0, 0)
        m.quad((x, y0, z1), (x, y0, z0), (x, ym, z0), (x, ym, z1), uv("bus_low"), o, flip_u=sx < 0)
        m.quad((x, ym, z1), (x, ym, z0), (x, yw, z0), (x, yw, z1), uv("bus_win", 0.04, 0.12, 0.96, 0.88), o, flip_u=sx < 0)
        m.quad((x, yw, z1), (x, yw, z0), (x, y1, z0), (x, y1, z1), uv("yellow", 0, 0, 1, 0.2), o)
    # Stirnseiten: Bus-Front an beiden Enden, oben leicht zurueckgesetzt
    for z, sgn in ((z0, -1), (z1, 1)):
        zt = z - sgn * 1.4
        m.quad((x1, y0, z), (x0, y0, z), (x0, y1, zt), (x1, y1, zt), uv("bus_front", 0.03, 0.05, 0.97, 0.88), (0, 0.15, sgn), flip_u=sgn > 0)
        m.quad((x1, y0, z), (x1, y1, zt), (x1, y1, z), (x1, y0, z), uv("yellow", 0, 0, 0.2, 1), (1, 0, 0))
        m.quad((x0, y0, z), (x0, y0, z), (x0, y1, z), (x0, y1, zt), uv("yellow", 0, 0, 0.2, 1), (-1, 0, 0))
        cowcatcher(m, z, sgn)
        lamps(m, z, 8.8, sgn)
    # gewoelbtes Dach: Schraegen und flacher Mittelteil
    zt0, zt1 = z0 + 1.4, z1 - 1.4
    ye = y1 + 1.6
    for sx in (-1, 1):
        m.quad((sx * 8.4, y1, zt1), (sx * 8.4, y1, zt0), (sx * 5.2, ye, zt0), (sx * 5.2, ye, zt1), uv("yellow", 0, 0.2, 1, 0.5), (sx, 1, 0))
    m.quad((-5.2, ye, zt0), (-5.2, ye, zt1), (5.2, ye, zt1), (5.2, ye, zt0), uv("yellow", 0, 0.3, 1, 1), (0, 1, 0))
    for z, sgn in ((zt0, -1), (zt1, 1)):
        m.quad((8.4, y1, z), (-8.4, y1, z), (-5.2, ye, z), (5.2, ye, z), uv("yellow", 0, 0, 1, 0.15), (0, 0, sgn))
    # Auspuff und Horn auf dem Dach
    m.box(3.0, 4.6, ye, ye + 3.4, 15.0, 16.6, uv("steel"), top=uv("steel"))
    m.box(-2.2, 2.2, ye, ye + 1.2, -21.0, -18.6, uv("rust"))
    m.conn.append((0, ye, -6))
    return m


# ---------------------------------------------------------------- Feuerwehr-Lok
def loco_fire():
    m = Mesh(); L = 64.0
    chassis(m, L)
    # Fuehrerkabine vorn
    cz0, cz1, cy0, cy1 = -30.0, -13.0, 6.4, 20.0
    m.box(-8.5, 8.5, cy0, cy1, cz0, cz1, uv("fire_cab", 0.05, 0.02, 0.95, 0.98), front=uv("fire_front", 0.02, 0.04, 0.98, 0.96),
          back=uv("red"), top=uv("red", 0, 0, 1, 0.45))
    cowcatcher(m, cz0, -1)
    lamps(m, cz0, 9.0, -1)
    # Blaulicht-Balken auf dem Dach
    m.box(-6.5, 6.5, cy1, cy1 + 1.6, -26.0, -23.5, uv("lamp", 0.5, 0, 1, 1), top=uv("lamp", 0.5, 0, 1, 1))
    # Geraeteaufbau: rote Faecher unten, Leisten oben
    bz0, bz1, by1 = -13.0, 29.0, 15.6
    for sx in (-1, 1):
        x = sx * 8.2; o = (sx, 0, 0)
        m.quad((x, cy0, bz1), (x, cy0, bz0), (x, 12.0, bz0), (x, 12.0, bz1), uv("fire_low", 0.02, 0.0, 0.98, 0.6), o, flip_u=sx < 0)
        m.quad((x, 12.0, bz1), (x, 12.0, bz0), (x, by1, bz0), (x, by1, bz1), uv("fire_up", 0.02, 0.1, 0.98, 0.9), o, flip_u=sx < 0)
    m.quad((-8.2, cy0, bz1), (8.2, cy0, bz1), (8.2, by1, bz1), (-8.2, by1, bz1), uv("red"), (0, 0, 1))
    m.quad((-8.2, by1, bz0), (-8.2, by1, bz1), (8.2, by1, bz1), (8.2, by1, bz0), uv("roof"), (0, 1, 0))
    lamps(m, bz1, 8.6, 1, xs=(-6.0, 6.0))
    cowcatcher(m, bz1 + 0.8, 1)
    # Leiter auf Stuetzen, ragt ueber die Kabine
    for z in (-6.0, 22.0):
        m.box(-0.8, 0.8, by1, by1 + 2.2, z - 0.8, z + 0.8, uv("steel"))
    lad = uv("ladder", 0.1, 0.0, 0.9, 1.0)
    for sx in (-1, 1):
        m.box(sx * 3.6 - 0.5, sx * 3.6 + 0.5, by1 + 2.2, by1 + 3.4, -24.0, 30.0, uv("steel"), top=uv("steel"))
    m.quad((-3.6, by1 + 3.0, -24.0), (-3.6, by1 + 3.0, 30.0), (3.6, by1 + 3.0, 30.0), (3.6, by1 + 3.0, -24.0), lad, (0, 1, 0))
    m.quad((-3.6, by1 + 2.8, 30.0), (-3.6, by1 + 2.8, -24.0), (3.6, by1 + 2.8, -24.0), (3.6, by1 + 2.8, 30.0), lad, (0, -1, 0))
    # Schlauchhaspel hinten
    m.box(-4.0, 4.0, by1, by1 + 1.8, 25.0, 28.0, uv("rust"))
    m.conn.append((0, by1 + 0.5, 8))
    return m


# ---------------------------------------------------------------- Truppenwaggon
def wagon_troop():
    m = Mesh(); L = 56.0
    chassis(m, L)
    fy0, fy1 = 6.4, 7.4
    m.box(-8.5, 8.5, fy0, fy1, -L / 2, L / 2, uv("steel", 0, 0, 1, 0.25), top=uv("wood"))
    wy = 13.0
    for sx in (-1, 1):
        # Bordwand aussen Wellblech, innen Rost, oben Kante
        xo, xi = sx * 8.5, sx * 7.7
        m.quad((xo, fy0, L / 2), (xo, fy0, -L / 2), (xo, wy, -L / 2), (xo, wy, L / 2), uv("corr", 0, 0.15, 1, 0.85), (sx, 0, 0))
        m.quad((xi, fy1, -L / 2), (xi, fy1, L / 2), (xi, wy, L / 2), (xi, wy, -L / 2), uv("rust"), (-sx, 0, 0))
        m.quad((xi, wy, L / 2), (xi, wy, -L / 2), (xo, wy, -L / 2), (xo, wy, L / 2), uv("steel"), (0, 1, 0))
        for z in (-L / 2 + 0.6, -9.0, 9.0, L / 2 - 0.6):                    # Rungen
            m.box(xo - 0.5 if sx > 0 else xo - 0.4, xo + 0.4 if sx > 0 else xo + 0.5, fy0 - 0.2, wy + 0.8, z - 0.7, z + 0.7, uv("steel"))
    for z, sgn in ((-L / 2, -1), (L / 2, 1)):
        zo, zi = z, z - sgn * 0.8
        m.quad((7.7, fy0, zo), (-7.7, fy0, zo), (-7.7, wy, zo), (7.7, wy, zo), uv("corr", 0.1, 0.15, 0.9, 0.85), (0, 0, sgn))
        m.quad((-7.7, fy1, zi), (7.7, fy1, zi), (7.7, wy, zi), (-7.7, wy, zi), uv("rust"), (0, 0, -sgn))
        m.quad((-7.7, wy, zo), (7.7, wy, zo), (7.7, wy, zi), (-7.7, wy, zi), uv("steel"), (0, 1, 0))
        lamps(m, zo, 5.4, sgn, xs=(-6.4, 6.4))
    # Laengsbaenke
    for sx in (-1, 1):
        m.box(sx * 5.6 - 1.4, sx * 5.6 + 1.4, fy1, fy1 + 2.4, -L / 2 + 3, L / 2 - 3, uv("wood", 0, 0, 1, 0.3), top=uv("wood"))
    return m


# ---------------------------------------------------------------- MG-Flachwagen
def wagon_mg():
    m = Mesh(); L = 54.0
    chassis(m, L)
    fy0, fy1 = 6.4, 7.6
    m.box(-8.5, 8.5, fy0, fy1, -L / 2, L / 2, uv("wood", 0, 0, 1, 0.2), top=uv("wood"))
    sb = uv("sandbag")
    # Sandsack-Ring (8 Stuecke) um die Mitte, vorn offen fuer das MG
    R0, R1, h = 6.0, 8.2, 4.4
    for k in range(8):
        if k == 0: continue
        a0, a1 = (k - 0.5) * math.pi / 4, (k + 0.5) * math.pi / 4
        p = [(math.sin(a) * r, math.cos(a) * r * 1.25) for a in (a0, a1) for r in (R0, R1)]
        (x00, z00), (x01, z01), (x10, z10), (x11, z11) = p
        top = fy1 + h - (0.6 if k % 2 else 0.0)
        m.quad((x01, fy1, -z01), (x11, fy1, -z11), (x11, top, -z11), (x01, top, -z01), sb, (math.sin((a0 + a1) / 2), 0, -math.cos((a0 + a1) / 2)))
        m.quad((x10, fy1, -z10), (x00, fy1, -z00), (x00, top, -z00), (x10, top, -z10), sb, (-math.sin((a0 + a1) / 2), 0, math.cos((a0 + a1) / 2)))
        m.quad((x00, top, -z00), (x01, top, -z01), (x11, top, -z11), (x10, top, -z10), sb, (0, 1, 0))
    # Munitionskisten an den Enden
    m.box(-6.0, -1.0, fy1, fy1 + 3.0, 17.0, 23.0, uv("corr", 0, 0, 0.5, 0.5))
    m.box(1.0, 6.0, fy1, fy1 + 2.4, -23.0, -18.0, uv("rust"))
    for z, sgn in ((-L / 2, -1), (L / 2, 1)):
        lamps(m, z, 5.4, sgn, xs=(-6.4, 6.4))
    m.conn.append((0, fy1 + 1.0, 0))
    return m


# ---------------------------------------------------------------- Gleisstuecke (fuer die Engine)
# (21.11. 15:40) Querschnitt des Damms (x quer, y hoch; Welteinheiten, ein Feld = 128):
VS = 1.8                     # Fahrzeuge so gross wie der Scav-Bus (Wunsch 15:48)
BT, BW, BS = 6.5, 20.0, 30.0  # Schotter: Oberkante, halbe Breite oben, Fuss (bei y = 1) - (15:40 "noch etwas mehr vom Boden absetzen")
EW0, EH0, EW1, EH1 = 26.0, 2.4, 48.0, -0.9   # Erde: von (26, 2.4) abfallend bis (48, -0.9), durchscheinend auslaufend (eigene Seite mit Alpha)
SX, SY0, SY1, SLD = 17.0, 6.1, 7.9, 2.7     # Schwellen: halbe Laenge, Unter-/Oberkante, halbe Breite
RG = GAUGE * VS               # Schienen bei x = +-10,8
RAIL_TOP2 = 10.9
YOFF = RAIL_TOP2 - 0.8 * VS   # Fahrzeuge: Raeder auf der Schiene


def _ballast_top(m, z0, z1):
    """Schotter oben zwischen z0 und z1, Textur je ~11 Einheiten wiederholt (Steine bleiben scharf)"""
    n = max(1, int(round((z1 - z0) / 11.0)))
    for k in range(n):
        a, b = z0 + (z1 - z0) * k / n, z0 + (z1 - z0) * (k + 1) / n
        m.quad((-BW, BT, b), (-BW, BT, a), (BW, BT, a), (BW, BT, b), uv("ballast2", 0, 0, 1, min(1.0, (b - a) / 20.0)), (0, 1, 0))
        for sx in (-1, 1):
            m.quad((sx * BW, BT, b), (sx * BW, BT, a), (sx * BS, 1.0, a), (sx * BS, 1.0, b), uv("ballast2", 0, 0.3, 0.3, 0.3 + min(0.7, (b - a) / 20.0)), (sx, 1, 0))


def _earth(m, z0, z1):
    for sx in (-1, 1):
        m.quad((sx * EW0, EH0, z1), (sx * EW0, EH0, z0), (sx * EW1, EH1, z0), (sx * EW1, EH1, z1), uv("earth", 0, 0, 1, min(1.0, (z1 - z0) / 40.0)), (sx * 0.25, 1, 0))


def _sleepers(m, z0, z1, wood, n):
    sl = uv(wood)
    for k in range(n):
        z = z0 + (k + 0.5) * (z1 - z0) / n
        m.box(-SX, SX, SY0, SY1, z - SLD, z + SLD, uv(wood, 0, 0.1, 1, 0.9), front=uv(wood, 0, 0, 0.12, 1), top=sl, skip=("yn",))


def _rails(m, z0, z1):
    rl = uv("rail2")
    for sx in (-1, 1):
        x = sx * RG
        m.box(x - 1.6, x + 1.6, SY1, SY1 + 0.5, z0, z1, uv("rail2", 0, 0.6, 1, 1), skip=("zn", "zp", "yn"))       # Fuss
        m.box(x - 0.6, x + 0.6, SY1 + 0.5, RAIL_TOP2 - 1.0, z0, z1, uv("rail2", 0, 0.35, 1, 0.85), skip=("zn", "zp", "yn", "yp"))   # Steg
        m.box(x - 1.1, x + 1.1, RAIL_TOP2 - 1.0, RAIL_TOP2, z0, z1, rl, top=uv("rail2", 0, 0, 1, 0.3), skip=("zn", "zp"))    # Kopf


def track_piece(length, wood="sleeper_d"):
    """halbes Gleisfeld von z = 0 bis +length (Modell-z = Richtung zum Nachbarfeld): Damm, Erde, Schwellen, zwei Schienen"""
    m = Mesh()
    _ballast_top(m, 0.0, length)
    _sleepers(m, 0.0, length, wood, max(1, int(round(length / 10.7))))
    _rails(m, 0.0, length)
    return m


def _prism(m, a, b, side, hw, hh, r):
    """Stab von a nach b, Querschnitt 2 hw (entlang side) x 2 hh; Textur r: u entlang des Stabs"""
    a = np.array(a, float); b = np.array(b, float); s = np.array(side, float); s /= np.linalg.norm(s)
    d = b - a; u = np.cross(d, s); u /= np.linalg.norm(u)
    c = (a + b) / 2
    A = [a + s * hw + u * hh, a - s * hw + u * hh, a - s * hw - u * hh, a + s * hw - u * hh]
    B = [p + d for p in A]
    for i in range(4):
        j = (i + 1) % 4
        mid = (A[i] + A[j] + B[i] + B[j]) / 4
        m.quad(tuple(A[i]), tuple(B[i]), tuple(B[j]), tuple(A[j]), r, tuple(mid - c))
    m.quad(*[tuple(p) for p in A], r, tuple(-d))
    m.quad(*[tuple(p) for p in B], r, tuple(d))


def _cyl_z(m, cx, cy, r, z0, z1, side, cap=None, n=10):
    """Rundstab entlang z (n-Eck), Stirn bei z0 (zum Zug) mit Scheibe 'cap'"""
    pts = [(cx + r * math.cos(2 * math.pi * (k + 0.5) / n), cy + r * math.sin(2 * math.pi * (k + 0.5) / n)) for k in range(n)]
    for k in range(n):
        (x0, y0), (x1, y1) = pts[k], pts[(k + 1) % n]
        m.quad((x0, y0, z0), (x0, y0, z1), (x1, y1, z1), (x1, y1, z0), uv(side, k / n, 0, (k + 1) / n, 1), ((x0 + x1) / 2 - cx, (y0 + y1) / 2 - cy, 0))
    if cap is None:
        return
    u0, v0, u1, v1 = uv(cap)
    cu, cv, ru, rv = (u0 + u1) / 2, (v0 + v1) / 2, (u1 - u0) / 2, (v1 - v0) / 2
    for k in range(n):
        q = (k + 1) % n
        a0, a1 = 2 * math.pi * (k + 0.5) / n, 2 * math.pi * (q + 0.5) / n
        m.tri((cx, cy, z0), (pts[k][0], pts[k][1], z0), (pts[q][0], pts[q][1], z0),
              [(cu, cv), (cu + ru * math.cos(a0), cv - rv * math.sin(a0)), (cu + ru * math.cos(a1), cv - rv * math.sin(a1))], (0, 0, -1))


BUF_FACE = 40.0       # Pufferflaeche vor der Feldmitte (modrail.cpp BUFFER_FACE: die Zugspitze haelt hier)


def _buffer_stop(m, z):
    """Prellbock (Wunsch 21.11. 19:35): beide Schienen biegen vor dem Ende zu Boecken hoch, rot-weisse Pufferbohle mit zwei Puffern zur
    Strecke, Streben nach hinten auf die Schwellen, Schutzhalt-Tafel (rot mit weissem Rand) obendrauf; Puffer-Teller bei z"""
    st = uv("steel"); rl = uv("rail2", 0, 0.25, 1, 0.85)
    zb0, zb1 = z + 4.6, z + 7.6            # Pufferbohle
    yb0, yb1 = 13.0, 20.6
    yc = (yb0 + yb1) / 2
    for sx in (-1, 1):
        x = sx * RG
        # vorderes Bein: die Schiene biegt in zwei Abschnitten hoch bis unter die Bohlenoberkante
        _prism(m, (x, RAIL_TOP2 - 1.5, z + 0.6), (x, 14.6, z + 3.4), (1, 0, 0), 1.1, 1.5, rl)
        _prism(m, (x, 14.0, z + 3.0), (x, yb1 - 0.4, z + 5.6), (1, 0, 0), 1.1, 1.5, rl)
        # hintere Strebe vom Bohlenkopf schraeg auf die Schwelle
        _prism(m, (x, yb1 - 1.2, z + 6.6), (x, SY1 + 0.9, z + 14.8), (1, 0, 0), 1.1, 1.5, rl)
        m.box(x - 2.2, x + 2.2, SY1, SY1 + 0.8, z + 13.4, z + 16.2, st, top=st, skip=("yn",))          # Fussplatte der Strebe
        # Puffer: Teller, Stoessel, Huelse
        _cyl_z(m, x, yc, 2.7, z, z + 0.8, "steel", "bufplate")
        _cyl_z(m, x, yc, 1.1, z + 0.8, z + 2.6, "steel")
        _cyl_z(m, x, yc, 1.9, z + 2.6, zb0, "steel", "steel")
    m.box(-16.0, 16.0, yb0, yb1, zb0, zb1, st, front=uv("bufbeam"), back=st, top=st, bottom=st)
    # Schutzhalt-Tafel auf kurzem Pfosten
    m.box(-0.6, 0.6, yb1, yb1 + 3.2, zb0 + 1.6, zb0 + 2.6, st, top=st)
    m.box(-4.4, 4.4, yb1 + 2.4, yb1 + 7.6, zb0 + 1.0, zb0 + 1.6, st, front=uv("sh2"), back=st, top=st, bottom=st)


def track_end(wood="sleeper_d", length=56.0):
    """Gleisende (Wunsch 15:40 "nicht in diesem abgekanteten Stueck, sondern im harten 90-Grad-Stueck aufhoeren"): gerades Stueck von der
    Feldmitte weg, endet mit einer senkrechten Stirn des Damms; Erde laeuft hinter der Stirn aus. (19:35) Prellbock: Schienen gehen bis
    zur Pufferflaeche BUF_FACE und biegen dort hoch, dahinter Bohle und Streben; der Damm reicht dafuer bis 56"""
    m = Mesh()
    _ballast_top(m, 0.0, length)
    _sleepers(m, 0.0, length - 2.0, wood, max(1, int(round(length / 10.7))))
    _rails(m, 0.0, BUF_FACE + 1.0)
    _buffer_stop(m, BUF_FACE)
    ba = uv("ballast2", 0, 0, 1, 0.3)
    z = length
    m.quad((BW, BT, z), (-BW, BT, z), (-BS, 1.0, z + 0.6), (BS, 1.0, z + 0.6), ba, (0, 0.2, 1))                       # Stirn (fast senkrecht)
    for sx in (-1, 1):
        m.tri((sx * BW, BT, z), (sx * BS, 1.0, z + 0.6), (sx * BS, 1.0, z), [(ba[0], ba[1]), (ba[2], ba[3]), (ba[0], ba[3])], (sx, 0.5, 0.5))
    return m


def hub():
    """Mitte an Kurven und Weichen: achteckiger Damm mit Schotter, Hang und Erde (gleicher Querschnitt wie die Stuecke)"""
    m = Mesh()
    ba = uv("ballast2"); ea = uv("earth")
    c8 = math.cos(math.pi / 8)
    ring = lambda r, y: [(math.cos(k * math.pi / 4 + math.pi / 8) * r / c8, y, math.sin(k * math.pi / 4 + math.pi / 8) * r / c8) for k in range(8)]
    top, foot = ring(BW, BT + 0.02), ring(BS, 1.0)
    for k in range(8):
        q = (k + 1) % 8
        m.tri((0, BT + 0.02, 0), top[k], top[q], [((ba[0] + ba[2]) / 2, (ba[1] + ba[3]) / 2), (ba[0], ba[1]), (ba[2], ba[1])], (0, 1, 0))
        out = (top[k][0] + top[q][0], 0.6, top[k][2] + top[q][2])
        m.quad(top[q], top[k], foot[k], foot[q], uv("ballast2", 0, 0.3, 0.3, 1), out)
    return m


# ---------------------------------------------------------------- (15:40) Erde am Dammfuss: eigene Seite mit Alpha, die Engine zeichnet sie
# durchscheinend - innen deckend, nach aussen unregelmaessig auslaufend in den Boden ("etwas Erde, die sich etwas verlaeuft")
EPAGE = "page-1372-railearth.png"
def earth_page():
    w, h = 256, 128
    r = np.random.RandomState(1372)
    a = r.rand(h, w).astype(np.float32)
    blot = np.array(Image.fromarray((a * 255).astype(np.uint8)).filter(ImageFilter.GaussianBlur(5)), np.float32) / 255.0
    col = np.array((114, 88, 62), np.float32)[None, None, :] * (0.8 + 0.42 * blot[..., None]) + r.randint(-10, 11, (h, w, 1))
    peb = r.rand(h, w) > 0.97
    col[peb] = np.array((134, 126, 114), np.float32)
    v = np.linspace(0.0, 1.0, h, dtype=np.float32)[:, None]                 # v = 0 aussen, 1 innen (am Damm)
    edge = np.clip((v - 0.15 - (blot - 0.5) * 0.5) / 0.6, 0, 1)
    alpha = (edge * edge * (3 - 2 * edge)) * 255
    rgba = np.dstack((np.clip(col, 0, 255), alpha)).astype(np.uint8)
    Image.fromarray(rgba, "RGBA").save(os.path.join(TP, EPAGE))


def euv(z0, z1):
    return (0.002, 0.004, min(0.998, (z1 - z0) / 64.0), 0.996)


def earth_piece(length):
    m = Mesh()
    for sx in (-1, 1):
        m.quad((sx * EW0, EH0, length), (sx * EW0, EH0, 0.0), (sx * EW1, EH1, 0.0), (sx * EW1, EH1, length), euv(0, length), (sx * 0.25, 1, 0))
    return m


def earth_end(length=56.0, run=8.0):
    """(19:35) Damm bis 56 (Prellbock): Erde laeuft auf 8 aus, bleibt so im eigenen Feld (Kante bei 64)"""
    m = earth_piece(length)
    z = length; e = euv(0, 2 * EW0)
    m.quad((EW0, EH0, z), (-EW0, EH0, z), (-EW1, EH1, z + run), (EW1, EH1, z + run), e, (0, 1, 0.3))
    for sx in (-1, 1):
        m.tri((sx * EW0, EH0, z), (sx * EW1, EH1, z), (sx * EW1, EH1, z + run), [(e[0], e[3]), (e[2], e[1]), (e[0], e[1])], (sx, 1, 0.3))
    return m


def earth_hub():
    m = Mesh()
    c8 = math.cos(math.pi / 8)
    ring = lambda r, y: [(math.cos(k * math.pi / 4 + math.pi / 8) * r / c8, y, math.sin(k * math.pi / 4 + math.pi / 8) * r / c8) for k in range(8)]
    e0, e1 = ring(EW0, EH0), ring(EW1, EH1)
    for k in range(8):
        q = (k + 1) % 8
        out = (e0[k][0] + e0[q][0], 4.0, e0[k][2] + e0[q][2])
        m.quad(e0[q], e0[k], e1[k], e1[q], euv(0, 30), out)
    return m


def track_structure(wood="sleeper_d"):
    """Bauwerksmodell (Vorschau, Knopf): gerades Gleisfeld"""
    a = track_piece(64.0, wood); b = track_piece(64.0, wood)
    m = Mesh()
    for src_, sgn in ((a, 1), (b, -1)):
        base = len(m.pts)
        for (x, y, z) in src_.pts: m.pts.append((x * sgn, y, z * sgn))
        for vs, uvs in src_.tris: m.tris.append(([v + base for v in vs], uvs))
    return m


# ---------------------------------------------------------------- Lokschuppen
def depot():
    m = Mesh()
    # Halle 2 Felder lang (z), 1 Feld breit (x): Wellblech-Waende, Satteldach, offenes Tor vorn (Gleis faehrt hinein)
    hx, hz, wy, ry = 56.0, 120.0, 58.0, 80.0                 # (21.11.) hoeher: die Fahrzeuge sind jetzt so gross wie der Scav-Bus
    co = uv("corr"); ru = uv("rust")
    for sx in (-1, 1):
        x = sx * hx
        m.quad((x, 0, hz), (x, 0, -hz), (x, wy, -hz), (x, wy, hz), co, (sx, 0, 0))
        m.quad((x * 0.97, 0, -hz), (x * 0.97, 0, hz), (x * 0.97, wy, hz), (x * 0.97, wy, -hz), ru, (-sx, 0, 0))
        m.quad((x * 1.06, wy - 2, hz + 4), (x * 1.06, wy - 2, -hz - 4), (0, ry, -hz - 4), (0, ry, hz + 4), uv("corr", 0, 0.1, 1, 0.95), (sx * 0.6, 1, 0))
        m.quad((x * 1.06, wy - 2, -hz - 4), (x * 1.06, wy - 2, hz + 4), (0, ry, hz + 4), (0, ry, -hz - 4), uv("rust"), (-sx * 0.6, -1, 0))
    # Rueckwand und Giebel
    m.quad((-hx, 0, hz), (hx, 0, hz), (hx, wy, hz), (-hx, wy, hz), co, (0, 0, 1))
    m.tri((-hx, wy, hz), (hx, wy, hz), (0, ry, hz), [(co[0], co[3]), (co[2], co[3]), ((co[0] + co[2]) / 2, co[1])], (0, 0, 1))
    # Front: Torrahmen + Giebel, Tor offen (Gleisbreite 34)
    gx = 26.0
    for sx in (-1, 1):
        m.quad((sx * hx, 0, -hz), (sx * gx, 0, -hz), (sx * gx, wy, -hz), (sx * hx, wy, -hz), co, (0, 0, -1))
    m.quad((gx, wy - 8, -hz), (-gx, wy - 8, -hz), (-gx, wy, -hz), (gx, wy, -hz), uv("hazard"), (0, 0, -1))
    m.tri((hx, wy, -hz), (-hx, wy, -hz), (0, ry, -hz), [(co[2], co[3]), (co[0], co[3]), ((co[0] + co[2]) / 2, co[1])], (0, 0, -1))
    # dunkles Inneres (Rueckwand innen), Lampe ueber dem Tor
    m.quad((hx * 0.96, 0, hz * 0.98), (-hx * 0.96, 0, hz * 0.98), (-hx * 0.96, wy, hz * 0.98), (hx * 0.96, wy, hz * 0.98), uv("steel"), (0, 0, -1))
    m.box(-4.0, 4.0, wy + 1, wy + 5, -hz - 3, -hz, uv("lamp", 0, 0, 0.5, 1))
    # Gleis faehrt hinein
    t = track_structure()
    base = len(m.pts)
    for (x, y, z) in t.pts: m.pts.append((x, y, z * 1.8))
    for vs, uvs in t.tris: m.tris.append(([v + base for v in vs], uvs))
    return m


# ---------------------------------------------------------------- schreiben
os.makedirs(BD, exist_ok=True); os.makedirs(SD, exist_ok=True)
models = {"trainlocobus.pie": loco_bus(), "trainlocofire.pie": loco_fire(), "trainwagontroop.pie": wagon_troop(), "trainwagonmg.pie": wagon_mg()}
counts = {}
for n, m in models.items():
    counts[n] = m.write(os.path.join(BD, n), scale=VS, yoff=YOFF)
for n, m in (("modrail_half.pie", track_piece(64.0)), ("modrail_diag.pie", track_piece(90.51)), ("modrail_end.pie", track_end()),
             ("modrail_half_l.pie", track_piece(64.0, "sleeper_l")), ("modrail_diag_l.pie", track_piece(90.51, "sleeper_l")),
             ("modrail_end_l.pie", track_end("sleeper_l")), ("modrail_hub.pie", hub()),
             ("blrailtrack.pie", track_structure()), ("blrailtrack_l.pie", track_structure("sleeper_l")), ("blraildepot.pie", depot())):
    counts[n] = m.write(os.path.join(SD, n))
earth_page()
for n, m in (("modrail_earth_half.pie", earth_piece(64.0)), ("modrail_earth_diag.pie", earth_piece(90.51)), ("modrail_earth_end.pie", earth_end()),
             ("modrail_earth_hub.pie", earth_hub())):
    counts[n] = m.write(os.path.join(SD, n), page=EPAGE)

# ---------------------------------------------------------------- Werte
J = lambda n: json.load(open(os.path.join(ST, n + ".json"), encoding="utf-8"))
def Wj(n, d): json.dump(d, open(os.path.join(ST, n + ".json"), "w", encoding="utf-8"), indent="\t", sort_keys=True)
B, P, T, S = J("body"), J("propulsion"), J("templates"), J("structure")
base = dict(B["BusBody"])
for k in ("propulsionExtraModels", "designable"): base.pop(k, None)
BODIES = {
    "TrainLocoBus": ("Rail Bus", "trainlocobus.pie", "HEAVY", 430, 70, 160, 1),
    "TrainLocoFire": ("Fire Loco", "trainlocofire.pie", "HEAVY", 380, 75, 170, 1),
    "TrainWagonTroop": ("Troop Wagon", "trainwagontroop.pie", "MEDIUM", 260, 30, 80, 1),
    "TrainWagonMG": ("MG Flatcar", "trainwagonmg.pie", "MEDIUM", 240, 35, 90, 1),
}
for bid, (nm, mdl, size, hp, pw, pts_, slots) in BODIES.items():
    b = dict(base)
    b.update({"id": bid, "name": nm, "model": mdl, "size": size, "hitpoints": hp, "buildPower": pw, "buildPoints": pts_, "weaponSlots": slots,
              "armourKinetic": 12 if "Loco" in bid else 8, "armourHeat": 8 if "Loco" in bid else 5, "weight": 2600 if "Loco" in bid else 1500,
              "powerOutput": 12000 if "Loco" in bid else 0, "designable": 0, "class": "Babas"})
    B[bid] = b
P["RailBogie"] = {"id": "RailBogie", "name": "Rail Bogies", "type": "Wheeled", "speed": 300, "weight": 100, "buildPower": 10, "buildPoints": 20,
                  "hitpointPctOfBody": 100, "skidDeceleration": 600, "designable": 0}
TPL = {
    "TrainRailBus": ("Rail Bus", "TrainLocoBus", []),
    "TrainRailBusMG": ("Rail Bus MG", "TrainLocoBus", ["BabaHeavyMG"]),
    "TrainFireLoco": ("Fire Loco", "TrainLocoFire", []),
    "TrainFireLocoFlamer": ("Fire Loco Flamer", "TrainLocoFire", ["BabaFlame"]),
    "TrainTroopWagon": ("Troop Wagon", "TrainWagonTroop", []),
    "TrainMGFlatcar": ("MG Flatcar", "TrainWagonMG", ["BabaHeavyMG"]),
}
for tid, (nm, body, weap) in TPL.items():
    T[tid] = {"available": True, "body": body, "id": tid, "name": nm, "propulsion": "RailBogie", "type": "DROID", "weapons": weap}
rail = dict(S["A0Mine"])
for k in ("infantryBuildable",): rail.pop(k, None)
rail.update({"id": "A0RailTrack", "name": "Rail Track", "structureModel": ["blrailtrack.pie"], "passable": True, "hitpoints": 220, "armour": 10,
             "thermal": 10, "resistance": 100, "buildPower": 6, "buildPoints": 18, "strength": "MEDIUM", "type": "DEFENSE", "width": 1, "breadth": 1, "height": 1})
S["A0RailTrack"] = rail
rail_l = dict(rail)
rail_l.update({"id": "A0RailTrackLight", "name": "Rail Track (light wood)", "structureModel": ["blrailtrack_l.pie"]})
S["A0RailTrackLight"] = rail_l
dep = dict(S["A0BaBaFactory"])
dep.update({"id": "A0RailDepot", "name": "Train Depot", "structureModel": ["blraildepot.pie"] * 5, "trainDepot": True, "width": 1, "breadth": 2,
            "hitpoints": 260, "buildPower": 60, "buildPoints": 60})
S["A0RailDepot"] = dep
Wj("body", B); Wj("propulsion", P); Wj("templates", T); Wj("structure", S)
M = os.path.join(OUT, "script", "modsetup.js")
js = open(M, encoding="utf-8").read()
add = "".join('\ttry { makeComponentAvailable("%s", P); } catch (e) {}   // Zuege (21.11.)\n' % x for x in list(BODIES) + ["RailBogie", "BabaHeavyMG", "BabaFlame"])
add += "".join('\ttry { enableStructure("%s", P); } catch (e) {}   // Zuege (21.11.)\n' % x for x in ("A0RailTrack", "A0RailTrackLight", "A0RailDepot"))
js = js.replace("function modSetupPlayer(P)\n{\n", "function modSetupPlayer(P)\n{\n" + add, 1)
open(M, "w", encoding="utf-8").write(js)
print("Zuege: Seite %s, Modelle %s; Rumpfe %s, Laufwerk RailBogie, Vorlagen %d, Bauwerke A0RailTrack + A0RailDepot"
      % (PAGE, ", ".join("%s %d" % (k, v) for k, v in counts.items()), ", ".join(BODIES), len(TPL)))
