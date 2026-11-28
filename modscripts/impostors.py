"""impostors.py OUT - Wunsch 17.11. 18:02: "saemtliche Einheiten erscheinen als Sprites bei hoher Zoomstufe. Nicht nur die Infanterie."
(Vorbild Rome Total War: weit draussen werden die 3D-Modelle durch vorgerenderte Bilder aus mehreren Blickrichtungen ersetzt.)

 - Fuer jede Einheiten-Zusammenstellung aus den Vorlagen (Rumpf bzw. jedes abwechselnde Rumpfmodell + Antrieb + Waffe/Turm) wird
   das zusammengesetzte Modell so gerendert, wie die Engine es zeichnet (component.cpp: Antrieb links/rechts, Rumpf mit allen Ebenen
   im ersten Animationsbild, Halterung am Rumpf-Anschlusspunkt, Waffe am Anschluss der Halterung, VTOL-Waffen unten und gedreht).
 - 8 Blickrichtungen (alle 45 Grad) aus 40 Grad Hoehe (Startneigung der Kamera), orthografisch, mit eingebackenem weichen Licht;
   Teamfarben-Maske wird mitgerendert (die Engine faerbt das Sprite dann wie das Modell in der Spielerfarbe).
 - Bilder 40x40 (doppelt gross gerendert und verkleinert = glatte Kanten) auf Atlas-Seiten page-1300.. (2048x2048) mit _tcmask.
 - Je Zusammenstellung eine Sprite-PIE (components/bodies/imp_<nr>.pie): ein Viereck mit 8 Texturbildern (Bildnummer = Blickrichtung).
 - stats/impostors.json: "rumpf|antrieb|turm" (Modell-Dateinamen, klein) -> {pie, c (Mittelpunkt im Modellraum)}; Rueckfall-Eintraege
   "rumpf|antrieb|" und "rumpf||" fuer selbst entworfene Einheiten.
 - Zwischenspeicher w/impcache: unveraenderte Zusammenstellungen werden nicht neu gerendert.
Laeuft als (fast) letzter Schritt, nach allen Modell- und Vorlagen-Aenderungen.   impostors.py OUT"""
import sys, os, json, math, re, hashlib
import numpy as np
from PIL import Image

OUT = sys.argv[1]
ST = os.path.join(OUT, "stats"); TP = os.path.join(OUT, "texpages")
CACHE = os.path.join(os.path.dirname(os.path.abspath(__file__)), "impcache"); os.makedirs(CACHE, exist_ok=True)
CELL = 40; SS = 2; R = CELL * SS; DIRS = 8; ELEV = 40.0
ATLAS = 2048; PAGE0 = 1300
J = lambda n: json.load(open(os.path.join(ST, n + ".json"), encoding="utf-8"))
B, P, W, T = J("body"), J("propulsion"), J("weapons"), J("templates")
COMP = {}
for n, key in (("sensor", "sensor"), ("construction", "construct"), ("repair", "repair"), ("ecm", "ecm")):
    try: COMP[key] = J(n)
    except Exception: COMP[key] = {}

DIRS_M = [os.path.join(OUT, d) for d in ("components/bodies", "components/prop", "components/weapons", "structs", "effects", "misc", "features")]
_files = {}
for d in DIRS_M:
    if os.path.isdir(d):
        for f in os.listdir(d): _files.setdefault(f.lower(), os.path.join(d, f))


# ---------------------------------------------------------------- PIE lesen (alle Ebenen, erstes Animationsbild)
def _frame_matrix(fr):
    f, px, py, pz, rx, ry, rz = fr[:7]
    a, b, c = math.radians(-rx / 1000.0), math.radians(-rz / 1000.0), math.radians(-ry / 1000.0)
    ca, sa, cb, sb, cc, sc = math.cos(a), math.sin(a), math.cos(b), math.sin(b), math.cos(c), math.sin(c)
    Rx = np.array([[1, 0, 0], [0, ca, -sa], [0, sa, ca]]); Ry = np.array([[cb, 0, sb], [0, 1, 0], [-sb, 0, cb]])
    Rz = np.array([[cc, -sc, 0], [sc, cc, 0], [0, 0, 1]])
    return Rx @ Ry @ Rz, np.array([px / 1000.0, pz / 1000.0, py / 1000.0])


