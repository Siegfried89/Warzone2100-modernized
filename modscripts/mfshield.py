"""mfshield.py OUT -> MF-Schadensarten (Wunsch 18): Rumpf/Beine der MF-Teile bekommen prozentuale Schilde gegen mechanischen und Energieschaden
(aus MF-Werte.csv, Konzern X; Deckel 90 % in der Engine), MF-Waffen bekommen den Energieanteil ihres Schadens (energyShare 0..100).
WZ-Einheiten bleiben unveraendert (keine Felder = keine Wirkung). Die Engine rechnet: Schaden x [(1-SchildMech)(1-e) + (1-SchildEnergie)e]."""
import json, os, sys, re
OUT = sys.argv[1]
S = os.path.join(OUT, "stats")
def load(n): return json.load(open(os.path.join(S, n), encoding="utf-8"))
def save(n, d): json.dump(d, open(os.path.join(S, n), "w", encoding="utf-8"), indent="\t", sort_keys=True)
LEGS = {"Basic": (2, 2), "BlastPulse": (10, 1), "HTHupgrade": (3, 3), "HighSpeed": (2, 2), "HighStrength": (10, 10), "JumpJet": (2, 2),
        "PowerGun": (1, 7), "PowerShield": (5, 20), "Recon": (5, 0), "Sonar": (6, 0), "Steady": (8, 12)}
TORSO = {"Armor": (20, 5), "Basic": (5, 5), "Camo": (7, 2), "DrunkMissile": (7, 2), "EMP": (0, 8), "Flak": (3, 12), "ForceField": (5, 10),
         "JetPack": (2, 2), "Recon": (0, 8), "SelfRepair": (15, 5), "Tracer": (3, 12)}
ENERGY = {"Laser": 100, "EnergyBlaster": 100, "PlasmaCannon": 25, "PowerPulse": 100, "SniperLaser": 100, "LaserSword": 88, "PowerFist": 95,
          "ElectroGrip": 93, "GattlingGun": 50, "BladeArm": 5, "HammerHand": 10, "KatanaSword": 20, "CarpetBomb": 50, "HomingMissile": 50,
          "Basic": 50, "RotaryBlade": 25, "Axe": 0, "Howitzer": 0, "LongMissile": 0, "DrunkMissile": 0, "HighSpeed": 50}
def fam(k, pre):
    m = re.match(r"^%s_(.+?)_[A-Z]?\d$" % pre, k)
    return m.group(1) if m else None
P = load("propulsion.json"); n1 = 0
for k, v in P.items():
    f = fam(k, "MFL")
    if f in LEGS:
        v["shieldMech"], v["shieldEnergy"] = LEGS[f]; n1 += 1
save("propulsion.json", P)
B = load("body.json"); n2 = 0
for k, v in B.items():
    f = fam(k, "MFT")
    if f in TORSO:
        v["shieldMech"], v["shieldEnergy"] = TORSO[f]; n2 += 1
save("body.json", B)
W = load("weapons.json"); n3 = 0
for k, v in W.items():
    f = fam(k, "MFA")
    if f in ENERGY:
        v["energyShare"] = ENERGY[f]; n3 += 1
save("weapons.json", W)
print("MF-Schadensarten: Beine %d, Rumpfe %d, Waffen %d" % (n1, n2, n3))
