// MOD (04.12., Gesamtliste E3): Zufallskarten-Generator - Rockies, 2 Spieler, 144x144. Erzeugt aus genmaps.py (Grundlage 6c-Entropy).
'use strict';

var mapWidth = 144, mapHeight = 144; //map size (works better if it's a square)
var players = 2; //number of players (excl. scavs)
var richness = 3; //how much oil is in the map, must be >=1
var playerPositioningYStrictness = 0; //higher = player positioning more predictable (vertically). Values too high may cause generation to freeze. 0 = completely random
var trucksPerPlayer = 2; //number of starting trucks for each player, must be >=1
var minFieldSize = 10; //size of smallest areas of terrain
var targetFieldSize = 750; //target size of generated areas of terrain
var maxDifference = 192; //max height difference between connectable areas of terrain
var playerPositioningIters = 400; //how many times we should try to find better positions for the players during map generation. Higher values cause longer generation times. Must be >=1
var decorationMode = 1; //0 = no decorations, 1 = decorate everything except near structures, 2 = decorate everything
var decorationDensity = 0.006; //how much decoration we want in the map. Must be >=0
var decorationFreeRange = 5; //when decorationMode is set to 1, this determines the range around structures that should be free of decorations
var minReachable = 0.82; //how much of the map should be reachable by tanks to be considered acceptable
var noCraters = false; //if set to true, oils will not have a crater texture under them, that way you can't know where they are until they're within sensor range

var mapSize = mapWidth*mapHeight;
var START_EDGE = 24; // MOD (04.12.): Abstand der Startbasen zum Kartenrand

var verbose = false;


// Divides map into small regions, giving the centre-of-mass of each region and a matrix saying the size of the border between pairs of regions.
function genFields() {
	var fields = [];
	var fieldSizes = [];
	for (var i = 0; i < mapSize; ++i) {
		fields[i] = i;
		fieldSizes[i] = 1;
	}
	function rep(i) {
		var r = i;
		while (fields[r] != r) {
			r = fields[r];
		}
		while (i != r) {
			var j = i;
			i = fields[i];
			fields[j] = r;
		}
		return r;
	}
	function merge(i, j) {
		var ri = rep(i), rj = rep(j);
		if (ri != rj && (fieldSizes[ri] + fieldSizes[rj] < targetFieldSize || fieldSizes[ri] < minFieldSize || fieldSizes[rj] < minFieldSize)) {
			fields[rj] = ri;
			fieldSizes[ri] += fieldSizes[rj];
		}
	}
	var edges = [];
	for (var y = 0; y < mapHeight - 1; ++y) {
		for (var x = 0; x < mapWidth; ++x) {
			edges.push(x << 8 | y);
		}
	}
	for (var y = 0; y < mapHeight; ++y) {
		for (var x = 0; x < mapWidth - 1; ++x) {
			edges.push(0x10000 | x << 8 | y);
		}
	}
	for (var i = edges.length; i > 0; --i) {
		var j = gameRand(i);
		var e = edges[j];
		edges[j] = edges[i - 1];
		var h = !!(e & 0x10000);
		var x = (e >> 8) & 0xff, y = e & 0xff;
		var x2 = h? x + 1 : x, y2 = h? y : y + 1;
		merge(mapWidth*y + x, mapWidth*y2 + x2);
	}

	var regionCount = 0;
	var regions = {};
	var avg = [];
	var simpleFields = [];
	for (var y = 0; y < mapHeight; ++y) {
		for (var x = 0; x < mapWidth; ++x) {
			var i = mapWidth*y + x;
			var ri = rep(i);
			var reg = regions[ri];
			if (reg === undefined) {
				reg = regions[ri] = regionCount++;
				avg[reg] = [0, 0, 0];
			}
			simpleFields[i] = reg;
			avg[reg][0] += x;
			avg[reg][1] += y;
			avg[reg][2] += 1;
		}
	}
	var count = avg.length;
	for (var i = 0; i < count; ++i) {
		var sumX = avg[i][0], sumY = avg[i][1], sum = avg[i][2];
		avg[i] = [sumX/sum, sumY/sum, sum];
	}

	// Initialise connectivity matrix between regions with 0.
	var connectivityMatrix = [];
	for (var j = 0; j < count; ++j) {
		var row = [];
		for (var i = 0; i < count; ++i) {
			row.push(0);
		}
		connectivityMatrix.push(row);
	}

	for (var y = 0; y < mapHeight - 1; ++y) {
		for (var x = 0; x < mapWidth; ++x) {
			var i = mapWidth*y + x, j = i + mapWidth;
			var regi = simpleFields[i], regj = simpleFields[j];
			++connectivityMatrix[regi][regj];
			++connectivityMatrix[regj][regi];
		}
	}
	for (var y = 0; y < mapHeight; ++y) {
		for (var x = 0; x < mapWidth - 1; ++x) {
			var i = mapWidth*y + x, j = i + 1;
			var regi = simpleFields[i], regj = simpleFields[j];
			++connectivityMatrix[regi][regj];
			++connectivityMatrix[regj][regi];
		}
	}

	if (verbose) log('Field count = ' + count);

	return {region: simpleFields, count: count, avg: avg, con: connectivityMatrix};
}

//var ttyp = [[0,1,25,34,35,38,74,89],[8,20,27,28,36,49,50,51,52,53,72],[2,3,4,5,6,7,11,21,58,80,81,82,83,84,85,86,87,88],[],[39],[40,43,57],[13,19,22,37,59,60,79],[14,15,16,17,31,32,33],[9,18,29,30,42,44,45,46,54,61,63,68,69,71,76,77,78],[55,56,62],[64,65,70,73,75],[10,12,23,24,26,41,47,48,66,67]];

