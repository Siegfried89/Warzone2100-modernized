"""outpostdepots.py OUT - Wunsch 17.11. 15:46 (Punkt 18): "Munitionsdepots automatisch an die Aussenposten der Scav-Karten setzen? ja."
Haengt an script/modsetup.js eine Funktion modOutpostDepots() und ruft sie in modSetupWorld() auf: zu Spielbeginn bekommt jeder
Scav-Aussenposten (A0BaBaOutpost*), der auf der Karte steht, ein fertiges Munitionsdepot (A0BaBaAmmoDepot) auf einem freien Feld direkt
daneben (Reihenfolge der Nachbarfelder fest -> auf allen Rechnern gleich). Gilt fuer alle Spielarten (eine Stelle, modsetup.js).
Laeuft NACH modsetup.py.   outpostdepots.py OUT"""
import sys, os

OUT = sys.argv[1]
M = os.path.join(OUT, "script", "modsetup.js")
js = open(M, encoding="utf-8").read()
if "function modOutpostDepots" in js:
    print("Depots an Aussenposten: schon drin"); sys.exit(0)
FUNC = r'''

// ---- MOD (17.11. 15:46): Munitionsdepot neben jedem Scav-Aussenposten der Karte -----------------------------------------------
function modDepotFree(x, y)
{
	try
	{
		if (x < 2 || y < 2 || x >= mapWidth - 2 || y >= mapHeight - 2) { return false; }
		const t = terrainType(x, y);
		if (t === TER_WATER || t === TER_CLIFFFACE) { return false; }
		return enumRange(x * 128 + 64, y * 128 + 64, 90, ALL_PLAYERS, false).length === 0;
	}
	catch (e) { return false; }
}
function modOutpostDepots()
{
	const RING = [[2, 0], [2, 1], [-1, 0], [-1, 1], [0, 2], [1, 2], [0, -1], [1, -1], [2, 2], [-1, -1], [2, -1], [-1, 2]];
	var n = 0;
	for (var p = 0; p < maxPlayers; ++p)
	{
		var list = [];
		try { list = enumStruct(p); } catch (e) { continue; }
		for (var i = 0; i < list.length; ++i)
		{
			const s = list[i];
			if (String(s.name).indexOf("Outpost") < 0 && String(s.id).indexOf("Outpost") < 0) { continue; }
			var near = [];
			try { near = enumRange(s.x * 128 + 64, s.y * 128 + 64, 4 * 128, p, false); } catch (e) { near = []; }
			var has = false;
			for (var k = 0; k < near.length; ++k) { if (near[k].type === STRUCTURE && String(near[k].name).indexOf("Ammo") >= 0) { has = true; break; } }
			if (has) { continue; }
			for (var r = 0; r < RING.length; ++r)
			{
				const x = s.x + RING[r][0], y = s.y + RING[r][1];
				if (!modDepotFree(x, y)) { continue; }
				try { if (addStructure("A0BaBaAmmoDepot", p, x * 128 + 64, y * 128 + 64)) { ++n; break; } } catch (e) {}
			}
		}
	}
	if (n > 0) { debug("MOD: Munitionsdepots an Aussenposten gesetzt: " + n); }
}
'''
js = js.replace("function modSetupWorld()\n{\n", "function modSetupWorld()\n{\n\ttry { modOutpostDepots(); } catch (e) {}\n", 1)
assert "modOutpostDepots();" in js, "modSetupWorld nicht gefunden"
js = js.rstrip("\n") + FUNC
open(M, "w", encoding="utf-8").write(js)
print("Depots an Aussenposten: modOutpostDepots() in modSetupWorld")
