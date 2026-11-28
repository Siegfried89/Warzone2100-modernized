////////////////////////////////////////////////////////////////////////////////
// MOD: Missions-Bibliothek (Muster aus Metal Fatigue) fuer Kampagne und Mehrspieler-Szenarien.
//
//   include("script/mfmission.js");
//
// Bietet
//   * geordnete HAUPTZIELE (eines nach dem anderen, das naechste meldet sich erst, wenn das vorige erledigt ist) und
//     parallele NEBENZIELE (mit Belohnung, optional "erst nach" / "verfaellt mit" einem Hauptziel)
//   * HALTEZEIT: ein Gebiet erobern UND eine Zeit lang halten (der Feind im Gebiet haelt die Uhr an oder setzt sie zurueck)
//   * benannte HELDEN: Name + Raengebonus, Meldung bei Verwundung und Tod, Mission verloren wenn ein Pflicht-Held faellt
//   * ZEITBONUS: schnell fertig = Energie-Praemie
//
// Aller Zustand steht in der globalen Variablen __mf und besteht nur aus Zahlen, Texten und Listen (keine Funktionen),
// damit er mit dem Spielstand gespeichert wird. Eigene Pruefungen/Folgen werden deshalb als NAME einer globalen Funktion angegeben.
// Die Bibliothek benutzt einen einzigen Zeitgeber (__mfTick, alle 1000 ms) und haengt sich in keine Ereignisse ein.
//
// Beispiel:
//   mfSetup({ player: 0, onWin: "myWin", timeBonus: { par: 900, power: 400 } });
//   mfHero("kowalski", "kowalskiLabel", { name: "Kowalski", title: "Sgt.", experience: 400 });
//   mfObjectives({
//     primary: [
//       { id: "camp",   text: "Destroy the scavenger camp",  type: "destroyAll", player: 5, area: "campArea" },
//       { id: "bridge", text: "Hold the bridge",             type: "hold", area: "bridgeArea", seconds: 90, minUnits: 3 },
//       { id: "exit",   text: "Bring Sgt. Kowalski to the exit", type: "heroReach", hero: "kowalski", area: "exitArea" }
//     ],
//     secondary: [
//       { id: "depot", text: "Destroy the fuel depot", type: "destroyLabels", labels: ["depotTank1", "depotTank2"],
//         reward: { power: 300 }, expiresWith: "bridge" }
//     ]
//   });
//
// Pruefungsarten (type):
//   destroyAll     { player (Zahl oder ENEMIES), area (Marke, optional), onlyDroids (optional) }  nichts mehr da
//   destroyLabels  { labels: [Marken] }                                                           alle Objekte mit diesen Marken sind weg
//   reach          { area, count (Zahl oder "all"), player (Standard: Spieler der Mission) }       genug eigene Einheiten im Gebiet
//   hold           { area, seconds, minUnits (1), contested ("pause" | "reset", Standard "pause") } Gebiet halten
//   survive        { seconds }                                                                     so lange durchhalten
//   heroReach      { hero, area }                                                                  Held im Gebiet
//   structures     { stat, count, player }                                                         so viele Bauwerke dieser Art
//   power          { amount }                                                                      so viel Energie auf dem Konto
//   custom         { fn }                                                                          globale Funktion, liefert true wenn erledigt
// Alle: text, id, timeLimit (Sekunden ab Aktivierung, danach verloren), reward { power, time (Sekunden Missionszeit), exp (Erfahrung fuer reward.hero) }
////////////////////////////////////////////////////////////////////////////////

var __mf = {
	started: false,
	player: 0,
	t0: 0,
	primary: [],
	secondary: [],
	pIndex: 0,
	heroes: {},
	onWin: "",
	onFail: "",
	par: 0,
	parPower: 0,
	sound: true,
	finished: false,
	failed: false,
	tickMs: 1000
};

// Funktion statt Variable: eine globale Variable, die auf das globale Objekt selbst zeigt, laesst sich nicht als JSON speichern (Zirkelbezug)
function __mfCtx() { return (typeof globalThis !== "undefined") ? globalThis : Function("return this")(); }

function __mfSay(text)
{
	console(text);
}

function __mfPlay(file)
{
	if (!__mf.sound) { return; }
	try { playSound(file); } catch (e) { /* Ton ist nur Zugabe */ }
}

function __mfSecs(ms)
{
	return Math.floor(ms / 1000);
}

function __mfFmt(sec)
{
	sec = Math.max(0, Math.floor(sec));
	const m = Math.floor(sec / 60), s = sec % 60;
	return m + ":" + (s < 10 ? "0" : "") + s;
}

function __mfFind(list, id)
{
	for (let i = 0; i < list.length; i++) { if (list[i].id === id) { return list[i]; } }
	return null;
}