var TERRAIN0 = [19,22];  // Tiles.
var TERRAIN1 = [40,57,40,57,40,57,40,57,40,57,40, 43];  // Dirt or rocks or something, with occasional white spots.
var TERRAIN2 = [39,39,39,39,39,39,39,39,39,39,39,39,39,39,39, 55];  // Maybe rock or something, with an occasional green spot.
var TERRAIN3 = [2,4,5,7];  // More rocks or dirt or something.
var TERRAIN4 = [3,3,3,3,3,3,3,3,3, 2,21];  // Grass with occasional tiles or dirt.
//var TERRAIN5 = [82];  // White rocks. Broken, apparently sometimes randomly renders as complete black if starting the game a few times! All textures from 80 up seem broken.
var TERRAIN5 = [20,21,20,21, 3];  // Mixture of tiles, dirt and some grass.
var TERRAIN6 = [20,36,49,52,53,20,36,49,52,53,20,36,49,52,53,20,36,49,52,53, 8,27,28,50,51,72];  // Dirt with occasional rocks or tracks or white spots.
var TERRAIN7 = [0,25,0,25,0,25,0,25,0,25,0,25,0,25,0,25, 1,34,74];  // Grass with some dirt and spots.
var TERRAIN8 = [64,65,70,64,65,70,64,65,70,64,65,70,64,65,70, 73,75];  // Snow with occasional grass/dirt showing through.
TERRAIN8.isSnow = true;
var TERRAIN9 = [10,12,23,24,26,41,48,66,10,12,23,24,26,41,48,66, 47,67];  // Light snow on grass/dirt with spots with less/more snow.
TERRAIN9.isSnow = true;
var WATER = [17];
WATER.isWater = true;
var CLIFFFACE = [30];
CLIFFFACE.isCliff = true;
var SNOWCLIFFFACE = [69];
SNOWCLIFFFACE.isCliff = true;
SNOWCLIFFFACE.isSnow = true;
var textureTypes = [TERRAIN0, TERRAIN1, TERRAIN2, TERRAIN3, TERRAIN4, TERRAIN5, TERRAIN6, TERRAIN7, TERRAIN8, TERRAIN9, WATER, WATER];

// Pick random element of array.
function sample(array) {
	return array[gameRand(array.length)];
}

// Pick randomly rotated texture from array.
function sampleTexture(array) {
	return sample(array) | gameRand()&0xf800;
}

// Assigns each region a texture distribution and a height.
function genRegions(fields) {
	var tries = 0;
	while (true) {  // eslint-disable-line no-constant-condition
		++tries;

		// Assign regions.
		var regions = [];
		for (var i = 0; i < fields.count; ++i) {
			var textureType = textureTypes[gameRand(textureTypes.length)];
			var height = textureType.isWater? 0 : gameRand(440) + 30;
			regions.push({texture: textureType, height: height, avg: fields.avg[i], reachable: false});
		}

		// Check if most of the map is connected (without needing hover), and without needing narrow passages less than 5 tiles wide.
		var visit = [];
		var next = [];
		function queue(i) {  // eslint-disable-line no-inner-declarations
			if (!visit[i] && !regions[i].texture.isWater) {
				visit[i] = true;
				next.push(i);
				regions[i].reachable = true;
			}
		}
		queue(gameRand(fields.count));
		var reachableArea = 0;
		while (next.length) {
			var cur = next;
			next = [];
			for (var n = 0; n < cur.length; ++n) {
				var i = cur[n];
				var iHeight = regions[i].height;
				reachableArea += regions[i].avg[2];
				for (var j = 0; j < fields.count; ++j) {
					if (fields.con[i][j] >= 10 && Math.abs(iHeight - regions[j].height) <= maxDifference) {
						queue(j);
						//log('Connect ' + i + ' → ' + j);
					}
				}
			}
		}

		// Accept region configuration, if it makes at least minReachable% of the map reachable, else retry.
		if (reachableArea/mapSize >= minReachable) {
			if (verbose) log('Region assignment tries = ' + tries + ', reachable area = ' + Math.round((reachableArea/mapSize)*100) + '%');
			return regions;
		}
	}
}

var fields = genFields();
var regions = genRegions(fields);

var texture = [];
var height = [];

// Assign textures and assign a map height which is smooth except through cliffs.
var smoothDirs = [];  // 1, 2, 4, 8 = right, down, left, up
var isCliffOrWater = [];
var isSnow = [];
for (var y = 0; y < mapHeight; ++y) {
	for (var x = 0; x < mapWidth; ++x) {
		var i00 = mapWidth*y + x, i01 = i00 + (x < mapWidth - 1), i10 = i00 + mapWidth*(y < mapHeight - 1), i11 = i01 + i10 - i00;
		var reg00 = regions[fields.region[i00]], reg01 = regions[fields.region[i01]], reg10 = regions[fields.region[i10]], reg11 = regions[fields.region[i11]];
		var minHeight = Math.min(reg00.height, reg01.height, reg10.height, reg11.height);
		var maxHeight = Math.max(reg00.height, reg01.height, reg10.height, reg11.height);
		if (maxHeight - minHeight > maxDifference) {
			// Corners have very different heights, so make tile a cliff.
			var nearSnow = !!(reg00.texture.isSnow || reg01.texture.isSnow || reg10.texture.isSnow || reg11.texture.isSnow);
			texture[i00] = sample(nearSnow? SNOWCLIFFFACE : CLIFFFACE);
			isCliffOrWater[i00] = true;
			isSnow[i00] = nearSnow;
		} else {
			// Pick randomly from the corners to set the tile texture.
			var reg = sample([reg00, reg01, reg10, reg11]);
			texture[i00] = sampleTexture(reg.texture);
			smoothDirs[i00] |= 3;
			smoothDirs[i01] |= 6;
			smoothDirs[i10] |= 9;
			smoothDirs[i11] |= 12;
			isCliffOrWater[i00] = !!reg.texture.isWater;
			isSnow[i00] = !!reg.texture.isSnow;
		}
		height[i00] = reg00.height;
	}
}
for (var y = 0; y < mapHeight; ++y) {
	smoothDirs[mapWidth*y + mapWidth - 1] &= ~1;
}
for (var x = 0; x < mapWidth; ++x) {
	smoothDirs[mapWidth*(mapHeight - 1) + x] &= ~2;
}
function doSmooth(factor) {
	var newHeight = [];
	var bits = [0, 1, 1, 2, 1, 2, 2, 3, 1, 2, 2, 3, 2, 3, 3, 4];
	for (var y = 0; y < mapHeight; ++y) {
		for (var x = 0; x < mapWidth; ++x) {
			var i = mapWidth*y + x;
			var s = smoothDirs[i]|0;
			var n = ((s & 1) && height[i + 1]) + ((s & 2) && height[i + mapWidth]) + ((s & 4) && height[i - 1]) + ((s & 8) && height[i - mapWidth]);
			var d = bits[s];
			newHeight[i] = (factor*height[i] + n)/(factor + d);
		}
	}
	height = newHeight;
}
doSmooth(.125);
doSmooth(.25);
doSmooth(.5);
doSmooth(1);
doSmooth(2);
var RIVER_CHANCE = 65;  // Prozent der Karten mit Fluss

