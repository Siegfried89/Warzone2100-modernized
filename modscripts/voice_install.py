"""voice_install.py OUT -> kopiert voice/out/audio/battle/*.ogg nach OUT/audio/battle, traegt sie in audio.json (Gruppe BattleVoice)
und in wrf/audio.wrf ein. Abgespielt von der Engine (modvoice.cpp). Die Dateien sind Kunststimmen (Flite-Sprachsynthese mit Funk-/Schreieffekten,
erzeugt von voice/gen_voice.py); echte Aufnahmen mit denselben Dateinamen koennen sie ersetzen."""
import sys, os, json, shutil
OUT = sys.argv[1]
SRC = "/home/claude/w/voice/out/audio/battle"
d = os.path.join(OUT, "audio", "battle")
shutil.rmtree(d, ignore_errors=True); os.makedirs(d, exist_ok=True)
files = sorted(f for f in os.listdir(SRC) if f.endswith(".ogg"))
for f in files: shutil.copy2(os.path.join(SRC, f), os.path.join(d, f))
# (17.11.) dramatische Rufe zusaetzlich (voice/gen_drama.py, Engine moddrama.cpp): Gefecht beginnt / laeuft, nah und fern
SRC2 = "/home/claude/w/voice/out_drama/audio/battle"
drama = sorted(f for f in os.listdir(SRC2) if f.endswith(".ogg")) if os.path.isdir(SRC2) else []
for f in drama: shutil.copy2(os.path.join(SRC2, f), os.path.join(d, f))
ap = os.path.join(OUT, "audio", "audio.json"); A = json.load(open(ap, encoding="utf-8"))
A["BattleVoice"] = {"_name": "Battle voices", "data": [
    {"fileName": f, "loop": False, "range": 1700, "volume": 75} for f in files]}
A["BattleDrama"] = {"_name": "Dramatic battle cries", "data": [
    {"fileName": f, "loop": False, "range": 4000, "volume": 80 if f.endswith("_n.ogg") else 100} for f in drama]}
json.dump(A, open(ap, "w"), indent=1)
wp = os.path.join(OUT, "wrf", "audio.wrf"); w = open(wp, "rb").read().decode("latin-1")
if "audio/battle" not in w:
    marker = 'directory\t"audio"\r\nfile\t\tAUDIOCFG\t"audio.json"'
    assert w.count(marker) == 1, "AUDIOCFG-Block nicht gefunden"
    block = 'directory\t"audio/battle"\r\n' + "".join('file\t\tWAV\t"%s"\r\n' % f for f in files + drama)
    open(wp, "wb").write(w.replace(marker, block + marker).encode("latin-1"))
print("Schlachtrufe eingetragen:", len(files), "+ dramatische Rufe:", len(drama))
