"""mfstructsnd.py OUT - Wunsch 16.11. 20:08: MF-Klaenge an den richtigen Stellen (Gebaeude). Aus objinfo.tbd (Feld +0x90 Auswahl,
+0xa4 Zerstoerung): Fahrzeugfabrik 72, Montagehalle 59, Teile-Fabrik 63, Kryo-Farm 13, Verteidigungs-Relais 17, Energiebank 24,
Matter Converter 45, Aussenposten 53, Punktverteidigung 55, Hangar 1, Forschung/AIL 0, Plattform/Solar/Aufzug/Turm 11, Mauer 73;
Einsturz aller Gebaeude 68. Gilt fuer alle Bauwerke mit MF-Modell. Schreibt audio/mf/mf_struct.txt (Engine modsound)."""
import sys, os, json, re
OUT = sys.argv[1]
S = json.load(open(os.path.join(OUT, "stats", "structure.json"), encoding="utf-8"))
RULES = [(r"cryo", 13), (r"assembly|gantry", 59), (r"part factory|parts factory", 63), (r"vehicle factory", 72), (r"defen[cs]e relay|relay", 17),
         (r"energy bank", 24), (r"matter conver", 45), (r"outpost", 53), (r"point defen", 55), (r"hang[ae]r", 1), (r"research|ail|ai facility", 0),
         (r"mobile wall|wall turret", 73), (r"solar|rail ?gun|turret|shaft|elevator|platform|pole|prison|archeolog|data relay", 11)]
lines = []
for k, v in sorted(S.items()):
    models = " ".join(v.get("structureModel", []) if isinstance(v.get("structureModel"), list) else [str(v.get("structureModel", ""))]).lower()
    mf = k.startswith("MFS_") or "mfs_" in models or "mfshaft" in models or "mfcryo" in models or k in ("A0CryoFarm", "A0EnergyBank", "A0BaBaGantry", "A0LayerShaft")
    if not mf:
        continue
    name = str(v.get("name", "")).lower()
    sel = next((n for pat, n in RULES if re.search(pat, name)), 11)
    lines.append("%s mfs%03d.ogg mfs068.ogg" % (k, sel))
os.makedirs(os.path.join(OUT, "audio", "mf"), exist_ok=True)
open(os.path.join(OUT, "audio", "mf", "mf_struct.txt"), "w").write("\n".join(lines) + "\n")
print("MF-Gebaeudeklaenge:", len(lines))