// MOD (Nutzer 06.12. 16:34 "haeufiger Wassermaps, mehr Fluesse ueber die ganzen Maps mit Bruecken"; 07.12. 17:47 "die automatisch
// generierten Fluesse etwas realistischer machen als immer nur die gleiche S Form ... Mal eine U Schlaufe machen.. mal unkonventionelle
// formen... mal Inseln darin... mal Landzungen... etc. kreativ sein."): Fluss von Rand zu Rand als frei gefuehrte Linie (Kurs mit
// wechselnder Kruemmung - kann zurueckschwingen), je Fluss eine Art: Maeander mit U-Schlaufen, kantiger Schluchtfluss (gerade Strecken,
// harte Knicke), breiter Fluss mit Inseln, ruhiger Lauf mit Buchten und Landzungen, Fluss durch einen See, grosser Bogen (kommt und geht
// am selben oder am Nachbarrand); grosser Verlauf ueber Wegpunkte, Breite wechselt entlang des Laufs. Wasserstand entlang des Laufs geglaettet (tiefstes Ufer), Ufer weich auf Wasserhoehe gezogen (keine Klippe am Wasser).
// Querungen: 2-4 Daemme quer zum Lauf (2 Felder breit, in Uferhoehe, an schmalen, geraden, achsparallelen Stellen) - die Engine zeichnet
// darauf Bruecken (modbridge::scanDams).
var isRiver = [];
(function () {
	if (gameRand(100) >= RIVER_CHANCE) { return; }
	var W = mapWidth, H = mapHeight;
	var nRivers = (W >= 150 && gameRand(100) < 45) ? 2 : 1;
	var firstVertical = gameRand(2) === 1;
	function rnd(a, b) { return a + (b - a) * gameRand(10000) / 10000; }
	function wrapAng(a) { while (a > Math.PI) { a -= 2 * Math.PI; } while (a < -Math.PI) { a += 2 * Math.PI; } return a; }
	function sstep(w) { w = Math.max(0, Math.min(1, w)); return w * w * (3 - 2 * w); }
	var STEP = 0.5;
	var BANK = 4;
	for (var r = 0; r < nRivers; ++r) {
		var vertical = r === 0 ? firstVertical : !firstVertical;   // zweiter Fluss quer zum ersten
		var L = vertical ? H : W, Wd = vertical ? W : H;
		// Art: 0 Maeander (U-Schlaufen), 1 kantig (Schlucht), 2 breit mit Inseln, 3 Buchten + Landzungen, 4 durch einen See,
		// 5 grosser Bogen (kommt und geht am selben oder am Nachbarrand)
		var style = gameRand(6);
		// Lauf in (a = quer, b = laengs) - am Ende in Kartenkoordinaten; Wegpunkte geben den grossen Verlauf vor
		var a = Wd * (0.25 + gameRand(50) / 100), b = -1;
		var wps = [];
		if (style === 5) {
			var sideDir = a < Wd / 2 ? 1 : -1;
			var deep = L * rnd(0.5, 0.72);
			wps.push([a + sideDir * Wd * 0.08, deep * 0.75], [a + sideDir * Wd * 0.25, deep], [a + sideDir * Wd * 0.42, deep * 0.8]);
			if (gameRand(2)) { wps.push([a + sideDir * Wd * 0.5, -3]); }                      // zurueck zum selben Rand
			else { wps.push([sideDir > 0 ? Wd + 3 : -3, deep * rnd(0.3, 0.6)]); }            // hinaus am Nachbarrand
		} else {
			var nW = 1 + gameRand(2);
			for (var q = 1; q <= nW; ++q) { wps.push([Wd * (0.2 + gameRand(60) / 100), L * q / (nW + 1)]); }
			wps.push([Wd * (0.25 + gameRand(50) / 100), L + 3]);
		}
		var wpi = 0;
		var head = 0;
		var pts = [];
		// Kurs relativ zur Richtung zum Wegpunkt: Kinoshita-Kurve (natuerliche Maeander - U- und Omega-Schlaufen ab etwa 1,5 rad), ihre
		// Staerke und Wellenlaenge schwanken entlang des Laufs (ruhige Strecken wechseln mit Schlaufen); kantig: gerade Strecken mit Knicken
		var th0 = style === 0 ? rnd(1.5, 2.0) : (style === 1 ? 0 : rnd(0.45, 0.95));
		var lam = style === 0 ? rnd(34, 56) : rnd(30, 50);           // Wellenlaenge entlang des Laufs (Felder)
		var Js = rnd(-0.03, 0.03), Jf = rnd(0.0, 0.04);              // Schiefe, Abflachung
		var envPh = rnd(0, 6.28), envF = rnd(0.005, 0.012);         // An- und Abschwellen
		var phase = rnd(0, 6.28), sLen = 0, lamJit = rnd(0, 6.28);
		var seg = 0, segPhi = 0, phi = 0;
		var maxSteps = Math.round(L * 8 / STEP);
		for (var k = 0; k < maxSteps; ++k) {
			pts.push([a, b]);
			var wp = wps[wpi];
			if (wpi < wps.length - 1 && Math.abs(a - wp[0]) + Math.abs(b - wp[1]) < 8) { ++wpi; wp = wps[wpi]; }
			if (wpi === wps.length - 1 && (a < -1 || a > Wd || b < -2 || b > L + 1) && k > 20) { break; }
			var beta = Math.atan2(wp[0] - a, wp[1] - b);                 // zum Wegpunkt (0 = laengs)
			if (wpi < wps.length - 1 || (wp[0] > 0 && wp[0] < Wd)) {
				if (a < 7) { beta += 0.08 * (7 - a); }
				if (a > Wd - 8) { beta -= 0.08 * (a - (Wd - 8)); }
			}
			var target;
			if (style === 1) {
				if (seg <= 0) {
					seg = rnd(4, 13);
					var np = rnd(-1.05, 1.05);
					if (Math.abs(np - segPhi) < 0.5) { np = segPhi + (np >= segPhi ? 0.5 : -0.5); }
					segPhi = Math.max(-1.1, Math.min(1.1, np));
				}
				seg -= STEP;
				phi += Math.max(-0.45, Math.min(0.45, segPhi - phi));      // harter Knick auf gut einem Feld
				target = phi;
			} else {
				var env = 0.55 + 0.45 * Math.sin(envPh + sLen * envF * 2 * Math.PI);
				var t0 = th0 * (style === 0 ? 0.35 + 0.65 * env : env);
				phase += 2 * Math.PI * STEP / (lam * (1 + 0.3 * Math.sin(lamJit + sLen * 0.021)));
				target = t0 * Math.sin(phase) + t0 * t0 * t0 * (Js * Math.sin(3 * phase) - Jf * Math.cos(3 * phase));
			}
			var hd = wrapAng(beta + target);
			// Abstand zu frueheren Teilen des Laufs (Sicherheit gegen ineinander laufende Schlaufen)
			for (var j = 0; j < pts.length - Math.round(16 / STEP); j += 2) {
				var dx = a - pts[j][0], dy = b - pts[j][1];
				var dd = dx * dx + dy * dy;
				if (dd < 64) {
					var away = Math.atan2(dx, dy);
					hd = wrapAng(hd + 0.35 * (1 - Math.sqrt(dd) / 8) * (wrapAng(away - hd) > 0 ? 1 : -1));
				}
			}
			head = hd;
			a += Math.sin(head) * STEP;
			b += Math.cos(head) * STEP;
			sLen += STEP;
		}
		var N = pts.length;
		if (N < 4) { continue; }
		// Breite entlang des Laufs: wechselnd, je Art; Inseln/Buchten/See verbreitern ortsweise
		// mindestens gut 3 Felder Wasser: schmaler zeichnet die Engine Landbruecken zwischen einzelnen Becken (Ufer-Eckhoehen ueber Wasser)
		var base = style === 2 ? rnd(2.0, 2.5) : (style === 1 ? rnd(1.65, 1.9) : rnd(1.7, 2.2));
		var wph = rnd(0, 6.28), wf = rnd(0.04, 0.09);
		var half = [];
		for (var k = 0; k < N; ++k) { half[k] = Math.max(1.6, base * (1 + 0.2 * Math.sin(wph + k * STEP * wf * 2 * Math.PI))); }
		// Richtung je Punkt (geglaettet)
		var dir = [];
		for (var k = 0; k < N; ++k) {
			var k0 = Math.max(0, k - 4), k1 = Math.min(N - 1, k + 4);
			var ddx = pts[k1][0] - pts[k0][0], ddy = pts[k1][1] - pts[k0][1], dl = Math.sqrt(ddx * ddx + ddy * ddy) || 1;
			dir[k] = [ddx / dl, ddy / dl];
		}
		// Besonderheiten entlang des Laufs (nicht an den Raendern)
		var islands = [], lakes = [], tongues = [];   // Insel: Mitte, Laengs-/Querhalbachse, Richtung; See: Mitte, Radius; Zunge: Kapsel
		var feat = function (from, to) { return Math.round(N * from + gameRand(Math.max(1, Math.round(N * (to - from))))); };
		if (style === 2) {
			var nI = 1 + gameRand(3);
			for (var q = 0; q < nI; ++q) {
				var c = feat(0.15 + 0.7 * q / nI, 0.15 + 0.7 * (q + 1) / nI);
				var len = rnd(7, 13);
				for (var k = 0; k < N; ++k) {
					var t = Math.abs(k - c) * STEP / len;
					if (t < 1.4) { half[k] = Math.max(half[k], half[k] + (rnd(3.2, 3.4) - half[k]) * sstep(1.4 - t)); }
				}
				islands.push({p: pts[c], d: dir[c], la: len * 0.75, qa: Math.max(0.9, half[c] - 1.8)});
			}
		}
		if (style === 3 || (style === 0 && gameRand(2))) {
			var nB = style === 3 ? 1 + gameRand(2) : 1;
			for (var q = 0; q < nB; ++q) {
				var c = feat(0.2 + 0.6 * q / nB, 0.2 + 0.6 * (q + 1) / nB);
				var side = gameRand(2) ? 1 : -1;
				var nx = -dir[c][1] * side, ny = dir[c][0] * side;   // quer zum Lauf (a, b)
				var R = rnd(5, 7.5);
				var cx = pts[c][0] + nx * (half[c] + R * 0.55), cy = pts[c][1] + ny * (half[c] + R * 0.55);
				lakes.push({x: cx, y: cy, r: R, p1: rnd(0, 6.28), p2: rnd(0, 6.28)});
				// Landzunge: vom fernen Ufer der Bucht schraeg in die Bucht hinein
				var tAng = rnd(-0.7, 0.7);
				var tx = Math.cos(tAng) * -nx - Math.sin(tAng) * -ny, ty = Math.sin(tAng) * -nx + Math.cos(tAng) * -ny;
				var sx = cx + nx * R * 1.05, sy = cy + ny * R * 1.05;
				tongues.push({x0: sx, y0: sy, x1: sx + tx * R * 1.45, y1: sy + ty * R * 1.45, w: rnd(1.1, 1.6)});
			}
		}
		if (style === 4) {
			var c = feat(0.3, 0.7);
			var R = rnd(5.5, 8);
			lakes.push({x: pts[c][0] + rnd(-1.5, 1.5), y: pts[c][1], r: R, p1: rnd(0, 6.28), p2: rnd(0, 6.28)});
			if (gameRand(2)) { islands.push({p: [pts[c][0] + rnd(-1, 1), pts[c][1] + rnd(-1, 1)], d: dir[c], la: R * 0.38, qa: R * 0.28}); }
		}
		// auf die Karte: je Feld naechster Laufpunkt (Abstand, Index)
		var dist = [], near = [];
		var tileIdx = function (aa, bb) { return vertical ? W * bb + aa : W * aa + bb; };
		var maxR = 4 + BANK + 9;
		for (var k = 0; k < N; ++k) {
			var pr = half[k] + BANK + 1;
			for (var qb = Math.floor(pts[k][1] - pr); qb <= Math.ceil(pts[k][1] + pr); ++qb) {
				if (qb < 0 || qb >= L) { continue; }
				for (var qa = Math.floor(pts[k][0] - pr); qa <= Math.ceil(pts[k][0] + pr); ++qa) {
					if (qa < 1 || qa >= Wd - 1) { continue; }
					var dA = qa + 0.5 - pts[k][0], dB = qb + 0.5 - pts[k][1];
					var d = Math.sqrt(dA * dA + dB * dB) - half[k];   // < 0 = im Wasser
					var i = tileIdx(qa, qb);
					if (dist[i] === undefined || d < dist[i]) { dist[i] = d; near[i] = k; }
				}
			}
		}
		// Seen/Buchten: Abstand zum Rand (negativ innen), Inseln/Zungen: Land
		var applyShape = function (fn, reach) {
			for (var qb = 0; qb < L; ++qb) {
				for (var qa = 1; qa < Wd - 1; ++qa) {
					var d = fn(qa + 0.5, qb + 0.5);
					if (d === null || d > reach) { continue; }
					var i = tileIdx(qa, qb);
					if (dist[i] === undefined || d < dist[i]) {
						dist[i] = d;
						if (near[i] === undefined) {
							// naechster Laufpunkt fuer den Wasserstand
							var best = 0, bd = 1e9;
							for (var k = 0; k < N; k += 2) { var ex = qa + 0.5 - pts[k][0], ey = qb + 0.5 - pts[k][1], e = ex * ex + ey * ey; if (e < bd) { bd = e; best = k; } }
							near[i] = best;
						}
					}
				}
			}
		};
		for (var q = 0; q < lakes.length; ++q) {
			(function (lk) {
				applyShape(function (x, y) {
					var dx = x - lk.x, dy = y - lk.y, an = Math.atan2(dy, dx);
					return Math.sqrt(dx * dx + dy * dy) - lk.r * (1 + 0.22 * Math.sin(3 * an + lk.p1) + 0.12 * Math.sin(5 * an + lk.p2));
				}, BANK + 1);
			})(lakes[q]);
		}
		var land = [];   // Insel/Zunge: Feld wird Land (Wert = Abstand zum Rand, negativ innen)
		var landShape = function (fn) {
			for (var qb = 0; qb < L; ++qb) {
				for (var qa = 1; qa < Wd - 1; ++qa) {
					var d = fn(qa + 0.5, qb + 0.5);
					if (d < 0) { var i = tileIdx(qa, qb); land[i] = Math.min(land[i] === undefined ? 0 : land[i], d); }
				}
			}
		};
		for (var q = 0; q < islands.length; ++q) {
			(function (is) {
				landShape(function (x, y) {
					var dx = x - is.p[0], dy = y - is.p[1];
					var u = dx * is.d[0] + dy * is.d[1], v = -dx * is.d[1] + dy * is.d[0];
					return Math.sqrt((u / is.la) * (u / is.la) + (v / is.qa) * (v / is.qa)) - 1;
				});
			})(islands[q]);
		}
		for (var q = 0; q < tongues.length; ++q) {
			(function (tg) {
				landShape(function (x, y) {
					var vx = tg.x1 - tg.x0, vy = tg.y1 - tg.y0, vl = vx * vx + vy * vy;
					var t = Math.max(0, Math.min(1, ((x - tg.x0) * vx + (y - tg.y0) * vy) / vl));
					var px = tg.x0 + vx * t - x, py = tg.y0 + vy * t - y;
					var wdt = tg.w * (1.25 - 0.5 * t);           // zur Spitze schmaler
					return Math.sqrt(px * px + py * py) / wdt - 1;
				});
			})(tongues[q]);
		}
		// Wasserstand je Laufpunkt: tiefstes Feld im Wasser und gleich daneben, laengs geglaettet
		var lvl = [];
		for (var k = 0; k < N; ++k) { lvl[k] = 1e9; }
		for (var i in dist) {
			if (dist[i] <= 1 && near[i] !== undefined) { lvl[near[i]] = Math.min(lvl[near[i]], height[i]); }
		}
		var last = 1e9;
		for (var k = 0; k < N; ++k) { if (lvl[k] >= 1e9) { lvl[k] = last; } else { last = lvl[k]; } }
		for (var k = N - 1; k >= 0; --k) { if (lvl[k] >= 1e9) { lvl[k] = (k + 1 < N ? lvl[k + 1] : 0); } }
		for (var pass = 0; pass < 12; ++pass) {
			var nl = [];
			for (var k = 0; k < N; ++k) { nl[k] = (lvl[Math.max(0, k - 2)] + lvl[Math.max(0, k - 1)] * 2 + lvl[k] * 2 + lvl[Math.min(N - 1, k + 1)] * 2 + lvl[Math.min(N - 1, k + 2)]) / 8; }
			lvl = nl;
		}
		// Querungen: schmale, gerade Stellen, deren Lauf fast achsparallel ist; Damm quer dazu, 2 Felder breit
		var nCross = 2 + (L >= 120 ? 1 : 0) + (L >= 170 ? 1 : 0);
		var cross = [];   // Felder des Damms
		var tried = 0;
		var taken = function (k) { for (var c = 0; c < cross.length; ++c) { if (Math.abs(cross[c].k - k) < N / (nCross + 2)) { return true; } } return false; };
		while (cross.length < nCross && tried < 80) {
			++tried;
			var k = Math.round(N * (0.12 + 0.76 * gameRand(1000) / 1000));
			if (taken(k) || half[k] > 2.6) { continue; }
			var dA = dir[k][0], dB = dir[k][1];
			var alongB = Math.abs(dB) > 0.9, alongA = Math.abs(dA) > 0.9;   // Lauf fast laengs (b) oder fast quer (a)
			if (!alongA && !alongB) { continue; }
			// Damm laeuft quer zum Lauf: entlang a, wenn der Lauf laengs (b) geht
			var qa0 = Math.floor(pts[k][0]), qb0 = Math.floor(pts[k][1]);
			var ok = true, rows = [];
			for (var rr = 0; rr < 2 && ok; ++rr) {
				var cells = [];
				var sa = alongB ? 0 : 1, sb = alongB ? 1 : 0;      // Schritt quer zur Dammrichtung (= laengs des Laufs)
				var ra = qa0 + sa * rr, rb = qb0 + sb * rr;
				var da = alongB ? 1 : 0, db = alongB ? 0 : 1;      // Dammrichtung
				var isW = function (aa, bb) { if (aa < 1 || aa >= Wd - 1 || bb < 0 || bb >= L) { return false; } var ii = tileIdx(aa, bb); return dist[ii] !== undefined && dist[ii] <= 0 && !(land[ii] < 0); };
				if (!isW(ra, rb)) { ok = false; break; }
				var lo = 0, hi = 0;
				while (lo < 10 && isW(ra - da * (lo + 1), rb - db * (lo + 1))) { ++lo; }
				while (hi < 10 && isW(ra + da * (hi + 1), rb + db * (hi + 1))) { ++hi; }
				var n = lo + hi + 1;
				if (n < 2 || n > 9) { ok = false; break; }
				for (var s = -lo; s <= hi; ++s) { cells.push(tileIdx(ra + da * s, rb + db * s)); }
				cells.lo = lo;
				rows.push(cells);
			}
			// beide Reihen gleich lang und buendig - sonst erkennt die Engine zwei schmale statt einer breiten Bruecke
			if (!ok || rows.length < 2 || rows[0].length !== rows[1].length || rows[0].lo !== rows[1].lo) { continue; }
			// nicht dort, wo eine Schlaufe naeher als 8 Felder ist (Damm koennte zwei Laufteile beruehren)
			var foreign = false;
			for (var c = 0; c < rows[0].length && !foreign; ++c) { var nk = near[rows[0][c]]; if (Math.abs(nk - k) > 30) { foreign = true; } }
			if (foreign) { continue; }
			cross.push({k: k, cells: rows[0].concat(rows[1])});
		}
		var isDam = [];
		for (var c = 0; c < cross.length; ++c) { for (var q = 0; q < cross[c].cells.length; ++q) { isDam[cross[c].cells[q]] = true; } }
		// schreiben: Wasser, Land in Inseln/Zungen, Daemme, Ufer
		var wl = [];   // Wasserstand je Wasserfeld (danach unter Nachbarn geglaettet - Schlaufen haben sonst Stufen)
		for (var i in dist) {
			i = +i;
			var k = near[i] === undefined ? 0 : near[i];
			var lv = lvl[k];
			var d = dist[i];
			var isLand = land[i] < 0;
			if (d <= 0 && !isLand) {
				if (isDam[i]) {
					height[i] = lv + 24;
					texture[i] = sampleTexture(TERRAIN5);
					isCliffOrWater[i] = false;
					isRiver[i] = 2;
				} else {
					wl[i] = lv;
					texture[i] = sampleTexture(WATER);
					isCliffOrWater[i] = true;
					isRiver[i] = 1;
				}
			} else if (!isRiver[i]) {
				var deck = lv + 24;
				var w = isLand ? 1 : sstep(1 - d / BANK);
				if (isLand) {
					// Insel/Zunge: flach knapp ueber dem Wasser, Kiesel am Rand, innen Boden
					height[i] = deck + Math.min(40, -land[i] * 30);
					texture[i] = sampleTexture(land[i] > -0.35 ? TERRAIN5 : TERRAIN1);
					isCliffOrWater[i] = true;   // wie Wasser behandelt: keine Startbasis, kein Oel auf Inseln (von Panzern unerreichbar)
					isRiver[i] = 3;
					continue;
				}
				if (height[i] > deck) { height[i] = height[i] * (1 - w * 0.85) + deck * w * 0.85; }
				if (w > 0.5 && texture[i] !== undefined && isCliffOrWater[i]) {
					// Klippen am Ufer werden zu Boden (der Hang ist jetzt sanft)
					var reg = regions[fields.region[i]];
					texture[i] = sampleTexture(reg.texture.isWater || reg.texture.isCliff ? TERRAIN1 : reg.texture);
					isCliffOrWater[i] = !!reg.texture.isWater;
				}
			}
		}
		for (var pass = 0; pass < 3; ++pass) {
			var nw = [];
			for (var i in wl) {
				i = +i;
				var s = wl[i] * 2, n = 2;
				var nb = [i - 1, i + 1, i - W, i + W];
				for (var q = 0; q < 4; ++q) { if (wl[nb[q]] !== undefined) { s += wl[nb[q]]; ++n; } }
				nw[i] = s / n;
			}
			wl = nw;
		}
		for (var i in wl) { height[+i] = wl[i]; }
	}
})();

