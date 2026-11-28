"""mfunit.py - (Wunsch 21.11. 15:25 "Denkst du die Combots funktionieren so? Ich denke nicht") die ECHTEN Werte der MF-Combotteile aus
Metal Fatigue selbst (mf_src/objinfo.tbd, Objekte "<Klasse>_UnitParams", je Konzern X/Y/Z ein Satz zu 0x10c Bytes):

  +0x0c Trefferpunkte des Teils     +0x2c Schild mechanisch (Anteil 0..1)   +0x30 Schild Energie
  +0x34 Nahkampf-Schaden mechanisch +0x38 Nahkampf-Schaden Energie          +0x3c Treffsicherheit (0..1)
  +0x40 Takt zwischen zwei Angriffen (s)   (+0x1c/+0x24 Reichweite^2 der Fernwaffen; Nahkampfarme: 0)

Belegt: DPS-Felder +0xe0/+0xe4 = Schaden / Takt (z. B. Katana 20/0,75 = 26,67). Die Klassen je Teildatei stehen im MF-Programm
(Zeichenketten "<Klasse>_UnitParams", Namenskennung CRC32 wie mfanim3.H).
Nutzt mfparts.py: st(kind, file, corp) -> {"mfhp","ms","es","md","ed","cyc","acc"} (fehlende/unplausible Werte bleiben weg)."""
import struct, zlib, os

SRC = "/home/claude/w/mf_src"
ARM = {"Alien": "AlienGenericArm", "Armor": "ArmorFistArm", "Axe": "AxeArm", "Basic": "BasicHandArm", "BladeArm": "BladeFistArm",
       "CarpetBomb": "CarpetBombArm", "ElectroGrip": "ElectroGripArm", "EnergyBlaster": "EnergyBlasterArm", "EnergyShield": "EnergyShieldArm",
       "GattlingGun": "GattlingGunArm", "HammerHand": "HammerHandArm", "HomingMissile": "HomingMissilesArm", "KatanaSword": "KatanaSwordArm",
       "LaserSword": "LaserSwordArm", "LongMissile": "LongMissileArm", "MultiClaw": "MultiClawArm", "PlasmaCannon": "PlasmaCannonArm",
       "PowerFist": "PowerFistArm", "ProtoBlast": "ProtoBlastArm", "RotaryBlade": "RotaryBladeArm", "Shield": "ShieldArm",
       "SniperLaser": "SniperLaserArm"}
TORSO = {"Alien": "AlienGenericTorso", "Armor": "ArmorTorso", "Basic": "BasicTorso", "Camo": "GRPCammoTorso", "DrunkMissile": "DrunkMissileTorso",
         "EMP": "EMPTorso", "Flak": "FlakTorso", "ForceField": "ForceFieldTorso", "Howitzer": "HowitzerTorso", "JetPack": "JetPackTorso",
         "Recon": "ReconTorso", "SelfRepair": "SelfRepairTorso", "Tracer": "TracerFireTorso"}
LEG = {"Alien": "AlienGenericLegs", "Armor": "ArmorLegs", "Basic": "BasicLegs", "BlastPulse": "BlastPulseLegs", "DrunkMissile": "DrunkMissileLegs",
       "HTHupgrade": "HTHupgradeLegs", "HighSpeed": "HighSpeedLegs", "HighStrength": "HighStrengthLegs", "JumpJet": "JumpJetLegs",
       "Laser": "LaserLegs", "PowerGun": "PowerGunLegs", "PowerPulse": "PowerPulseLegs", "PowerShield": "PowerShieldLegs", "Recon": "ReconLegs",
       "Sonar": "SonarLegs", "Steady": "SteadyLegs"}
# Konzeptarme des Nutzers (keine MF-Teile): Werte der naechsten MF-Sorte
ALIAS = {"BroadSword": "KatanaSword", "RoundShield": "EnergyShield"}

_D = None
_IM = None


def _load():
    global _D, _IM
    if _D is not None:
        return
    d = open(os.path.join(SRC, "objinfo.tbd"), "rb").read()
    p = 12
    ch = {}
    while p + 8 <= len(d):
        cid = d[p:p + 4]
        sz = struct.unpack("<I", d[p + 4:p + 8])[0]
        ch[cid.decode()] = d[p + 8:p + 8 + sz]
        p += 8 + sz + (sz & 1)
    n = struct.unpack_from("<I", ch["IMPT"], 0)[0]
    _IM = dict(struct.unpack_from("<II", ch["IMPT"], 4 + 8 * k) for k in range(n))
    _D = ch["DATA"]


def _H(s):
    return zlib.crc32(s.encode()) ^ 0xFFFFFFFF


def _f(a):
    return struct.unpack_from("<f", _D, a)[0]


def raw(cls, corp):
    _load()
    o = _IM.get(_H(cls + "_UnitParams"))
    if o is None:
        return None
    b = o + 0x10c * max(0, min(2, corp))
    return dict(hp=_f(b + 0x0c), ms=_f(b + 0x2c), es=_f(b + 0x30), md=_f(b + 0x34), ed=_f(b + 0x38), acc=_f(b + 0x3c), cyc=_f(b + 0x40))


def st(kind, f, corp):
    f = ALIAS.get(f, f)
    cls = {"arm": ARM, "torso": TORSO, "leg": LEG}[kind].get(f)
    if cls is None:
        return {}
    r = raw(cls, corp if corp >= 0 else 0)
    # Untergrenzen: Jetpack-Torso (20), Haubitzen-Torso (40) und Sprungduesen-Beine (20) haben an +0x0c offenbar einen anderen Wert
    # (Sonderklassen mit verschobenem Satz) - dann keine MF-Trefferpunkte, die Engine nimmt ihre Standard-Anteile
    if r is None or not ({"arm": 80, "torso": 75, "leg": 60}[kind] <= r["hp"] <= 5000):
        return {}
    out = {"mfhp": round(r["hp"], 1)}
    if 0 <= r["ms"] <= 0.95 and 0 <= r["es"] <= 0.95:
        out["ms"] = round(r["ms"], 3)
        out["es"] = round(r["es"], 3)
    if kind == "arm":
        if 0 <= r["md"] <= 500 and 0 <= r["ed"] <= 500:
            out["md"] = round(r["md"], 2)
            out["ed"] = round(r["ed"], 2)
        out["acc"] = round(r["acc"], 3) if 0.3 <= r["acc"] <= 1.0 else 0.85
        out["cyc"] = round(r["cyc"], 3) if 0.2 <= r["cyc"] <= 30 else 0.75   # Fauste (Armor/Blade/Power) und Alien: 0 in MF -> Standardtakt
    return out


if __name__ == "__main__":
    for kind, tab in (("arm", ARM), ("torso", TORSO), ("leg", LEG)):
        for f in sorted(tab):
            print(kind, f, st(kind, f, 0))
