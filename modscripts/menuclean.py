"""menuclean.py OUT - Wunsch 16.11. 22:50: "Die meisten nicht-Combot-Gebaeude ausser den wichtigen (Schacht usw., Solarpaneele,
Combot-Gebaeude) rausnehmen, um das Menue aufzuraeumen."
Aus dem Baumenue (Forschungs-Ergebnisse) verschwinden:
  - MF-Deko-Gebaeude ohne Funktion (KI-Anlage, Hangar, Gefaengnis, Archaeologie, Basen, Relais, Forschung/Fahrzeugfabrik als Deko,
    "MF Bau ..."), die MF-Doppel von Cryo-Farm/Energiebank/Solar/Materiewandler (die funktionierenden A0-Gebaeude bleiben),
  - je MF-Waffenstellung nur noch eine Ausfuehrung statt drei (Konzern-Varianten), ebenso Aussenposten und bewegliche Mauer,
  - doppelte Varianten: altes Reparaturgeruest, offene Munitionskiste, zwei weitere Depot-Formen, zwei weitere Scav-Aussenposten-Farben,
    drei weitere Containerfarben.
Die Gebaeude-Daten bleiben (Karten/Skripte koennen sie weiter setzen).   menuclean.py OUT"""
import sys, os, json, re
OUT = sys.argv[1]
ST = os.path.join(OUT, "stats")
S = json.load(open(os.path.join(ST, "structure.json"), encoding="utf-8"))
R = json.load(open(os.path.join(ST, "research.json"), encoding="utf-8"))

KEEP_ONE = ("Anti-Air Turret", "EMP Turret", "Imaging Salvo Turret", "Laser Turret", "Neutron Bomb Turret", "Orbital Bomb Turret",
            "Phase Charge Turret", "Point Defense", "Rail Gun", "Tectonic Torpedo Turret", "Wall Turret", "Mobile Wall", "Outpost")
remove = set()
kept = {}
for sid in sorted(S, key=lambda k: (k[:5], int(re.sub(r"\D", "", k[5:]) or 0)) if k.startswith("MFS_") else (k, 0)):
    if not sid.startswith("MFS_"):
        continue
    base = S[sid].get("name", "").rsplit(" ", 1)[0]
    if base in KEEP_ONE and base not in kept:
        kept[base] = sid
        continue
    remove.add(sid)
# (Wunsch 18.11. 12:56 "Diese MF-Gebaeude?? sind immer noch da") - alle MF-Bauwerke (MFS_*) raus aus dem Baumenue
# (Kryo-Farm, Solar, Energiebank haben eigene Kennungen und bleiben). MF_STRUCT_BACK = True stellt die Auswahl je Art wieder her.
MF_STRUCT_BACK = False
if not MF_STRUCT_BACK:
    remove |= {sid for sid in S if sid.startswith("MFS_")}
    kept = {}
remove |= {"A0BaBaGantryOld", "A0BaBaAmmoBoxOpen", "A0BaBaOutpostB", "A0BaBaOutpostG", "A0BaBaAmmoDepotHex", "A0BaBaAmmoDepotPit",
           "A0BaBaContainerG", "A0BaBaContainerR", "A0BaBaContainerY"}
n = 0
for r in R.values():
    rs = r.get("resultStructures")
    if rs:
        new = [x for x in rs if x not in remove]
        n += len(rs) - len(new)
        r["resultStructures"] = new
json.dump(R, open(os.path.join(ST, "research.json"), "w", encoding="utf-8"), indent="\t", sort_keys=True)
# auch direkte Freischaltungen in Skripten entfernen
m = 0
for root, _, files in os.walk(os.path.join(OUT, "script")):
    for fn in files:
        if not fn.endswith(".js"):
            continue
        p = os.path.join(root, fn); t = open(p, encoding="utf-8").read()
        t2 = re.sub(r'^.*enableStructure\("(%s)".*\n?' % "|".join(re.escape(x) for x in sorted(remove)), "", t, flags=re.M)
        if t2 != t:
            m += t.count("enableStructure") - t2.count("enableStructure"); open(p, "w", encoding="utf-8").write(t2)
print("Baumenue aufgeraeumt: %d Eintraege raus (%d aus Forschung, %d aus Skripten); MF behalten: %s" % (len(remove), n, m, ", ".join("%s=%s" % kv for kv in sorted(kept.items()))))
