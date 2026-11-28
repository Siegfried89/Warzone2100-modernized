"""scunits_prep.py SRC [CODE ...] - (Wunsch 27.11. 19:27 "saemtliche 3d Einheiten, Modelle von SupCom in den SupCom-Ordner in der Hull Forge
bringen ... Alle Texturen nicht vergessen"): wandelt die vom Spieler entpackten Supreme-Commander-Einheiten (supcom/units/<CODE>/) EINMAL um -
das Ergebnis liegt nur lokal in w/supcom_local/scunits/ (SupCom-Inhalte bleiben lokal, nie ins Repository); scunits.py kopiert es bei jedem
Paketbau ins Paket.
 - Modell: <CODE>_LOD0.scm (SCM v5) -> PIE 4 mit Eckpunkt-Normalen; SupCom +z vorn -> WZ -z vorn (180 Grad um die Hochachse), Unterkante 0.
 - Groesse: Modell x UniformScale (Blaupause) = SupCom-Spieleinheiten, x F (WZ-Einheiten je Spieleinheit) - so stehen alle Einheiten
   im selben Verhaeltnis wie in SupCom (Striker ~ WZ-Mittelpanzer, Fatboy/Monkeylord/Galactic Colossus riesig).
 - Texturen (Groesse nach Laenge: klein 256, mittel 512, gross 1024; Neben-Karten halb so gross):
     Albedo (DDS)            -> sc_<code>.png
     SpecTeam Alpha          -> sc_<code>_tcmask.png   (Teamfarbe wie in SupCom)
     SpecTeam Gruen          -> sc_<code>_sm.png       (Glanz)
     NormalsTS (DXT5nm: X im Alpha, Y im Gruen; DirectX "gruen unten") -> sc_<code>_nm.png (OpenGL "gruen oben" wie WZ)
 - catalog.json: Name, Beschreibung, Fraktion, Art (Land/Luft/See), Stufe, Lebenspunkte, Laenge."""
import sys, os, re, glob, json, struct
import numpy as np
from PIL import Image

SRC = sys.argv[1]
ONLY = {c.upper() for c in sys.argv[2:]}
BP = "/home/claude/w/supcom_local/units"
OUT = "/home/claude/w/supcom_local/scunits"
F = 56.0          # WZ-Einheiten je SupCom-Spieleinheit
os.makedirs(os.path.join(OUT, "pies"), exist_ok=True)
os.makedirs(os.path.join(OUT, "tex"), exist_ok=True)
CAT = os.path.join(OUT, "catalog.json")
cat = json.load(open(CAT)) if os.path.exists(CAT) else {}


def scm(f):
    d = open(f, "rb").read()
    assert d[:4] == b"MODL", f
    ver, bo, bc, vo, evo, vc, io, ic, info, infoc, tb = struct.unpack("<11I", d[4:48])
    V = np.frombuffer(d[vo:vo + vc * 68], dtype=np.dtype([("p", "<f4", 3), ("t", "<f4", 3), ("n", "<f4", 3), ("b", "<f4", 3),
                                                         ("uv0", "<f4", 2), ("uv1", "<f4", 2), ("bi", "u1", 4)]))
    I = np.frombuffer(d[io:io + ic * 2], "<u2").reshape(-1, 3)
    return V, I


def strip_low(P, I):
    """(27.11.) SupCom-Gebaeude im Wasser (UEF-Werften) haben tief unter dem Modell eine Grundplatte (Unterwasser-Fundament):
    liegen unter einer grossen leeren Hoehen-Luecke (>= 20 % der Hoehe, bis zu 3 Durchgaenge) hoechstens 3 % der Eckpunkte, fallen die Dreiecke darunter weg."""
    y = P[:, 1]
    lo, hi = float(y.min()), float(y.max())
    if hi - lo <= 1e-6:
        return P, I, 0
    nb = 20
    h, e = np.histogram(y, bins=nb, range=(lo, hi))
    cut = None
    k = 0
    while k < nb:
        if h[k] == 0:
            j = k
            while j < nb and h[j] == 0:
                j += 1
            if j - k >= nb * 0.2 and h[:k].sum() <= 0.03 * len(y) and j < nb:
                cut = e[j]
            k = j
        else:
            k += 1
    if cut is None:
        return P, I, 0
    keep = (P[I][:, :, 1] >= cut - 1e-6).all(1)
    I2 = I[keep]
    used = np.unique(I2)
    remap = -np.ones(len(P), dtype=np.int64); remap[used] = np.arange(len(used))
    return used, remap[I2], int((~keep).sum())


def find(d, suffix):
    for f in os.listdir(d):
        if f.lower().endswith(suffix.lower()):
            return os.path.join(d, f)
    return None