_pies = {}
def pie(name):
    """-> dict(tris=[(P3x3, UV3x2)], page, conn=[(x,y,z) Modellraum]) oder None"""
    if not name: return None
    k = name.lower()
    if k in _pies: return _pies[k]
    f = _files.get(k)
    if f is None: _pies[k] = None; return None
    L = open(f, encoding="latin-1").read().replace("\r", "").split("\n")
    ver = 3; page = None; tw = th = 256.0; lvls = []; cur = None; i = 0
    while i < len(L):
        t = L[i].split()
        if not t: i += 1; continue
        d = t[0]
        if d == "PIE": ver = int(t[1])
        elif d == "TEXTURE" and page is None:
            page = t[2]
            if len(t) >= 5 and float(t[3]) > 0: tw, th = float(t[3]), float(t[4])
        elif d == "LEVEL":
            cur = dict(pts=None, polys=[], frames=[], conn=[]); lvls.append(cur)
        elif d == "POINTS" and cur is not None:
            n = int(t[1]); cur["pts"] = np.array([[float(v) for v in L[i + 1 + q].split()[:3]] for q in range(n)]); i += n
        elif d == "POLYGONS" and cur is not None:
            n = int(t[1]); cur["polys"] = L[i + 1:i + 1 + n]; i += n
        elif d == "CONNECTORS" and cur is not None:
            n = int(t[1])
            for q in range(n):
                v = [float(x) for x in L[i + 1 + q].split()[:3]]
                cur["conn"].append((v[0], v[2], v[1]))        # Datei x y z -> Modell (x, z, y) wie connectors[i].xzy()
            i += n
        elif d == "ANIMOBJECT" and cur is not None:
            n = int(t[3])
            for q in range(n):
                v = L[i + 1 + q].split()
                cur["frames"].append(tuple([int(float(x)) for x in v[:7]] + [float(x) for x in v[7:10]]))
            i += n
        elif d in ("NORMALS", "SHADOWPOINTS", "SHADOWPOLYGONS") and len(t) > 1:
            i += int(t[1])
        i += 1
    tris = []
    for lv in lvls:
        Pp = lv["pts"]
        if Pp is None or not len(Pp): continue
        if lv["frames"]:
            fr = lv["frames"][0]
            if len(fr) >= 8 and fr[7] == -1.0: continue
            Rm, tv = _frame_matrix(fr); Pp = (Rm @ Pp.T).T + tv
        for pl in lv["polys"]:
            v = pl.split()
            if len(v) < 5: continue
            fl = int(v[0], 16); nv = int(v[1]); idx = [int(x) for x in v[2:2 + nv]]
            rest = v[2 + nv:]
            if fl & 0x4000: rest = rest[4:]
            uv = [float(x) for x in rest[:2 * nv]]
            if len(uv) < 2 * nv or max(idx) >= len(Pp): continue
            if ver < 3: uv = [uv[q] / (tw if q % 2 == 0 else th) for q in range(len(uv))]
            for a in range(1, nv - 1):
                ii = [0, a, a + 1]
                tris.append((Pp[[idx[j] for j in ii]], np.array([[uv[2 * idx_], uv[2 * idx_ + 1]] for idx_ in ii])))
    res = dict(tris=tris, page=page, conn=(lvls[0]["conn"] if lvls else []), lvl0=(lvls[0] if lvls else None))
    _pies[k] = res
    return res


_tex = {}
TEXDIRS = [TP, os.path.join(os.path.dirname(os.path.abspath(__file__)), "tex", "texpages")]   # Mod-Seiten, sonst WZ-Originalseiten
_tf = {}
def texfile(name):
    if name in _tf: return _tf[name]
    _tf[name] = _texfile(name); return _tf[name]

