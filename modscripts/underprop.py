"""underprop.py OUT [--preview PNG] - (Wunsch 28.11. 18:57 "eine neue Raeder-, Halbketten- und Kettenantriebs-Version erstellen, die nicht
wie bei allen WZ immer SEITLICH des Rumpfes ist, sondern wie bei echten Fahrzeugen eher darunter und abschliessend zur Seite. Der
Radkasten/die Teamfarbe darf jeweils nur 1 mm seitlich (symbolisch: nur so viel wie noetig) herausgucken, dass er sichtbar ist.")

Neue Antriebe "Wheels (under)", "Half-tracks (under)", "Tracks (under)" (wheeled01-Under, HalfTrack-Under, tracked01-Under): Werte,
Verfuegbarkeit und Forschung genau wie die WZ-Antriebe. Die Laufwerk-Modelle sind die WZ-Originale, je Rumpf versetzt: die Aussenkante
liegt knapp ausserhalb der Rumpfseite (Rumpf-Halbbreite in Hoehe des Laufwerks + 1 + 4 % - gerade sichtbar), das Laufwerk rueckt
darunter. Passt es nicht ganz unter den Rumpf (schmale Rumpfe), wird es schmaler (Innenkante nicht naeher als 25 % der Halbbreite an der
Mitte). Gleiche Versatz-Werte teilen sich eine Modelldatei. NACH allen Skripten, die Rumpfe/Laufwerke anlegen (compbodies, wz2120bodies,
cnc3units, scavspeed/scavwheels/scavtracks, glint/pieorder), VOR modsetupend.py (doppelte Freischaltungen) und pie4fix/ktx2pack."""
import sys, os, json, math, re
import numpy as np

OUT = sys.argv[1]
PREVIEW = sys.argv[sys.argv.index("--preview") + 1] if "--preview" in sys.argv else None
PROPS = {"wheeled01": ("wheeled01-Under", "Wheels (under)"), "HalfTrack": ("HalfTrack-Under", "Half-tracks (under)"),
         "tracked01": ("tracked01-Under", "Tracks (under)")}
PROPDIR = os.path.join(OUT, "components", "prop")
BODYDIR = os.path.join(OUT, "components", "bodies")


def read_points(path, level=1):
    """Punkte (x, y, z) einer PIE (nur Ebene level; 0 = alle)"""
    L = open(path, encoding="latin-1").read().replace("\r", "").split("\n")
    pts = []; lvl = 0; i = 0
    while i < len(L):
        t = L[i].split()
        if t and t[0] == "LEVEL": lvl += 1
        if t and t[0] == "POINTS" and (level == 0 or lvl == level):
            n = int(t[1])
            pts += [[float(x) for x in L[i + 1 + k].split()[:3]] for k in range(n)]
            i += n
        i += 1
    return np.array(pts, float).reshape(-1, 3)


def find_pie(name, dirs):
    for d in dirs:
        p = os.path.join(d, name)
        if os.path.exists(p): return p
        for f in os.listdir(d):
            if f.lower() == name.lower(): return os.path.join(d, f)
    return None


def side_params(prop_pts, body_pts):
    """(Aussen, Innen) alt je Seite und neu (gemeinsam fuer beide Seiten, gespiegelt)"""
    ax = np.abs(prop_pts[:, 0])
    outer, inner = float(ax.max()), float(ax.min())
    y0, y1 = prop_pts[:, 1].min(), prop_pts[:, 1].max()
    z0, z1 = prop_pts[:, 2].min(), prop_pts[:, 2].max()
    band = body_pts[(body_pts[:, 1] <= y1 + 2) & (body_pts[:, 1] >= y0 - 2) & (body_pts[:, 2] >= z0 - 2) & (body_pts[:, 2] <= z1 + 2)]
    if len(band) < 3: band = body_pts
    hw = float(np.abs(band[:, 0]).max())
    new_outer = hw + 1.0 + 0.04 * hw
    width = outer - inner
    new_width = min(width, new_outer - 0.25 * hw)
    return outer, inner, new_outer, max(new_width, 0.3 * width), hw


def map_x(x, outer, inner, new_outer, new_width):
    s = new_width / max(outer - inner, 1e-6)
    a = abs(x)
    nx = new_outer - (outer - a) * s
    return math.copysign(nx, x)


def write_shifted(src, dst, outer, inner, new_outer, new_width):
    L = open(src, encoding="latin-1").read().replace("\r", "").split("\n")
    out = []; i = 0
    while i < len(L):
        out.append(L[i]); t = L[i].split()
        if t and t[0] == "POINTS":
            n = int(t[1])
            for k in range(n):
                v = L[i + 1 + k].split()
                x = float(v[0])
                v[0] = ("%.4f" % map_x(x, outer, inner, new_outer, new_width)).rstrip("0").rstrip(".")
                out.append("\t" + " ".join(v))
            i += n
        i += 1
    open(dst, "w", encoding="latin-1", newline="\n").write("\n".join(out))