// Mark tiles occupied, if structures shouldn't be placed on them.
function makeOccupied() {
	var occupied = [];
	for (var y = 0; y < mapHeight; ++y) {
		for (var x = 0; x < mapWidth; ++x) {
			var i00 = mapWidth*y + x, i01 = i00 + 1, i10 = i00 + mapWidth, i11 = i01 + i10 - i00;
			if (x < 3 || x >= mapWidth - 3 || y < 3 || y >= mapWidth - 3) {
				occupied[i00] = 2;
				continue;
			}
			var minHeight = Math.min(height[i00], height[i01], height[i10], height[i11]);
			var maxHeight = Math.max(height[i00], height[i01], height[i10], height[i11]);
			occupied[i00] = maxHeight - minHeight > 16 || isCliffOrWater[i00]? 2 : 0;
		}
	}
	return occupied;
}

var occupied;

// Find if a structure can be placed at [x, y], and if so, mark it occupied and return the location in world coords.
function placeAt(x, y, w, h, pad) {
	if (x < 0 || x >= mapWidth || y < 0 || y >= mapHeight) {
		return null;
	}
	for (var t = y - h/2; t < y + h/2; ++t) {
		for (var s = x - w/2; s < x + w/2; ++s) {
			if (occupied[mapWidth*t + s]) {
				return null;
			}
		}
	}
	if (pad) {
		for (var t = y - h/2; t < y + h/2; ++t) {
			if (occupied[mapWidth*t + x - w/2 - 1] >= 2 || occupied[mapWidth*t + x + w/2] >= 2) {
				return null;
			}
		}
		for (var s = x - w/2 - 1; s < x + w/2 + 1; ++s) {
			if (occupied[mapWidth*(y - h/2 - 1) + s] >= 2 || occupied[mapWidth*(y + h/2) + s] >= 2) {
				return null;
			}
		}
	}
	for (var t = y - h/2; t < y + h/2; ++t) {
		for (var s = x - w/2; s < x + w/2; ++s) {
			occupied[mapWidth*t + s] = pad? 2 : 1;
		}
	}
	return [x*128, y*128];
}