//;; mfSetup(options) - einmal am Missionsanfang. options: player (0), onWin / onFail (Namen globaler Funktionen; Standard: gameOverMessage),
//;; timeBonus { par: Sekunden, power: Energie }, sound (true), tickMs (1000)
function mfSetup(options)
{
	if (__mf.started) { return; }
	options = options || {};
	__mf.started = true;
	__mf.player = (typeof options.player === "number") ? options.player : 0;
	__mf.onWin = options.onWin || "";
	__mf.onFail = options.onFail || "";
	__mf.sound = options.sound !== false;
	__mf.tickMs = options.tickMs || 1000;
	if (options.timeBonus) { __mf.par = options.timeBonus.par || 0; __mf.parPower = options.timeBonus.power || 0; }
	__mf.t0 = gameTime;
	setTimer("__mfTick", __mf.tickMs);
}

//;; mfObjectives({ primary: [...], secondary: [...] }) - Ziele eintragen; das erste Hauptziel wird sofort aktiv
function mfObjectives(def)
{
	if (!__mf.started) { mfSetup({}); }
	const mk = function (o, primary)
	{
		const x = {};
		for (const k in o) { if (Object.prototype.hasOwnProperty.call(o, k)) { x[k] = o[k]; } }
		x.id = x.id || ((primary ? "p" : "s") + (primary ? __mf.primary.length : __mf.secondary.length));
		x.state = "pending";       // pending -> active -> done | failed
		x.progress = 0;            // Haltezeit / Fortschritt in ms
		x.startedAt = 0;
		x.lastReport = -1;
		return x;
	};
	const p = (def && def.primary) || [];
	const s = (def && def.secondary) || [];
	for (let i = 0; i < p.length; i++) { __mf.primary.push(mk(p[i], true)); }
	for (let i = 0; i < s.length; i++) { __mf.secondary.push(mk(s[i], false)); }
	__mfActivate();
}

function __mfActivate()
{
	// Hauptziel der Reihe nach
	if (__mf.pIndex < __mf.primary.length)
	{
		const o = __mf.primary[__mf.pIndex];
		if (o.state === "pending")
		{
			o.state = "active";
			o.startedAt = gameTime;
			__mfSay("NEW OBJECTIVE: " + o.text);
			__mfPlay("pcv455.ogg");
		}
	}
	// Nebenziele: sofort oder nach einem bestimmten Hauptziel
	for (let i = 0; i < __mf.secondary.length; i++)
	{
		const o = __mf.secondary[i];
		if (o.state !== "pending") { continue; }
		if (o.after)
		{
			const a = __mfFind(__mf.primary, o.after);
			if (a === null || a.state !== "done") { continue; }
		}
		o.state = "active";
		o.startedAt = gameTime;
		__mfSay("OPTIONAL OBJECTIVE: " + o.text);
	}
}

//;; mfStatus() - Zeilen fuer die Zielanzeige (z. B. camSetExtraObjectiveMessage(mfStatus()))
function mfStatus()
{
	const out = [];
	for (let i = 0; i < __mf.primary.length; i++)
	{
		const o = __mf.primary[i];
		if (o.state === "pending") { continue; }
		out.push((o.state === "done" ? "[done] " : (o.state === "failed" ? "[failed] " : "")) + o.text + __mfProgressText(o));
	}
	for (let i = 0; i < __mf.secondary.length; i++)
	{
		const o = __mf.secondary[i];
		if (o.state === "pending") { continue; }
		out.push("(optional) " + (o.state === "done" ? "[done] " : (o.state === "failed" ? "[missed] " : "")) + o.text + __mfProgressText(o));
	}
	return out;
}

//;; mfPrintObjectives() - Zielliste in die Konsole
function mfPrintObjectives()
{
	const l = mfStatus();
	for (let i = 0; i < l.length; i++) { __mfSay(l[i]); }
}

function __mfProgressText(o)
{
	if (o.state !== "active") { return ""; }
	if (o.type === "hold" || o.type === "survive")
	{
		return "  (" + __mfFmt(Math.max(0, o.seconds - __mfSecs(o.progress))) + " left)";
	}
	return "";
}

// ---------------------------------------------------------------- Pruefungen

function __mfObjs(area, pf)
{
	if (typeof area === "string") { return enumArea(area, pf, false); }
	return enumArea(area.x, area.y, area.x2, area.y2, pf, false);
}

function __mfOwn(list, player)
{
	const out = [];
	for (let i = 0; i < list.length; i++) { if (list[i].type === DROID && list[i].player === player) { out.push(list[i]); } }
	return out;
}

function __mfHeroObj(h)
{
	if (h === null || h === undefined) { return null; }
	const o = getObject(OBJ_DROID, h.player, h.droidId);
	return (o === null || o === undefined) ? null : o;
}