def main():
    bj = os.path.join(OUT, "stats", "body.json"); pj = os.path.join(OUT, "stats", "propulsion.json")
    bodies = json.load(open(bj, encoding="utf-8")); props = json.load(open(pj, encoding="utf-8"))
    for src, (nid, name) in PROPS.items():
        base = props.get(src + "-Scav") or props.get(src)   # baubar sind die "-Scav"-Fassungen (Werte nach scavspeed.py)
        if base:
            e = dict(base); e["id"] = nid; e["name"] = name; e["designable"] = 1
            props[nid] = e
    made = {}; n_body = 0; samples = []
    body_cache = {}
    for bid, b in bodies.items():
        pem = b.get("propulsionExtraModels")
        if not isinstance(pem, dict): continue
        bm = b.get("model")
        bpath = find_pie(bm, [BODYDIR]) if bm else None
        if bpath is None: continue
        if bpath not in body_cache: body_cache[bpath] = read_points(bpath)
        bpts = body_cache[bpath]
        if len(bpts) == 0: continue
        any_ = False
        for src, (nid, _) in PROPS.items():
            e = pem.get(src)
            if not isinstance(e, dict) or not e.get("left"): continue
            ppath = find_pie(e["left"], [PROPDIR])
            if ppath is None: continue
            ppts = read_points(ppath, 0)
            if len(ppts) == 0: continue
            outer, inner, no, nw, hw = side_params(ppts, bpts)
            key = (os.path.basename(ppath).lower(), round(no * 2) / 2, round(nw * 2) / 2)
            if key not in made:
                fn = "u%s_%d_%d.pie" % (os.path.splitext(key[0])[0], int(key[1] * 10), int(key[2] * 10))
                write_shifted(ppath, os.path.join(PROPDIR, fn), outer, inner, key[1], key[2])
                made[key] = fn
            ne = dict(e); ne["left"] = made[key]
            ne.pop("right", None)
            pem[nid] = ne
            any_ = True
            if bid in ("Body1REC", "Body5REC", "Body11ABT", "Body9REC"):
                samples.append((bid, bpath, src, ppath, os.path.join(PROPDIR, made[key]), hw, outer, no))
        n_body += any_
    # eigenes Bild im Designer: der Designer im Spiel fasst Antriebe gleicher Art mit gleichem Modell zusammen - darum zeigt der neue Antrieb
    # das versetzte Laufwerk des Viper (sonst verdraengte er den WZ-Antrieb aus der Liste)
    ref = bodies.get("Body1REC", {}).get("propulsionExtraModels", {})
    for src, (nid, _) in PROPS.items():
        if nid in props:
            m = ref.get(nid, {}).get("left") or next((fn for (k, _a, _b), fn in made.items() if k == str(props[src].get("model", "")).lower()), None)
            if m: props[nid]["model"] = m
    json.dump(bodies, open(bj, "w", encoding="utf-8"), indent=4, sort_keys=True)
    json.dump(props, open(pj, "w", encoding="utf-8"), indent=4, sort_keys=True)
    # Forschung: wo der WZ-Antrieb freigeschaltet wird, auch der neue
    rj = os.path.join(OUT, "stats", "research.json"); nres = 0
    if os.path.exists(rj):
        res = json.load(open(rj, encoding="utf-8"))
        for r in res.values():
            rc = r.get("resultComponents")
            if isinstance(rc, list):
                add = [PROPS[c][0] for c in rc if isinstance(c, str) and c in PROPS and PROPS[c][0] not in rc]
                if add: rc += add; nres += 1
        json.dump(res, open(rj, "w", encoding="utf-8"), indent=4, sort_keys=True)
    # Start-Ausstattung (Skripte, die die WZ-Antriebe direkt freigeben)
    nscr = 0
    for root, _d, files in os.walk(os.path.join(OUT, "script")):
        for f in files:
            if not f.endswith(".js"): continue
            p = os.path.join(root, f); s = open(p, encoding="utf-8", errors="replace").read(); t = s
            for src, (nid, _) in PROPS.items():
                t = re.sub(r'makeComponentAvailable\("%s(?:-Scav)?",\s*([^)]+)\);' % re.escape(src),
                           lambda m, nid=nid: '%s makeComponentAvailable("%s", %s);' % (m.group(0), nid, m.group(1)), t)
            if t != s: open(p, "w", encoding="utf-8").write(t); nscr += 1
    print("Laufwerk darunter: %d Rumpfe, %d Modelle, Forschung %d Eintraege, Skripte %d" % (n_body, len(made), nres, nscr))
    if PREVIEW: preview(samples)


