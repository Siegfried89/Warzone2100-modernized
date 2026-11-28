"""glint.py OUT - (Wunsch 26.11.) "Alle Scavenger-Texturen ueberpruefen, ob sie jemals dunkler gemacht wurden. Sie sind jetzt alle MEGA dunkel,
dull und ohne Spiegelungen ... Ausserdem spiegeln und reflektieren das graue Wellblechdach vom Scav-Bunker und die Solarpaneele nicht mehr.
Das war SO schoen. Bring das zurueck und restore die Texturen! In einer weit frueheren Version hat alles schoen gestrahlt."
Befund: die Scav-Texturseiten (page-7-barbarians-*) sind unveraendert die Originale. Dunkel wurden die Modelle, weil glanzbau.py (20.11.)
ihnen Glanz-/Normalenkarten gab: Modelle MIT Glanzkarte beleuchtet die Engine gerichtet (Schattenseite, kein doppeltes Umgebungslicht),
ohne Glanzkarte klassisch hell. Dazu war die Glanzkarte der Scav-Seite auf dem Wellblech (unruhiges Streifenmuster) schwach (max. 0,62 -
unter der Spiegelschwelle 0,75), also keine Sonnenreflexe mehr.
Jetzt: Glanzkarten "<seite>_glint.png" - die Engine (seit 26.11.: Dateiname mit "_glint" = Modus 2) beleuchtet solche Modelle wieder
klassisch hell und setzt NUR die Sonnenreflexe aus der Karte darauf:
  - alle Modelle mit einer Scav-Seite (page-7-barbarians-arizona/-urban/-kevlar/-brick): Wellblech, Bleche, Stahl (unbunt, mittel bis
    hell) spiegeln (0,92), der Rest glaenzt nicht;
  - Solarpaneele (page-447-solar): die bisherige kraeftige Solar-Glanzkarte, nur im neuen Modus (hell + Funkeln der Zellen).
NACH glanzbau.py/factorycenter.py, VOR pieorder.py und ktx2pack.py (wandelt die neuen Karten mit um)."""
import sys, os, glob, subprocess, tempfile, shutil
import numpy as np
from PIL import Image, ImageFilter

OUT = sys.argv[1]
TP = os.path.join(OUT, "texpages")
HERE = os.path.dirname(os.path.abspath(__file__))
VANTP = [os.path.join(HERE, "base", "texpages"), "/tmp/claude-0/cmp/base/texpages", "/tmp/claude-0/cmp/mp/texpages", os.path.join(HERE, "extra", "texpages")]
SCAV = ("page-7-barbarians-arizona", "page-7-barbarians-urban", "page-7-barbarians-kevlar", "page-7-barbarians-arizona-brick",
        "page-400-barbarians-arizona")   # (29.11.) Scav-Forschungseinrichtung (scavlab) - war gerichtet beleuchtet und dadurch sehr dunkel
SOLAR = "page-447-solar"
BASISU = "/tmp/claude-0/dl_basis/bu/bin/basisu"


def find_color(page):
    for d in [TP] + VANTP:
        for ext in (".png",):
            p = os.path.join(d, page + ext)
            if os.path.exists(p):
                return p
    return None


def metal_glint(src):
    im = Image.open(src).convert("RGB")
    w, h = im.size
    im = im.resize((max(64, w // 2), max(64, h // 2)), Image.LANCZOS)
    a = np.asarray(im).astype(np.float32) / 255.0
    mx, mn = a.max(2), a.min(2)
    sat = (mx - mn) / np.maximum(mx, 1e-4)
    lum = a @ np.array([0.299, 0.587, 0.114], np.float32)
    # unbuntes Metall (Wellblech, Bleche, Stahl): geringe Saettigung, mittel bis hell
    m = np.clip((0.16 - sat) / 0.08, 0, 1) * np.clip((lum - 0.30) / 0.12, 0, 1) * np.clip((0.97 - lum) / 0.07, 0, 1)
    g = (m * 0.92 * 255).astype(np.uint8)
    out = Image.fromarray(g, "L").filter(ImageFilter.GaussianBlur(0.6))
    return out


def solar_glint():
    p = os.path.join(TP, SOLAR + "_sm.png")
    if os.path.exists(p):
        return Image.open(p).convert("L")
    k = os.path.join(TP, SOLAR + "_sm.ktx2")
    if os.path.exists(k) and os.path.exists(BASISU):
        tmp = tempfile.mkdtemp()
        shutil.copy(k, os.path.join(tmp, "s.ktx2"))
        subprocess.run([BASISU, "-unpack", "s.ktx2", "-no_ktx", "-format_only", "0"], cwd=tmp, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
        cand = sorted(glob.glob(os.path.join(tmp, "s_unpacked_rgb_*_level_0_*.png")))
        if cand:
            img = Image.open(cand[0]).convert("L")
            shutil.rmtree(tmp, ignore_errors=True)
            return img
        shutil.rmtree(tmp, ignore_errors=True)
    return None


made = {}
for pg in SCAV:
    src = find_color(pg)
    if src is None:
        continue
    metal_glint(src).save(os.path.join(TP, pg + "_glint.png"))
    made[pg] = pg + "_glint.png"
sg = solar_glint()
if sg is not None:
    sg.save(os.path.join(TP, SOLAR + "_glint.png"))
    made[SOLAR] = SOLAR + "_glint.png"

n = 0
for d in ("structs", "features", "components"):
    for f in glob.glob(os.path.join(OUT, d, "**", "*.pie"), recursive=True):
        txt = open(f, encoding="latin-1").read()
        head, sep, rest = txt.partition("LEVELS")
        lines = head.split("\n")
        tex = None
        for l in lines:
            q = l.split()
            if len(q) >= 3 and q[0] == "TEXTURE":
                tex = os.path.splitext(q[2])[0]
        if tex not in made:
            continue
        has_spec = any(l.split()[:1] == ["SPECULARMAP"] for l in lines)
        if not has_spec and tex != SOLAR:
            continue   # Modelle ohne Glanzkarte waren schon klassisch hell
        new = [l for l in lines if l.split()[:1] != ["SPECULARMAP"]]
        # vor LEVELS einfuegen (nach TEXTURE/NORMALMAP)
        k = max(i for i, l in enumerate(new) if l.split()[:1] in (["TEXTURE"], ["NORMALMAP"], ["TCMASK"]))
        new.insert(k + 1, "SPECULARMAP 0 %s" % made[tex])
        open(f, "w", encoding="latin-1", newline="").write("\n".join(new) + sep + rest)
        n += 1
print("Glanz nur fuer Reflexe: %d Karten (%s), %d Modelle klassisch hell mit Sonnenreflexen" % (len(made), ", ".join(sorted(made)), n))
