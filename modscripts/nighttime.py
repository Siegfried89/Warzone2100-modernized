"""nighttime.py OUT - Wunsch 17.11. 20:21 "den Nighttime-Mod auch reinnehmen, falls nicht schon drin".
Quelle: "wz2100 nighttime 3.2.3" (ModDB, WZ2100ModsFan; Himmel von Berg; Musik von Pouso-G, Tonal Discrepancy, HairyLee),
Kopie in w/nighttime_src. Der Mod dunkelt alle Texturen um 60 ab und setzt immer den Sternenhimmel. Hier stattdessen:
 - texpages/page-305-sky-night.png (Sternenhimmel von Berg) - die Engine (modweather, Einstellung "Tageszeit": Tag/Nacht/zufaellig)
   legt ihn auf und dunkelt das LICHT ab (wirkt so auch auf alle Mod-Modelle und -Texturen, ohne sie zu ersetzen).
 - Die Musik kommt als eigenes Musik-Paket (nighttime_music.py -> mods/music/nighttime_music.wz, Album "Nighttime").
Laeuft irgendwo nach weather.py.   nighttime.py OUT"""
import sys, os, shutil
OUT = sys.argv[1]
SRC = "/home/claude/w/nighttime_src"
shutil.copyfile(os.path.join(SRC, "page-305-sky-night.png"), os.path.join(OUT, "texpages", "page-305-sky-night.png"))
print("Nighttime: Sternenhimmel page-305-sky-night.png (Engine-Einstellung Tageszeit)")