// Find if a structure can be placed somewhere near [x, y], and if so, mark it occupied and return where in world coords.
var visit = [], visitC = 0;
var placeNearFailed;
function placeNear(x, y, w, h, pad, scatter) {
	x = Math.round(x - w/2) + w/2;
	y = Math.round(y - h/2) + h/2;
	function consider(x, y) {
		return (!scatter || !gameRand(scatter)) && placeAt(x, y, w, h, pad);
	}
	/*
	// Place nearby.
	var xy;
	if (xy = consider(x, y)) {
		return xy;
	}
	for (var a = 1; a < 100; ++a) {
		for (var bq = 0; bq < 2*a; ++bq) {
			var b = (bq >> 1) ^ -bq;
			if (xy = consider(x + a, y + b) || consider(x + b, y - a) || consider(x - a, y - b) || consider(x - b, y + a)) {
				return xy;
			}
		}
	}*/
	// Place nearby without crossing cliffs or water.
	++visitC;
	function queue(x, y, fromCW) {
		var i = mapWidth*(y | 0) + (x | 0);
		if (visit[i] !== visitC && x > 0 && x < mapWidth && y > 0 && y < mapHeight && (!isCliffOrWater[i] || fromCW)) {
			next.push([x, y]);
			visit[i] = visitC;
		}
	}
	var next = [];
	queue(x, y, true);
	while (next.length) {
		var cur = next;
		next = [];
		for (var i = 0; i < cur.length; ++i) {
			var cx = cur[i][0], cy = cur[i][1];
			var xy = consider(cx, cy);
			if (xy) {
				return xy;
			}
			var fromCW = isCliffOrWater[mapWidth*(cy | 0) + (cx | 0)];
			queue(cx + 1, cy, fromCW);
			queue(cx - 1, cy, fromCW);
			queue(cx, cy + 1, fromCW);
			queue(cx, cy - 1, fromCW);
		}
	}
	if (verbose) log('placeNear(' + x + ', ' + y + ', ' + w + ', ' + h + ', ' + pad + ', ' + scatter + ') couldn\'t find spot.');
	placeNearFailed = true;
	return null;
}

