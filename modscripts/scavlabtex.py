"""scavlabtex.py OUT - (Wunsch 29.11. 00:25 "die textur von scav forschungsinstitut ist extrem dunkel. VIEL heller machen")
Die Scav-Forschungseinrichtung (scavlab.pie -> sc_scavlab_*.pie, A0ResearchFacility/A0ResearchModule1) benutzt als einziges Modell die
Seite page-400-barbarians-arizona. Zwei Gruende fuer das dunkle Aussehen:
  1. die Seite selbst ist dunkler als die Scav-Seite page-7 (Ziegel, Fenster, Schatten fast schwarz);
  2. die Modelle haben eine Glanzkarte (_sm) -> die Engine beleuchtet sie gerichtet (Schattenseite) statt klassisch hell.
Hier: Seite aus der Vorlage (extra/texpages) kraeftig aufhellen (Gamma 0.68, x1.10, Rot/Gruen leicht waermer) -> out/texpages;
glint.py nimmt page-400 jetzt mit in die Scav-Liste (Glanzkarte "_glint" = klassisch hell + nur Sonnenreflexe).
Liest immer die Vorlage, also beliebig oft ausfuehrbar.  VOR glint.py und ktx2pack.py."""
import sys, os
import numpy as np
from PIL import Image

OUT = sys.argv[1]
HERE = os.path.dirname(os.path.abspath(__file__))
PG = "page-400-barbarians-arizona"
src = os.path.join(HERE, "extra", "texpages", PG + ".png")
a = np.asarray(Image.open(src).convert("RGB")).astype(np.float32) / 255.0
b = np.clip((a ** 0.68) * 1.10 * np.array([1.03, 1.0, 0.96], np.float32), 0, 1)
Image.fromarray((b * 255 + 0.5).astype(np.uint8)).save(os.path.join(OUT, "texpages", PG + ".png"))
for f in (PG + ".ktx2",):
    p = os.path.join(OUT, "texpages", f)
    if os.path.exists(p): os.remove(p)          # alte KTX2 weg, ktx2pack.py wandelt die neue PNG um
print("Scav-Forschung heller: %s Mittel %s -> %s" % (PG, (a * 255).reshape(-1, 3).mean(0).round().astype(int).tolist(),
                                                     (b * 255).reshape(-1, 3).mean(0).round().astype(int).tolist()))
