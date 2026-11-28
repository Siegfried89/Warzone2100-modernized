"""argrafik.py -> baut mods/grafik/ARGrafik.wz aus der Art-Revolution-Mod (ARmod 4.0.1, CC-BY-SA 3.0 / GPL2+).

(Wunsch 18.11. 01:58/02:07) AR-Grafik per Knopf (Hauptmenue) bzw. Einfg-Taste (im Spiel) umschaltbar. Das Paket wird von der Engine am
Einhaengepunkt graphics_overrides/curr eingehaengt und ersetzt dort nur die ANZEIGE-Modelle (Spielwerte bleiben die des Mods).

- Modelle: nur solche, deren Mod-Fassung ein unveraendertes oder nur skaliertes Original ist (Faktor 0.5 bzw. 1.0) - die AR-Fassung
  wird mit demselben Faktor skaliert; vom Mod umgestaltete Modelle (Scav-Umbauten, andere Textur) bleiben unangetastet.
- Texturen: alle umbenannt (page-N -> page-(N+2000), andere Namen -> page-26xx-<name>), damit keine Original-Seite verdeckt wird.
- Teamfarben: hat das Original eine Teamfarben-Maske, die AR-Fassung aber nicht (einige Ruempfe), wird aus den grauen Rumpfplatten der
  AR-Textur eine Maske erzeugt - sonst saehen alle Spieler gleich aus.
Aufruf: python3 -I argrafik.py AR_SRC OUT_U ZIEL.wz"""
import io, os, re, sys, zipfile
import numpy as np
from PIL import Image, ImageFilter

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), ".."))
from wz_scale import scale_pie   # noqa: E402

SRC, OUT_U, DST = sys.argv[1], sys.argv[2], sys.argv[3]
ORIG = ["/home/claude/w/base", "/home/claude/w/mp", "/tmp/claude-0/cmp/base", "/tmp/claude-0/cmp/mp"]
ORIG_TEX = ["/tmp/claude-0/cmp/base/texpages", "/tmp/claude-0/cmp/mp/texpages"]
MODEL_DIRS = ("components", "structs", "features", "effects")


def ci(dirp, name):
    if not os.path.isdir(dirp):
        return None
    for f in os.listdir(dirp):
        if f.lower() == name.lower():
            return os.path.join(dirp, f)
    return None


def read(p):
    return open(p, encoding="latin-1", newline="").read()


def info(text):
    s = text.replace("\r", "")
    pts = []
    for m in re.finditer(r"POINTS (\d+)\s*\n", s):
        for line in s[m.end():].split("\n")[:int(m.group(1))]:
            a = line.split()
            try:
                pts.append(tuple(float(x) for x in a[:3]))
            except ValueError:
                pass
    t = re.search(r"^TYPE\s+([0-9A-Fa-f]+)", s, re.M)
    tex = re.search(r"^TEXTURE\s+\d+\s+(\S+)", s, re.M)
    return pts, (int(t.group(1), 16) if t else 0), (tex.group(1) if tex else None)


def ext(pts):
    return [max(p[i] for p in pts) - min(p[i] for p in pts) for i in range(3)] if pts else None


# ---------------------------------------------------------------- Modelle auswaehlen
chosen = []   # (rel, factor, orig_has_tc)
skipped = []
for root, _, files in os.walk(SRC):
    for f in files:
        if not f.lower().endswith(".pie"):
            continue
        rel = os.path.relpath(os.path.join(root, f), SRC).replace("\\", "/")
        if rel.split("/")[0] not in MODEL_DIRS:
            continue
        d = os.path.dirname(rel)
        ours = ci(os.path.join(OUT_U, d), f)
        orig = None
        for o in ORIG:
            orig = ci(os.path.join(o, d), f)
            if orig:
                break
        if orig is None:
            skipped.append((rel, "kein Original")); continue
        _, otype, otex = info(read(orig))
        if ours is None:
            chosen.append((rel, 1.0, bool(otype & 0x10000))); continue
        po, _, tex_o = info(read(ours))
        pg, _, _ = info(read(orig))
        if tex_o != otex:
            skipped.append((rel, "vom Mod umgestaltet")); continue
        eo, eg = ext(po), ext(pg)
        fac = [eo[i] / eg[i] for i in range(3) if eg[i] > 1.0]
        if fac and all(0.47 <= x <= 0.53 for x in fac):
            chosen.append((rel, 0.5, bool(otype & 0x10000)))
        elif fac and all(0.97 <= x <= 1.03 for x in fac):
            chosen.append((rel, 1.0, bool(otype & 0x10000)))
        else:
            skipped.append((rel, "uneinheitlich skaliert %s" % [round(x, 2) for x in fac]))

# ---------------------------------------------------------------- Texturen umbenennen
texsrc = os.path.join(SRC, "texpages")
tex_lower = {f.lower(): f for f in os.listdir(texsrc) if os.path.isfile(os.path.join(texsrc, f))}
rename = {}
next_free = [2600]