def _texfile(name):
    for d in TEXDIRS:
        f = os.path.join(d, name)
        if os.path.exists(f): return f
        if os.path.isdir(d):
            for g in os.listdir(d):
                if g.lower() == name.lower(): return os.path.join(d, g)
    return None

def texture(page):
    if page in _tex: return _tex[page]
    f = texfile(page) if page else None
    if not f: _tex[page] = (None, None); return _tex[page]
    im = np.array(Image.open(f).convert("RGBA"))
    mf = re.sub(r"^(page-\d+).*\.png$", r"\1_tcmask.png", page, flags=re.I); m = None
    mp = texfile(mf) if mf != page else None
    if mp:
        mm = Image.open(mp).convert("L")
        if mm.size != (im.shape[1], im.shape[0]): mm = mm.resize((im.shape[1], im.shape[0]), Image.NEAREST)
        m = np.array(mm)
    _tex[page] = (im, m)
    return _tex[page]


# ---------------------------------------------------------------- Zusammenstellung wie component.cpp
def T4(t=(0, 0, 0), R=None):
    M = np.eye(4)
    if R is not None: M[:3, :3] = R
    M[:3, 3] = t
    return M

RZ180 = np.diag([-1.0, -1.0, 1.0])


def compose(body, pl, pr, turrets, lift, cyborg):
    """turrets: [(mount, gun)] -> Liste (Weltdreiecke, uv, page)"""
    parts = []
    def add(name, M):
        p = pie(name)
        if p is None: return None
        for P3, uv in p["tris"]:
            parts.append(((M[:3, :3] @ P3.T).T + M[:3, 3], uv, p["page"]))
        return p
    I = np.eye(4)
    add(pl, I); add(pr, I)
    bp = add(body, I)
    conns = bp["conn"] if bp else []
    if not conns: return parts
    start = 5 if lift else 0
    for i, (mount, gun) in enumerate(turrets):
        if (gun or "").lower() == "modflail.pie" and parts:
            # (17.11. 20:06) Minenraeumer sitzt wie in der Engine (modflail.cpp) vor dem Bug, auf die Fahrzeugbreite skaliert
            allp = np.concatenate([q[0] for q in parts])
            front = float(allp[:, 2].min()); hw = float(np.abs(allp[:, 0]).max())
            sc = min(1.6, max(0.55, hw / 20.5))
            add(gun, T4((0.0, 0.0, front), np.eye(3) * sc))
            continue
        ci = start + i if lift else i
        M = I.copy()
        if ci < len(conns): M = M @ T4(conns[ci])
        if lift: M = M @ T4(R=RZ180)
        mp = add(mount, M) if mount else None
        if mp and mp["conn"]: M = M @ T4(mp["conn"][0])
        elif cyborg and mp is None: pass
        if gun: add(gun, M)
    return parts


