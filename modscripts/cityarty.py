"""cityarty.py OUT - Wunsch 14.11. Punkt 22: Belagerungs-Artillerie auf dem Klippenring der Stadtkarte.
Die Stadtkarte (citymap.py) hat seit 17.11. einen Klippenring: steile Felswand zur Stadt hin, oben ein Plateau. Dort stehen vereinzelt
Artilleriepanzer (Python, schwere Kanone, Ketten) in Stellung und beschiessen die Stadt grossraeumig (zufaellige Ziele, grosse Streuung).
  - eigener, freier Spielerplatz CITY_ARTY (8): mit niemandem verbuendet, ohne KI - die Panzer gehorchen nur diesem Skript
  - Waffe = die Artillerie-Fassung der schweren Kanone (Cannon375mmMk1_ARTY, Rohr steil, Bogenschuss); nur fuer diesen Spieler
    wird die Reichweite hochgesetzt (Upgrades je Spieler), damit sie von der Klippe weit in die Stadt reicht
  - alle ~20 s: jeder Panzer waehlt einen neuen Zufallspunkt in der Stadt (in Reichweite) und beschiesst ihn (Befehl "Boden beschiessen",
    Engine DORDER_ATTACKGROUND), legt ab und zu eine Feuerpause ein
  - die Stellungen kommen aus stadt_arty_spots.json (von citymap.py geschrieben)
Laeuft nur, wenn die Karte 'Stadt' geladen ist (wird aus cityLifeInit aufgerufen). NACH civilians.py, VOR modsetup.py."""
import sys, os, json

OUT = sys.argv[1]
p = os.path.join(OUT, "multiplay", "script", "rules", "events", "gameinit.js")
s = open(p, encoding="utf-8").read()
if "cityArtyInit" in s:
    print("Stadt-Artillerie: schon vorhanden"); sys.exit(0)
HERE = os.path.dirname(os.path.abspath(__file__))
spots = json.load(open(os.path.join(HERE, "stadt_arty_spots.json")))
assert spots["spots"], "keine Stellungen in stadt_arty_spots.json"
# (17.11. 14:24) auch die Karte "Wueste" hat jetzt einen Klippenring (desertmap.py -> wueste_arty_spots.json)
_wp = os.path.join(HERE, "wueste_arty_spots.json")
wspots = json.load(open(_wp)) if os.path.exists(_wp) else {"center": [0, 0], "city_r": 0, "spots": []}
CFG = {"Stadt": {"center": spots["center"], "r": int(spots["city_r"]), "spots": spots["spots"]},
       "Wueste": {"center": wspots["center"], "r": int(wspots["city_r"]), "spots": wspots["spots"]}}

ANCHOR = '\tqueue("cityLifeSpawn", 2000);\n}'
assert s.count(ANCHOR) == 1, "Anker in cityLifeInit nicht gefunden"
s = s.replace(ANCHOR, '\tqueue("cityLifeSpawn", 2000);\n\ttry { cityArtyInit(); } catch (e) {}\n}', 1)

JS = r'''

// ---- MOD: Belagerungs-Artillerie auf dem Klippenring der Stadtkarte (Wunsch 22) -----------------------------
const CITY_ARTY = 8;                       // freier Spielerplatz: mit niemandem verbuendet, keine KI
const CITY_ARTY_WEAPON = "Cannon375mmMk1_ARTY";
const CITY_ARTY_RANGE = 3600;              // Weltmass (~28 Kacheln): von der Klippe weit in die Stadt
// je Karte: Mitte und Radius des beschossenen Gebiets, Stellungen auf dem Klippenring (Stadt: Stadtgebiet; Wueste: Scav-Siedlung)
const CITY_ARTY_CFG = %(cfg)s;
var __cityArty = { pause: {}, cfg: null };

function cityArtyInit(key)
{
	if (maxPlayers > CITY_ARTY) { return; }
	const cfg = CITY_ARTY_CFG[key || "Stadt"];
	if (!cfg || cfg.spots.length === 0 || __cityArty.cfg !== null) { return; }
	__cityArty.cfg = cfg;
	try { changePlayerColour(CITY_ARTY, 3); } catch (e) {}
	try
	{
		Upgrades[CITY_ARTY].Weapon[CITY_ARTY_WEAPON].MaxRange = CITY_ARTY_RANGE;
		Upgrades[CITY_ARTY].Weapon[CITY_ARTY_WEAPON].ShortRange = CITY_ARTY_RANGE;
	}
	catch (e) {}
	queue("cityArtySpawn", 4000);
}

function cityArtySpawn()
{
	const spots = __cityArty.cfg.spots;
	for (let i = 0; i < spots.length; ++i)
	{
		const s = spots[i];
		try { addDroid(CITY_ARTY, s[0], s[1], "Siege Artillery", "Body11ABT", "tracked01", "", "", CITY_ARTY_WEAPON); } catch (e) {}
	}
	setTimer("cityArtyFire", 20000);
	queue("cityArtyFire", 9000);
}

// Zufallspunkt in der Stadt, den der Panzer erreichen kann (ohne zu fahren)
function cityArtyTarget(d)
{
	const maxT = Math.floor(CITY_ARTY_RANGE * 0.88 / 128);
	for (let t = 0; t < 30; ++t)
	{
		const a = syncRandom(360) * Math.PI / 180;
		const r = 5 + syncRandom(Math.max(1, maxT - 5));
		const x = Math.floor(d.x + r * Math.cos(a)), y = Math.floor(d.y + r * Math.sin(a));
		if (x < 4 || y < 4 || x > mapWidth - 5 || y > mapHeight - 5) { continue; }
		const c = __cityArty.cfg.center, R = __cityArty.cfg.r;
		const cx = x - c[0], cy = y - c[1];
		if (cx * cx + cy * cy > (R - 2) * (R - 2)) { continue; }   // nur ins Ziel-Gebiet (Stadt bzw. Siedlung)
		return [x, y];
	}
	return null;
}

function cityArtyFire()
{
	const list = enumDroid(CITY_ARTY);
	for (let i = 0; i < list.length; ++i)
	{
		const d = list[i];
		const p = __cityArty.pause[d.id] || 0;
		if (p > 0) { __cityArty.pause[d.id] = p - 1; continue; }
		if (syncRandom(100) < 22)
		{
			// Feuerpause (20-60 s): das Bombardement kommt in Wellen, nicht als Dauerfeuer
			__cityArty.pause[d.id] = 1 + syncRandom(3);
			try { orderDroid(d, DORDER_STOP); } catch (e) {}
			continue;
		}
		const tgt = cityArtyTarget(d);
		if (tgt === null) { continue; }
		try { orderDroidLoc(d, DORDER_ATTACKGROUND, tgt[0], tgt[1]); } catch (e) {}
	}
}
''' % {"cfg": json.dumps(CFG)}

s = s.rstrip("\n") + "\n" + JS
open(p, "w", encoding="utf-8").write(s)
print("Klippenring-Artillerie: Stadt %d, Wueste %d Stellungen" % (len(spots["spots"]), len(wspots["spots"])))
