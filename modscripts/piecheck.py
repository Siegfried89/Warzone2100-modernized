"""piecheck.py DIR...: prueft in allen PIE-Dateien, ob die Anzahlen (POINTS/NORMALS/POLYGONS/CONNECTORS) zu den Zeilen passen
und alle Polygon-Indizes gueltig sind. Ausgabe nur bei Fehlern; Rueckgabe != 0 bei Fehlern."""
import sys, os, glob
DIRS = ("POINTS", "NORMALS", "POLYGONS", "CONNECTORS", "LEVEL", "LEVELS", "ANIMOBJECT", "TYPE", "TEXTURE", "PIE", "EVENT",
        "NORMALMAP", "SPECULARMAP", "TCMASK", "INTERPOLATE", "SHADOWPOINTS", "SHADOWPOLYGONS")
bad = 0
for d in sys.argv[1:]:
    for f in glob.glob(os.path.join(d, "**", "*.pie"), recursive=True):
        t = open(f, encoding="latin-1").read().replace("\r", "").split("\n")
        i = 0; npts = 0; err = None
        while i < len(t) and not err:
            w = t[i].split()
            if w and w[0] in ("POINTS", "NORMALS", "POLYGONS", "CONNECTORS"):
                n = int(w[1]); j = i + 1; cnt = 0
                while j < len(t) and t[j].strip() and t[j].split()[0] not in DIRS:
                    if w[0] == "POLYGONS":
                        v = t[j].split()
                        try:
                            nv = int(v[1]); idx = [int(x) for x in v[2:2 + nv]]
                            # (19.11. 21:02) das Programm zerlegt Vielecke (3..32 Ecken) jetzt selbst in Dreiecke (ab Commit 190f118)
                            if nv < 3 or nv > 32: err = "Polygon mit %d Ecken - erlaubt sind 3 bis 32 (Zeile %d)" % (nv, j + 1)
                            elif len(v) < 2 + nv + 2 * nv: err = "zu wenige Texturkoordinaten (Zeile %d)" % (j + 1)
                            elif any(k < 0 or k >= npts for k in idx): err = "Index ausserhalb (Zeile %d)" % (j + 1)
                        except Exception:
                            err = "Polygonzeile kaputt (Zeile %d)" % (j + 1)
                    cnt += 1; j += 1
                if cnt != n: err = "%s: Kopf %d, Zeilen %d (Zeile %d)" % (w[0], n, cnt, i + 1)
                if w[0] == "POINTS": npts = n
                i = j; continue
            i += 1
        if err:
            bad += 1; print("FEHLER", f, err)
print("PIE-Pruefung: %d fehlerhafte Dateien" % bad)
sys.exit(1 if bad else 0)