# ---------------------------------------------------------------- Rendern
def render(parts):
    allp = np.concatenate([p[0] for p in parts]) if parts else np.zeros((1, 3))
    mn, mx = allp.min(0), allp.max(0); c = (mn + mx) / 2
    rad = max(float(np.linalg.norm(allp - c, axis=1).max()), 1.0) * 1.04
    texs = {}
    frames = []
    phi = math.radians(ELEV)
    for k in range(DIRS):
        th = math.radians(k * 360.0 / DIRS)
        v = np.array([math.sin(th) * math.cos(phi), math.sin(phi), math.cos(th) * math.cos(phi)])   # zur Kamera
        f = -v
        right = np.cross([0.0, 1.0, 0.0], f); right /= np.linalg.norm(right)
        up = np.cross(f, right)
        Ld = -0.35 * right + 0.75 * up + 0.55 * v; Ld /= np.linalg.norm(Ld)
        img = np.zeros((R, R, 3), np.float32); al = np.zeros((R, R), np.float32); tcm = np.zeros((R, R), np.float32)
        zb = np.full((R, R), 1e9, np.float32)
        sc = R / (2 * rad)
        for P3, uv, page in parts:
            Q = P3 - c
            X = Q @ right * sc + R / 2; Y = R / 2 - Q @ up * sc; Z = Q @ f
            n = np.cross(P3[1] - P3[0], P3[2] - P3[0]); nl = np.linalg.norm(n)
            if nl < 1e-9: continue
            n = n / nl
            if n @ v < 0: n = -n
            shade = 0.60 + 0.48 * max(0.0, float(n @ Ld))
            x0, x1 = int(max(0, math.floor(X.min()))), int(min(R - 1, math.ceil(X.max())))
            y0, y1 = int(max(0, math.floor(Y.min()))), int(min(R - 1, math.ceil(Y.max())))
            if x1 < x0 or y1 < y0: continue
            den = (Y[1] - Y[2]) * (X[0] - X[2]) + (X[2] - X[1]) * (Y[0] - Y[2])
            if abs(den) < 1e-9: continue
            gx, gy = np.meshgrid(np.arange(x0, x1 + 1) + 0.5, np.arange(y0, y1 + 1) + 0.5)
            w0 = ((Y[1] - Y[2]) * (gx - X[2]) + (X[2] - X[1]) * (gy - Y[2])) / den
            w1 = ((Y[2] - Y[0]) * (gx - X[2]) + (X[0] - X[2]) * (gy - Y[2])) / den
            w2 = 1 - w0 - w1
            m = (w0 >= -1e-4) & (w1 >= -1e-4) & (w2 >= -1e-4)
            if not m.any(): continue
            z = w0 * Z[0] + w1 * Z[1] + w2 * Z[2]
            if page not in texs: texs[page] = texture(page)
            tex, tm = texs[page]
            if tex is not None:
                h, w = tex.shape[:2]
                uu = w0 * uv[0, 0] + w1 * uv[1, 0] + w2 * uv[2, 0]; vv = w0 * uv[0, 1] + w1 * uv[1, 1] + w2 * uv[2, 1]
                tx = np.clip((uu * w).astype(int) % w, 0, w - 1); ty = np.clip((vv * h).astype(int) % h, 0, h - 1)
                col = tex[ty, tx].astype(np.float32); a = col[..., 3]
                mk = tm[ty, tx].astype(np.float32) / 255.0 if tm is not None else np.zeros(col.shape[:2], np.float32)
            else:
                col = np.full(gx.shape + (4,), 170.0, np.float32); a = col[..., 3] * 0 + 255; mk = np.zeros(gx.shape, np.float32)
            sub = zb[y0:y1 + 1, x0:x1 + 1]
            ok = m & (z < sub) & (a > 40)
            if not ok.any(): continue
            sub[ok] = z[ok]
            img[y0:y1 + 1, x0:x1 + 1][ok] = np.clip(col[..., :3][ok] * shade, 0, 255)
            al[y0:y1 + 1, x0:x1 + 1][ok] = 1.0
            tcm[y0:y1 + 1, x0:x1 + 1][ok] = mk[ok]
        # verkleinern (Mittelwert, Farbe nach Deckung gewichtet)
        a2 = al.reshape(CELL, SS, CELL, SS).mean((1, 3))
        rgb = (img * al[..., None]).reshape(CELL, SS, CELL, SS, 3).sum((1, 3)) / np.maximum(1e-6, al.reshape(CELL, SS, CELL, SS).sum((1, 3)))[..., None]
        t2 = (tcm * al).reshape(CELL, SS, CELL, SS).sum((1, 3)) / np.maximum(1e-6, al.reshape(CELL, SS, CELL, SS).sum((1, 3)))
        # Farbe in leere Nachbarpixel ausdehnen (keine dunklen Raender beim Filtern)
        filled = a2 > 0
        for _ in range(3):
            if filled.all(): break
            acc = np.zeros_like(rgb); cnt = np.zeros(a2.shape, np.float32)
            for dy, dx in ((0, 1), (0, -1), (1, 0), (-1, 0)):
                sh = np.roll(np.roll(filled, dy, 0), dx, 1); sr = np.roll(np.roll(rgb, dy, 0), dx, 1)
                acc += sr * sh[..., None]; cnt += sh
            new = (~filled) & (cnt > 0)
            rgb[new] = acc[new] / cnt[new][:, None]; filled = filled | new
        frames.append((np.clip(rgb, 0, 255).astype(np.uint8), np.clip(a2 * 255, 0, 255).astype(np.uint8), np.clip(t2 * 255, 0, 255).astype(np.uint8)))
    return frames, c, rad


