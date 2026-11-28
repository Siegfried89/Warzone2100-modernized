"""pie4fix.py OUT - (23.11. 03:40, Fehler im Spiel) Modelle mit eigenen Einstellungen je Ebene (TYPE/TEXTURE/... direkt nach "LEVEL n",
z. B. die Leucht-Ebenen aus glowlevels.py) muessen "PIE 4" sein - die Engine liest Ebenen-Einstellungen nur ab PIE 4. Mit "PIE 2/3"
brach das Laden ab ("Unsuccessful loading level 13/14" bei den Kollektiv-Kriegern, "Structure A0LabIndirect has no valid
structureModel") und damit jede Kampagne/Partie ("Failed to load level data or map").
Wandelt solche Dateien in PIE 4 um; PIE-2-Dateien bekommen dabei 0..1-Texturkoordinaten (Pixel / Seitengroesse der jeweiligen Ebene).
NACH glowlevels.py (und allem, was Ebenen anhaengt), VOR ktx2pack.py.   pie4fix.py OUT"""
import sys, os

OUT = sys.argv[1]
LEVEL_KEYS = ("TYPE", "INTERPOLATE", "TEXTURE", "NORMALMAP", "SPECULARMAP", "TCMASK")
fixed, conv2 = [], []


def tex_size(line):
    t = line.split()
    if len(t) >= 5:
        try:
            w, h = float(t[3]), float(t[4])
            if w > 0 and h > 0: return w, h
        except ValueError:
            pass
    return None


for sub in ("components", "structs", "features", "effects"):
    root = os.path.join(OUT, sub)
    for dp, dn, fn in os.walk(root):
        for f in fn:
            if not f.lower().endswith(".pie"): continue
            path = os.path.join(dp, f)
            text = open(path, encoding="latin-1").read()
            L = text.replace("\r", "").split("\n")
            if not L or not L[0].startswith("PIE "): continue
            ver = int(L[0].split()[1])
            if ver >= 4: continue
            need = False
            for i, l in enumerate(L):
                if l.startswith("LEVEL "):
                    j = i + 1
                    while j < len(L) and not L[j].strip(): j += 1
                    if j < len(L) and L[j].split() and L[j].split()[0] in LEVEL_KEYS: need = True; break
            if not need: continue
            if ver == 2:
                gsize = None
                for l in L:
                    if l.startswith("LEVEL "): break
                    if l.startswith("TEXTURE"): gsize = tex_size(l)
                out, cur, in_pol, left = [], gsize, False, 0
                for l in L:
                    t = l.split()
                    if l.startswith("LEVEL "): cur = gsize; in_pol = False
                    elif t and t[0] == "TEXTURE":
                        s = tex_size(l)
                        if s: cur = s
                        l = " ".join(t[:3] + ["0", "0"])
                    elif t and t[0] == "POLYGONS":
                        in_pol, left = True, int(t[1]); out.append(l); continue
                    elif in_pol and left > 0 and t:
                        left -= 1
                        fl = int(t[0], 16); nv = int(t[1])
                        if fl & 0x4000: raise SystemExit("pie4fix: Texturanimation in PIE 2 nicht umgesetzt: " + path)
                        if cur is None: raise SystemExit("pie4fix: keine Seitengroesse in " + path)
                        uv = [float(x) for x in t[2 + nv:2 + nv + 2 * nv]]
                        uv = [v / (cur[0] if k % 2 == 0 else cur[1]) for k, v in enumerate(uv)]
                        l = "\t" + " ".join(t[:2 + nv] + ["%.6f" % v for v in uv])
                        if left == 0: in_pol = False
                    out.append(l)
                L = out
                conv2.append(f)
            L[0] = "PIE 4"
            open(path, "w", encoding="latin-1", newline="").write("\n".join(L))
            fixed.append(f)
print("PIE 4 (Ebenen-Einstellungen): %d Modelle umgestellt%s" % (len(fixed), (", davon aus PIE 2: " + ", ".join(conv2)) if conv2 else ""))
