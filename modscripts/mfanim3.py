"""mfanim3.py OUT - (Wunsch 20.11. 21:43 "die combots animationen sind immer noch KOMPLETT falsch ... Schau dir bitte ganz genau an wie das
in MF auszusehen hat") Combot-Animationen 1:1 nach den MF-Daten und dem MF-Programmcode (mfatigue.exe / SGLRendEng.dll):

 * Alle Animationen beider MF-Formate (76-Byte-Bilder mit 15 Knochen UND 112-Byte-Bilder mit 24 Knochen - in dem zweiten Format
   stehen die echten Gehanimationen "walk", das Drehen "standturn" und die Kampfhaltung "attackidlestill").
   Kopf je Animation: Dauer, Ueberblendzeit, Knochen-Maske (28 Plaetze), Gewicht je Knochen (Schichten wie in MF), Ereignisse.
 * Namen wie im MF-Code (CRC32-Namen): stand, standturn, attackidlestill, death_*, GetHit_*, TorsoJetPack*, LegsJet*.
 * Gang-Stufen je Beinsorte aus objinfo.tbd: 4 Tempo-Schwellen + 4 Gehanimationen (MF CRobot: Stufe nach Hoechsttempo,
   Abspielrate = Tempo / Stufentempo -> die Fuesse gleiten nicht).
 * Angriffsanimationen je Waffenarm, getrennt nach rechtem/linkem Arm (welcher Arm sich in der Animation bewegt).
 * Skelett je Teil exakt aus den MF-Verbindungspunkten (GRP-Objekte): Elternteil, Versatz und Knochenplatz je Einzelteil
   (Anbauteile wie Haubitzen-Rohr am Ruecken, Gatling-Lauf, Raeder an den Beinen sitzen jetzt am richtigen Gelenk).
Schreibt mfmodular/anims.json (Version 3) und ergaenzt mfmodular/parts.json ("bones", "ground").
Laeuft direkt NACH mfparts.py (ersetzt mfjetanim.py).   mfanim3.py OUT"""
import sys, os, json, struct, glob, zlib
import numpy as np
sys.path.insert(0, "/home/claude/w/mf_src"); sys.path.insert(0, "/home/claude/w")
import tbd, mfskel as M

OUT = sys.argv[1]
SRC = "/home/claude/w/mf_src"
MD = os.path.join(OUT, "mfmodular")
ANIM, GRP, MESH = 0x04B3B894, 0xD9228448, 0xD40ADA54


def H(s):
    """MF-Namenskennung (mfatigue.exe GetId): CRC32-Tabelle ohne Abschluss-XOR"""
    return zlib.crc32(s.encode()) ^ 0xFFFFFFFF


def chunks(fn):
    d = open(fn, "rb").read(); p = 12; ch = {}
    while p + 8 <= len(d):
        cid = d[p:p + 4]; sz = struct.unpack("<I", d[p + 4:p + 8])[0]; ch[cid.decode()] = d[p + 8:p + 8 + sz]; p += 8 + sz + (sz & 1)
    return ch


def table(b):
    n = struct.unpack_from("<I", b, 0)[0]
    return [struct.unpack_from("<II", b, 4 + 8 * k) for k in range(n)]


def sg(v):
    v = int(v); return (v - 1024 if v >= 512 else v) * 360.0 / 1024.0