// Pick random starting positions, which aren't too close.
function genStartPos(fields, regions) {
	function randPos(player) {
		var x, y, i;
		do {
			x = START_EDGE + gameRand(mapWidth - 2*START_EDGE);
			y = playerPositioningYStrictness==0?START_EDGE + gameRand(mapHeight - 2*START_EDGE):(~~((((player+1)/players)*mapHeight)+gameRand(~~(mapHeight/playerPositioningYStrictness))-(mapHeight/(playerPositioningYStrictness*2))));
			i = mapWidth*y + x;
		} while (occupied[i] || fields.region[i]===undefined || !regions[fields.region[i]].reachable);
		return [x, y];
	}
	var startPos = [];
	for (var player = 0; player < players; ++player) {
		startPos[player] = randPos(player);
	}
	for (var iter = 0; iter < playerPositioningIters; ++iter) {
		var player = gameRand(players);
		var newPos = randPos(player);
		// Based on very rough slightly-asymmetric pathfinding approximation.
		function scoreAt(pos) {  // eslint-disable-line no-inner-declarations
			var next = [];
			var visit = [];
			function queue(i, pos, dist) {
				if (regions[i].texture === WATER) {
					return;
				}
				if (!visit[i]) {
					//log('visiting i = ' + i);
					next.push(i);
					visit[i] = [pos, dist];
				} else if (visit[i][1] > dist) {
					visit[i] = [pos, dist];
				}
			}
			queue(fields.region[mapWidth*pos[1] + pos[0]], pos, 0);
			while (next.length) {
				var cur = next;
				next = [];
				for (var n = 0; n < cur.length; ++n) {
					var i = cur[n];
					//log('from i = ' + i);
					var iPos = regions[i].avg;
					var iHeight = regions[i].height;
					var oldPos = visit[i][0];
					var dx = iPos[0] - oldPos[0], dy = iPos[1] - oldPos[1];
					var newDist = Math.sqrt(dx*dx + dy*dy) + visit[i][1];
					for (var j = 0; j < fields.count; ++j) {
						if (i !== j && fields.con[i][j] > 0 && Math.abs(iHeight - regions[j].height) <= maxDifference) {
							queue(j, iPos, newDist);
						}
					}
				}
			}
			var score = 0;
			for (var b = 0; b < players; ++b) {
				if (b !== player) {
					var r = fields.region[mapWidth*startPos[b][1] + startPos[b][0]];
					//log('r = ' + r + ', visit[r] = ' + visit[r] + ', regions[r].reachable = ' + regions[r].reachable);
					var nearPos = visit[r][0], nearDist = visit[r][1];
					var tdx = startPos[b][0] - nearPos[0], tdy = startPos[b][1] - nearPos[1];
					var tankDist = Math.sqrt(tdx*tdx + tdy*tdy) + nearDist;
					var vdx = startPos[b][0] - pos[0], vdy = startPos[b][1] - pos[1];
					var vtolDist2 = vdx*vdx + vdy*vdy;
					// Being 10 tiles further away as the tank drives is as important as being 1 tile further away as the VTOL flies.
					score -= 10/(tankDist*tankDist*tankDist*tankDist) + 1/(vtolDist2*vtolDist2);
				}
			}
			return score;
		}
		var newScore = scoreAt(newPos), oldScore = scoreAt(startPos[player]);
		var deltaScore = newScore - oldScore;
		if (deltaScore >= 0) {
			startPos[player] = newPos;
		}
		//if (verbose) log('score[' + player + '] from ' + oldScore + ' → ' + newScore + ': ' + (deltaScore >= 0? 'accept' : 'reject'));
	}
	return startPos;
}

