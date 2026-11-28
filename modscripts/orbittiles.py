"""orbittiles.py OUT - Grundstock der Zusatzkacheln (texpages/modisland*). Ersetzt seit 17.11. islandtiles.py.
Wunsch 17.11.: "Mache alles alte Unnoetige da raus, was du fuer das neue System nicht mehr brauchst."
Frueher: ueber 1100 aus MF-Karten ausgeschnittene Inselkacheln, eine gekachelte Planetenboden-Textur (256) und ein Gesteins-Bild (257)
fuer den nachgebauten Shader-Fels. Heute sind die Inseln die echten MF-Asteroiden-Modelle (mfasteroid.py) und der Planetenboden ist die
echte Oberflaechenkarte (Engine: lightmap.rgb im Orbit). Uebrig bleibt:
  - Kachel 256 = Orbit-Leere (Kennung fuer Engine und Shader, das Bild selbst wird nicht gezeichnet) - kleines neutrales Bild,
  - Kachel 257 = frei (Platzhalter, damit die Nummern ab 258 gleich bleiben).
mfasteroid.py haengt danach die Asteroiden-Plattform (258) an, concretetiles.py die Betonkacheln.
Die Ordner werden geleert, damit keine alten Kacheln mehr im Mod landen (spart ~1100 Texturebenen Grafikspeicher und Ladezeit).
orbittiles.py OUT"""
import sys, os, shutil
from PIL import Image

OUT = sys.argv[1]
TP = os.path.join(OUT, "texpages")
for sz in (128, 64):
    d = os.path.join(TP, "modisland-%d" % sz)
    shutil.rmtree(d, ignore_errors=True)
    os.makedirs(d)
    img = Image.new("RGB", (sz, sz), (40, 44, 52))
    for n in (256, 257):
        img.save(os.path.join(d, "tile-%d.png" % n), optimize=True)
open(os.path.join(TP, "modisland.txt"), "w", newline="\n").write("2\n1a1e28\n1a1e28\n")
print("Zusatzkacheln: Grundstock 256 (Orbit-Leere) + 257 (frei); alte MF-Inselkacheln entfernt")