def bpinfo(code):
    f = glob.glob(os.path.join(BP, code, "*_unit.bp")) + glob.glob(os.path.join(BP, code.lower(), "*_unit.bp"))
    if not f:   # (27.11.) Gebaeude: Blaupause liegt noch im entpackten Ordner - nach supcom_local/units sichern
        g = glob.glob(os.path.join(SRC, code, "*_unit.bp")) + glob.glob(os.path.join(SRC, code.lower(), "*_unit.bp"))
        if g:
            os.makedirs(os.path.join(BP, code), exist_ok=True)
            dst = os.path.join(BP, code, os.path.basename(g[0]))
            open(dst, "wb").write(open(g[0], "rb").read())
            f = [dst]
    if not f:
        for d in os.listdir(BP):
            if d.upper() == code:
                f = glob.glob(os.path.join(BP, d, "*_unit.bp"))
    if not f:
        return {}
    t = open(f[0], encoding="latin-1").read()
    def g(p):
        m = re.search(p, t); return m.group(1) if m else ""
    return {"name": g(r"UnitName\s*=\s*'(?:<LOC [^>]*>)?([^']*)'"), "desc": g(r"\n    Description\s*=\s*'(?:<LOC [^>]*>)?([^']*)'"),
            "scale": float(g(r"UniformScale\s*=\s*([\d.]+)") or 0), "hp": float(g(r"MaxHealth\s*=\s*([\d.]+)") or 0),
            "tech": g(r"TechLevel\s*=\s*'RULEUTL_(\w+)'"), "motion": g(r"MotionType\s*=\s*'RULEUMT_(\w+)'")}


def resized(img, n):
    return img if img.size == (n, n) else img.resize((n, n), Image.LANCZOS)


# (27.11.) ohne Blaupause: Massstab von Hand (URB0401 = ortsfeste Scathis wie URL0401)
SCALE_FIX = {"URB0401": 0.1, "URB3302": 0.125, "URB4301": 0.2}
FACTION = {"E": "UEF", "A": "Aeon", "R": "Cybran", "X": "Campaign"}
KIND = {"L": "Land", "A": "Air", "S": "Naval", "B": "Building", "C": "Civilian"}   # (27.11. 20:38) Gebaeude und zivile Bauten
TECH = {"Basic": "T1", "Advanced": "T2", "Secret": "T3", "Experimental": ""}

