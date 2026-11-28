"""gdiwalker.py OUT - (20.11. 23:46 "Der GDI Walker hat nichts, aber auch GAR NICHTS mit MF zu tun"): der GDI-Walker ist der Juggernaut
(juggernaut.py: Mech-Beine + Scorpion-Aufbau, Wunsch 18.11. 19:09 "den Mech aus dem WZ-Mod als Basis"). Die fruehere Geh-Variante aus
Metal-Fatigue-Teilen vom 17.11. (Vorlage MFP_GDIWalker, Teil GDIArt_A0, Waffe MFA_GDIArt_A0) war ein Ueberbleibsel und ist WEG:
keine Vorlage, kein Combot-Teil, nichts wird freigeschaltet. Es bleibt nur die Waffen-Kennung MFA_GDIArt_A0 als reiner Wert bestehen,
weil ein alter Spielstand mit einer unbekannten Waffe nicht geladen werden kann.   gdiwalker.py OUT"""
import sys, os, json, copy
OUT = sys.argv[1]
ST = os.path.join(OUT, "stats")
def J(n): return json.load(open(os.path.join(ST, n + ".json"), encoding="utf-8"))
def W(n, d): json.dump(d, open(os.path.join(ST, n + ".json"), "w", encoding="utf-8"), indent="\t", sort_keys=True)

# Combot-Teil und Vorlage entfernen (falls ein frueherer Schritt sie angelegt hat)
pj = os.path.join(OUT, "mfmodular", "parts.json")
if os.path.exists(pj):
    P = json.load(open(pj, encoding="utf-8"))
    n0 = len(P["parts"])
    P["parts"] = [p for p in P["parts"] if not p["id"].startswith("GDIArt_")]
    if len(P["parts"]) != n0: json.dump(P, open(pj, "w"))
Tp = J("templates")
if Tp.pop("MFP_GDIWalker", None) is not None: W("templates", Tp)
Bd = J("body")
if Bd.pop("MFT_GDIArt_T0", None) is not None: W("body", Bd)

# alte Spielstaende: die Waffe als reiner Wert (ohne Modell, nicht waehlbar, in keiner Vorlage)
Wp = J("weapons")
Wp.pop("MFB_GDIArt_T0", None)
base = Wp.get("CyborgGDIArtillery") or Wp["BabaCannon"]
w = copy.deepcopy(base)
for k in ("model", "mountModel"): w.pop(k, None)
w.update({"id": "MFA_GDIArt_A0", "name": "(old) GDI Artillery Arm", "designable": 0, "rotate": 180, "weight": 60, "energyShare": 0})
Wp["MFA_GDIArt_A0"] = w
W("weapons", Wp)
print("GDI-Walker = Juggernaut (juggernaut.py); die fruehere MF-Geh-Variante ist entfernt, MFA_GDIArt_A0 bleibt nur als Wert fuer alte Spielstaende")
