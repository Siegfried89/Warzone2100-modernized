"""resmsg.py OUT - Forschungsmeldungen fuer ALLE Spielarten gleich (Grundregel): messages/resmessagesall.json = Vereinigung der
Kampagnen- und der Gefechts-Fassung. Sonst fehlen in der Kampagne die Meldungen zu Gefechts-Forschungen (Log: "Message RES_... not found")."""
import sys, os, json
OUT = sys.argv[1]
b = json.load(open("/tmp/claude-0/cmp/base/messages/resmessagesall.json", encoding="utf-8"))
m = json.load(open("/tmp/claude-0/cmp/mp/messages/resmessagesall.json", encoding="utf-8"))
u = dict(m); u.update(b)   # bei gleichen Namen gewinnt die Kampagnen-Fassung
# (17.11.) auch die Kampagnen-Teildateien (resmessages1/2/3.json ...): im Gefecht fehlten sonst z.B. RES_TOWER2-4, RES_SY_RESU3-5
import glob
for f in sorted(glob.glob("/tmp/claude-0/cmp/base/messages/resmessages*.json")) + sorted(glob.glob("/tmp/claude-0/cmp/mp/messages/resmessages*.json")):
    if os.path.basename(f) == "resmessagesall.json": continue
    try:
        d = json.load(open(f, encoding="utf-8"))
    except Exception:
        continue
    for k, v in d.items():
        if k not in u: u[k] = v
os.makedirs(os.path.join(OUT, "messages"), exist_ok=True)
json.dump(u, open(os.path.join(OUT, "messages", "resmessagesall.json"), "w", encoding="utf-8"), indent=1, ensure_ascii=False)
print("Forschungsmeldungen:", len(u))
