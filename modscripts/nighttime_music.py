"""nighttime_music.py ZIELDATEI.wz - Musik aus "wz2100 nighttime 3.2.3" als WZ-Musik-Paket (mods/music): Album "Nighttime"
(Musik von Pouso-G, Tonal Discrepancy, HairyLee; laut README des Mods) fuer Kampagne, Gefecht und Mehrspieler."""
import sys, os, json, zipfile, io
from PIL import Image, ImageDraw
import numpy as np
SRC = "/home/claude/w/nighttime_src"
OUT = sys.argv[1]
TR = [("track1.ogg", "Nighttime I"), ("track2.ogg", "Nighttime II"), ("track3.ogg", "Nighttime III"), ("menu.ogg", "Nighttime (Menu Theme)")]
album = {"title": "Nighttime", "author": "Pouso-G, Tonal Discrepancy, HairyLee", "date": "2017",
         "description": "Music from the 'wz2100 nighttime 3.2.3' mod (WZ2100ModsFan). Artists: Pouso-G (1 track), Tonal Discrepancy (2 tracks), HairyLee (1 track).",
         "album_cover_filename": "cover.png",
         "tracks": [{"filename": f, "title": t, "author": "Pouso-G / Tonal Discrepancy / HairyLee", "base_volume": 100, "bpm": 100,
                     "default_music_modes": ["campaign", "challenge", "skirmish", "multiplayer"]} for f, t in TR]}
# Cover: Sternenhimmel mit Mond
sky = Image.open(os.path.join(SRC, "page-305-sky-night.png")).convert("RGB").resize((256, 256))
a = np.array(sky).astype(float)
yy, xx = np.mgrid[0:256, 0:256]
a += (np.clip(1 - yy / 256.0, 0, 1) * 40)[..., None] * np.array([0.3, 0.4, 1.0])
d = np.hypot(xx - 180, yy - 70); a[d < 26] = [210, 225, 235]; a += (np.exp(-d / 30.0) * 60)[..., None] * np.array([0.6, 0.7, 1.0])
im = Image.fromarray(np.clip(a, 0, 255).astype(np.uint8)); dr = ImageDraw.Draw(im)
dr.text((20, 214), "NIGHTTIME", fill=(220, 230, 255))
buf = io.BytesIO(); im.save(buf, "PNG")
with zipfile.ZipFile(OUT, "w", zipfile.ZIP_STORED) as z:
    base = "music/albums/nighttime/"
    z.writestr(base + "album.json", json.dumps(album, indent=2))
    z.writestr(base + "cover.png", buf.getvalue())
    for f, _ in TR:
        z.write(os.path.join(SRC, f), base + f)
print("Musik-Paket:", OUT, os.path.getsize(OUT) // 1024, "KB")
