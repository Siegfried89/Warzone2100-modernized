"""supcomtrans.py OUT - Wunsch 17.11. 14:56: "Als Transporter (fuer das automatische Transportsystem zur Front) die beiden UEF-Transporter
nehmen. Die sind perfekt fuer Cyborgs." (Supreme Commander, vom Spieler entpackt: supcom/units/UEA0104 + UEA0107; Quelle w/supcom_src)
 - UEA0107 "C-6 Courier" (leichter Transporter) und UEA0104 "C-14 Star Lifter" (schwerer Transporter): SupCom-Modell (SCM v5) -> PIE,
   Albedo-Textur (DDS) -> PNG, Teamfarben-Maske aus dem Alpha-Kanal der SpecTeam-Textur (wie in SupCom).
 - Ausrichtung: SupCom +z vorn -> WZ -z vorn (um 180 Grad gedreht); Groesse: Courier etwa so lang wie der WZ-Transporter, Star Lifter
   1,4-mal so lang.
 - Ruempfe UEFCourierBody (wie TransporterBody) / UEFStarLifterBody (wie SuperTransportBody), Vorlagen "UEF C-6 Courier" (Transporter,
   Cyborg-Transporter-Werte) und "UEF C-14 Star Lifter" (Super-Transporter) - fuer alle Spieler baubar (modsetup.js); die Transport-
   schleife (Engine modferry) nimmt jeden eigenen Transporter.
supcomtrans.py OUT   (laeuft NACH modsetup.py)"""
import sys, os, json, struct, copy
import numpy as np
from PIL import Image

OUT = sys.argv[1]
SRC = "/home/claude/w/supcom_src"
ST = os.path.join(OUT, "stats"); TP = os.path.join(OUT, "texpages"); BD = os.path.join(OUT, "components", "bodies")
J = lambda n: json.load(open(os.path.join(ST, n + ".json"), encoding="utf-8"))
def W(n, d): json.dump(d, open(os.path.join(ST, n + ".json"), "w", encoding="utf-8"), indent="\t", sort_keys=True)


def scm(f):
    d = open(f, "rb").read()
    assert d[:4] == b"MODL"
    ver, bo, bc, vo, evo, vc, io, ic, info, infoc, tb = struct.unpack("<11I", d[4:48])
    V = np.frombuffer(d[vo:vo + vc * 68], dtype=np.dtype([("p", "<f4", 3), ("t", "<f4", 3), ("n", "<f4", 3), ("b", "<f4", 3),
                                                         ("uv0", "<f4", 2), ("uv1", "<f4", 2), ("bi", "u1", 4)]))
    I = np.frombuffer(d[io:io + ic * 2], "<u2").reshape(-1, 3)
    return V, I


def bbox_len(pie):
    t = open(pie, encoding="latin-1").read().split("\n")
    i = next(k for k, l in enumerate(t) if l.startswith("POINTS")); n = int(t[i].split()[1])
    P = np.array([[float(v) for v in t[i + 1 + k].split()[:3]] for k in range(n)])
    return P.max(0) - P.min(0)


def convert(code, scm_name, page_no, target_len):
    V, I = scm(os.path.join(SRC, code, scm_name))
    P = V["p"].astype(np.float64).copy()
    P[:, 0] *= -1; P[:, 2] *= -1                       # 180 Grad um die Hochachse: SupCom +z vorn -> WZ -z vorn
    P[:, 1] -= P[:, 1].min()                           # Unterkante auf 0
    s = target_len / (P[:, 2].max() - P[:, 2].min())
    P *= s
    uv = V["uv0"]
    page = "page-%d-%s.png" % (page_no, code.lower())
    alb = Image.open(os.path.join(SRC, code, "%s_Albedo.dds" % code)).convert("RGB")
    alb.save(os.path.join(TP, page))
    try:
        spec = Image.open(os.path.join(SRC, code, "%s_SpecTeam.dds" % code)).convert("RGBA").resize(alb.size)
        a = np.array(spec)[:, :, 3]
        m = Image.fromarray(np.where(a > 40, 255, 0).astype(np.uint8), "L").convert("RGB")
        m.save(os.path.join(TP, "page-%d_tcmask.png" % page_no))
    except Exception as e:
        print("  Teamfarben-Maske fehlt (%s)" % e)
    out = ["PIE 3", "TYPE 10200", "TEXTURE 0 %s 0 0" % page, "LEVELS 1", "LEVEL 1", "POINTS %d" % len(P)]
    out += ["\t%.3f %.3f %.3f" % tuple(p) for p in P]
    out.append("POLYGONS %d" % len(I))
    for a, b, c in I:
        # Windung: durch die Spiegelung zweier Achsen bleibt die Haendigkeit gleich; WZ erwartet die andere Reihenfolge als SupCom
        out.append("\t200 3 %d %d %d %.5f %.5f %.5f %.5f %.5f %.5f" % (a, c, b, uv[a][0], uv[a][1], uv[c][0], uv[c][1], uv[b][0], uv[b][1]))
    fn = "uef_%s.pie" % code.lower()
    open(os.path.join(BD, fn), "w", encoding="latin-1", newline="\n").write("\n".join(out) + "\n")
    return fn, P


ref = os.path.join(BD, "drtrans.pie")
L = bbox_len(ref)[2] if os.path.exists(ref) else 120.0
c6, _ = convert("UEA0107", "UEA0107_lod0.scm", 482, L * 1.0)
c14, _ = convert("UEA0104", "UEA0104_LOD0.scm", 483, L * 1.4)

B, Tp = J("body"), J("templates")
for bid, src, mdl, nm in (("UEFCourierBody", "TransporterBody", c6, "UEF C-6 Courier"), ("UEFStarLifterBody", "SuperTransportBody", c14, "UEF C-14 Star Lifter")):
    if src not in B: continue
    v = copy.deepcopy(B[src]); v.update({"id": bid, "model": mdl, "name": nm}); B[bid] = v
made = []
for tid, src, bid, nm in (("UEFCourier", "Transporter", "UEFCourierBody", "UEF C-6 Courier"), ("UEFStarLifter", "SuperTransport", "UEFStarLifterBody", "UEF C-14 Star Lifter")):
    if src not in Tp or bid not in B: continue
    t = copy.deepcopy(Tp[src]); t.update({"id": tid, "name": nm, "body": bid, "available": True}); Tp[tid] = t
    made.append((tid, t))
W("body", B); W("templates", Tp)
M = os.path.join(OUT, "script", "modsetup.js")
js = open(M, encoding="utf-8").read()
parts = sorted({x for _, t in made for x in (t["body"], t["propulsion"])})
add = "".join('\ttry { makeComponentAvailable("%s", P); } catch (e) {}   // UEF-Transporter (SupCom, 17.11.)\n' % x for x in parts)
if add and "function modSetupPlayer(P)\n{\n" in js:
    js = js.replace("function modSetupPlayer(P)\n{\n", "function modSetupPlayer(P)\n{\n" + add, 1)
    open(M, "w", encoding="utf-8").write(js)
print("UEF-Transporter: %s (Laenge %.0f), %s; Vorlagen %s" % (c6, L, c14, ", ".join(t for t, _ in made)))
