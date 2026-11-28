"""kanon.py OUT - (Wunsch 22.11. 17:46) "Kampagne soll im Mod Kanon sein und nicht in den Stats abweichen. Alle Multiplayer-Buffs/
-Debuffs sollen absolut weg. Der MP soll sich genauso spielen wie Singleplayer." + "Tuerme ... rueckgaengig machen, die sollen
Vanilla-Werte haben."

1. Mehrspieler-Erbe raus: Ein Wert, der im Paket GENAU dem Mehrspieler-Original entspricht, waehrend die Kampagne einen anderen Wert hat,
   stammt aus data/mp -> er wird auf den Kampagnenwert gesetzt (fehlt das Feld in der Kampagne, faellt es weg). Bewusste Mod-Aenderungen
   (Wert weder Kampagne noch Mehrspieler, z. B. halbe Reichweite) bleiben so unberuehrt. Gilt fuer alle Stat-Dateien der Kampagne,
   Forschung eingeschlossen (Ergebnisse, Kosten, Voraussetzungen).
2. Verteidigungsbauten (Typ DEFENSE) mit Vanilla-Vorbild bekommen dessen Lebenspunkte, Panzerung, Hitze-Panzerung, Kosten, Bauzeit und
   Haerte zurueck (Kampagne, sonst Mehrspieler). sc_post.py/scavify.py hatten sie auf 70 % Lebenspunkte und 50 % Kosten gesetzt.
Laeuft ganz am Ende (vor clean.py), damit kein spaeteres Skript die Werte wieder verschiebt."""
import sys, os, json

OUT = sys.argv[1]
VB = "/home/claude/warzone2100-modernized/data/base/stats"
VM = "/home/claude/warzone2100-modernized/data/mp/stats"
FILES = ("body", "propulsion", "weapons", "structure", "research", "sensor", "ecm", "repair", "construction", "brain",
         "propulsiontype", "structuremodifier", "weaponmodifier", "features")
# reine Darstellung/Bezeichnung - nie anfassen
SKIP = {"model", "structureModel", "baseModel", "weaponWav", "weaponWavAlt", "hitGfx", "missGfx", "waterGfx", "flightGfx", "muzzleGfx",
        "trailGfx", "headlight", "name", "msgName", "iconID", "mountModel", "sensorModel", "propulsionExtraModels", "alternativeModels",
        "imdName", "effectSize", "lightWorld", "facePlayer", "faceInFlight", "keyTopic", "statID", "z_comment", "structureGfx",
        "animation", "sound", "muzzle", "damageModel", "destroySound", "subgroupIconID", "techCode", "id", "type", "designable",
        "usageClass", "variantGroup", "variantRank", "variantRoll", "variantWeight", "collisionRadius"}
DEF_FIELDS = ("hitpoints", "armour", "thermal", "buildPower", "buildPoints", "strength", "resistance")
MISSING = object()


def load(p):
    return json.load(open(p, encoding="utf-8")) if os.path.exists(p) else None


