"""Erdgraeben (Bagger-Graeben, OHNE Sandsaecke): eingesenkter Graben mit kleinem Erdwall links und rechts, als Hoehenfeld modelliert.
  A0BaBaTrenchEarthDeep : eingegraben (Boden 19,5 unter dem Gelaende; "Deep" im Namen -> Engine senkt das Gelaende darunter ab), Erdwall +7
  A0BaBaTrenchEarth     : flacher Erdgraben (24.11.: Boden 9,5 unter dem Gelaende, Engine senkt ab; Erdwall +8 links/rechts)
Je 4 Modelle (gerade, Kreuz, T, L) wie die Sandsack-Graeben. Textur: page-431-trench.png (Matsch). earthtrench.py OUT"""
import sys, os, json, math
import numpy as np
OUT = sys.argv[1]
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import trench as T
import trenchtex as TX

STEP = 8.0
N = 16                                  # Zellen je Seite (16 x 8 = 128)
HI = 20.0


def noise(ix, iz, salt):
    h = (ix * 73856093) ^ (iz * 19349663) ^ (salt * 83492791)
    return ((h & 0xffff) / 65535.0 - 0.5)


def dist_to_axes(x, z, arms):
    d = math.hypot(x, z)
    for a in arms:
        sg = 1.0 if a[0] == "+" else -1.0
        if a[1] == "x":
            px = min(64.0, max(0.0, x * sg)); d = min(d, math.hypot(x * sg - px, z))
        else:
            pz = min(64.0, max(0.0, z * sg)); d = min(d, math.hypot(x, z * sg - pz))
    return d


def profile(d, deep):
    """Hoehe ueber (bzw. unter) dem urspruenglichen Gelaende"""
    # (Wunsch 24.11. 15:33 "Die Graeben sind keine"): auch der flache Erdgraben ist eingegraben (Engine senkt das Gelaende entlang der Rinne)
    floor = -19.5 if deep else -9.5
    top = 7.0 if deep else 8.0
    wall_to = 26.0
    crest = 31.0
    out_end = 52.0
    if d <= HI: return floor
    if d <= wall_to:
        t = (d - HI) / (wall_to - HI); return floor + (top - 1.0 - floor) * (t * t * (3 - 2 * t) * 0.35 + t * 0.65)
    if d <= crest:
        t = (d - wall_to) / (crest - wall_to); return (top - 1.0) + 1.0 * math.sin(t * math.pi / 2)
    t = min(1.0, (d - crest) / (out_end - crest))
    return top + (floor - top) * (t * t * (3 - 2 * t) * 0.6 + t * 0.4)


def build(arms, deep, salt):
    m = T.Model()
    V = {}
    def vert(ix, iz):
        if (ix, iz) not in V:
            x = -64.0 + ix * STEP; z = -64.0 + iz * STEP
            d = dist_to_axes(x, z, arms)
            y = profile(min(d, 52.0), deep)
            if 0 < ix < N and 0 < iz < N and d > HI + 1.0 and d < 50.0:
                y += noise(ix, iz, salt) * 2.2
            V[(ix, iz)] = (m.p(x, y, z), (x, y, z), d)
        return V[(ix, iz)]
    cen = np.array([0.0, -200.0, 0.0])
    def uv(x, z): return ((TX.MUD_AT[0] + (x + 64.0)) / T.SIZE, (TX.MUD_AT[1] + (z + 64.0)) / T.SIZE)
    for ix in range(N):
        for iz in range(N):
            corners = [vert(ix, iz), vert(ix + 1, iz), vert(ix + 1, iz + 1), vert(ix, iz + 1)]
            if all(c[2] > 52.0 for c in corners): continue
            a, b, c, d = corners
            m.tri(a[0], b[0], c[0], uv(a[1][0], a[1][2]), uv(b[1][0], b[1][2]), uv(c[1][0], c[1][2]), cen)
            m.tri(a[0], c[0], d[0], uv(a[1][0], a[1][2]), uv(c[1][0], c[1][2]), uv(d[1][0], d[1][2]), cen)
    return m


if __name__ == "__main__":
    os.makedirs(os.path.join(OUT, "structs"), exist_ok=True)
    st = json.load(open(os.path.join(OUT, "stats", "structure.json"), encoding="utf-8"))
    wall = st["A0BaBaSandbagWall"]; ids = []
    for (key, deep, sid, nm, hp, bp) in (("ertf", False, "A0BaBaTrenchEarth", "Earth Trench", 120, 10), ("erdf", True, "A0BaBaTrenchEarthDeep", "Deep Earth Trench", 160, 16)):
        names = []
        for k, (s, arms) in enumerate(T.SHAPES.items()):
            m = build(arms, deep, k + (5 if deep else 0))
            fn = "%s_%s.pie" % (key, s)
            open(os.path.join(OUT, "structs", fn), "w", encoding="latin-1", newline="").write(m.text()); names.append(fn)
        e = dict(wall); e.update({"id": sid, "name": nm, "structureModel": names, "hitpoints": hp, "armour": 6, "thermal": 4, "buildPower": bp, "buildPoints": bp, "strength": "MEDIUM", "height": 1})
        st[sid] = e; ids.append(sid)
    json.dump(st, open(os.path.join(OUT, "stats", "structure.json"), "w", encoding="utf-8"), indent="\t", sort_keys=True)
    rp = os.path.join(OUT, "stats", "research.json"); rs = json.load(open(rp, encoding="utf-8"))
    res = rs["R-Sys-Spade1Mk1"]["resultStructures"]
    for i in ids:
        if i not in res: res.append(i)
    json.dump(rs, open(rp, "w", encoding="utf-8"), indent="\t", sort_keys=True)
    print("Erdgraeben:", ", ".join(ids))