// liefert true, wenn das Ziel erreicht ist; darf o.progress veraendern
function __mfEval(o)
{
	const dt = __mf.tickMs;
	switch (o.type)
	{
	case "destroyAll":
	{
		const pl = (o.player === undefined) ? ENEMIES : o.player;
		if (o.area)
		{
			const l = __mfObjs(o.area, pl);
			for (let i = 0; i < l.length; i++)
			{
				if (l[i].type === DROID || (!o.onlyDroids && l[i].type === STRUCTURE)) { return false; }
			}
			return true;
		}
		if (typeof pl === "number")
		{
			if (enumDroid(pl).length > 0) { return false; }
			return o.onlyDroids ? true : enumStruct(pl).length === 0;
		}
		return false;
	}
	case "destroyLabels":
	{
		for (let i = 0; i < o.labels.length; i++)
		{
			const x = getObject(o.labels[i]);
			if (x !== null && x !== undefined) { return false; }
		}
		return true;
	}
	case "reach":
	{
		const pl = (o.player === undefined) ? __mf.player : o.player;
		const here = __mfOwn(__mfObjs(o.area, pl), pl).length;
		if (o.count === "all") { return here > 0 && here >= enumDroid(pl).length; }
		return here >= (o.count || 1);
	}
	case "hold":
	{
		const pl = (o.player === undefined) ? __mf.player : o.player;
		const mine = __mfOwn(__mfObjs(o.area, pl), pl).length;
		let enemies = 0;
		const all = __mfObjs(o.area, ENEMIES);
		for (let i = 0; i < all.length; i++) { if (all[i].type === DROID) { enemies++; } }
		const enough = mine >= (o.minUnits || 1);
		if (enough && enemies === 0)
		{
			o.progress += dt;
			o.contestedShown = false;
			const left = o.seconds - __mfSecs(o.progress);
			if (left > 0 && left % 15 === 0 && o.lastReport !== left) { o.lastReport = left; __mfSay("Hold the position: " + left + " s"); }
		}
		else if (enough && o.contested !== "reset")
		{
			// feindliche Einheiten im Gebiet: die Uhr steht
			if (!o.contestedShown) { o.contestedShown = true; __mfSay("The position is contested - clear it of enemies!"); }
		}
		else if (o.progress > 0)
		{
			o.progress = 0;
			o.lastReport = -1;
			o.contestedShown = false;
			__mfSay("Position lost - the countdown starts over.");
		}
		return o.progress >= o.seconds * 1000;
	}
	case "survive":
		o.progress += dt;
		return o.progress >= o.seconds * 1000;
	case "heroReach":
	{
		const hero = __mfHeroObj(__mf.heroes[o.hero]);
		if (hero === null) { return false; }
		const l = __mfObjs(o.area, hero.player);
		for (let i = 0; i < l.length; i++) { if (l[i].id === hero.id && l[i].type === DROID) { return true; } }
		return false;
	}
	case "structures":
	{
		const pl = (o.player === undefined) ? __mf.player : o.player;
		return countStruct(o.stat, pl) >= (o.count || 1);
	}
	case "power":
		return playerPower(__mf.player) >= o.amount;
	case "custom":
	{
		const f = __mfCtx()[o.fn];
		return (typeof f === "function") ? !!f(o) : false;
	}
	default:
		return false;
	}
}

// ---------------------------------------------------------------- Ereignisse der Ziele

function __mfReward(o)
{
	if (!o.reward) { return ""; }
	let txt = "";
	if (o.reward.power)
	{
		setPower(playerPower(__mf.player) + o.reward.power, __mf.player);
		txt += " +" + o.reward.power + " power";
	}
	if (o.reward.time && getMissionTime() >= 0)
	{
		setMissionTime(getMissionTime() + o.reward.time);
		txt += " +" + __mfFmt(o.reward.time) + " mission time";
	}
	if (o.reward.exp && o.reward.hero)
	{
		const d = __mfHeroObj(__mf.heroes[o.reward.hero]);
		if (d !== null) { setDroidExperience(d, (d.experience || 0) + o.reward.exp); txt += " " + __mf.heroes[o.reward.hero].name + " gains experience"; }
	}
	return txt === "" ? "" : " (" + txt.trim() + ")";
}

function __mfDone(o, primary)
{
	o.state = "done";
	__mfSay((primary ? "OBJECTIVE COMPLETE: " : "OPTIONAL OBJECTIVE COMPLETE: ") + o.text + __mfReward(o));
}

function __mfFail(reason)
{
	if (__mf.finished) { return; }
	__mf.finished = true;
	__mf.failed = true;
	removeTimer("__mfTick");
	__mfSay("MISSION FAILED: " + reason);
	const f = __mf.onFail ? __mfCtx()[__mf.onFail] : null;
	if (typeof f === "function") { f(reason); } else { gameOverMessage(false); }
}

