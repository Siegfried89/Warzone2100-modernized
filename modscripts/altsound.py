"""MF- und Mayday-Sounds als ZUSAETZLICHE Schussgeraeusche (Wunsch 16.11. Punkt 9): die originalen WZ-Sounds bleiben,
dazu kommen Alternativen, aus denen die Engine bei jedem Schuss zufaellig waehlt (Feld "weaponWavAlt", Komma-Liste,
gelesen in stats.cpp, gespielt in projectile.cpp).
  - WZ-Waffen, denen mayday.py ein Mayday-MG gegeben hat: weaponWav wieder = WZ-Original, Mayday als Alternative
  - WZ-Maschinengewehre / Flak  -> 2 MF-MG-Sounds als Alternative
  - WZ-Kanonen                  -> 2 MF-Kanonen-Sounds
  - WZ-Raketen / Lenkraketen    -> 2 MF-Raketen-Sounds
  Reine MF-Waffen (ohne WZ-Vorbild) behalten ihren MF-Sound.
altsound.py OUT   (NACH mayday.py/hall.py/mfsound.py)"""
import sys, os, json, zlib

OUT = sys.argv[1]
sp = os.path.join(OUT, "stats", "weapons.json")
S = json.load(open(sp, encoding="utf-8"))
WZ = {}
for f in ("/tmp/claude-0/cmp/mp/stats/weapons.json", "/tmp/claude-0/cmp/base/stats/weapons.json"):
    for k, v in json.load(open(f, encoding="utf-8")).items():
        WZ.setdefault(k, v)

# (16.11. 20:08) MF-Alternativen jetzt aus den MF-Daten (mfsound.py -> audio/mf/mf_alt.json): je WZ-Waffenart die passenden
# MF-Schussklaenge (MG -> MF-Gatling/Leuchtspur, Kanone -> MF-Panzerkanone, Raketen -> MF-Raketen, Haubitze/Moerser -> MF-Haubitze,
# Laser -> MF-Laser, EMP -> MF-EMP, Bomben -> MF-Bomber/Teppichbombe, Gauss -> MF-Power-Gun)
ALT = json.load(open(os.path.join(OUT, "audio", "mf", "mf_alt.json"), encoding="utf-8"))
n = 0
for k, v in S.items():
    if k not in WZ:
        continue
    orig = WZ[k].get("weaponWav")
    cur = v.get("weaponWav", "")
    alts = []
    if orig and cur != orig and (cur.startswith("mayday") or cur.startswith("mfs")):
        alts.append(cur)
        v["weaponWav"] = orig
    for snd in ALT.get(v.get("weaponSubClass"), []):
        if snd not in alts:
            alts.append(snd)
    if alts:
        v["weaponWavAlt"] = ",".join(alts)
        n += 1
json.dump(S, open(sp, "w", encoding="utf-8"), indent="\t", sort_keys=True)
print("Alternative Schussgeraeusche:", n, "WZ-Waffen;", {g: len(p) for g, p in ALT.items()})
