"""pieorder.py OUT - (20.11.) Sicherheitsdurchgang am Ende: in PIE 2/3 muss NORMALMAP VOR SPECULARMAP stehen, sonst bricht das Laden des
Modells ab ("Expecting 'LEVELS' directive"). Bringt den Kopf jeder PIE-Datei in die Reihenfolge TEXTURE/TCMASK, NORMALMAP, SPECULARMAP
(die neue Engine verzeiht beides, die installierte aeltere nicht). Meldet ausserdem fehlende Karten-Dateien.   pieorder.py OUT"""
import sys, os, glob, re
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import glanzlib as G

OUT = sys.argv[1]
fixed = 0
missing = set()
for f in glob.glob(os.path.join(OUT, "**", "*.pie"), recursive=True) + glob.glob(os.path.join(OUT, "**", "*.PIE"), recursive=True):
    if G.link_maps(f, {}):
        fixed += 1
    head = open(f, encoding="latin-1").read(4000).split("LEVELS")[0]
    for m in re.findall(r"^(?:NORMALMAP|SPECULARMAP)\s+\d+\s+(\S+)", head, re.M):
        if not os.path.exists(os.path.join(OUT, "texpages", m)) and not os.path.exists(os.path.join("/tmp/claude-0/cmp/base/texpages", m)):
            missing.add(m)
print("PIE-Kopf-Reihenfolge: %d Dateien korrigiert; fehlende Karten: %d %s" % (fixed, len(missing), sorted(missing)[:8]))
