"""ktx2pack.py OUT - (Wunsch 22.11. 18:36 "Tu alles um Ladezeiten, Ressourcen ... so effizient wie moeglich zu machen"; 20:29 Erlaubnis fuer
basis_universal): Modell-Texturseiten des Mods als KTX2 (UASTC, mit fertigen Mipmaps) statt PNG. Die Engine sucht zu "x.png" auch "x.ktx2"
(gfx_api imageLoadFilenameFromInputFilename) und laedt KTX2 ohne PNG-Entpacken und ohne Mipmap-Rechnen, in der Grafikkarte als BC7
(4x weniger Speicher als RGBA). Einstellungen wie Warzone selbst (cmake/WZBasisEncode.cmake), nur UASTC-Stufe 1 statt 2 (8x schneller
beim Umwandeln, kaum Unterschied):
  - Farbseiten (TEXTURE): -mipmap
  - Normalenkarten (NORMALMAP): -mipmap -normal_map -mip_filter mitchell
  - Glanzkarten (SPECULARMAP): -mipmap -linear -mip_linear -swizzle rrra -no_alpha -mip_filter mitchell
  - Teamfarben-Masken (page-NNN_tcmask): -mipmap -linear -mip_linear -swizzle rrrr -no_alpha (unsere Masken sind einkanalig)
Nur Seiten, die es im Grundspiel NICHT gibt (gleichnamige Grundspiel-PNGs haetten Vorrang vor unserem KTX2) und auf die nur Modelle verweisen
(nichts aus Bildlisten/Skripten). Zwischenablage cache_ktx2/ (nach Inhalt): umgewandelt wird nur, was sich geaendert hat.
GANZ AM ENDE von bu2.sh (nach validate/piecheck).   ktx2pack.py OUT"""
import sys, os, re, glob, hashlib, shutil, subprocess

OUT = sys.argv[1]
BASISU = "/tmp/claude-0/dl_basis/bu/bin/basisu"
CACHE = "/home/claude/w/cache_ktx2"
TP = os.path.join(OUT, "texpages")
VANILLA = set()
for d in ("/tmp/claude-0/cmp/base/texpages", "/tmp/claude-0/cmp/mp/texpages"):
    if os.path.isdir(d):
        VANILLA |= {f.lower() for f in os.listdir(d)}
if not os.path.exists(BASISU):
    print("KTX2: basisu fehlt - Seiten bleiben PNG"); sys.exit(0)
os.makedirs(CACHE, exist_ok=True)

ARGS = {"tex": ["-mipmap"],
        "nm": ["-mipmap", "-normal_map", "-mip_filter", "mitchell"],
        "sm": ["-mipmap", "-linear", "-mip_linear", "-swizzle", "rrra", "-no_alpha", "-mip_filter", "mitchell"],
        "tc": ["-mipmap", "-linear", "-mip_linear", "-swizzle", "rrrr", "-no_alpha"]}

kind = {}
TC = re.compile(r"^(page-\d+)")
for d in ("components", "structs", "features", "effects", "misc"):
    for f in glob.glob(os.path.join(OUT, d, "**", "*.pie"), recursive=True):
        head = open(f, encoding="latin-1").read(4000).split("LEVELS")[0]
        for l in head.split("\n"):
            p = l.split()
            if len(p) < 3 or p[0] not in ("TEXTURE", "NORMALMAP", "SPECULARMAP", "TCMASK"):
                continue
            k = {"TEXTURE": "tex", "NORMALMAP": "nm", "SPECULARMAP": "sm", "TCMASK": "tc"}[p[0]]
            kind.setdefault(p[2], k)
            if p[0] == "TEXTURE":
                m = TC.match(p[2])
                if m: kind.setdefault(m.group(1) + "_tcmask.png", "tc")
# Seiten, auf die etwas anderes als Modelle verweist (Bildlisten, Skripte, Werte): nicht anfassen
other = set()
names = {n.lower() for n in kind}
for f in glob.glob(os.path.join(OUT, "**", "*"), recursive=True):
    if os.path.isdir(f) or f.endswith((".pie", ".png", ".ogg", ".ktx2", ".wz", ".jpg", ".webm")):
        continue
    try:
        t = open(f, encoding="latin-1").read().lower()
    except Exception:
        continue
    for n in re.findall(r"page-[0-9a-z_\-]+\.png", t):
        if n in names: other.add(n)
done, cached, skipped, saved = 0, 0, 0, 0
for name, k in sorted(kind.items()):
    src = os.path.join(TP, name)
    if not os.path.exists(src) or name.lower() in VANILLA or name.lower() in other:
        skipped += os.path.exists(src)
        continue
    data = open(src, "rb").read()
    key = hashlib.sha1(data + " ".join(ARGS[k]).encode() + b"uastc1").hexdigest()
    cf = os.path.join(CACHE, key + ".ktx2")
    if not os.path.exists(cf):
        tmp = cf + ".tmp.ktx2"
        r = subprocess.run([BASISU, "-ktx2", "-uastc", "-uastc_level", "1"] + ARGS[k] + ["-output_file", tmp, "-file", src],
                           capture_output=True, text=True)
        if r.returncode != 0 or not os.path.exists(tmp):
            print("   KTX2-Fehler %s: %s" % (name, (r.stdout + r.stderr).strip().split("\n")[-1][:160])); continue
        os.replace(tmp, cf); done += 1
    else:
        cached += 1
    shutil.copyfile(cf, os.path.join(TP, name[:-4] + ".ktx2"))
    saved += len(data) - os.path.getsize(cf)
    os.remove(src)
print("KTX2: %d neu umgewandelt, %d aus der Zwischenablage, %d Grundspiel-/Fremd-Seiten bleiben PNG; %.1f MB kleiner" % (done, cached, skipped, saved / 1e6))
