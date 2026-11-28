"""atcradar.py OUT - Wunsch 17.11. 21:05: "An den Air-Traffic-Control-Tower einen VTOL-Schlagturm haengen oder drauf - weil das cool aussieht."
Der Flugkontrollturm (A0BaBaATC, Modell miairtrf.pie) bekommt oben auf dem Dach (Hoehe 181) einen Anschluss und als Sensor den
VTOL-Radar (VTOL-Schlagturm) - in voller Groesse (WZ-Originalmodelle gnmsnsr2/trmecm2 x1,5, nicht wie Fahrzeugteile halbiert).
Damit leitet der Turm auch VTOL-Angriffe wie ein VTOL-Radarturm. Laeuft NACH transport.py."""
import sys, os, json, copy, re
sys.path.insert(0, "/home/claude/w")
from wz_scale import scale_pie
OUT = sys.argv[1]
B = "/tmp/claude-0/cmp/base/components/weapons"
WD = os.path.join(OUT, "components", "weapons"); os.makedirs(WD, exist_ok=True)
for src, dst in (("gnmsnsr2.pie", "atcradar.pie"), ("trmecm2.pie", "atcradarmount.pie")):
    txt = open(os.path.join(B, src), encoding="latin-1").read()
    open(os.path.join(WD, dst), "w", encoding="latin-1", newline="\n").write(scale_pie(txt, 1.5))
ST = os.path.join(OUT, "stats")
Sn = json.load(open(os.path.join(ST, "sensor.json"), encoding="utf-8"))
s = copy.deepcopy(Sn["Sys-VTOLRadarTower01"])
s.update({"id": "Sys-ATC-VTOLRadar", "name": "ATC VTOL Strike Radar", "sensorModel": "atcradar.pie", "mountModel": "atcradarmount.pie", "designable": 0})
Sn["Sys-ATC-VTOLRadar"] = s
json.dump(Sn, open(os.path.join(ST, "sensor.json"), "w", encoding="utf-8"), indent="\t", sort_keys=True)
S = json.load(open(os.path.join(ST, "structure.json"), encoding="utf-8"))
S["A0BaBaATC"]["sensorID"] = "Sys-ATC-VTOLRadar"
json.dump(S, open(os.path.join(ST, "structure.json"), "w", encoding="utf-8"), indent=1, sort_keys=True, ensure_ascii=False)
p = os.path.join(OUT, "structs", "miairtrf.pie")
txt = open(p, encoding="latin-1").read().rstrip("\n")
txt = re.sub(r"\nCONNECTORS[^\n]*(\n\t[^\n]*)*", "", txt)
open(p, "w", encoding="latin-1", newline="\n").write(txt + "\nCONNECTORS 1\n\t0 0 181\n")
print("Flugkontrollturm: VTOL-Radar (VTOL-Schlagturm) auf dem Dach, Sensor Sys-ATC-VTOLRadar")