def preview(samples):
    sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
    import pieview
    from PIL import Image, ImageDraw
    os.environ["LVL"] = "0"
    pieview.LVL = 0

    def scene(meshes, yaw, pitch, size, frame=None):
        allp = np.concatenate([m[0] for m in (frame or meshes)])
        cy, sy = math.cos(math.radians(yaw)), math.sin(math.radians(yaw))
        cp, sp = math.cos(math.radians(pitch)), math.sin(math.radians(pitch))
        R = np.array([[1, 0, 0], [0, cp, -sp], [0, sp, cp]]) @ np.array([[cy, 0, sy], [0, 1, 0], [-sy, 0, cy]])
        P = (R @ allp.T).T
        mn = P[:, :2].min(0); mx = P[:, :2].max(0); sc = 0.84 * size / max(mx[0] - mn[0], mx[1] - mn[1]); ctr = (mn + mx) / 2   # Massstab vom WZ-Bild
        img = np.zeros((size, size, 3), np.uint8); img[:] = (52, 56, 78); zb = np.full((size, size), 1e9)
        for pts, polys, tex in meshes:
            Q = (R @ pts.T).T
            X = (Q[:, 0] - ctr[0]) * sc + size / 2; Y = size / 2 - (Q[:, 1] - ctr[1]) * sc; Z = Q[:, 2]
            for idx, uv in polys:
                for a in range(1, len(idx) - 1):
                    tri = [0, a, a + 1]
                    vx = np.array([X[idx[j]] for j in tri]); vy = np.array([Y[idx[j]] for j in tri]); vz = np.array([Z[idx[j]] for j in tri])
                    u = np.array([uv[j][0] for j in tri]); v = np.array([uv[j][1] for j in tri])
                    x0, x1 = int(max(0, math.floor(vx.min()))), int(min(size - 1, math.ceil(vx.max())))
                    y0, y1 = int(max(0, math.floor(vy.min()))), int(min(size - 1, math.ceil(vy.max())))
                    if x1 < x0 or y1 < y0: continue
                    den = (vy[1] - vy[2]) * (vx[0] - vx[2]) + (vx[2] - vx[1]) * (vy[0] - vy[2])
                    if abs(den) < 1e-9: continue
                    gx, gy = np.meshgrid(np.arange(x0, x1 + 1) + 0.5, np.arange(y0, y1 + 1) + 0.5)
                    w0 = ((vy[1] - vy[2]) * (gx - vx[2]) + (vx[2] - vx[1]) * (gy - vy[2])) / den
                    w1 = ((vy[2] - vy[0]) * (gx - vx[2]) + (vx[0] - vx[2]) * (gy - vy[2])) / den
                    w2 = 1 - w0 - w1
                    m = (w0 >= -1e-4) & (w1 >= -1e-4) & (w2 >= -1e-4)
                    if not m.any(): continue
                    z = w0 * vz[0] + w1 * vz[1] + w2 * vz[2]
                    uu = w0 * u[0] + w1 * u[1] + w2 * u[2]; vv = w0 * v[0] + w1 * v[1] + w2 * v[2]
                    if tex is not None:
                        h, w = tex.shape[:2]
                        col = tex[np.clip((vv * h).astype(int), 0, h - 1), np.clip((uu * w).astype(int), 0, w - 1)]
                    else:
                        col = np.full(uu.shape + (4,), 180, np.uint8)
                    sub = zb[y0:y1 + 1, x0:x1 + 1]; ok = m & (z < sub) & (col[..., 3] > 40)
                    sub[ok] = z[ok]; img[y0:y1 + 1, x0:x1 + 1][ok] = col[..., :3][ok]
        # Boden-Linie
        return Image.fromarray(img)

    S = 250
    rows = []
    for (bid, bpath, src, ppath, upath, hw, outer, no) in samples:
        body = pieview.load_pie(OUT, bpath)[:3]
        a = pieview.load_pie(OUT, ppath)[:3]; b = pieview.load_pie(OUT, upath)[:3]
        tiles = []
        for (yw, pt) in ((0, -8), (35, -30), (0, -89)):   # vorne, schraeg von oben, Draufsicht - je WZ und darunter (gleicher Massstab)
            tiles += [scene([body, a], yw, pt, S), scene([body, b], yw, pt, S, [body, a])]
        rows.append((bid, src, tiles, hw, outer, no))
    W = Image.new("RGB", (6 * S + 170, len(rows) * S), (30, 30, 40)); d = ImageDraw.Draw(W)
    for r, (bid, src, tiles, hw, outer, no) in enumerate(rows):
        d.text((6, r * S + 10), "%s\n%s\nRumpf %.1f\nalt %.1f\nneu %.1f" % (bid, src, hw, outer, no), fill=(230, 230, 230))
        for k, t in enumerate(tiles): W.paste(t, (170 + k * S, r * S))
    for k, lab in enumerate(("vorne", "schraeg", "von oben")):
        d.text((170 + 2 * k * S + 10, 4), lab + ": WZ", fill=(255, 220, 120)); d.text((170 + (2 * k + 1) * S + 10, 4), lab + ": darunter", fill=(120, 255, 160))
    W.save(PREVIEW)
    print("Vorschau:", PREVIEW)


if __name__ == "__main__":
    main()
