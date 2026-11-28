"""Panzerigel (Czech hedgehog) als echtes 3D-Modell (Wunsch 16.11.): drei Stahlwinkel, in der Mitte vernietet, stehen auf drei Enden.
Fuenf Igel pro Feld (wie die Sprite-Sperre MITRAP2), kraeftige Winkel, leicht gedreht. Die alten Panzersperren (A0TankTrap = Stachel-"Sprites", A0TankTrapHeavy) bleiben erhalten.
  structs/hedgehog.pie, texpages/page-438-hedgehog.png, Bauwerk A0BaBaHedgehog (Werte wie A0TankTrap, gleiche Forschung).
Der Befestigungsbau (modbuild) nimmt fuer die Igel-Ringe zuerst A0BaBaHedgehog.  hedgehog.py OUT"""
import sys, os, json, math
import numpy as np
from PIL import Image

OUT = sys.argv[1]
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import ammobox as A

PAGE = "page-438-hedgehog.png"
SZ = 256.0
# (Wunsch 18.11. 01:16) "Die 3D-Variante soll dieselbe Textur benutzen wie das Sprite": Stahl-Streifen der alten Panzersperre (MITRAP2,
# page-12-player-buildings.png, u 0.332..0.352 / v 0.719..0.871) - quer gelegt, damit er entlang der Balken laeuft
R_STEEL = (1, 1, 254, 44)      # Balken (Streifen der alten Sperre, laengs)
R_EDGE = (1, 49, 254, 92)      # Kanten (derselbe Streifen, etwas heller)
R_RIVET = (1, 97, 60, 156)     # Nietplatte (Mitte des Streifens)