dirs = sorted(d for d in os.listdir(SRC) if os.path.isdir(os.path.join(SRC, d)))
done = 0
for d in dirs:
    code = d.upper()
    if ONLY and code not in ONLY:
        continue
    p = os.path.join(SRC, d)
    fm, fa = find(p, "_LOD0.scm"), find(p, "_Albedo.dds")
    if fm is None or fa is None:
        continue
    fs, fn = find(p, "_SpecTeam.dds"), find(p, "_NormalsTS.dds")
    info = bpinfo(code)
    V, I = scm(fm)
    I = I.astype(np.int64)
    for _ in range(3):
        used, I2, dropped = strip_low(V["p"].astype(np.float64), I)
        if not dropped:
            break
        V, I = V[used], I2
        print("   %s: Unterwasser-Grundplatte entfernt (%d Dreiecke)" % (code, dropped))
    P = V["p"].astype(np.float64).copy()
    N = V["n"].astype(np.float64).copy()
    P[:, 0] *= -1; P[:, 2] *= -1; N[:, 0] *= -1; N[:, 2] *= -1
    scale = info.get("scale") or SCALE_FIX.get(code) or 0.3
    if not info.get("scale") and code not in SCALE_FIX and code[2:3] in ("B", "C"):
        # (27.11.) Kampagnen-Gebaeude ohne Blaupause (UXB...): kleine Geschuetztuerme liegen schon in Spieleinheiten vor
        rawL = float(max(np.ptp(V["p"][:, 0]), np.ptp(V["p"][:, 2])))
        scale = 0.6 if rawL < 10 else 0.1   # ohne Blaupause (Kampagnen-Einheiten UX*, UES0403): etwa so gross wie die Gegenstuecke mit Blaupause
    P *= scale * F
    P[:, 1] -= P[:, 1].min()
    P[:, 0] -= (P[:, 0].max() + P[:, 0].min()) / 2   # Mitte des Grundrisses in den Ursprung
    P[:, 2] -= (P[:, 2].max() + P[:, 2].min()) / 2
    N /= np.maximum(np.linalg.norm(N, axis=1, keepdims=True), 1e-6)
    ext = P.max(0) - P.min(0)
    L = float(max(ext[0], ext[2]))
    big = 1024 if L >= 250 else (512 if L >= 80 else 256)
    lo = c = code.lower()
    # Texturen
    alb = Image.open(fa).convert("RGB")
    n0 = min(big, max(alb.size))
    resized(alb, n0).save(os.path.join(OUT, "tex", "sc_%s.png" % lo), optimize=True)
    n1 = max(128, n0 // 2)
    maps = []
    if fs:
        st = np.asarray(Image.open(fs).convert("RGBA")).astype(np.float32)
        tc = np.clip(st[..., 3] * 1.6, 0, 255).astype(np.uint8)
        if tc.max() > 20:
            resized(Image.fromarray(tc, "L"), n1).save(os.path.join(OUT, "tex", "sc_%s_tcmask.png" % lo), optimize=True)
            maps.append("TCMASK 0 sc_%s_tcmask.png" % lo)
        sm = np.clip(np.maximum(st[..., 1], st[..., 0] * 0.6) * 1.15, 0, 255).astype(np.uint8)
        smi = resized(Image.fromarray(sm, "L"), n1)
    if fn:
        nt = np.asarray(Image.open(fn).convert("RGBA")).astype(np.float32) / 255.0
        if nt[..., 0].std() > 0.02 and abs(nt[..., 0].mean() - nt[..., 1].mean()) < 0.02 and nt[..., 3].std() > 0.02:
            nx, ny = nt[..., 3] * 2 - 1, nt[..., 1] * 2 - 1          # DXT5nm
        else:
            nx, ny = nt[..., 0] * 2 - 1, nt[..., 1] * 2 - 1
        ny = -ny                                                    # DirectX -> OpenGL
        nz = np.sqrt(np.clip(1 - nx * nx - ny * ny, 0, 1))
        nrm = np.stack([nx, ny, nz], -1) * 0.5 + 0.5
        resized(Image.fromarray((nrm * 255).astype(np.uint8), "RGB"), n1).save(os.path.join(OUT, "tex", "sc_%s_nm.png" % lo), optimize=True)
        maps.append("NORMALMAP 0 sc_%s_nm.png" % lo)
    if fs:
        smi.save(os.path.join(OUT, "tex", "sc_%s_sm.png" % lo), optimize=True)
        maps.append("SPECULARMAP 0 sc_%s_sm.png" % lo)
    # Modell
    uv = V["uv0"]
    top = float(P[:, 1].max())
    out = ["PIE 4", "TYPE %s" % ("10200" if any(m.startswith("TCMASK") for m in maps) else "200"), "TEXTURE 0 sc_%s.png 0 0" % lo] + maps   # (28.11.) ohne Maske keine Teamfarben-Kennung + ["LEVELS 1", "LEVEL 1", "POINTS %d" % len(P)]
    out += ["\t%.3f %.3f %.3f" % tuple(q) for q in P]
    out.append("NORMALS %d" % len(I))
    for a, b, cc in I:
        out.append("\t" + " ".join("%.4f %.4f %.4f" % tuple(N[k]) for k in (a, cc, b)))
    out.append("POLYGONS %d" % len(I))
    for a, b, cc in I:
        out.append("\t200 3 %d %d %d %.5f %.5f %.5f %.5f %.5f %.5f" % (a, cc, b, uv[a][0], uv[a][1], uv[cc][0], uv[cc][1], uv[b][0], uv[b][1]))
    out += ["CONNECTORS 1", "\t0 0 %d" % int(round(top))]
    open(os.path.join(OUT, "pies", "sc_%s.pie" % lo), "w", encoding="latin-1", newline="\n").write("\n".join(out) + "\n")
    fac = FACTION.get(code[1], "Campaign")
    kind = KIND.get(code[2], "Land")
    tech = TECH.get(info.get("tech", ""), "")
    name = info.get("name", "").replace("\\", "").strip()
    desc = info.get("desc", "").strip()
    if not name:
        name = ("%s %s %s" % (fac, desc, tech)).strip() if desc else "%s %s" % (fac, code)
    cat[code] = {"name": name, "desc": desc, "faction": fac, "kind": kind, "tech": info.get("tech", ""), "hp": info.get("hp", 0),
                 "len": round(L, 1), "height": round(float(ext[1]), 1), "width": round(float(ext[0]), 1), "tris": int(len(I)),
                 "motion": info.get("motion", ""), "tex": n0}
    done += 1
    print("%-8s %-28s %-8s %-6s L=%6.1f B=%6.1f H=%6.1f tex=%d tris=%d" % (code, name[:28], fac, kind, L, ext[0], ext[1], n0, len(I)))
json.dump(cat, open(CAT, "w"), indent=1, sort_keys=True)
print("SupCom-Einheiten umgewandelt: %d (Katalog %d)" % (done, len(cat)))