# ---------------------------------------------------------------- Zusammenstellungen aus den Vorlagen
def mdl(st, key="model"):
    st = st or {}
    if key == "model": return st.get("model") or st.get("sensorModel") or ""   # Sensor/Bau/Reparatur/ECM: Modell unter "sensorModel"
    return st.get(key) or ""

combos = {}
for tid, t in sorted(T.items()):
    b = B.get(t.get("body")); p = P.get(t.get("propulsion"))
    if not b or not p: continue
    typ = t.get("type", "DROID")
    pe = (b.get("propulsionExtraModels") or {}).get(t.get("propulsion"), {})
    pl, pr = pe.get("left", ""), pe.get("right", "")
    lift = p.get("type") == "Lift" and typ == "DROID"
    cyb = typ.startswith("CYBORG")
    turrets = []
    if typ in ("DROID", "WEAPON", "CYBORG", "CYBORG_SUPER", "DROID_COMMAND", "TRANSPORTER", "SUPERTRANSPORTER"):
        for wid in t.get("weapons", []) or []:
            w = W.get(wid)
            if w: turrets.append((mdl(w, "mountModel"), mdl(w)))
    elif typ != "PERSON":
        key = {"CONSTRUCT": "construct", "CYBORG_CONSTRUCT": "construct", "REPAIR": "repair", "CYBORG_REPAIR": "repair", "SENSOR": "sensor", "ECM": "ecm"}.get(typ)
        if key:
            s = COMP[key].get(t.get(key))
            if s: turrets.append((mdl(s, "mountModel"), mdl(s)))
    if typ in ("DROID", "WEAPON") and not turrets:
        for key in ("sensor", "construct", "repair", "ecm"):
            s = COMP[key].get(t.get(key))
            if s and t.get(key) not in ("ZNULLSENSOR", "ZNULLCONSTRUCT", "ZNULLREPAIR", "ZNULLECM", "DefaultSensor1Mk1"):
                turrets.append((mdl(s, "mountModel"), mdl(s))); break
    bodies = [b.get("model")] + list(b.get("alternativeModels") or [])
    tk = turrets[0][1] if turrets else ""
    for bm in bodies:
        if not bm or pie(bm) is None: continue
        for key, tur in (("%s|%s|%s" % (bm, pl, tk), turrets), ("%s|%s|" % (bm, pl), []), ("%s||" % bm, [])):
            key = key.lower()
            if key not in combos:
                combos[key] = (bm, pl if "||" not in key else "", pr if "||" not in key else "", tur, lift and bool(tur), cyb)

# ---------------------------------------------------------------- rendern (mit Zwischenspeicher) und packen
def sig(c):
    h = hashlib.sha1(repr((c, CELL, SS, DIRS, ELEV, 4)).encode())
    names = [c[0], c[1], c[2]] + [x for tr in c[3] for x in tr]
    pages = set()
    for n in names:
        f = _files.get((n or "").lower())
        if f:
            h.update(open(f, "rb").read())
            p = pie(n)
            if p and p["page"]: pages.add(p["page"])
    for pg in sorted(pages):
        for f in (texfile(pg), texfile(re.sub(r"^(page-\d+).*\.png$", r"\1_tcmask.png", pg, flags=re.I))):
            if f: st = os.stat(f); h.update(("%s %d" % (os.path.basename(f), st.st_size)).encode()); h.update(open(f, "rb").read(65536))
    return h.hexdigest()

