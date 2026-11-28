"""Scav-Karte 3 'Wueste': Missionsskript mit der Missions-Bibliothek (mfmission.js). Laeuft nur, wenn die Karte 'Wueste' geladen ist (mapName enthaelt 'Wueste').
Ablauf (Spieler 0 = Scavenger/Mensch, Spieler 1 = New Paradigm/KI):
  1. 4 Oelbohrtuerme bauen          2. Siedlung am Hang 90 s halten (>= 3 Einheiten)
  3. 4 Einfaelle von New Paradigm am Tor ueberstehen (4 min; Einheiten kommen aus dem Skript)
  4. Tor im Osten mit 4 Einheiten erreichen -> RECHTE HAELFTE WIRD FREIGESCHALTET (setScrollLimits)
  5. New Paradigm-Festung zerstoeren (alles von Spieler 1)      Nebenziel: Rico (Held) zum Tor bringen (Belohnung Energie + Erfahrung)
wueste.py OUT   -> haengt Funktionen an OUT/multiplay/script/rules/events/gameinit.js an und ruft sie am Ende von eventGameInit auf (nach cityLifeInit)."""
import sys, os

OUT = sys.argv[1]
p = os.path.join(OUT, "multiplay", "script", "rules", "events", "gameinit.js")
s = open(p, encoding="utf-8").read()
if "wuesteInit" in s:
    print("Wueste: schon vorhanden"); sys.exit(0)
assert os.path.exists(os.path.join(OUT, "script", "mfmission.js")), "script/mfmission.js fehlt (bu2.sh kopiert es vor clean.py; wueste.py danach starten oder Datei vorher kopieren)"

ANCHOR = "\ttry { cityLifeInit(); } catch (e) {}"
assert s.count(ANCHOR) == 1, "Anker cityLifeInit nicht eindeutig"
s = s.replace(ANCHOR, ANCHOR + "\n\ttry { wuesteInit(); } catch (e) {}")

JS = r'''

// ---- MOD: Scav-Karte 3 "Wueste" (Mission mit der Missions-Bibliothek) ------------------------------------
include("script/mfmission.js");

var __wue = { on: false, unlocked: false, waves: 0 };
const WUE_WEST_LIMIT = 124;        // Kacheln: die rechte Haelfte (x >= 124) ist am Anfang gesperrt
const WUE_RAIDS = [
	{ at: 40,  units: [["Body4ABT", "HalfTrack", "MG3Mk1"], ["Body4ABT", "HalfTrack", "MG3Mk1"], ["Body4ABT", "HalfTrack", "Rocket-LtA-T"], ["Body4ABT", "wheeled01", "Rocket-Pod"]] },
	{ at: 100, units: [["Body4ABT", "HalfTrack", "MG3Mk1"], ["Body4ABT", "HalfTrack", "Cannon1Mk1"], ["Body4ABT", "HalfTrack", "Rocket-LtA-T"], ["Body8MBT", "HalfTrack", "Cannon1Mk1"], ["Body4ABT", "HalfTrack", "Rocket-MRL"], ["Body4ABT", "wheeled01", "Rocket-Pod"]] },
	{ at: 160, units: [["Body8MBT", "HalfTrack", "Cannon2A-TMk1"], ["Body8MBT", "HalfTrack", "Cannon2A-TMk1"], ["Body8MBT", "HalfTrack", "Mortar1Mk1"], ["Body4ABT", "HalfTrack", "MG3Mk1"], ["Body4ABT", "HalfTrack", "Rocket-LtA-T"], ["Body4ABT", "HalfTrack", "Rocket-LtA-T"]] },
	{ at: 215, units: [["Body8MBT", "tracked01", "Cannon2A-TMk1"], ["Body8MBT", "tracked01", "Cannon2A-TMk1"], ["Body8MBT", "HalfTrack", "Rocket-BB"], ["Body8MBT", "HalfTrack", "Mortar1Mk1"], ["Body4ABT", "HalfTrack", "MG3Mk1"], ["Body4ABT", "HalfTrack", "MG3Mk1"], ["Body4ABT", "HalfTrack", "Rocket-MRL"], ["Body4ABT", "wheeled01", "Rocket-Pod"]] }
];

function wuesteRaid(raid)
{
	if (enumStruct(1).length === 0) { return; }          // nur, wenn New Paradigm (Spieler 1) ueberhaupt noch existiert
	for (let i = 0; i < raid.units.length; i++)
	{
		const u = raid.units[i];
		const d = addDroid(1, 119 + (i % 3), 124 + Math.floor(i / 3) * 2, "NP raider", u[0], u[1], "", "", u[2]);
		if (d) { orderDroidLoc(d, DORDER_SCOUT, 36, 190); }
	}
	console("WARNING: New Paradigm raiders are coming through the gate!");
}

function wuesteTick()
{
	if (!__mf.started || __mf.finished) { return; }
	const raid = __mfFind(__mf.primary, "raid");
	if (raid !== null && raid.state === "active")
	{
		const t = __mfSecs(gameTime - raid.startedAt);
		while (__wue.waves < WUE_RAIDS.length && t >= WUE_RAIDS[__wue.waves].at)
		{
			wuesteRaid(WUE_RAIDS[__wue.waves]);
			__wue.waves++;
		}
	}
	const gate = __mfFind(__mf.primary, "gate");
	if (!__wue.unlocked && gate !== null && (gate.state === "active" || gate.state === "done"))
	{
		__wue.unlocked = true;
		setScrollLimits(0, 0, mapWidth, mapHeight);
		console("The way to the east is open. The desert of New Paradigm lies ahead.");
	}
}

function wuesteInit()
{
	if (typeof mapName !== "string" || mapName.indexOf("Wueste") < 0 || mapName.indexOf("LeereWueste") >= 0) { return; }   // (26.11.) nicht auf der leeren Bau-Karte
	if (__wue.on) { return; }
	__wue.on = true;
	try { cityArtyInit("Wueste"); } catch (e) {}   // (17.11.) Belagerungs-Artillerie auf dem Klippenring um die Siedlung
	setScrollLimits(0, 0, WUE_WEST_LIMIT, mapHeight);
	mfSetup({ player: 0, timeBonus: { par: 2400, power: 800 } });
	mfHero("rico", "heroRico", { name: "Rico", title: "Cpl.", experience: 300, mustSurvive: false });
	mfObjectives({
		primary: [
			{ id: "oil",      text: "Build four oil derricks", type: "structures", stat: "A0ResourceExtractor", count: 4, reward: { power: 300 } },
			{ id: "hill",     text: "Hold the hill settlement with at least three units", type: "hold", area: "hillHold", seconds: 90, minUnits: 3 },
			{ id: "raid",     text: "Survive the New Paradigm raids", type: "survive", seconds: 240 },
			{ id: "gate",     text: "Bring four units to the eastern gate", type: "reach", area: "eastGate", count: 4, reward: { power: 400 } },
			{ id: "fortress", text: "Destroy the New Paradigm fortress", type: "destroyAll", player: 1 }
		],
		secondary: [
			{ id: "rico", text: "Bring Cpl. Rico to the eastern gate", type: "heroReach", hero: "rico", area: "eastGate", after: "raid", reward: { power: 250, exp: 200, hero: "rico" } }
		]
	});
	setTimer("wuesteTick", 2000);
	console("SCAV MISSION: break out of the western desert and destroy New Paradigm.");
}
'''
s += JS
open(p, "w", encoding="utf-8").write(s)
print("Wueste: Missionsskript angehaengt")