changed = {}
for f in FILES:
    pp = os.path.join(OUT, "stats", f + ".json")
    P = load(pp); K = load(os.path.join(VB, f + ".json")); M = load(os.path.join(VM, f + ".json")) or {}
    if not isinstance(P, dict) or not isinstance(K, dict):
        continue
    n = 0
    for k, pe in P.items():
        ke = K.get(k); me = M.get(k)
        if not isinstance(pe, dict) or not isinstance(ke, dict) or not isinstance(me, dict):
            continue
        for field in sorted(set(pe) | set(ke) | set(me)):
            if field in SKIP or field not in me:
                continue
            pv = pe.get(field, MISSING); mv = me[field]; kv = ke.get(field, MISSING)
            if pv is MISSING or pv != mv or kv == mv:
                continue
            if kv is MISSING:
                del pe[field]
            else:
                pe[field] = kv
            n += 1
    if f == "structure":
        for k, pe in P.items():
            if not isinstance(pe, dict) or pe.get("type") != "DEFENSE":
                continue
            ref = K.get(k) if isinstance(K.get(k), dict) else (M.get(k) if isinstance(M.get(k), dict) else None)
            if ref is None:
                continue
            for field in DEF_FIELDS:
                if field in ref and pe.get(field) != ref[field]:
                    pe[field] = ref[field]; n += 1
    if f == "structure":
        # (Wunsch 22.11. 18:17 "Basisgebaeude: Lebenspunkte, Bauzeit, Kosten wiederherstellen"): alle Bauwerke mit Vanilla-Vorbild
        # (sc_post.py/scavify.py: Lebenspunkte x0,7, Kosten x0,5, Bauzeit x0,3); Grundflaeche bleibt
        for k, pe in P.items():
            ref = K.get(k) if isinstance(K.get(k), dict) else (M.get(k) if isinstance(M.get(k), dict) else None)
            if not isinstance(pe, dict) or ref is None:
                continue
            for field in ("hitpoints", "buildPoints", "buildPower"):
                if field in ref and pe.get(field) != ref[field]:
                    pe[field] = ref[field]; n += 1
    if f == "weapons":
        # (Wunsch 22.11. 18:17) Einzelwerte wie Vanilla; Reichweiten bleiben im halben Massstab, MG-Geschosse schnell wie alle MGs
        def back(k, fields):
            global_n = 0
            pe = P.get(k); ref = K.get(k) if isinstance(K.get(k), dict) else M.get(k)
            if not isinstance(pe, dict) or not isinstance(ref, dict):
                return 0
            for field in fields:
                if field in ref:
                    if pe.get(field) != ref[field]:
                        pe[field] = ref[field]; global_n += 1
                elif field in pe:
                    del pe[field]; global_n += 1
            return global_n
        hm = P.get("BabaHeavyMG"); kh = K.get("BabaHeavyMG")
        n += back("BabaHeavyMG", ("damage", "firePause", "longHit", "shortHit", "recoilValue", "radius", "radiusDamage", "numRounds", "reloadTime"))
        if isinstance(hm, dict) and isinstance(kh, dict):
            for field in ("longRange", "shortRange"):
                v = int(round(kh[field] * 0.5))
                if hm.get(field) != v:
                    hm[field] = v; n += 1
        n += back("LasSat", ("damage", "radiusDamage", "periodicalDamage", "periodicalDamageTime", "periodicalDamageRadius"))
        for k in ("BabaBuggyMG", "BabaFlame", "BabaPitRocket", "BabaPitRocketAT", "BabaTowerMG", "MG3-Tower", "Mortar1Mk1"):
            n += back(k, ("rotate",))   # Schwenkbereich wie Vanilla (Mod: 360 Grad)
        # "Flammen sollen so langsam schiessen wie im Original. Dann hat man was zu sehen."
        for k, pe in P.items():
            if not isinstance(pe, dict) or pe.get("weaponSubClass") != "FLAME":
                continue
            ref = K.get(k) if isinstance(K.get(k), dict) and "flightSpeed" in K[k] else M.get(k)
            v = ref.get("flightSpeed") if isinstance(ref, dict) else 700   # neue Flammenwerfer wie die Mehrspieler-Flammen
            if v and pe.get("flightSpeed") != v:
                pe["flightSpeed"] = v; n += 1
        # "Den schweres-MG-Sound vom Scav-Bunker wiederherstellen": Original-Schuss ohne Hall und ohne MF-Alternativen
        mt = P.get("MG3-Tower")
        if isinstance(mt, dict) and (mt.get("weaponWav") != "mgheavy.ogg" or "weaponWavAlt" in mt):
            mt["weaponWav"] = "mgheavy.ogg"; mt.pop("weaponWavAlt", None); n += 1
    if n:
        json.dump(P, open(pp, "w", encoding="utf-8"), indent="\t", sort_keys=True)
    changed[f] = n
print("Kanon (Kampagnenwerte statt Mehrspieler, Tuerme Vanilla):", {k: v for k, v in changed.items() if v})