per_row = ATLAS // (CELL * DIRS); rows = ATLAS // CELL; per_page = per_row * rows
pages_rgb, pages_tc = [], []
index = {}; nnew = 0
items = sorted(combos.items())
for n, (key, c) in enumerate(items):
    s = sig(c); cf = os.path.join(CACHE, s + ".npz")
    if os.path.exists(cf):
        z = np.load(cf); fr = [(z["rgb"][q], z["a"][q], z["t"][q]) for q in range(DIRS)]; ctr = z["c"]; rad = float(z["r"])
    else:
        parts = compose(*c)
        if not parts: continue
        fr, ctr, rad = render(parts); nnew += 1
        np.savez_compressed(cf, rgb=np.stack([f[0] for f in fr]), a=np.stack([f[1] for f in fr]), t=np.stack([f[2] for f in fr]), c=ctr, r=rad)
    slot = len(index); pg, rem = divmod(slot, per_page); ry, rx = divmod(rem, per_row)
    while len(pages_rgb) <= pg:
        pages_rgb.append(np.zeros((ATLAS, ATLAS, 4), np.uint8)); pages_tc.append(np.zeros((ATLAS, ATLAS), np.uint8))
    x0, y0 = rx * CELL * DIRS, ry * CELL
    for q, (rgb, a, t) in enumerate(fr):
        pages_rgb[pg][y0:y0 + CELL, x0 + q * CELL:x0 + (q + 1) * CELL, :3] = rgb
        pages_rgb[pg][y0:y0 + CELL, x0 + q * CELL:x0 + (q + 1) * CELL, 3] = a
        pages_tc[pg][y0:y0 + CELL, x0 + q * CELL:x0 + (q + 1) * CELL] = t
    index[key] = dict(slot=slot, page=pg, x=x0, y=y0, c=[round(float(v), 2) for v in ctr], r=rad)

for pg in range(len(pages_rgb)):
    Image.fromarray(pages_rgb[pg], "RGBA").save(os.path.join(TP, "page-%d-impostors.png" % (PAGE0 + pg)), optimize=True)
    Image.fromarray(pages_tc[pg], "L").convert("RGB").save(os.path.join(TP, "page-%d_tcmask.png" % (PAGE0 + pg)), optimize=True)

BD = os.path.join(OUT, "components", "bodies")
for f in os.listdir(BD):
    if f.startswith("imp_") and f.endswith(".pie"): os.remove(os.path.join(BD, f))
out = {}
tw, th = CELL / ATLAS, CELL / ATLAS
for key, e in index.items():
    hw = e["r"]
    u0, v0 = e["x"] / ATLAS, e["y"] / ATLAS; u1, v1 = u0 + tw, v0 + th
    # Viereck in der Bildebene (x rechts, y oben, z = 0); beide Windungen (die Engine dreht es zur Kamera)
    pts = [(-hw, -hw, 0), (hw, -hw, 0), (hw, hw, 0), (-hw, hw, 0)]
    uvs = [(u0, v1), (u1, v1), (u1, v0), (u0, v0)]
    pol = []
    for tri in ((0, 1, 2), (0, 2, 3), (2, 1, 0), (3, 2, 0)):
        pol.append("\t4200 3 %d %d %d %d 1 %.6f %.6f %s" % (tri + (DIRS, tw, th, " ".join("%.6f %.6f" % uvs[q] for q in tri))))
    name = "imp_%04d.pie" % e["slot"]
    txt = ["PIE 3", "TYPE 10200", "TEXTURE 0 page-%d-impostors.png 0 0" % (PAGE0 + e["page"]), "LEVELS 1", "LEVEL 1", "POINTS 4"]
    txt += ["\t%.3f %.3f %.3f" % p for p in pts] + ["POLYGONS %d" % len(pol)] + pol
    open(os.path.join(BD, name), "w", encoding="latin-1", newline="\n").write("\n".join(txt) + "\n")
    out[key] = {"pie": name, "c": e["c"]}
json.dump({"dirs": DIRS, "elevation": ELEV, "units": out}, open(os.path.join(ST, "impostors.json"), "w", encoding="utf-8"), indent=0, sort_keys=True)
print("Sprites fuer weit herausgezoomte Einheiten: %d Zusammenstellungen (%d neu gerendert), %d Atlas-Seiten ab page-%d" % (len(out), nnew, len(pages_rgb), PAGE0))