def load_anims(fn, tag):
    """alle Animationen einer Datei: [(obj, [Namenskennungen], dict)]"""
    ch = chunks(fn); T = table(ch["TYPE"]); D = ch["DATA"]
    names = {}
    for hx, o in table(ch["IMPT"]): names.setdefault(o, []).append(hx)
    S = sorted(o for h, o in T) + [len(D)]
    out = []
    for k, (h, o) in enumerate(T):
        if h != ANIM: continue
        nxt = min(x for x in S if x > o); sz = nxt - o
        w = struct.unpack_from("<%dI" % (sz // 4), D, o)
        rec = w[5] >> 16; mask = w[6]; nf = w[8]; fptr = w[9]
        bl = [i for i in range(32) if mask >> i & 1]; nb = len(bl)
        hw = (fptr - o) // 4
        f = struct.unpack_from("<%df" % hw, D, o)
        if nf < 2 or rec < 16 + 4 * nb: print("  ! %s obj %d: Format unbekannt" % (tag, k)); continue
        wts = list(f[10:10 + nb])
        # Ereignisse (Zeit, Bits, 0) bis zum Abschluss (Bits 0): 0x10 = Schritt-Geraeusch usw. (CRobotPart: Tonplaetze)
        tail = list(w[10 + nb:hw]); ev = []
        for q in range(0, len(tail) - 2, 3):
            t_ = struct.unpack("<f", struct.pack("<I", tail[q]))[0]; code = tail[q + 1]
            if code == 0: break
            ev.append([round(t_, 4), int(code)])
        R = np.frombuffer(D[fptr:fptr + nf * rec], "<u4").reshape(nf, rec // 4)
        t = R[:, 0].view("<f4"); pos = R[:, 1:4].view("<f4")
        dt = np.diff(t)
        uniform = bool(np.allclose(dt, dt.mean(), atol=1e-3))
        a = dict(T=round(float(t[-1]), 4), nf=int(nf), bi=round(float(f[3]), 4), bo=round(float(f[4]), 4), s=bl,
                 wt=[round(float(x), 3) for x in wts], p=[[round(float(x), 3) for x in q] for q in pos],
                 w=[[int(x) for x in row[4:4 + nb]] for row in R], ev=ev)
        if not uniform: a["t"] = [round(float(x), 4) for x in t]
        out.append((k, names.get(o, []), a))
    return out


# ---------------------------------------------------------------- Animationen
AN = {}            # Schluessel "Datei:Objekt" -> Animation
BYNAME = {}        # Namenskennung -> Schluessel
OWN = {}           # Namenskennung -> (Datei, Objekt, Typ)
FILES = sorted(glob.glob(os.path.join(SRC, "RobotParts*.tbd"))) + [os.path.join(SRC, "animbase.tbd"), os.path.join(SRC, "animoverlay.tbd")]
for fn in FILES:
    tag = os.path.basename(fn)[:-4].replace("RobotParts", "")
    ch = chunks(fn); T = table(ch["TYPE"])
    tobj = {o: (k, t) for k, (t, o) in enumerate(T)}
    for hx, o in table(ch["IMPT"]):
        if o in tobj: OWN[hx] = (tag, tobj[o][0], tobj[o][1])
    for k, nm, a in load_anims(fn, tag):
        key = "%s:%d" % (tag, k); AN[key] = a
        for hx in nm: BYNAME[hx] = key


def named(n):
    return BYNAME.get(H(n))


base = {n: named(n) for n in ("stand", "standturn", "attackidlestill", "cancelfiresequence")}
base["death"] = [named(n) for n in ("death_kneel", "death_break", "death_collapse", "death_deadarm", "death_stun")]
base["hit"] = [named(n) for n in ("GetHit_front", "GetHit_back", "GetHit_left", "GetHit_right")]
jet = {"torso": {r: named("TorsoJetPack" + r) for r in ("Fly", "Idle", "TakeOff", "Land")},
       "legs": {r: named("LegsJet" + r) for r in ("Fly", "Idle", "TakeOff", "Land")}}
for k, v in list(base.items()) + list(jet["torso"].items()) + list(jet["legs"].items()):
    assert v, "MF-Animation fehlt: %s" % k

# ---------------------------------------------------------------- Gang-Stufen je Beinsorte (objinfo.tbd)
ch = chunks(os.path.join(SRC, "objinfo.tbd")); D = ch["DATA"]
REFAT = {o: hx for hx, o in table(ch["EXPT"])}   # Verweise auf benannte Objekte anderer Dateien (Fixups)
legs = {}
for a in range(0, len(D) - 32, 4):
    th = struct.unpack_from("<4f", D, a)
    if not (all(1 < x < 100 for x in th) and th[0] < th[1] < th[2] < th[3]): continue
    refs = [REFAT.get(a + 16 + 4 * q) for q in range(4)]
    if not all(r in BYNAME for r in refs): continue
    owner = OWN.get(REFAT.get(a + 40))      # dahinter: die Bein-Modellgruppen (je Konzern)
    if not owner or owner[2] != GRP: continue
    legs[owner[0]] = dict(thr=[round(x, 3) for x in th], walk=[BYNAME[r] for r in refs])
print("Gang-Stufen:", ", ".join("%s %s" % (k, v["thr"]) for k, v in sorted(legs.items())))

# ---------------------------------------------------------------- Angriffe je Waffenarm (rechter / linker Arm)
RSL, LSL = list(range(13, 18)), list(range(18, 23))


def motion(a, slots):
    s = 0.0
    for i, sl in enumerate(a["s"]):
        if sl not in slots: continue
        ang = np.array([[sg(w & 1023), sg(w >> 10 & 1023), sg(w >> 20 & 1023)] for w in (row[i] for row in a["w"])])
        s += float(np.abs(np.diff(ang, axis=0)).sum())
    return s


XSL = [4, 5, 9, 10, 23, 24, 25, 26, 27]
_ARMFILES = {d["file"] for d in json.load(open(os.path.join(MD, "parts.json")))["parts"] if d["kind"] == "arm"}
arms = {}
for key, a in AN.items():
    f = key.split(":")[0]
    if f in ("animbase", "JetPack", "JumpJet", "Frame"): continue
    # lange Kombinationen (Duell) nicht als Einzelschlag; Sorten ohne Arme (Torso/Beine mit eingebauter Waffe, z. B. die Haubitze:
    # Rohr senken, Schuss bei 1,57 s, wieder aufrichten = 3 s) behalten ihre Schuss-Animation
    if len(a["s"]) < 9 or (a["T"] > 2.7 and f in _ARMFILES): continue
    mr, ml, mx = motion(a, RSL), motion(a, LSL), motion(a, XSL)
    if max(mr, ml, mx) < 1e-3: continue
    # rechter / linker Arm, oder Waffe an Beinen/Torso (z. B. Bein-Laser feuern, Flak-Torso)
    side = "X" if mx > max(mr, ml) else ("R" if mr >= ml else "L")
    arms.setdefault(f, {"R": [], "L": [], "X": []})[side].append(key)
for f, v in arms.items():
    for q in v.values(): q.sort(key=lambda k: int(k.split(":")[1]))
print("Angriffe (R/L/Anbau):", ", ".join("%s %d/%d/%d" % (f, len(v["R"]), len(v["L"]), len(v["X"])) for f, v in sorted(arms.items())))

# ---------------------------------------------------------------- Klaenge (objinfo.tbd -> sound.tbd, Nummer = Reihenfolge in sound.tbd)
# (Wunsch 20.11. 22:11 "vergiss nicht die sounds. Da hat auch NICHTS gestimmt"): MF-Code: die Einheit kopiert ihre UnitParams nach +0x38;
# Ereignis-Bits der Animationen spielen: Beine 0x10 -> Robot+0xf0 (Schritt), Arme 0x20 -> +0xf4, 0x40 -> +0xf8 (Servos),
# 0x200 -> Arm +0xd4 (= UnitParams +0x9c, Nahkampf-Treffer). Waffe: +0x98 Schuss, Teil: +0xa4 Zerstoerung, +0xa8 Bewegung (Jetpack-Schub).
sch = chunks(os.path.join(SRC, "sound.tbd")); SDATA = sch["DATA"]
_raw = open(os.path.join(SRC, "sound.tbd"), "rb").read()
_riff = [m for m in range(len(_raw)) if _raw.startswith(b"RIFF", m)][1:]
_doff = _raw.index(b"DATA") + 8
SND = {}
for hx, o in table(sch["IMPT"]):
    if o + _doff in _riff: SND[hx] = _riff.index(o + _doff)
NAMES = {}
for hx, o in table(ch["IMPT"]): NAMES.setdefault(o, []).append(hx)
UP = {}
SPECIAL = {"BasicHand": "Basic", "ArmorFist": "Armor", "BladeFist": "BladeArm", "HomingMissiles": "HomingMissile", "GRPCammo": "Camo",
           "TracerFire": "Tracer", "AlienGeneric": "Alien"}
import re as _re
_cands = {}
for o, hs in NAMES.items():
    for hx in hs: _cands[hx] = o


def _uparams(f, kind):
    kw = {"torso": "Torso", "leg": "Legs", "arm": "Arm"}[kind]
    inv = {v: k for k, v in SPECIAL.items()}
    for stem in (inv.get(f, f), f):
        o = _cands.get(H(stem + kw + "_UnitParams"))
        if o is not None: return o
    return None


def _snd(o, off):
    v = struct.unpack_from("<I", D, o + off)[0]
    return SND.get(v)


robot = _cands.get(H("Robot_UnitParams"))
snd = dict(step=_snd(robot, 0xb8), servoA=_snd(robot, 0xbc), servoB=_snd(robot, 0xc0), move=_snd(robot, 0xa8), select=_snd(robot, 0x90), parts={})
for f in sorted(set(os.path.basename(x)[10:-4] for x in glob.glob(os.path.join(SRC, "RobotParts*.tbd")))):
    for kind in ("torso", "leg", "arm"):
        o = _uparams(f, kind)
        if o is None: continue
        e = {k: _snd(o, off) for k, off in (("fire", 0x98), ("melee", 0x9c), ("destroy", 0xa4), ("move", 0xa8))}
        e = {k: v for k, v in e.items() if v is not None}
        if e: snd["parts"]["%s:%s" % (f, kind)] = e
print("Klaenge: Schritt %s, Servos %s/%s, %d Teile mit eigenen Klaengen" % (snd["step"], snd["servoA"], snd["servoB"], len(snd["parts"])))

# nur benutzte Animationen schreiben
used = set(x for x in base.values() if isinstance(x, str)) | set(sum((v for v in base.values() if isinstance(v, list)), []))
used |= set(jet["torso"].values()) | set(jet["legs"].values())
for v in legs.values(): used |= set(v["walk"])
for v in arms.values(): used |= set(v["R"]) | set(v["L"]) | set(v["X"])
out = dict(v=3, anims={k: AN[k] for k in sorted(used)}, base=base, jet=jet, legs=legs, arms=arms, snd=snd)
json.dump(out, open(os.path.join(MD, "anims.json"), "w"), separators=(",", ":"))
print("anims.json: %d Animationen (%d KB)" % (len(used), os.path.getsize(os.path.join(MD, "anims.json")) // 1024))

# ---------------------------------------------------------------- Skelett je Teil (GRP-Verbindungen)


def grp_info(fn):
    """GRP-Offset -> Liste der Netze [(Offset, [Namen], [(x,y,z,Kindname)])]"""
    ch = chunks(fn); T = table(ch["TYPE"]); Dd = ch["DATA"]
    names = {}
    for hx, o in table(ch["IMPT"]): names.setdefault(o, []).append(hx)
    G = {}
    for k, (h, o) in enumerate(T):
        if h != GRP: continue
        nconn, nmesh = struct.unpack_from("<II", Dd, o + 8)
        ents = []
        for m in range(nmesh):
            mp, nc, c0, c1 = struct.unpack_from("<4I", Dd, o + 16 + 16 * m)
            cs = [struct.unpack_from("<3fI", Dd, c0 + 16 * c) for c in range(nc)]
            mn = struct.unpack_from("<3f", Dd, mp + 32)
            ents.append(dict(o=mp, names=names.get(mp, []), conns=[(x, y, z, w) for x, y, z, w in cs], minz=mn[2]))
        G[k] = ents
    return T, G


def hierarchy(kind, side, ents):
    """je Netz: (Knochenplatz, Elternnetz, Versatz im Elternnetz). MF-Platzbelegung (aus den Animationsmasken abgeleitet):
    Beine 0 Becken, rechts 1 Ober-, 2 Unterschenkel, 3 Fuss, 4/5 weitere Anbauten am Unterschenkel, links 6..10;
    Torso 11, Kopf 12, Anbauten 23..27; Arm rechts 13 Ober-, 14 Unterarm, 15 Hand, 16 Anbau an der Hand, 17 Anbau am Unterarm
    (Gatling-Lauf), links 18..22."""
    n = len(ents)
    byname = {}
    for i, e in enumerate(ents):
        for nm in e["names"]: byname.setdefault(nm, i)
    parent = [-1] * n; off = [(0.0, 0.0, 0.0)] * n; order = {}
    for i, e in enumerate(ents):
        kids = []
        for (x, y, z, w) in e["conns"]:
            j = byname.get(w)
            if j is None or j == i or parent[j] != -1 or j == 0: continue
            parent[j] = i; off[j] = (x, y, z); kids.append(j)
        order[i] = kids
    slot = [-1] * n
    if kind == "leg":
        slot[0] = 0
        hips = sorted(order.get(0, []), key=lambda j: -off[j][0])   # +x = rechts zuerst
        for side_i, j in enumerate(hips[:2]):
            b = 1 if side_i == 0 else 6
            free = list(range(b, b + 5))

            def take(want, q):
                if want in free: free.remove(want); slot[q] = want
                elif free: slot[q] = free.pop(0)
            take(b, j)
            shins = order.get(j, [])
            for q in shins[:1]:
                take(b + 1, q)
                ch_ = order.get(q, [])
                for r, c in enumerate(ch_): take(b + 2 + r, c)
            for q in shins[1:]: take(b + 3, q)
    elif kind == "torso":
        slot[0] = 11
        kids = order.get(0, [])
        nxt = iter(range(23, 28))
        if kids: slot[kids[0]] = 12
    else:
        b = 13 if side > 0 else 18
        slot[0] = b
        fore = order.get(0, [])
        if fore:
            slot[fore[0]] = b + 1
            fk = order.get(fore[0], [])
            if fk: slot[fk[0]] = b + 2
            for c in fk[1:2]: slot[c] = b + 4
            for c in fk[2:3]: slot[c] = b + 3
            if fk:
                for c in order.get(fk[0], [])[:1]:
                    if b + 3 not in slot: slot[c] = b + 3
    # alles Uebrige (Anbauten): Platz ohne Animationsdaten bzw. Torso-Anbauten 23.. in Baumreihenfolge
    extra = iter(range(23, 28))
    for i in range(n):
        if slot[i] == -1 and kind == "torso":
            slot[i] = next(extra, 31)
        elif slot[i] == -1:
            slot[i] = 31          # kein Animationsplatz: bewegt sich starr mit dem Elternteil
        if i > 0 and parent[i] == -1:
            parent[i] = 0         # nicht verbunden: am Wurzelteil
    return slot, parent, off


C_TORSO, C_ARM_R, C_ARM_L, C_LAUNCH = 0x761d9ba0, 0x5a8a5abd, 0x6d6bbd2e, H("Launch_1")
PJ = os.path.join(MD, "parts.json")
P = json.load(open(PJ))
cache = {}
done = 0
for d in P["parts"]:
    f = d["file"]; kind = d["kind"]
    fn = os.path.join(SRC, "RobotParts%s.tbd" % f)
    if not os.path.exists(fn): continue
    if f not in cache:
        T, G = grp_info(fn)
        cache[f] = (T, G)
    T, G = cache[f]
    g = G.get(d.get("grp"))   # (20.11. 23:03) Netzgruppe laut MF-Teiletabelle (mfparts.py "grp")
    if g is None or len(g) != len(d["pies"]):
        print("  ! %s: Skelett passt nicht (%s Netze, %d Teile)" % (d["id"], None if g is None else len(g), len(d["pies"]))); continue
    hk = kind
    slot, parent, off = hierarchy(hk, d.get("side", 0), g)
    # (20.11. 23:03) Haltepunkte nach ihrem MF-Namen statt nach der Reihenfolge: Torso auf dem Becken, Arme an den Schultern, Muendung.
    # Vorher galt der LETZTE Punkt des Beckens als Torso-Halter - bei den PowerGun-Beinen ist das der Punkt der Waffe (Torso sass 14 tief).
    root_conns = {w: (x, y, z) for (x, y, z, w) in g[0]["conns"][::-1]}
    if kind == "leg" and C_TORSO in root_conns: d["mount"] = [round(float(v), 4) for v in root_conns[C_TORSO]]
    if kind == "torso":
        if C_ARM_R in root_conns: d["shR"] = [round(float(v), 4) for v in root_conns[C_ARM_R]]
        if C_ARM_L in root_conns: d["shL"] = [round(float(v), 4) for v in root_conns[C_ARM_L]]
    for i, e in enumerate(g):
        for (x, y, z, w) in e["conns"]:
            if w == C_LAUNCH: d["launch"] = dict(piece=i, pos=[round(float(v), 4) for v in (x, y, z)])   # Muendung (MF "Launch_1")
    rel = d.get("rel", {})
    bones = []
    for i in range(len(d["pies"])):
        if i < len(g):
            r = rel.get(str(i), [0, 0, 0])
            bones.append([slot[i], parent[i]] + [round(float(v), 4) for v in off[i]] + [round(float(v), 4) for v in r])
        else:
            bones.append(list(bones[-1]) if bones else [31, 0, 0, 0, 0, 0, 0, 0])
    d["bones"] = bones
    if hk == "leg":
        # Bodenhoehe: tiefster Punkt der Fuesse in der Ruhehaltung "stand" (alle Winkel 0, Becken 21.2 ueber dem Ursprung)
        st = AN[base["stand"]]["p"][0][2]
        zs = []
        for i, b in enumerate(bones):
            if b[0] in (3, 8):
                z = st; j = i
                while j > 0:
                    z += bones[j][4]; j = bones[j][1]
                zs.append(z + g[i]["minz"])
        if zs: d["ground"] = round(min(zs), 3)
        _so = [g[i]["minz"] for i, b in enumerate(bones) if b[0] in (3, 8) and i < len(g)]
        if _so: d["sole"] = round(float(min(_so)), 3)   # Unterkante des Fusses unter dem Fussgelenk (Engine: Fuesse nie unter den Boden)
    done += 1
json.dump(P, open(PJ, "w"))
print("Skelett aus den MF-Verbindungen: %d Teile, Muendungen: %d" % (done, sum(1 for d in P["parts"] if d.get("launch"))))