def new_name(name):
    key = name.lower()
    if key in rename:
        return rename[key]
    m = re.match(r"page-(\d+)(.*)$", name, re.I)
    if m:
        nn = "page-%d%s" % (int(m.group(1)) + 2000, m.group(2))
    else:
        nn = "page-%d-%s" % (next_free[0], name)
        next_free[0] += 1
    rename[key] = nn
    return nn


def page_of(name):
    m = re.match(r"page-(\d+)", name, re.I)
    return int(m.group(1)) if m else None


files_out = {}   # Pfad im Paket -> Bytes
gen_masks = []


def add_tex(src_name, dst_name):
    p = os.path.join(texsrc, tex_lower.get(src_name.lower(), src_name))
    if os.path.exists(p):
        files_out["texpages/" + dst_name] = open(p, "rb").read()
        return True
    return False


def make_tcmask(tex_file):
    """Teamfarben-Maske aus den grauen, hellen Rumpfplatten (wenig Saettigung, mittlere bis hohe Helligkeit; Rost/Schwarz bleiben frei)."""
    im = Image.open(os.path.join(texsrc, tex_lower[tex_file.lower()])).convert("RGBA")
    a = np.asarray(im).astype(np.float32) / 255.0
    rgb, alpha = a[..., :3], a[..., 3]
    mx, mn = rgb.max(-1), rgb.min(-1)
    sat = (mx - mn) / np.maximum(mx, 1e-3)
    lum = rgb @ np.array([0.299, 0.587, 0.114], np.float32)
    m = np.clip((0.22 - sat) / 0.12, 0, 1) * np.clip((lum - 0.32) / 0.18, 0, 1) * alpha
    mask = Image.fromarray((m * 255).astype(np.uint8), "L").filter(ImageFilter.GaussianBlur(0.8))
    buf = io.BytesIO()
    mask.save(buf, "PNG")
    return buf.getvalue()


n_pies = 0
for rel, fac, orig_tc in chosen:
    text = read(os.path.join(SRC, rel))
    _, ptype, tex = info(text)
    # Texturverweise umschreiben
    def sub(mo):
        global_name = mo.group(2)
        nn = new_name(global_name)
        add_tex(global_name, nn)
        return mo.group(1) + nn
    text = re.sub(r"^((?:TEXTURE|NORMALMAP|SPECULARMAP|TCMASK)\s+\d+\s+)(\S+)", sub, text, flags=re.M)
    newtex = rename.get(tex.lower()) if tex else None
    if newtex:
        pg_old, pg_new = page_of(tex), page_of(newtex)
        # Ruempfe brauchen Teamfarbe (sonst saehen alle Spieler gleich aus) - ausser Scav-Fahrzeuge (ex*)
        is_body = rel.startswith("components/bodies/") and not os.path.basename(rel).lower().startswith(("ex", "fire", "run", "sc"))
        want_tc = bool(ptype & 0x10000) or orig_tc or is_body
        if want_tc:
            mask_dst = "texpages/page-%d_tcmask.png" % pg_new
            if mask_dst not in files_out:
                ok = pg_old is not None and add_tex("page-%d_tcmask.png" % pg_old, "page-%d_tcmask.png" % pg_new)
                if not ok and tex.lower() in tex_lower:
                    files_out[mask_dst] = make_tcmask(tex)
                    gen_masks.append(rel)
            if not (ptype & 0x10000):
                text = re.sub(r"^(TYPE\s+)([0-9A-Fa-f]+)", lambda mo: mo.group(1) + format(int(mo.group(2), 16) | 0x10000, "x"), text, count=1, flags=re.M)
    if fac != 1.0:
        text = scale_pie(text, fac)
    files_out[rel] = text.encode("latin-1")
    n_pies += 1

os.makedirs(os.path.dirname(os.path.abspath(DST)), exist_ok=True)
with zipfile.ZipFile(DST, "w", zipfile.ZIP_DEFLATED) as z:
    z.writestr("license.txt", "ARmod (Art Revolution) - cc-by-sa-3.0 or, at your discretion, any later version; alternatively GPL v2 or later.\n"
               "Fuer Warzone modernized angepasst: Modelle auf die Mod-Groessen skaliert, Texturen umbenannt, fehlende Teamfarben-Masken ergaenzt.\n")
    for k in sorted(files_out):
        z.writestr(k, files_out[k], compress_type=zipfile.ZIP_STORED if k.endswith(".png") else zipfile.ZIP_DEFLATED)
print("AR-Paket: %d Modelle, %d Texturen, %d Masken erzeugt (%s) -> %s (%.1f MB)" % (
    n_pies, sum(1 for k in files_out if k.startswith("texpages/")), len(gen_masks), ", ".join(os.path.basename(g) for g in gen_masks),
    DST, os.path.getsize(DST) / 1e6))
for r, why in skipped:
    print("  ausgelassen:", r, "-", why)