def texture():
    src = "/home/claude/w/tex/texpages/page-12-player-buildings.png"
    pg = Image.open(src).convert("RGB")
    W, H = pg.size
    strip = pg.crop((int(0.332031 * W) + 1, int(0.71875 * H) + 1, int(0.351562 * W) - 1, int(0.871094 * H) - 1))   # wie MITRAP2
    lying = strip.rotate(90, expand=True)                                                             # Laenge -> u
    img = Image.new("RGB", (int(SZ), int(SZ)), (90, 90, 92))
    def put(region, im):
        x0, y0, x1, y1 = region
        img.paste(im.resize((x1 - x0 + 1, y1 - y0 + 1), Image.BICUBIC), (x0, y0))
    put(R_STEEL, lying)
    edge = Image.eval(lying, lambda v: min(255, int(v * 1.12)))
    put(R_EDGE, edge)
    mid = strip.crop((0, strip.height // 3, strip.width, strip.height // 3 + strip.width))
    put(R_RIVET, mid)
    img.save(os.path.join(OUT, "texpages", PAGE))


def rot_matrix():
    """Drehung, die die Raumdiagonale (1,1,1) senkrecht stellt: der Igel steht auf drei Balkenenden"""
    a = np.array([1.0, 1.0, 1.0]) / math.sqrt(3)
    b = np.array([0.0, 1.0, 0.0])
    v = np.cross(a, b); s = np.linalg.norm(v); c = a @ b
    vx = np.array([[0, -v[2], v[1]], [v[2], 0, -v[0]], [-v[1], v[0], 0]])
    return np.eye(3) + vx + vx @ vx * ((1 - c) / (s * s))


def hedgehog(m, cx, cz, yaw_deg, scale):
    R = rot_matrix()
    yaw = math.radians(yaw_deg)
    Y = np.array([[math.cos(yaw), 0, math.sin(yaw)], [0, 1, 0], [-math.sin(yaw), 0, math.cos(yaw)]])
    L = 15.5 * scale     # halbe Balkenlaenge (Wunsch 16.11. 20:54: so gross wie die alten Sprite-Igel, nicht lang und duenn)
    T = 3.6 * scale      # Schenkelbreite (17.11. 15:55: "regelrecht fett" -> schlanker Winkelstahl)
    D = 1.5 * scale      # Blechstaerke
    lift = L / math.sqrt(3)   # die Enden der Balken liegen dann auf dem Boden
    for axis in range(3):
        def tf(v, axis=axis):
            p = np.array(v, float)
            # Balken laeuft lokal entlang x; auf Achse axis drehen
            if axis == 1: p = np.array([p[1], p[0], p[2]])
            if axis == 2: p = np.array([p[2], p[1], p[0]])
            p = Y @ (R @ p)
            return (cx + p[0], p[1] + lift, cz + p[2])
        # Winkelprofil: zwei Schenkel (L-Form)
        A.box(m, 0, T / 2, 0, 2 * L, T, D, R_STEEL, tf, R_EDGE)
        A.box(m, 0, 0, T / 2, 2 * L, D, T, R_STEEL, tf, R_EDGE)
    # Nietplatte in der Mitte
    def tfc(v):
        p = Y @ (R @ np.array(v, float))
        return (cx + p[0], p[1] + lift, cz + p[2])
    A.box(m, 0, 0, 0, 1.25 * T, 1.25 * T, 1.25 * T, R_RIVET, tfc, R_RIVET)


if __name__ == "__main__":
    os.makedirs(os.path.join(OUT, "structs"), exist_ok=True); os.makedirs(os.path.join(OUT, "texpages"), exist_ok=True)
    A.PAGE = PAGE
    A.SZ = SZ
    texture()
    # fuenf Igel je Feld wie die alte Sprite-Panzersperre (MITRAP2): Mitte + vier Ecken, leicht gedreht und verschieden gross
    # (18.11. 12:33 "Hedgehog-Modelle fixen": standen als hohe Spitzen da) Verteidigungsbauten werden am Hang nach unten "gestreckt" -
    # die Balkenenden auf Bodenhoehe wurden dabei zu langen Spiessen. NOSTRETCH (0x1000) haelt das Modell in Form.
    # (Wunsch 20.11. "Kann man das Runterziehen bei den Hedgehog-Panzersperren verhindern?"): der NOSTRETCH-Merker galt fuer Mauern
    # (die Igel sind vom Typ WALL) nicht. Jetzt ist jeder Igel eine eigene Ebene und das Modell traegt den Merker 0x100000 (Engine:
    # iV_IMD_MOD_GROUNDLEVELS) - jeder Igel steht auf dem Boden unter seiner eigenen Mitte und neigt sich mit dem Hang, nichts wird gestreckt.
    # Ebene 1 = der mittlere Igel (die Spielwerte des Modells umfassen in der Engine alle Ebenen)
    levels = []
    for (x, z, yaw, sc) in ((0, 0, 52, 1.08), (-30, -29, 15, 1.0), (-31, 29, 80, 0.95), (31, -30, 33, 0.97), (31, 29, 64, 1.03)):
        m = A.Model()
        hedgehog(m, x, z, yaw, sc)
        levels.append(m.text((0, 0, 0)))
    head, body = [], []
    for i, t in enumerate(levels):
        lines = t.split("\n")
        k = lines.index("LEVEL 1")
        if i == 0:
            head = [l.replace("TYPE 200", "TYPE 101200") for l in lines[:k] if not l.startswith("LEVELS")] + ["LEVELS %d" % len(levels)]
        lv = lines[k + 1:]
        if i > 0:   # Anschlusspunkt nur in der ersten Ebene
            lv = lv[:next(j for j, l in enumerate(lv) if l.startswith("CONNECTORS"))]
        body += ["LEVEL %d" % (i + 1)] + [l for l in lv if l != ""]
    open(os.path.join(OUT, "structs", "hedgehog.pie"), "w", encoding="latin-1", newline="").write("\n".join(head + body) + "\n")
    m = None
    sp = os.path.join(OUT, "stats", "structure.json"); st = json.load(open(sp, encoding="utf-8"))
    e = dict(st["A0TankTrap"])
    e.update({"id": "A0BaBaHedgehog", "name": "Czech Hedgehogs", "structureModel": ["hedgehog.pie"]})
    st["A0BaBaHedgehog"] = e
    json.dump(st, open(sp, "w", encoding="utf-8"), indent="\t", sort_keys=True)
    rp = os.path.join(OUT, "stats", "research.json"); rs = json.load(open(rp, encoding="utf-8"))
    n = 0
    for k, r in rs.items():
        res = r.get("resultStructures", [])
        if "A0TankTrap" in res and "A0BaBaHedgehog" not in res:
            res.append("A0BaBaHedgehog"); n += 1
    json.dump(rs, open(rp, "w", encoding="utf-8"), indent="\t", sort_keys=True)
    print("Panzerigel A0BaBaHedgehog: %d Igel (je eine Ebene, stehen einzeln auf dem Boden), Forschung %d" % (len(levels), n))