function __mfWin()
{
	if (__mf.finished) { return; }
	__mf.finished = true;
	removeTimer("__mfTick");
	// Zeitbonus
	if (__mf.par > 0 && __mf.parPower > 0)
	{
		const used = __mfSecs(gameTime - __mf.t0);
		if (used < __mf.par)
		{
			const bonus = Math.round(__mf.parPower * (__mf.par - used) / __mf.par);
			if (bonus > 0)
			{
				setPower(playerPower(__mf.player) + bonus, __mf.player);
				__mfSay("TIME BONUS: " + __mfFmt(used) + " (par " + __mfFmt(__mf.par) + ") +" + bonus + " power");
			}
		}
	}
	__mfSay("ALL OBJECTIVES COMPLETE");
	const f = __mf.onWin ? __mfCtx()[__mf.onWin] : null;
	if (typeof f === "function") { f(); } else { gameOverMessage(true); }
}

// ---------------------------------------------------------------- Helden

//;; mfHero(id, droid, options) - benannter Held. droid = Objekt, Marke (Text) oder Einheiten-Nummer.
//;; options: name, title, mustSurvive (true), experience (Start-Erfahrung), warnAt (Gesundheit in %, Standard 35)
function mfHero(id, droid, options)
{
	options = options || {};
	let d = droid;
	if (typeof droid === "string") { d = getObject(droid); }
	else if (typeof droid === "number") { d = getObject(OBJ_DROID, __mf.player, droid); }
	if (d === null || d === undefined) { return false; }
	__mf.heroes[id] = {
		id: id,
		droidId: d.id,
		player: d.player,
		name: options.name || id,
		title: options.title || "",
		mustSurvive: options.mustSurvive !== false,
		warnAt: options.warnAt || 35,
		warned: false,
		dead: false
	};
	if (options.experience) { setDroidExperience(d, options.experience); }
	return true;
}

function __mfHeroName(h)
{
	return (h.title ? h.title + " " : "") + h.name;
}

//;; mfSay(heroId, text) - Funkspruch des Helden in der Konsole ("Sgt. Kowalski: Over here!")
function mfSay(heroId, text)
{
	const h = __mf.heroes[heroId];
	__mfSay((h ? __mfHeroName(h) : heroId) + ": " + text);
}

function __mfHeroTick()
{
	for (const id in __mf.heroes)
	{
		if (!Object.prototype.hasOwnProperty.call(__mf.heroes, id)) { continue; }
		const h = __mf.heroes[id];
		if (h.dead) { continue; }
		const d = __mfHeroObj(h);
		if (d === null)
		{
			h.dead = true;
			__mfSay(__mfHeroName(h) + " has been killed in action.");
			if (h.mustSurvive) { __mfFail(__mfHeroName(h) + " was killed"); }
			continue;
		}
		if (!h.warned && d.health !== undefined && d.health <= h.warnAt)
		{
			h.warned = true;
			mfSay(id, "I'm badly hurt! I need a medic!");
		}
		else if (h.warned && d.health !== undefined && d.health > h.warnAt + 25)
		{
			h.warned = false;   // wieder gesund: die Warnung darf erneut kommen
		}
	}
}

// ---------------------------------------------------------------- Zeitgeber

function __mfTick()
{
	if (__mf.finished) { return; }
	__mfHeroTick();
	if (__mf.finished) { return; }

	// Hauptziele der Reihe nach
	let guard = 0;
	while (__mf.pIndex < __mf.primary.length && guard++ < 8)
	{
		const o = __mf.primary[__mf.pIndex];
		if (o.state === "pending") { __mfActivate(); }
		if (o.timeLimit && __mfSecs(gameTime - o.startedAt) >= o.timeLimit)
		{
			o.state = "failed";
			__mfFail("Out of time: " + o.text);
			return;
		}
		if (!__mfEval(o)) { break; }
		__mfDone(o, true);
		__mf.pIndex++;
		__mfActivate();
	}

	// Nebenziele
	for (let i = 0; i < __mf.secondary.length; i++)
	{
		const o = __mf.secondary[i];
		if (o.state !== "active") { continue; }
		if (o.expiresWith)
		{
			const e = __mfFind(__mf.primary, o.expiresWith);
			if (e !== null && e.state === "done")
			{
				o.state = "failed";
				__mfSay("Optional objective missed: " + o.text);
				continue;
			}
		}
		if (o.timeLimit && __mfSecs(gameTime - o.startedAt) >= o.timeLimit)
		{
			o.state = "failed";
			__mfSay("Optional objective missed: " + o.text);
			continue;
		}
		if (__mfEval(o)) { __mfDone(o, false); }
	}
	// neu freigeschaltete Nebenziele (after)
	__mfActivate();

	if (__mf.pIndex >= __mf.primary.length && __mf.primary.length > 0) { __mfWin(); }
}