// Place stuff on map, including a base at each starting position.
function placeStuff(regions, startPos) {
	var structures = [];
	var droids = [];
	var features = [];
	for (var q = 0; q < regions.length; ++q) {
		var r = regions[q];
		features.push({name: "OilResource", position: placeNear(r.avg[0], r.avg[1], 1, 1, true), direction: 0});
	}
	placeNearFailed = false;
	for (var player = 0; player < players && !placeNearFailed; ++player) {
		//var q = gameRand(regions.length);
		//var r = regions[q];
		//var x = r.avg[0], y = r.avg[1];
		var x = startPos[player][0], y = startPos[player][1];
		structures.push({name: "A0CommandCentre", position: placeNear(x, y, 2, 2, true), direction: 0x4000*gameRand(4), modules: 0, player: player});
		structures.push({name: "A0LightFactory", position: placeNear(x, y, 3, 3, true, 4), direction: 0x4000*gameRand(4), modules: 1, player: player});
		structures.push({name: "A0ResearchFacility", position: placeNear(x, y, 2, 2, true, 4), direction: 0x4000*gameRand(4), modules: 1, player: player});
		structures.push({name: "A0ResearchFacility", position: placeNear(x, y, 2, 2, true, 4), direction: 0x4000*gameRand(4), modules: 1, player: player});
		structures.push({name: "A0PowerGenerator", position: placeNear(x, y, 2, 2, true, 4), direction: 0x4000*gameRand(4), modules: 1, player: player});
		structures.push({name: "A0LightFactory", position: placeNear(x, y, 3, 3, true, 4), direction: 0x4000*gameRand(4), modules: 0, player: player});
		var gr = gameRand(4);
		structures.push({name: "A0CyborgFactory", position: placeNear(x, y, 1 + gr%2, 2 - gr%2, true, 4), direction: 0x4000*gr, modules: 0, player: player});
		structures.push({name: "A0RepairCentre3", position: placeNear(x, y, 1, 1, true, 4), direction: 0x4000*gameRand(4), modules: 0, player: player});
		for (var n = 0; n < richness; ++n) {
			var oilPos = placeNear(x, y, 1, 1, true, 20);
			if (oilPos === null) {  // Unlikely to be null, if so placeNearFailed is true.
				break;
			}
			features.push({name: "OilResource", position: oilPos, direction: 0});
			structures.push({name: "A0ResourceExtractor", position: oilPos, direction: 0x4000*gameRand(4), modules: 0, player: player});
			structures.push({name: "WallTower01", position: placeNear(oilPos[0]/128, oilPos[1]/128, 1, 1, false, 4), direction: 0x4000*gameRand(4), modules: 0, player: player});
		}
		for(var i=0;i<trucksPerPlayer;i++){
			droids.push({name: "ConstructionDroid", position: placeNear(x, y, 1, 1, false, 4), direction: gameRand(0x10000), player: player});
		}
	}
	if (placeNearFailed) {
		if (verbose) log('Base placement failed!');
		return null;  // Failed to place something important.
	}
	if(decorationMode!=0){
		var featureTypes = ["Tree1", "Tree2", "Tree3", "Tree1", "Tree2", "Tree3", "LogCabin1", "LogCabin2", "WaterTower"];
		var snowFeatureTypes = ["TreeSnow1", "TreeSnow2", "TreeSnow3", "TreeSnow1", "TreeSnow2", "TreeSnow3", "LogCabin1", "LogCabin2", "WaterTower"];
		for (var i = 0; i < mapSize*decorationDensity; ++i) {
			var pos = placeNear(gameRand(mapWidth), gameRand(mapHeight), 1, 1, true);
			if (pos === null) {
				continue;
			}
			var x = pos[0]/128 | 0, y = pos[1]/128 | 0;
			if(decorationMode==1){
				var nearStructure=false;
				for(var j=0;j<structures.length;j++){
					var s=structures[j];
					if(Math.sqrt(Math.pow(x-s.position[0]/128,2)+Math.pow(y-s.position[1]/128,2))<decorationFreeRange){
						nearStructure=true;
						break;
					}
				}
				if(nearStructure) continue;
			}
			var snow = isSnow[mapWidth*y + x];
			features.push({name: sample(snow? snowFeatureTypes : featureTypes), position: pos, direction: gameRand(0x10000)});
		}
	}

	// Add additional oils
	for(var i=0;i<60*(richness-3);i++){
		var oilPos = placeNear(gameRand(mapWidth), gameRand(mapHeight), 1, 1, true, 20);
		if (oilPos !== null) {  // Unlikely to be null, if so placeNearFailed is true.
			features.push({name: "OilResource", position: oilPos, direction: 0});
		}
	}

	// Skip unimportant features which couldn't be placed anywhere, maybe was trying to place them in water far from land.
	for (var f = 0; f < features.length; ++f) {
		if (features[f].position === null) {
			features[f] = features[features.length - 1];
			--features.length;
			--f;
		}
	}

	return {structures: structures, droids: droids, features: features};
}

var stuff = null;
while (stuff === null) {
	occupied = makeOccupied();
	var startPos = genStartPos(fields, regions);
	stuff = placeStuff(regions, startPos);
}

// MOD (04.12.): ebener, freier Bauplatz um jede Startbasis (Feldzug-Schlachtkarten) - Hoehe der Basis im Radius FLAT_R, weicher
// Uebergang bis FLAT_R + FLAT_BLEND; Klippen und Wasser darin werden zu Boden, Deko (nicht Oel) wird entfernt
var FLAT_R = 15, FLAT_BLEND = 8;   // (05.12.) die erzeugten Stuetzpunkte sind kleiner (Mauer + Igel + Draht bis ~15 Felder)
(function () {
	var hq = [];
	for (var k = 0; k < stuff.structures.length; ++k) {
		if (stuff.structures[k].name === "A0CommandCentre") { hq.push([stuff.structures[k].position[0] / 128, stuff.structures[k].position[1] / 128]); }
	}
	for (var q = 0; q < hq.length; ++q) {
		var cx = hq[q][0], cy = hq[q][1];
		var bi = mapWidth * Math.min(mapHeight - 1, Math.max(0, Math.round(cy))) + Math.min(mapWidth - 1, Math.max(0, Math.round(cx)));
		var base = height[bi];
		var R = FLAT_R + FLAT_BLEND;
		for (var y = Math.max(0, Math.floor(cy - R)); y < Math.min(mapHeight, Math.ceil(cy + R)); ++y) {
			for (var x = Math.max(0, Math.floor(cx - R)); x < Math.min(mapWidth, Math.ceil(cx + R)); ++x) {
				var d = Math.sqrt((x - cx) * (x - cx) + (y - cy) * (y - cy));
				if (d >= R) { continue; }
				var w = d <= FLAT_R ? 1 : 1 - (d - FLAT_R) / FLAT_BLEND;
				w = w * w * (3 - 2 * w);
				var i = mapWidth * y + x;
				if (isRiver[i]) { continue; }   // (06.12.) Fluss und Bruecken bleiben
				height[i] = height[i] * (1 - w) + base * w;
				if (w > 0.35 && isCliffOrWater[i]) {
					var reg = regions[fields.region[i]];
					texture[i] = sampleTexture(reg.texture.isWater || reg.texture.isCliff ? TERRAIN1 : reg.texture);
					isCliffOrWater[i] = false;
				}
			}
		}
	}
	stuff.features = stuff.features.filter(function (f) {
		if (f.name === "OilResource") { return true; }
		for (var q = 0; q < hq.length; ++q) {
			var dx = f.position[0] / 128 - hq[q][0], dy = f.position[1] / 128 - hq[q][1];
			if (dx * dx + dy * dy < FLAT_R * FLAT_R) { return false; }
		}
		return true;
	});
})();

// Mark oil resources with craters.
if(!noCraters){
	for (var f = 0; f < stuff.features.length; ++f) {
		if (stuff.features[f].name === 'OilResource') {
			var pos = stuff.features[f].position;
			var x = (pos[0] - 64)/128, y = (pos[1] - 64)/128;
			texture[mapWidth*y + x] = 0x38 | gameRand()&0xf800;
		}
	}
}

// Done.
if (verbose) log('Done.');
setMapData(mapWidth, mapHeight, texture, height, stuff.structures, stuff.droids, stuff.features);
