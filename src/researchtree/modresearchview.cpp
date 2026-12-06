// SPDX-License-Identifier: GPL-2.0-or-later
//
// Forschungsbaum im Flotten-Stil. Siehe modresearchview.h.
//
// Aufbau des Fensters (wie der Entwurf "Forschung"):
//   Kopf      Titel, Fortschritt, Suche, Filter (Alles / Nur moegliche / Ziele)
//   links     8 Kategorien mit Fortschrittsbalken, darunter die Legende
//   Mitte     Unterbereiche als Bahnen; Karten in 4 Stufen (frueh .. spaet), Linien = Voraussetzung,
//             Verbesserungsreihen (Schaden, Feuerrate, Panzerung ...) als Leiste je Bahn
//   rechts    Auswahl: Modell, Zustand, Kosten/Dauer, BRAUCHT, SCHALTET FREI, Knoepfe
//   unten     Labore mit Fortschritt und das aktive Forschungsziel
//
// Die Einteilung in Kategorien und Bahnen leitet sich aus dem ab, was eine Forschung
// freischaltet (Bauteil, Gebaeude, Verbesserung) - sie gilt damit auch fuer Kampagne und Mods.

#include "lib/framework/frame.h"
#include "modresearchview.h"

#include "researchassign.h"
#include "researcheffecttext.h"
#include "../modfleetstyle.h"
#include "../modcqunits.h"

#include "lib/framework/input.h"
#include "lib/gamelib/gtime.h"
#include "lib/ivis_opengl/bitimage.h"
#include "lib/ivis_opengl/pieblitfunc.h"
#include "lib/ivis_opengl/textdraw.h"
#include "lib/netplay/netplay.h"
#include "lib/widget/editbox.h"
#include "../console.h"
#include "../hci/research.h"
#include "../intimage.h"
#include "../mapdisplay.h"
#include "../multiplay.h"
#include "../research.h"
#include "../screens/researchtreescreen.h"
#include "../stats.h"
#include "../structure.h"

#include <algorithm>
#include <functional>
#include <map>
#include <set>
#include <string>
#include <unordered_map>
#include <vector>

using namespace modfleet;

namespace
{
// ---------------------------------------------------------------- Kategorien
enum : uint8_t { C_WAFFEN, C_VERT, C_FAHRZ, C_CYB, C_LUFT, C_SYS, C_BASIS, C_SUPER, C_NUM };
const char *const CAT_NAME[C_NUM] = {"Waffen", "Verteidigung", "Fahrzeuge", "Cyborgs & Combots", "Luftwaffe", "Systeme", "Basis & Wirtschaft", "Superwaffen"};
const PIELIGHT CAT_COL[C_NUM] = {rgba(255, 138, 92), rgba(170, 235, 255), rgba(155, 224, 122), rgba(240, 160, 255), rgba(122, 184, 255), rgba(255, 224, 122), rgba(200, 160, 110), rgba(255, 110, 110)};

// Reihenfolge der Bahnen innerhalb einer Kategorie (unbekannte Namen danach, "Weiteres" zuletzt)
const char *const GROUP_ORDER[] = {
	"Mauern & Tore", "Maschinengewehre", "Kanonen", "Raketen", "Lenkraketen", "Raketenartillerie", "Mörser", "Haubitzen",
	"Flammenwerfer", "Laser", "Gauss-Waffen", "Flugabwehr", "EMP", "Elektronik", "Schilde", "Festungen", "Weitere Stellungen",
	"Rümpfe leicht", "Rümpfe mittel", "Rümpfe schwer", "Antriebe", "Panzerung & Motor",
	"Cyborg-Basis", "Cyborg-Körper", "Combots", "Cyborg-Panzerung",
	"VTOL-Basis", "VTOL-Antrieb", "Bomben", "Transporter",
	"Sensoren", "Reparatur", "Bau", "Kommando", "Störsender",
	"Energie", "Produktion", "Forschung", "Gebäude-Panzerung", "Weitere Gebäude",
	"Orbit", "Raketensilo"};

int groupRank(const std::string &g)
{
	if (g == "Weiteres") { return 1000; }
	for (size_t i = 0; i < sizeof(GROUP_ORDER) / sizeof(GROUP_ORDER[0]); ++i)
	{
		if (g == GROUP_ORDER[i]) { return static_cast<int>(i); }
	}
	return 500;
}

const char *subclassName(WEAPON_SUBCLASS s)
{
	switch (s)
	{
	case WSC_MGUN: return "Maschinengewehre";
	case WSC_CANNON: return "Kanonen";
	case WSC_MORTARS: return "Mörser";
	case WSC_MISSILE: return "Lenkraketen";
	case WSC_ROCKET: return "Raketen";
	case WSC_ENERGY: return "Laser";
	case WSC_GAUSS: return "Gauss-Waffen";
	case WSC_FLAME: return "Flammenwerfer";
	case WSC_HOWITZERS: return "Haubitzen";
	case WSC_ELECTRONIC: return "Elektronik";
	case WSC_AAGUN: return "Flugabwehr";
	case WSC_SLOWMISSILE:
	case WSC_SLOWROCKET: return "Raketenartillerie";   // nur noch fuer Verbesserungen (Bauteile: weaponGroup)
	case WSC_LAS_SAT: return "Orbit";
	case WSC_BOMB: return "Bomben";
	case WSC_COMMAND: return "Kommando";
	case WSC_EMP: return "EMP";
	default: return "Weiteres";
	}
}

/// Verbesserungs-Parameter -> kurzer deutscher Name der Reihe
std::string paramName(const std::string &p)
{
	static const std::map<std::string, std::string> names = {
		{"Damage", "Schaden"}, {"RadiusDamage", "Flächenschaden"}, {"RepeatDamage", "Brandschaden"},
		{"FirePause", "Feuerrate"}, {"ReloadTime", "Feuerrate"}, {"HitChance", "Treffsicherheit"},
		{"LongRange", "Reichweite"}, {"Range", "Reichweite"}, {"Armour", "Panzerung"}, {"Thermal", "Hitzeschutz"},
		{"HitPoints", "Struktur"}, {"HitPointPct", "Struktur"}, {"Power", "Motor"}, {"Resistance", "Resistenz"},
		{"ResearchPoints", "Forschungstempo"}, {"PowerPoints", "Energieausbeute"}, {"ProductionPoints", "Produktionstempo"},
		{"RearmPoints", "Aufmunitionieren"}, {"RepairPoints", "Reparaturtempo"}, {"ConstructorPoints", "Bautempo"},
		{"BaseCommandLimit", "Kommandogröße"}, {"CommandLimitByLevel", "Kommandogröße"}, {"RankThresholds", "Ränge"}};
	const auto it = names.find(p);
	return it != names.end() ? it->second : p;
}

/// Bahn einer Waffe (Bauteil oder Stellung): Raketen/Lenkraketen nach Flugbahn getrennt
std::string weaponGroup(const WEAPON_STATS &w)
{
	const bool indirect = w.movementModel == MM_INDIRECT || w.movementModel == MM_HOMINGINDIRECT;
	switch (w.weaponSubClass)
	{
	case WSC_ROCKET: case WSC_SLOWROCKET: return indirect ? "Raketenartillerie" : "Raketen";
	case WSC_MISSILE: case WSC_SLOWMISSILE: return indirect ? "Raketenartillerie" : "Lenkraketen";
	default: return subclassName(w.weaponSubClass);
	}
}

struct Classified
{
	uint8_t cat = C_SYS;
	std::string group = "Weiteres";
	bool upgrade = false;      // aendert nur Werte (keine neuen Bauteile/Gebaeude)
	std::string param;         // Reihen-Name einer Verbesserung
};

bool isAntiAir(const WEAPON_STATS *w)
{
	return w != nullptr && (w->surfaceToAir & SHOOT_IN_AIR) && !(w->surfaceToAir & SHOOT_ON_GROUND);
}

bool fromStructure(const STRUCTURE_STATS &st, Classified &c)
{
	const WEAPON_STATS *w = (st.numWeaps > 0) ? st.psWeapStat[0] : nullptr;
	switch (st.type)
	{
	case REF_LASSAT: case REF_SAT_UPLINK: c.cat = C_SUPER; c.group = "Orbit"; return true;
	case REF_MISSILE_SILO: c.cat = C_SUPER; c.group = "Raketensilo"; return true;
	case REF_WALL: case REF_WALLCORNER: case REF_GATE: c.cat = C_VERT; c.group = "Mauern & Tore"; return true;
	case REF_FORTRESS: c.cat = C_VERT; c.group = "Festungen"; return true;
	case REF_DEFENSE: case REF_GENERIC:
		// jedes Gebaeude hat einen Standard-Sensor - nur ein eigener macht es zum Sensor-Bau
		if (w == nullptr && st.pSensor != nullptr && !st.pSensor->id.startsWith("Default")) { c.cat = C_SYS; c.group = "Sensoren"; return true; }
		if (w == nullptr && st.pECM != nullptr && !st.pECM->id.startsWith("Default") && !st.pECM->id.startsWith("ZNULL")) { c.cat = C_SYS; c.group = "Störsender"; return true; }
		if (w == nullptr && st.type == REF_GENERIC) { c.cat = C_BASIS; c.group = "Weitere Gebäude"; return true; }
		if (w != nullptr && w->weaponSubClass == WSC_LAS_SAT) { c.cat = C_SUPER; c.group = "Orbit"; return true; }
		c.cat = C_VERT;
		c.group = w ? (isAntiAir(w) ? std::string("Flugabwehr") : weaponGroup(*w)) : std::string("Weitere Stellungen");
		if (c.group == "Weiteres") { c.group = "Weitere Stellungen"; }
		return true;
	case REF_VTOL_FACTORY: case REF_REARM_PAD: c.cat = C_LUFT; c.group = "VTOL-Basis"; return true;
	case REF_CYBORG_FACTORY: c.cat = C_CYB; c.group = "Cyborg-Basis"; return true;
	case REF_REPAIR_FACILITY: c.cat = C_SYS; c.group = "Reparatur"; return true;
	case REF_COMMAND_CONTROL: case REF_HQ: c.cat = C_SYS; c.group = "Kommando"; return true;
	case REF_FACTORY: case REF_FACTORY_MODULE: c.cat = C_BASIS; c.group = "Produktion"; return true;
	case REF_RESEARCH: case REF_RESEARCH_MODULE: case REF_LAB: c.cat = C_BASIS; c.group = "Forschung"; return true;
	case REF_POWER_GEN: case REF_POWER_MODULE: case REF_RESOURCE_EXTRACTOR: c.cat = C_BASIS; c.group = "Energie"; return true;
	default: c.cat = C_BASIS; c.group = "Weitere Gebäude"; return true;
	}
}

bool fromComponent(const COMPONENT_STATS &comp, Classified &c)
{
	const bool cyborgPart = comp.usageClass == UsageClass::Cyborg || comp.usageClass == UsageClass::SuperCyborg;
	switch (comp.compType)
	{
	case COMP_WEAPON:
	{
		const auto &w = static_cast<const WEAPON_STATS &>(comp);
		if (w.weaponSubClass == WSC_BOMB) { c.cat = C_LUFT; c.group = "Bomben"; return true; }
		if (w.weaponSubClass == WSC_LAS_SAT) { c.cat = C_SUPER; c.group = "Orbit"; return true; }
		c.cat = (cyborgPart || !comp.designable) ? C_CYB : C_WAFFEN;
		c.group = isAntiAir(&w) ? std::string("Flugabwehr") : weaponGroup(w);
		return true;
	}
	case COMP_BODY:
	{
		const auto &b = static_cast<const BODY_STATS &>(comp);
		if (cyborgPart || b.bodyClass.toLower().contains(WzString("cyborg"))) { c.cat = C_CYB; c.group = "Cyborg-Körper"; return true; }
		c.cat = C_FAHRZ;
		c.group = (b.size == SIZE_LIGHT) ? "Rümpfe leicht" : (b.size == SIZE_MEDIUM) ? "Rümpfe mittel" : "Rümpfe schwer";
		return true;
	}
	case COMP_PROPULSION:
	{
		const auto &p = static_cast<const PROPULSION_STATS &>(comp);
		if (p.propulsionType == PROPULSION_TYPE_LIFT) { c.cat = C_LUFT; c.group = "VTOL-Antrieb"; return true; }
		if (p.propulsionType == PROPULSION_TYPE_LEGGED) { c.cat = C_CYB; c.group = "Cyborg-Körper"; return true; }
		c.cat = C_FAHRZ; c.group = "Antriebe"; return true;
	}
	case COMP_SENSOR: c.cat = C_SYS; c.group = "Sensoren"; return true;
	case COMP_ECM: c.cat = C_SYS; c.group = "Störsender"; return true;
	case COMP_REPAIRUNIT: c.cat = C_SYS; c.group = "Reparatur"; return true;
	case COMP_CONSTRUCT: c.cat = C_SYS; c.group = "Bau"; return true;
	case COMP_BRAIN: c.cat = C_SYS; c.group = "Kommando"; return true;
	default: return false;
	}
}

bool fromUpgrade(const RESEARCH &r, Classified &c)
{
	if (!r.results.is_array() || r.results.empty() || !r.results[0].is_object()) { return false; }
	const auto &e = r.results[0];
	const std::string cls = e.value("class", "");
	const std::string fv = e.contains("filterValue") && e["filterValue"].is_string() ? e["filterValue"].get<std::string>() : std::string();
	const std::string par = e.value("parameter", "");
	c.upgrade = true;
	c.param = paramName(par);
	if (cls == "Weapon")
	{
		WEAPON_SUBCLASS sub = WSC_NUM_WEAPON_SUBCLASSES;
		// MOD (04.12.): Verbesserungen fuer eine einzelne Waffe ("filterParameter": "Id", z. B. Mortar3ROTARYMk1) nennen die Waffe, keine
		// Waffenart - die Art aus den Waffenwerten nehmen (sonst Assert "Invalid weapon sub class")
		if (e.value("filterParameter", "") == "Id")
		{
			const int wi = getCompFromName(COMP_WEAPON, WzString::fromUtf8(fv));
			if (wi >= 0) { sub = asWeaponStats[static_cast<size_t>(wi)].weaponSubClass; }
		}
		else if (!fv.empty()) { getWeaponSubClass(fv.c_str(), &sub); }
		if (sub == WSC_BOMB) { c.cat = C_LUFT; c.group = "Bomben"; }
		else if (sub == WSC_LAS_SAT) { c.cat = C_SUPER; c.group = "Orbit"; }
		else { c.cat = C_WAFFEN; c.group = subclassName(sub); }
		return true;
	}
	if (cls == "Body")
	{
		if (fv == "Cyborgs") { c.cat = C_CYB; c.group = "Cyborg-Panzerung"; }
		else if (fv == "Transports") { c.cat = C_LUFT; c.group = "Transporter"; }
		else { c.cat = C_FAHRZ; c.group = "Panzerung & Motor"; }
		return true;
	}
	if (cls == "Building")
	{
		if (fv == "Wall" || fv == "Defense") { c.cat = C_VERT; c.group = "Mauern & Tore"; }
		else if (fv == "Structure") { c.cat = C_BASIS; c.group = "Gebäude-Panzerung"; }
		else if (par == "ResearchPoints") { c.cat = C_BASIS; c.group = "Forschung"; }
		else if (par == "PowerPoints") { c.cat = C_BASIS; c.group = "Energie"; }
		else if (par == "ProductionPoints") { c.cat = C_BASIS; c.group = "Produktion"; }
		else if (par == "RearmPoints") { c.cat = C_LUFT; c.group = "VTOL-Basis"; }
		else if (par == "RepairPoints") { c.cat = C_SYS; c.group = "Reparatur"; }
		else { c.cat = C_BASIS; c.group = "Weitere Gebäude"; }
		return true;
	}
	if (cls == "Repair") { c.cat = C_SYS; c.group = "Reparatur"; return true; }
	if (cls == "Sensor") { c.cat = C_SYS; c.group = "Sensoren"; return true; }
	if (cls == "Construct") { c.cat = C_SYS; c.group = "Bau"; return true; }
	if (cls == "Brain") { c.cat = C_SYS; c.group = "Kommando"; return true; }
	if (cls == "ECM") { c.cat = C_SYS; c.group = "Störsender"; return true; }
	return true;
}

Classified classify(const RESEARCH &r)
{
	Classified c;
	const std::string id = r.id.toUtf8();
	if (!r.componentResults.empty())
	{
		// das bestimmende Bauteil: Waffe vor Rumpf vor Antrieb vor allem anderen
		auto rank = [](const COMPONENT_STATS *cs) {
			if (cs == nullptr) { return 9; }
			switch (cs->compType)
			{
			case COMP_WEAPON: return 0;
			case COMP_BODY: return 2;
			case COMP_PROPULSION: return 3;
			default: return 1;   // Sensor, Bau, Reparatur, Stoersender, Kommando: bestimmen die Forschung eher als ein Rumpf
			}
		};
		const COMPONENT_STATS *best = nullptr;
		for (const auto *cs : r.componentResults) { if (cs && (best == nullptr || rank(cs) < rank(best))) { best = cs; } }
		if (best != nullptr) { fromComponent(*best, c); }
	}
	else if (!r.pStructureResults.empty() && r.pStructureResults[0] < numStructureStats)
	{
		fromStructure(asStructureStats[r.pStructureResults[0]], c);
	}
	else if (!fromUpgrade(r, c))
	{
		// nichts Greifbares: nach dem Symbol der Forschung
		switch (laneOfResearchIcon(r.iconID))
		{
		case 0: c.cat = C_FAHRZ; break;
		case 1: c.cat = C_WAFFEN; break;
		case 3: case 5: c.cat = C_BASIS; break;
		case 6: c.cat = C_CYB; break;
		case 7: c.cat = C_VERT; break;
		default: c.cat = C_SYS; break;
		}
	}
	// Namens-Hinweise fuer Mod-Gebaeude ohne eigenen Gebaeudetyp
	const std::string lid = WzString::fromUtf8(id).toLower().toUtf8();
	auto has = [&](const char *k) { return lid.find(k) != std::string::npos; };
	if (!c.upgrade && !r.pStructureResults.empty())
	{
		const bool vague = c.group == "Weitere Gebäude" || c.group == "Sensoren" || c.group == "Weitere Stellungen";
		if (has("silo")) { c.cat = C_SUPER; c.group = "Raketensilo"; }
		else if (has("lassat") || has("satellite") || has("uplink")) { c.cat = C_SUPER; c.group = "Orbit"; }
		else if (has("shield")) { c.cat = C_VERT; c.group = "Schilde"; }
		else if (vague && (has("power") || has("plant") || has("hydro") || has("nuclear") || has("cooling"))) { c.cat = C_BASIS; c.group = "Energie"; }
	}
	if (id.find("Combot") != std::string::npos || id.find("combot") != std::string::npos)
	{
		c.cat = C_CYB;
		c.group = c.upgrade ? std::string("Combots") : c.group == "Weiteres" ? std::string("Combots") : c.group;
	}
	return c;
}

// ---------------------------------------------------------------- Modell
struct Topic
{
	uint8_t cat = C_SYS;
	uint8_t tier = 0;
	int depth = 0;
	int lane = -1;
	int chain = -1;        // Verbesserungsreihe (nur bei upgrade)
	bool upgrade = false;
	bool shown = false;    // sichtbar im Baum (Kampagne kann verbergen)
	bool known = true;     // darf benannt werden
};

struct Lane
{
	uint8_t cat = C_SYS;
	std::string name;
	std::vector<uint16_t> cards;   // Forschungen mit eigener Karte
	std::vector<int> chains;       // Verbesserungsreihen
};

struct Chain
{
	std::string name;
	std::vector<uint16_t> members;   // in Forschungsreihenfolge
	int lane = -1;
};

// ---------------------------------------------------------------- Ziele und Sterne (je Spieler, fuer die laufende Partie)
struct GoalState
{
	int goal = -1;
	std::set<uint16_t> stars;
};
GoalState s_goals[MAX_PLAYERS];
uint32_t s_goalLastTick = 0;

void resetGoalsIfNewGame()
{
	static size_t researchCount = 0;
	static uint32_t lastGameTime = 0;
	if (asResearch.size() != researchCount || gameTime + 2000 < lastGameTime)
	{
		for (auto &g : s_goals) { g = GoalState(); }
		researchCount = asResearch.size();
	}
	lastGameTime = gameTime;
}

// (Nutzer 04.12. 21:25 "die Forschung ... komplett in den Conquest-Modus verlegen - das gleiche Menue, keine Kopie"): in den Schlachten des
// Feldzugs arbeitet das Menue mit dem Feldzug-Stand (modcqunits; auf der Karte: Forschungsfenster modcqresearch): Forschungsplaetze statt
// Labore, Dauer in Tagen, Ziele im Feldzug; geforscht wird Tag fuer Tag auf der Karte.
bool cq() { return modcqunits::researchMode(); }
std::string rid(uint16_t i) { return i < asResearch.size() ? asResearch[i].id.toUtf8() : std::string(); }
int indexOfId(const std::string &id)
{
	if (id.empty()) { return -1; }
	for (size_t i = 0; i < asResearch.size(); ++i) { if (asResearch[i].id.toUtf8() == id) { return static_cast<int>(i); } }
	return -1;
}
/// Forschungsziel setzen (im Feldzug auch im Feldzug-Stand)
void writeGoal(uint32_t player, int i);

bool researched(uint32_t player, uint16_t i)
{
	return player < MAX_PLAYERS && i < asPlayerResList[player].size() && IsResearchCompleted(&asPlayerResList[player][i]);
}

bool startedOrPending(uint32_t player, uint16_t i)
{
	if (cq()) { return modcqunits::inSlot(rid(i)); }
	return player < MAX_PLAYERS && i < asPlayerResList[player].size()
		&& (asPlayerResList[player][i].ResearchStatus & (STARTED_RESEARCH | STARTED_RESEARCH_PENDING)) != 0;
}

int topicDepth(uint16_t i, std::vector<int> &memo)
{
	if (memo[i] >= 0) { return memo[i]; }
	memo[i] = 0;   // Schutz gegen Kreise (der Loader verbietet sie ohnehin)
	int d = 0;
	for (const auto p : asResearch[i].pPRList)
	{
		if (p < asResearch.size()) { d = std::max(d, topicDepth(p, memo) + 1); }
	}
	memo[i] = d;
	return d;
}

/// Alle noch offenen Schritte bis einschliesslich `target`, Voraussetzungen zuerst
std::vector<uint16_t> missingSteps(uint32_t player, uint16_t target)
{
	std::vector<uint16_t> out;
	if (target >= asResearch.size()) { return out; }
	std::vector<char> seen(asResearch.size(), 0);
	std::vector<uint16_t> stack = {target};
	while (!stack.empty())
	{
		const uint16_t i = stack.back();
		stack.pop_back();
		if (seen[i] || researched(player, i)) { continue; }
		seen[i] = 1;
		out.push_back(i);
		for (const auto p : asResearch[i].pPRList)
		{
			if (p < asResearch.size()) { stack.push_back(p); }
		}
	}
	std::vector<int> memo(asResearch.size(), -1);
	std::vector<std::pair<int, uint16_t>> byDepth;
	for (const auto i : out) { byDepth.push_back({topicDepth(i, memo), i}); }
	std::sort(byDepth.begin(), byDepth.end());
	out.clear();
	for (const auto &p : byDepth) { out.push_back(p.second); }
	return out;
}

/// Freie Labore mit den naechsten machbaren Schritten zum Ziel belegen; Anzahl gestarteter Schritte
int feedGoal(uint32_t player)
{
	if (player >= MAX_PLAYERS || s_goals[player].goal < 0) { return 0; }
	if (cq())
	{
		// Feldzug: freie Forschungsplaetze sofort mit den naechsten machbaren Schritten belegen (geforscht wird auf der Karte)
		int started = 0;
		for (const std::string &step : modcqunits::missingSteps(modcqunits::goal()))
		{
			if (modcqunits::canStart(step)) { if (!modcqunits::startTopic(step)) { break; } ++started; }
		}
		return started;
	}
	const uint16_t goal = static_cast<uint16_t>(s_goals[player].goal);
	if (researched(player, goal))
	{
		addConsoleMessage(astringf("Forschungsziel erreicht: %s", getLocalizedStatsName(&asResearch[goal])).c_str(), DEFAULT_JUSTIFY, SYSTEM_MESSAGE);
		writeGoal(player, -1);
		return 0;
	}
	std::vector<uint16_t> ready;
	for (const auto s : missingSteps(player, goal))
	{
		if (!startedOrPending(player, s) && canStartResearchNow(player, s)) { ready.push_back(s); }
	}
	int started = 0;
	size_t next = 0;
	for (const auto &lab : researchLabsFor(player))
	{
		if (next >= ready.size()) { break; }
		if (!lab.idle || lab.onHold || lab.changing) { continue; }
		if (STRUCTURE *facility = IdToStruct(lab.facilityId, player))
		{
			if (startResearchAt(facility, asResearch[ready[next]], player)) { ++started; }
			++next;
		}
	}
	return started;
}

void writeGoal(uint32_t player, int i)
{
	if (player >= MAX_PLAYERS) { return; }
	s_goals[player].goal = i;
	if (cq()) { modcqunits::setGoal(i >= 0 ? rid(static_cast<uint16_t>(i)) : std::string()); }
}

// ---------------------------------------------------------------- Textzwischenspeicher
class TextCache
{
public:
	WzText &get(const std::string &s, iV_fonts f)
	{
		std::string key = std::to_string(static_cast<int>(f));
		key += '\x1f';
		key += s;
		auto it = m_map.find(key);
		if (it != m_map.end()) { return *it->second; }
		if (m_map.size() > 4000) { m_map.clear(); }
		auto t = std::make_unique<WzText>();
		t->setText(WzString::fromUtf8(s), f);
		WzText &ref = *t;
		m_map.emplace(std::move(key), std::move(t));
		return ref;
	}

	/// so kuerzen, dass es in w passt ("…" am Ende)
	std::string fit(const std::string &s, iV_fonts f, int w)
	{
		if (w <= 0) { return std::string(); }
		if (get(s, f).width() <= w) { return s; }
		const WzString ws = WzString::fromUtf8(s);
		int lo = 0, hi = ws.length();
		while (lo < hi)
		{
			const int mid = (lo + hi + 1) / 2;
			const std::string cand = ws.substr(0, static_cast<size_t>(mid)).toUtf8() + "…";
			if (get(cand, f).width() <= w) { lo = mid; } else { hi = mid - 1; }
		}
		return lo > 0 ? ws.substr(0, static_cast<size_t>(lo)).toUtf8() + "…" : std::string("…");
	}

	void clear() { m_map.clear(); }

private:
	std::unordered_map<std::string, std::unique_ptr<WzText>> m_map;
};

struct Hot
{
	int x0, y0, x1, y1;
	int id;                          // fuer den Doppelklick (gleiches Ziel)
	std::function<void()> click;
	std::function<void()> dbl;
};

enum class Filter : uint8_t { All, Possible, Goals };

// zuletzt gewaehlte Ansicht (bleibt zwischen dem Oeffnen erhalten)
int s_lastCat = C_WAFFEN;
int s_lastSelected = -1;
}

// ====================================================================== Impl
struct WzModResearchView::Impl
{
	ResearchTreeContext ctx;
	ResearchGraph graph;
	std::vector<Topic> topics;
	std::vector<Lane> lanes;
	std::vector<Chain> chains;
	std::vector<int> laneOrder[C_NUM];   // Bahnen je Kategorie in Anzeige-Reihenfolge

	// Zustand der Ansicht
	int cat = C_WAFFEN;
	int laneFilter = -1;     // -1 = alle Bahnen der Kategorie
	Filter filter = Filter::All;
	int selected = -1;
	int scrollY = 0;
	int contentH = 0;
	std::vector<int> snaps;  // Bildlauf rastet an Bahn- und Kartenzeilen ein (keine halben Karten oben)
	std::string search;      // klein geschrieben
	bool escapeHandled = false;

	// Eingabe
	std::vector<Hot> hots;
	int pressedHot = -1;
	int lastClickId = -1;
	uint32_t lastClickTime = 0;
	int mouseX = -1, mouseY = -1;
	uint32_t lastWheelFrame = 0;
	int viewX0 = 0, viewY0 = 0, viewX1 = 0, viewY1 = 0;   // Bahnen-Bereich (lokal)
	uint32_t lastRefresh = 0;

	std::shared_ptr<W_EDITBOX> searchBox;
	TextCache text;

	// ------------------------------------------------------------ Aufbau
	void build()
	{
		graph = ResearchGraph::build(ctx);
		const std::vector<bool> visible = researchVisibleTo(ctx);
		const std::vector<bool> knownTo = researchKnownTo(ctx);
		const size_t n = asResearch.size();
		topics.assign(n, Topic());
		lanes.clear();
		chains.clear();
		for (auto &o : laneOrder) { o.clear(); }

		std::vector<int> memo(n, -1);
		std::vector<int> depths;
		for (size_t i = 0; i < n; ++i)
		{
			Topic &t = topics[i];
			t.shown = visible.empty() || (i < visible.size() && visible[i]);
			t.known = knownTo.empty() || (i < knownTo.size() && knownTo[i]);
			t.depth = topicDepth(static_cast<uint16_t>(i), memo);
			if (t.shown) { depths.push_back(t.depth); }
		}
		// Stufen nach Vierteln der Tiefenverteilung (nicht nach der groessten Tiefe -
		// einzelne sehr lange Ketten wuerden sonst alles in Stufe 1 druecken)
		std::sort(depths.begin(), depths.end());
		int cut[3] = {1, 2, 3};
		if (!depths.empty())
		{
			for (int q = 0; q < 3; ++q) { cut[q] = depths[std::min(depths.size() - 1, depths.size() * static_cast<size_t>(q + 1) / 4)]; }
			for (int q = 1; q < 3; ++q) { cut[q] = std::max(cut[q], cut[q - 1] + 1); }
		}
		auto tierOf = [&](int d) { return d < cut[0] ? 0 : d < cut[1] ? 1 : d < cut[2] ? 2 : 3; };

		std::map<std::pair<int, std::string>, int> laneOf;
		std::map<std::pair<int, std::string>, int> chainOf;
		for (size_t i = 0; i < n; ++i)
		{
			Topic &t = topics[i];
			if (!t.shown) { continue; }
			const Classified c = classify(asResearch[i]);
			t.cat = c.cat;
			t.upgrade = c.upgrade;
			t.tier = static_cast<uint8_t>(tierOf(t.depth));
			const auto lk = std::make_pair(static_cast<int>(c.cat), c.group);
			auto it = laneOf.find(lk);
			if (it == laneOf.end())
			{
				Lane l;
				l.cat = c.cat;
				l.name = c.group;
				lanes.push_back(l);
				it = laneOf.emplace(lk, static_cast<int>(lanes.size()) - 1).first;
			}
			t.lane = it->second;
			if (c.upgrade)
			{
				const auto ck = std::make_pair(t.lane, c.param.empty() ? std::string(getLocalizedStatsName(&asResearch[i])) : c.param);
				auto ci = chainOf.find(ck);
				if (ci == chainOf.end())
				{
					Chain ch;
					ch.name = "+" + ck.second;
					ch.lane = t.lane;
					chains.push_back(ch);
					ci = chainOf.emplace(ck, static_cast<int>(chains.size()) - 1).first;
					lanes[t.lane].chains.push_back(ci->second);
				}
				t.chain = ci->second;
				chains[ci->second].members.push_back(static_cast<uint16_t>(i));
			}
			else
			{
				lanes[t.lane].cards.push_back(static_cast<uint16_t>(i));
			}
		}
		for (auto &ch : chains)
		{
			std::stable_sort(ch.members.begin(), ch.members.end(), [this](uint16_t a, uint16_t b) { return topics[a].depth < topics[b].depth; });
		}
		for (auto &l : lanes)
		{
			std::stable_sort(l.cards.begin(), l.cards.end(), [this](uint16_t a, uint16_t b) { return topics[a].depth < topics[b].depth; });
		}
		for (size_t li = 0; li < lanes.size(); ++li) { laneOrder[lanes[li].cat].push_back(static_cast<int>(li)); }
		for (auto &o : laneOrder)
		{
			std::stable_sort(o.begin(), o.end(), [this](int a, int b) {
				const int ra = groupRank(lanes[a].name), rb = groupRank(lanes[b].name);
				return ra != rb ? ra < rb : lanes[a].name < lanes[b].name;
			});
		}
	}

	// ------------------------------------------------------------ Abfragen
	NodeState stateOf(uint16_t i) const
	{
		return i < graph.nodes().size() ? graph.nodes()[i].state : NodeState::Locked;
	}

	int percentOf(uint16_t i) const
	{
		if (cq())
		{
			for (const auto &sl : modcqunits::slots()) { if (sl.id == rid(i)) { return sl.percent; } }
			return 0;
		}
		if (ctx.player >= MAX_PLAYERS || i >= asPlayerResList[ctx.player].size() || asResearch[i].researchPoints == 0) { return 0; }
		return std::min(99, static_cast<int>(asPlayerResList[ctx.player][i].currentPoints * 100 / asResearch[i].researchPoints));
	}

	std::string nameOf(uint16_t i) const
	{
		return topics[i].known ? std::string(getLocalizedStatsName(&asResearch[i])) : std::string("???");
	}

	bool matchesSearch(uint16_t i) const
	{
		if (search.empty()) { return true; }
		if (!topics[i].known) { return false; }
		return WzString::fromUtf8(getLocalizedStatsName(&asResearch[i])).toLower().toUtf8().find(search) != std::string::npos;
	}

	bool possible(uint16_t i) const
	{
		const NodeState s = stateOf(i);
		return s == NodeState::Available || s == NodeState::InProgress;
	}

	/// alle Voraussetzungen (transitiv) samt i selbst
	std::set<uint16_t> ancestors(int i) const
	{
		std::set<uint16_t> out;
		if (i < 0) { return out; }
		std::vector<uint16_t> stack = {static_cast<uint16_t>(i)};
		while (!stack.empty())
		{
			const uint16_t k = stack.back();
			stack.pop_back();
			if (!out.insert(k).second) { continue; }
			for (const auto p : asResearch[k].pPRList) { if (p < asResearch.size()) { stack.push_back(p); } }
		}
		return out;
	}

	std::set<uint16_t> goalSet() const
	{
		std::set<uint16_t> out;
		if (ctx.player >= MAX_PLAYERS) { return out; }
		for (const auto s : s_goals[ctx.player].stars)
		{
			for (const auto a : missingSteps(ctx.player, s)) { out.insert(a); }
			out.insert(s);
		}
		if (s_goals[ctx.player].goal >= 0)
		{
			for (const auto a : missingSteps(ctx.player, static_cast<uint16_t>(s_goals[ctx.player].goal))) { out.insert(a); }
		}
		return out;
	}

	/// nur der gewaehlte Filter (Alles / Nur moegliche / Ziele), ohne Suche
	bool filterOk(uint16_t i, const std::set<uint16_t> &goals) const
	{
		switch (filter)
		{
		case Filter::Possible: return possible(i);
		case Filter::Goals: return goals.count(i) != 0;
		default: return true;
		}
	}

	bool passesFilter(uint16_t i, const std::set<uint16_t> &goals) const
	{
		return filterOk(i, goals) && matchesSearch(i);
	}

	/// naechster offener Schritt einer Reihe (oder der letzte, wenn fertig)
	uint16_t chainNext(const Chain &ch) const
	{
		for (const auto m : ch.members) { if (stateOf(m) != NodeState::Researched) { return m; } }
		return ch.members.back();
	}

	int chainDone(const Chain &ch) const
	{
		int d = 0;
		for (const auto m : ch.members) { if (stateOf(m) == NodeState::Researched) { ++d; } }
		return d;
	}

	int bestLabRate() const
	{
		int best = 0;
		if (ctx.source != ResearchTreeContext::Source::LivePlayerState) { return 0; }
		for (const auto &lab : researchLabsFor(ctx.player)) { best = std::max(best, lab.pointsPerSecond); }
		return best;
	}

	bool canAct() const
	{
		return ctx.allowAssignment && ctx.source == ResearchTreeContext::Source::LivePlayerState && ctx.player == selectedPlayer;
	}

	// ------------------------------------------------------------ Handlungen
	void select(int i, bool jump)
	{
		selected = i;
		s_lastSelected = i;
		if (jump && i >= 0 && topics[i].shown)
		{
			if (cat != topics[i].cat || (laneFilter >= 0 && laneFilter != topics[i].lane))
			{
				cat = topics[i].cat;
				s_lastCat = cat;
				laneFilter = -1;
				scrollY = 0;
			}
			scrollToLane(topics[i].lane);
		}
	}

	int pendingScrollLane = -1;
	void scrollToLane(int lane) { pendingScrollLane = lane; }

	void researchNow(uint16_t i)
	{
		if (!canAct()) { return; }
		const NodeState s = stateOf(i);
		if (s == NodeState::Researched || s == NodeState::InProgress || s == NodeState::Disabled) { return; }
		if (s != NodeState::Available)
		{
			setGoal(i);
			return;
		}
		if (cq())
		{
			const modcqunits::Topic *t = modcqunits::topic(rid(i));
			if (modcqunits::startTopic(rid(i)))
			{
				addConsoleMessage(astringf("Forschung im Feldzug: %s - etwa %d Tage", nameOf(i).c_str(), t != nullptr ? modcqunits::daysFor(*t) : 1).c_str(), DEFAULT_JUSTIFY, SYSTEM_MESSAGE);
			}
			else
			{
				writeGoal(ctx.player, i);
				addConsoleMessage("Alle Forschungsplätze belegt – als Ziel gemerkt, startet am nächsten freien Platz", DEFAULT_JUSTIFY, SYSTEM_MESSAGE);
			}
			refresh(true);
			return;
		}
		std::vector<ResearchLabOption> options = researchLabOptionsFor(ctx.player, asResearch[i]);
		options.erase(std::remove_if(options.begin(), options.end(), [](const ResearchLabOption &o) { return o.researchingThis; }), options.end());
		if (!options.empty() && options.front().idle)
		{
			if (STRUCTURE *facility = IdToStruct(options.front().facilityId, ctx.player))
			{
				startResearchAt(facility, asResearch[i], ctx.player);
				refresh(true);
			}
			return;
		}
		// alle Labore beschaeftigt: als Ziel merken, startet beim naechsten freien Labor
		writeGoal(ctx.player, i);
		addConsoleMessage(options.empty() ? "Kein Forschungslabor bereit" : "Alle Labore beschäftigt – startet, sobald eines frei wird", DEFAULT_JUSTIFY, SYSTEM_MESSAGE);
	}

	void startAtLab(uint32_t facilityId)
	{
		if (!canAct() || selected < 0 || stateOf(static_cast<uint16_t>(selected)) != NodeState::Available) { return; }
		if (STRUCTURE *facility = IdToStruct(facilityId, ctx.player))
		{
			startResearchAt(facility, asResearch[selected], ctx.player);
			refresh(true);
		}
	}

	void setGoal(uint16_t i)
	{
		if (!canAct()) { return; }
		writeGoal(ctx.player, i);
		const int started = feedGoal(ctx.player);
		const size_t steps = missingSteps(ctx.player, i).size();
		addConsoleMessage(astringf("Forschungsziel: %s (%u Schritte%s)", nameOf(i).c_str(), static_cast<unsigned>(steps), started > 0 ? ", läuft" : "").c_str(), DEFAULT_JUSTIFY, SYSTEM_MESSAGE);
		refresh(true);
	}

	void toggleStar(uint16_t i)
	{
		if (ctx.player >= MAX_PLAYERS) { return; }
		auto &stars = s_goals[ctx.player].stars;
		if (!stars.erase(i)) { stars.insert(i); }
	}

	void refresh(bool force)
	{
		if (!force && realTime - lastRefresh < 400) { return; }
		lastRefresh = realTime;
		graph.refreshState(ctx);
	}

	// ------------------------------------------------------------ Zeichnen
	void hot(int x0, int y0, int x1, int y1, int id, std::function<void()> click, std::function<void()> dbl = {})
	{
		hots.push_back(Hot{x0, y0, x1, y1, id, std::move(click), std::move(dbl)});
	}

	bool hover(int x0, int y0, int x1, int y1) const
	{
		return mouseX >= x0 && mouseX < x1 && mouseY >= y0 && mouseY < y1;
	}

	void txt(const std::string &s, iV_fonts f, int x, int y, int w, int h, PIELIGHT c, bool centre = false)
	{
		if (w <= 4 || s.empty()) { return; }
		drawText(text.get(text.fit(s, f, w), f), x, y, w, h, c, centre);
	}

	int textW(const std::string &s, iV_fonts f) { return text.get(s, f).width(); }

	/// Zeilenumbruch nach Woertern, hoechstens maxLines Zeilen (Rest mit "…")
	std::vector<std::string> wrap(const std::string &s, iV_fonts f, int w, int maxLines)
	{
		std::vector<std::string> words, lines;
		size_t a = 0;
		while (a < s.size())
		{
			size_t b = s.find(' ', a);
			if (b == std::string::npos) { b = s.size(); }
			if (b > a) { words.push_back(s.substr(a, b - a)); }
			a = b + 1;
		}
		std::string cur;
		for (size_t k = 0; k < words.size(); ++k)
		{
			const std::string test = cur.empty() ? words[k] : cur + " " + words[k];
			if (cur.empty() || textW(test, f) <= w) { cur = test; continue; }
			lines.push_back(cur);
			cur = words[k];
			if (static_cast<int>(lines.size()) == maxLines - 1)
			{
				for (size_t j = k + 1; j < words.size(); ++j) { cur += " " + words[j]; }
				break;
			}
		}
		if (!cur.empty()) { lines.push_back(cur); }
		for (auto &l : lines) { l = text.fit(l, f, w); }
		return lines;
	}

	/// Knopf im Flotten-Stil
	void chip(int ox, int oy, int x, int y, int w, int h, const std::string &label, bool on, iV_fonts f, int id, std::function<void()> click, PIELIGHT fgOff = rgba(200, 204, 240))
	{
		const bool hv = hover(x, y, x + w, y + h);
		if (on)
		{
			fillBox(ox + x, oy + y, ox + x + w, oy + y + h, rgba(77, 77, 121));
			glowFrame(ox + x, oy + y, ox + x + w - 1, oy + y + h - 1, rgba(184, 196, 255), 3, 0.7f);
		}
		else
		{
			gradientBox(ox + x, oy + y, ox + x + w, oy + y + h, hv ? rgba(77, 80, 120) : rgba(61, 64, 98), hv ? rgba(56, 60, 98) : rgba(46, 50, 86), 6);
			iV_Box(ox + x, oy + y, ox + x + w - 1, oy + y + h - 1, hv ? rgba(140, 150, 210) : rgba(85, 88, 138));
		}
		txt(label, f, ox + x + 4, oy + y, w - 8, h, on ? rgba(255, 255, 255) : fgOff, true);
		if (click) { hot(x, y, x + w, y + h, id, std::move(click)); }
	}

	struct Look { PIELIGHT top, bottom, border, fg, subFg, iconBg; bool glow; };
	static Look lookOf(NodeState s)
	{
		switch (s)
		{
		case NodeState::Researched: return {rgba(18, 48, 82), rgba(12, 34, 64), rgba(63, 143, 196), rgba(200, 212, 240), rgba(95, 211, 138), rgba(10, 24, 48), false};
		case NodeState::Available: return {rgba(29, 58, 110), rgba(20, 42, 82), rgba(170, 235, 255), rgba(255, 255, 255), rgba(170, 235, 255), rgba(10, 24, 48), true};
		case NodeState::InProgress: return {rgba(58, 52, 32), rgba(42, 36, 20), rgba(240, 192, 80), rgba(255, 255, 255), rgba(240, 192, 80), rgba(30, 26, 12), true};
		case NodeState::Disabled: return {rgba(20, 22, 30, 160), rgba(16, 18, 26, 160), rgba(40, 42, 54), rgba(90, 94, 120), rgba(90, 94, 120), rgba(13, 16, 26), false};
		default: return {rgba(20, 30, 58, 115), rgba(20, 30, 58, 115), rgba(42, 53, 80), rgba(124, 133, 184), rgba(111, 120, 168), rgba(13, 20, 36), false};
		}
	}

	static std::string stateLine(NodeState s, int pct)
	{
		switch (s)
		{
		case NodeState::Researched: return "✔ erforscht";
		case NodeState::Available: return "◆ jetzt möglich";
		case NodeState::InProgress: return astringf("▶ läuft %d %%", pct);
		case NodeState::Disabled: return "– nicht verfügbar";
		case NodeState::Reachable: return "■ später möglich";
		default: return "■ gesperrt";
		}
	}

	static const char *stateMark(NodeState s)
	{
		switch (s)
		{
		case NodeState::Researched: return "✔";
		case NodeState::Available: return "◆";
		case NodeState::InProgress: return "▶";
		case NodeState::Disabled: return "–";
		default: return "■";
		}
	}

	void drawCard(int ox, int oy, int x, int y, int w, int h, uint16_t i, bool inChain, bool dim, const std::set<uint16_t> &stars)
	{
		const NodeState s = stateOf(i);
		Look lk = lookOf(s);
		const bool sel = static_cast<int>(i) == selected;
		const bool hv = hover(x, y, x + w, y + h);
		const int X0 = ox + x, Y0 = oy + y, X1 = X0 + w, Y1 = Y0 + h;
		gradientBox(X0, Y0, X1, Y1, lk.top, lk.bottom, 6);
		if (hv && !sel) { fillBox(X0, Y0, X1, Y1, rgba(120, 160, 255, 28)); }
		if (sel)
		{
			glowFrame(X0, Y0, X1 - 1, Y1 - 1, COL_GOLD, 5, 0.55f + 0.35f * pulse(1400));
			iV_Box(X0 + 1, Y0 + 1, X1 - 2, Y1 - 2, COL_GOLD);
		}
		else if (inChain)
		{
			iV_Box(X0, Y0, X1 - 1, Y1 - 1, COL_GOLD);
		}
		else if (lk.glow)
		{
			glowFrame(X0, Y0, X1 - 1, Y1 - 1, lk.border, 3, 0.45f);
		}
		else
		{
			iV_Box(X0, Y0, X1 - 1, Y1 - 1, lk.border);
		}
		fillBox(X0 + 1, Y0 + 1, X0 + 3, Y1 - 1, lk.subFg);   // Zustandsstreifen
		// Symbol
		const int ib = std::min(26, h - 16);
		const int iy = Y0 + (h - ib) / 2;
		fillBox(X0 + 6, iy, X0 + 6 + ib, iy + ib, lk.iconBg);
		if (asResearch[i].iconID != 0 && topics[i].known)
		{
			const float isz = static_cast<float>(ib - 2);
			iV_DrawImageTint(IntImages, asResearch[i].iconID, static_cast<float>(X0 + 7), static_cast<float>(iy + 1),
			                 s == NodeState::Researched || s == NodeState::Available || s == NodeState::InProgress ? rgba(255, 255, 255) : rgba(130, 136, 170, 200),
			                 Vector2f(isz, isz));
		}
		// Merkzeichen oben rechts: Zustand, andere Kategorie, Ziel-Stern
		int mx = X1 - 13;
		txt(stateMark(s), font_small, mx, Y0 + 2, 12, 14, lk.subFg);
		if (crossCategory(i)) { mx -= 11; txt("↗", font_small, mx, Y0 + 2, 11, 14, rgba(255, 159, 110)); }
		if (stars.count(i)) { mx -= 11; txt("★", font_small, mx, Y0 + 2, 11, 14, COL_GOLD); }
		// Name in bis zu zwei Zeilen
		const int tx = X0 + 10 + ib;
		const auto lines = wrap(nameOf(i), font_small, mx - tx - 1, 2);
		const int lh = (h - 6) / 2;
		const int ty = lines.size() == 1 ? Y0 + (h - lh) / 2 : Y0 + 3;
		for (size_t k = 0; k < lines.size(); ++k)
		{
			txt(lines[k], font_small, tx, ty + static_cast<int>(k) * lh, (k == 0 ? mx : X1 - 4) - tx, lh, dim ? withAlpha(lk.fg, 110) : lk.fg);
		}
		if (s == NodeState::InProgress)
		{
			fillBox(X0 + 4, Y1 - 4, X1 - 4, Y1 - 2, rgba(42, 47, 64));
			fillBox(X0 + 4, Y1 - 4, X0 + 4 + (w - 8) * percentOf(i) / 100, Y1 - 2, COL_GOLD);
		}
		if (dim) { fillBox(X0, Y0, X1, Y1, rgba(5, 8, 15, 130)); }
	}

	bool crossCategory(uint16_t i) const
	{
		for (const auto p : asResearch[i].pPRList)
		{
			if (p < topics.size() && topics[p].shown && topics[p].cat != topics[i].cat) { return true; }
		}
		return false;
	}

	void drawFrame(int ox, int oy, int W, int H)
	{
		gradientBox(ox, oy, ox + W, oy + H * 45 / 100, rgba(18, 28, 49, 250), rgba(7, 12, 24, 250), 14);
		gradientBox(ox, oy + H * 45 / 100, ox + W, oy + H, rgba(7, 12, 24, 250), rgba(9, 11, 21, 250), 10);
		// (06.12. "Es soll jetzt alles high quality werden"): Kante und Akzent wie alle Fenster statt der grossen Eckwinkel
		iV_Box(ox, oy, ox + W - 1, oy + H - 1, COL_EDGE);
		fillBox(ox + 1, oy + 1, ox + W - 1, oy + 2, rgba(150, 205, 255, 40));
		const int al = std::clamp(W / 4, 40, 260);
		fillBox(ox + 18, oy - 1, ox + 18 + al, oy + 1, COL_GLOW);
		fillBox(ox + 18, oy + 1, ox + 18 + al, oy + 2, withAlpha(COL_GLOW, 70));
		fillBox(ox + W - 18 - al / 3, oy + H - 1, ox + W - 18, oy + H + 1, withAlpha(COL_GLOW, 190));
	}

	void drawAtom(int cx, int cy, int r)
	{
		const PIELIGHT c = COL_ACCENT;
		for (int k = 0; k < 3; ++k)
		{
			const float rot = static_cast<float>(k) * 1.0471976f;
			int px = 0, py = 0;
			for (int a = 0; a <= 36; ++a)
			{
				const float t = static_cast<float>(a) / 36.f * 6.2831853f;
				const float ex = std::cos(t) * static_cast<float>(r), ey = std::sin(t) * static_cast<float>(r) * 0.4f;
				const int x = cx + static_cast<int>(ex * std::cos(rot) - ey * std::sin(rot));
				const int y = cy + static_cast<int>(ex * std::sin(rot) + ey * std::cos(rot));
				if (a > 0) { iV_Line(px, py, x, y, c); }
				px = x; py = y;
			}
		}
		fillBox(cx - 2, cy - 2, cx + 3, cy + 3, c);
	}

	void displayAll(int ox, int oy, int W, int H);
	void drawHeader(int ox, int oy, int W, int headH, const std::set<uint16_t> &goals);
	void drawNav(int ox, int oy, int x0, int y0, int w, int h, const std::set<uint16_t> &goals);
	void drawCenter(int ox, int oy, int x0, int y0, int w, int h, const std::set<uint16_t> &goals);
	void drawDetail(int ox, int oy, int x0, int y0, int w, int h);
	void drawLabs(int ox, int oy, int x0, int y0, int w, int h);
};

// ---------------------------------------------------------------------- Kopf
void WzModResearchView::Impl::drawHeader(int ox, int oy, int W, int headH, const std::set<uint16_t> &goals)
{
	(void)goals;
	drawAtom(ox + 32, oy + 12 + headH / 2 - 4, 15);
	int done = 0, total = 0;
	for (size_t i = 0; i < topics.size(); ++i)
	{
		if (!topics[i].shown) { continue; }
		++total;
		if (stateOf(static_cast<uint16_t>(i)) == NodeState::Researched) { ++done; }
	}
	txt("FORSCHUNG", font_large, ox + 56, oy + 8, 300, headH / 2 + 4, COL_TITLE);
	txt(cq() ? astringf("%d von %d erforscht · Klick = auswählen · Doppelklick = auf freien Forschungsplatz", done, total)
	         : astringf("%d von %d erforscht · Klick = auswählen · Doppelklick = sofort erforschen", done, total), font_small, ox + 57, oy + 8 + headH / 2 + 2, W / 2 - 40, headH / 2 - 8, COL_SUB);

	// Filter rechts, Suche davor (das Eingabefeld selbst ist ein Kind-Widget)
	const char *const names[3] = {"Alles", "Nur mögliche", "Ziele ★"};
	int fx = W - 20;
	{
		const int cw = 26, cy = 8 + (headH - cw) / 2;
		fx -= cw;
		chip(ox, oy, fx, cy, cw, cw, "✕", false, font_regular_bold, 9100, [] { widgScheduleTask([] { closeResearchTreeScreen(); }); });
		fx -= 14;
	}
	const int fh = 24, fy = 8 + (headH - fh) / 2;
	for (int k = 2; k >= 0; --k)
	{
		const int fw = textW(names[k], font_small) + 18;
		fx -= fw;
		chip(ox, oy, fx, fy, fw, fh, names[k], filter == static_cast<Filter>(k), font_small, 9000 + k, [this, k] { filter = static_cast<Filter>(k); scrollY = 0; });
		fx -= 5;
	}
	const int sw = std::clamp(W / 6, 120, 200);
	if (searchBox && (searchBox->x() != fx - 6 - sw || searchBox->y() != fy || searchBox->width() != sw))
	{
		searchBox->setGeometry(fx - 6 - sw, fy, sw, fh);
	}
	txt("SUCHE", font_small, fx - 6 - sw - 48, oy + fy, 44, fh, COL_LABEL);
	fillBox(ox + 14, oy + 8 + headH, ox + W - 14, oy + 10 + headH, rgba(54, 98, 142));
}

// ---------------------------------------------------------------------- Kategorien
void WzModResearchView::Impl::drawNav(int ox, int oy, int x0, int y0, int w, int h, const std::set<uint16_t> &goals)
{
	const int legendH = 5 * 14 + 12;
	const int itemH = std::clamp((h - legendH - 8) / C_NUM, 30, 46);
	for (int c = 0; c < C_NUM; ++c)
	{
		int done = 0, total = 0, matches = 0;
		for (size_t i = 0; i < topics.size(); ++i)
		{
			if (!topics[i].shown || topics[i].cat != c) { continue; }
			++total;
			if (stateOf(static_cast<uint16_t>(i)) == NodeState::Researched) { ++done; }
			if (!search.empty() && passesFilter(static_cast<uint16_t>(i), goals)) { ++matches; }
		}
		const int y = y0 + c * itemH;
		const bool on = c == cat;
		const bool hv = hover(x0, y, x0 + w, y + itemH - 3);
		if (on) { hGradientBox(ox + x0, oy + y, ox + x0 + w, oy + y + itemH - 3, rgba(35, 72, 151), rgba(25, 52, 100)); }
		else if (hv) { fillBox(ox + x0, oy + y, ox + x0 + w, oy + y + itemH - 3, rgba(35, 52, 96, 120)); }
		fillBox(ox + x0, oy + y, ox + x0 + 3, oy + y + itemH - 3, on ? rgba(140, 230, 255) : withAlpha(CAT_COL[c], 90));
		const PIELIGHT fg = total == 0 ? rgba(90, 96, 130) : on ? rgba(255, 255, 255) : rgba(168, 176, 255);
		const std::string right = search.empty() ? std::to_string(c + 1) : astringf("%d Treffer", matches);
		const int rw = textW(right, font_small) + 4;
		txt(CAT_NAME[c], w < 170 ? font_regular : font_regular_bold, ox + x0 + 10, oy + y + 2, w - 18 - rw, itemH / 2, fg);
		txt(right, font_small, ox + x0 + w - rw - 4, oy + y + 2, rw, itemH / 2, (!search.empty() && matches > 0) ? COL_GOLD : COL_SUB);
		const int by = oy + y + itemH / 2 + 4;
		const std::string cnt = astringf("%d/%d", done, total);
		const int cw = textW(cnt, font_small) + 4;
		fillBox(ox + x0 + 10, by, ox + x0 + w - cw - 10, by + 4, rgba(26, 36, 64));
		if (total > 0) { fillBox(ox + x0 + 10, by, ox + x0 + 10 + (w - cw - 20) * done / total, by + 4, CAT_COL[c]); }
		txt(cnt, font_small, ox + x0 + w - cw - 4, by - 6, cw, 16, COL_SUB);
		hot(x0, y, x0 + w, y + itemH - 3, 100 + c, [this, c] { cat = c; s_lastCat = c; laneFilter = -1; scrollY = 0; });
	}
	// Legende
	const int ly = y0 + h - legendH;
	fillBox(ox + x0, oy + ly, ox + x0 + w, oy + y0 + h, rgba(20, 30, 58, 100));
	iV_Box(ox + x0, oy + ly, ox + x0 + w - 1, oy + y0 + h - 1, rgba(34, 50, 79));
	const struct { const char *mark; const char *label; PIELIGHT col; } legend[5] = {
		{"✔", "erforscht", rgba(95, 211, 138)}, {"◆", "jetzt möglich", COL_ACCENT}, {"▶", "läuft", COL_GOLD},
		{"■", "gesperrt", rgba(111, 120, 168)}, {"↗", "braucht andere Kategorie", rgba(255, 159, 110)}};
	for (int k = 0; k < 5; ++k)
	{
		txt(legend[k].mark, font_small, ox + x0 + 8, oy + ly + 6 + k * 14, 14, 14, legend[k].col);
		txt(legend[k].label, font_small, ox + x0 + 24, oy + ly + 6 + k * 14, w - 28, 14, COL_SUB);
	}
}

// ---------------------------------------------------------------------- Mitte: Bahnen
void WzModResearchView::Impl::drawCenter(int ox, int oy, int x0, int y0, int w, int h, const std::set<uint16_t> &goals)
{
	// Titelzeile: Kategorie + Unterbereiche (bis zu zwei Zeilen)
	const auto &order = laneOrder[cat];
	int y = y0;
	const int catW = textW(CAT_NAME[cat], font_regular_bold) + 14;
	txt(CAT_NAME[cat], font_regular_bold, ox + x0, oy + y, catW, 22, COL_GOLD);
	{
		int cx = x0 + catW, row = 0;
		const int chH = 20;
		std::vector<std::pair<std::string, int>> subs = {{"Alle", -1}};
		for (const int li : order) { subs.push_back({lanes[li].name, li}); }
		for (const auto &sb : subs)
		{
			const int cw = textW(sb.first, font_small) + 14;
			if (cx + cw > x0 + w)
			{
				if (row == 1) { break; }
				row = 1;
				cx = x0;
			}
			const int li = sb.second;
			chip(ox, oy, cx, y + 1 + row * (chH + 4), cw, chH, sb.first, laneFilter == li, font_small, 200 + li, [this, li] { laneFilter = li; scrollY = 0; });
			cx += cw + 4;
		}
		y += 24 + row * 24;
	}
	// Stufen-Kopf
	const int colW = (w - 4) / 4;
	const char *const tiers[4] = {"STUFE 1 · FRÜH", "STUFE 2", "STUFE 3", "STUFE 4 · SPÄT"};
	for (int t = 0; t < 4; ++t)
	{
		txt(tiers[t], font_small, ox + x0 + t * colW, oy + y, colW - 4, 16, COL_LABEL);
	}
	y += 17;
	fillBox(ox + x0, oy + y, ox + x0 + w, oy + y + 1, rgba(34, 50, 79));
	y += 4;

	viewX0 = x0; viewY0 = y; viewX1 = x0 + w; viewY1 = y0 + h;
	const int viewH = viewY1 - viewY0;
	const int cardH = 40, gap = 6;
	const int cardW = std::min(170, colW - 8);
	const std::set<uint16_t> chain = ancestors(selected);
	const std::set<uint16_t> &stars = ctx.player < MAX_PLAYERS ? s_goals[ctx.player].stars : std::set<uint16_t>();

	// Bahnen vermessen
	struct Placed { uint16_t i; int x, y; bool dim; };
	struct LaneDraw { int li; int y, h; std::vector<Placed> cards; std::vector<std::pair<int, int>> chipPos; std::vector<int> chipW; std::vector<int> chainIdx; };
	std::vector<LaneDraw> drawn;
	std::vector<int> snapsNew;
	int cy = 0;
	for (const int li : order)
	{
		if (laneFilter >= 0 && li != laneFilter) { continue; }
		const Lane &L = lanes[li];
		LaneDraw d;
		d.li = li;
		d.y = cy;
		int ly = 20;
		// Verbesserungsreihen
		int px = 0, rows = 0;
		for (const int ci : L.chains)
		{
			const Chain &ch = chains[ci];
			bool any = false;
			for (const auto m : ch.members) { if (filterOk(m, goals) && matchesSearch(m)) { any = true; break; } }
			if (!any) { continue; }
			const std::string lab = astringf("%s %d/%d", ch.name.c_str(), chainDone(ch), static_cast<int>(ch.members.size()));
			const int cw = textW(lab, font_small) + 22;
			if (px + cw > w - 4 && px > 0) { px = 0; ++rows; }
			d.chipPos.push_back({px, ly + rows * 24});
			d.chipW.push_back(cw);
			d.chainIdx.push_back(ci);
			px += cw + 5;
		}
		if (!d.chainIdx.empty()) { ly += (rows + 1) * 24; }
		// Karten je Stufe stapeln
		int stack[4] = {0, 0, 0, 0};
		for (const auto i : L.cards)
		{
			if (!filterOk(i, goals)) { continue; }
			const int t = topics[i].tier;
			d.cards.push_back(Placed{i, t * colW, ly + stack[t] * (cardH + gap), !matchesSearch(i)});
			++stack[t];
		}
		const int maxStack = std::max(std::max(stack[0], stack[1]), std::max(stack[2], stack[3]));
		const bool searchHit = search.empty() || std::any_of(d.cards.begin(), d.cards.end(), [](const Placed &p) { return !p.dim; }) || !d.chainIdx.empty();
		if ((d.cards.empty() && d.chainIdx.empty()) || !searchHit) { continue; }
		d.h = ly + maxStack * (cardH + gap) + 8;
		snapsNew.push_back(cy);
		for (int r = 1; r < maxStack; ++r) { snapsNew.push_back(cy + ly + r * (cardH + gap) - 2); }
		cy += d.h;
		drawn.push_back(std::move(d));
	}
	contentH = cy;
	snaps = std::move(snapsNew);
	if (pendingScrollLane >= 0)
	{
		for (const auto &d : drawn)
		{
			if (d.li == pendingScrollLane && (d.y < scrollY || d.y + d.h > scrollY + viewH)) { scrollY = d.y; }
		}
		pendingScrollLane = -1;
	}
	scrollY = std::clamp(scrollY, 0, std::max(0, contentH - viewH));

	if (drawn.empty())
	{
		txt(search.empty() ? (filter == Filter::Goals ? "Noch keine Ziele – eine Forschung wählen und „Als Ziel merken“" : "Hier ist gerade nichts möglich.") : "Keine Treffer in dieser Kategorie.",
		    font_regular, ox + x0, oy + viewY0 + 20, w, 24, COL_SUB, true);
		return;
	}

	const int top = viewY0 - scrollY;
	auto visibleY = [&](int ry, int rh) { return top + ry >= viewY0 && top + ry + rh <= viewY1; };
	for (const auto &d : drawn)
	{
		const Lane &L = lanes[d.li];
		const int base = d.y;
		// Kopf
		if (visibleY(base, 18))
		{
			int done = 0, total = 0;
			for (const auto i : L.cards) { ++total; if (stateOf(i) == NodeState::Researched) { ++done; } }
			for (const int ci : L.chains) { total += static_cast<int>(chains[ci].members.size()); done += chainDone(chains[ci]); }
			const std::string nm = WzString::fromUtf8(L.name).toUpper().toUtf8();
			const int nw = std::min(w - 80, textW(nm, font_small) + 10);
			txt(nm, font_small, ox + x0, oy + top + base, nw, 18, COL_LABEL);
			txt(astringf("· %d/%d erforscht", done, total), font_small, ox + x0 + nw, oy + top + base, 140, 18, rgba(111, 120, 168));
		}
		// Reihen-Leisten
		for (size_t k = 0; k < d.chainIdx.size(); ++k)
		{
			const Chain &ch = chains[d.chainIdx[k]];
			const int rx = d.chipPos[k].first, ry = base + d.chipPos[k].second;
			if (!visibleY(ry, 20)) { continue; }
			const uint16_t next = chainNext(ch);
			const NodeState ns = stateOf(next);
			const bool complete = chainDone(ch) == static_cast<int>(ch.members.size());
			const bool sel = std::find(ch.members.begin(), ch.members.end(), static_cast<uint16_t>(selected)) != ch.members.end();
			const PIELIGHT border = complete ? rgba(63, 143, 196) : ns == NodeState::InProgress ? COL_GOLD : ns == NodeState::Available ? COL_ACCENT : rgba(60, 70, 104);
			const int X0 = ox + x0 + rx, Y0 = oy + top + ry;
			gradientBox(X0, Y0, X0 + d.chipW[k], Y0 + 20, rgba(26, 40, 74), rgba(16, 28, 54), 4);
			if (sel) { glowFrame(X0, Y0, X0 + d.chipW[k] - 1, Y0 + 19, COL_GOLD, 3, 0.7f); }
			else if (!complete && (ns == NodeState::Available || ns == NodeState::InProgress)) { glowFrame(X0, Y0, X0 + d.chipW[k] - 1, Y0 + 19, border, 2, 0.4f); }
			else { iV_Box(X0, Y0, X0 + d.chipW[k] - 1, Y0 + 19, border); }
			const std::string lab = astringf("%s %d/%d", ch.name.c_str(), chainDone(ch), static_cast<int>(ch.members.size()));
			txt(complete ? "✔" : ns == NodeState::InProgress ? "▶" : ns == NodeState::Available ? "◆" : "■", font_small, X0 + 4, Y0, 12, 20,
			    complete ? rgba(95, 211, 138) : ns == NodeState::InProgress ? COL_GOLD : ns == NodeState::Available ? COL_ACCENT : rgba(111, 120, 168));
			txt(lab, font_small, X0 + 17, Y0, d.chipW[k] - 20, 20, complete ? rgba(160, 200, 230) : rgba(220, 226, 255));
			if (ns == NodeState::InProgress)
			{
				fillBox(X0 + 3, Y0 + 17, X0 + 3 + (d.chipW[k] - 6) * percentOf(next) / 100, Y0 + 19, COL_GOLD);
			}
			hot(x0 + rx, top + ry, x0 + rx + d.chipW[k], top + ry + 20, 20000 + d.chainIdx[k],
			    [this, next] { select(next, false); }, [this, next] { select(next, false); researchNow(next); });
		}
		// Verbindungslinien (Voraussetzung innerhalb der Bahn)
		std::map<uint16_t, const Placed *> where;
		for (const auto &p : d.cards) { where[p.i] = &p; }
		for (const auto &p : d.cards)
		{
			for (const auto q : asResearch[p.i].pPRList)
			{
				const auto it = where.find(q);
				if (it == where.end()) { continue; }
				const Placed &a = *it->second;
				const bool hotLine = chain.count(p.i) && chain.count(q) && selected >= 0;
				const PIELIGHT lc = hotLine ? COL_GOLD : rgba(47, 78, 120);
				const int ayA = top + a.y + base, byA = top + p.y + base;
				if (a.x < p.x)
				{
					const int x1 = x0 + a.x + cardW, x2 = x0 + p.x;
					const int y1 = ayA + cardH / 2, y2 = byA + cardH / 2;
					const int mx = x2 - 6;
					if (y1 < viewY0 || y1 > viewY1 || y2 < viewY0 || y2 > viewY1) { continue; }
					iV_Line(ox + x1, oy + y1, ox + mx, oy + y1, lc);
					iV_Line(ox + mx, oy + y1, ox + mx, oy + y2, lc);
					iV_Line(ox + mx, oy + y2, ox + x2, oy + y2, lc);
					if (hotLine) { iV_Line(ox + x1, oy + y1 + 1, ox + mx, oy + y1 + 1, lc); iV_Line(ox + mx, oy + y2 + 1, ox + x2, oy + y2 + 1, lc); }
				}
				else if (a.x == p.x && a.y < p.y)
				{
					const int lx = x0 + a.x + cardW / 2;
					const int y1 = ayA + cardH, y2 = byA;
					if (y1 < viewY0 || y2 > viewY1) { continue; }
					iV_Line(ox + lx, oy + y1, ox + lx, oy + y2, lc);
				}
			}
		}
		// Karten
		for (const auto &p : d.cards)
		{
			if (!visibleY(base + p.y, cardH)) { continue; }
			const bool inChain = selected >= 0 && chain.count(p.i) && static_cast<int>(p.i) != selected && stateOf(p.i) != NodeState::Researched;
			drawCard(ox, oy, x0 + p.x, top + base + p.y, cardW, cardH, p.i, inChain, p.dim, stars);
			const uint16_t i = p.i;
			hot(x0 + p.x, top + base + p.y, x0 + p.x + cardW, top + base + p.y + cardH, 30000 + i,
			    [this, i] { select(i, false); }, [this, i] { select(i, false); researchNow(i); });
		}
		// Trennlinie
		if (visibleY(base + d.h - 4, 2)) { fillBox(ox + x0, oy + top + base + d.h - 3, ox + x0 + w, oy + top + base + d.h - 2, rgba(26, 38, 62)); }
	}
	// Bildlauf-Anzeige
	if (contentH > viewH)
	{
		const int barH = std::max(20, viewH * viewH / contentH);
		const int barY = viewY0 + (viewH - barH) * scrollY / std::max(1, contentH - viewH);
		fillBox(ox + x0 + w - 3, oy + viewY0, ox + x0 + w, oy + viewY1, rgba(26, 36, 64));
		fillBox(ox + x0 + w - 3, oy + barY, ox + x0 + w, oy + barY + barH, rgba(63, 143, 196));
	}
}

// ---------------------------------------------------------------------- Detailspalte
void WzModResearchView::Impl::drawDetail(int ox, int oy, int x0, int y0, int w, int h)
{
	if (selected < 0 || selected >= static_cast<int>(topics.size()))
	{
		txt("Eine Forschung anklicken,", font_regular, ox + x0, oy + y0 + 20, w, 20, COL_SUB, true);
		txt("um Details zu sehen.", font_regular, ox + x0, oy + y0 + 42, w, 20, COL_SUB, true);
		return;
	}
	const uint16_t i = static_cast<uint16_t>(selected);
	const RESEARCH &r = asResearch[i];
	const NodeState s = stateOf(i);
	const int ms = 62;
	// Modell
	fillBox(ox + x0, oy + y0, ox + x0 + ms, oy + y0 + ms, rgba(8, 14, 30));
	glowFrame(ox + x0, oy + y0, ox + x0 + ms - 1, oy + y0 + ms - 1, rgba(63, 143, 196), 2, 0.4f);
	if (topics[i].known)
	{
		renderResearchFittedToBuffer(const_cast<RESEARCH *>(&r), ox + x0 + ms / 2, oy + y0 + ms / 2, ms - 6);
	}
	const int tx = x0 + ms + 10, tw = w - ms - 10;
	const auto title = wrap(nameOf(i), font_regular_bold, tw, 2);
	const int titleH = title.size() > 1 ? 34 : 20;
	for (size_t k = 0; k < title.size(); ++k) { txt(title[k], font_regular_bold, ox + tx, oy + y0 + static_cast<int>(k) * 17, tw, 18, rgba(230, 232, 255)); }
	const PIELIGHT stCol = s == NodeState::Researched ? rgba(95, 211, 138) : s == NodeState::Available ? COL_ACCENT : s == NodeState::InProgress ? COL_GOLD : rgba(255, 159, 110);
	const std::string stTxt = s == NodeState::Researched ? "Erforscht" : s == NodeState::Available ? "Jetzt möglich" : s == NodeState::InProgress ? astringf("Läuft (%d %%)", percentOf(i))
		: s == NodeState::Disabled ? "Nicht verfügbar" : s == NodeState::Reachable ? "Später möglich" : "Gesperrt";
	txt(stTxt, font_small, ox + tx, oy + y0 + titleH + 2, tw, 16, stCol);
	txt(std::string(CAT_NAME[topics[i].cat]) + " › " + (topics[i].lane >= 0 ? lanes[topics[i].lane].name : std::string()), font_small, ox + tx, oy + y0 + titleH + 18, tw, 16, COL_SUB);
	int y = y0 + std::max(ms, titleH + 34) + 8;
	// Kosten / Dauer
	{
		const int rate = bestLabRate();
		uint32_t remaining = r.researchPoints;
		if (ctx.player < MAX_PLAYERS && i < asPlayerResList[ctx.player].size())
		{
			const uint32_t already = asPlayerResList[ctx.player][i].currentPoints;
			remaining = already < remaining ? remaining - already : 0;
		}
		std::string dauer = rate > 0 ? astringf("%u:%02u", remaining / static_cast<uint32_t>(rate) / 60, remaining / static_cast<uint32_t>(rate) % 60) : astringf("%u Pkt.", static_cast<unsigned>(r.researchPoints));
		if (cq())
		{
			const modcqunits::Topic *t = modcqunits::topic(rid(i));
			dauer = t != nullptr ? astringf("%d Tage (1 Platz)", modcqunits::daysFor(*t)) : std::string("?");
		}
		txt("Kosten", font_small, ox + x0, oy + y, 44, 16, COL_SUB);
		txt(std::to_string(r.researchPower), font_regular_bold, ox + x0 + 46, oy + y, 50, 16, rgba(255, 255, 255));
		txt("Dauer", font_small, ox + x0 + 100, oy + y, 40, 16, COL_SUB);
		txt(dauer, font_regular_bold, ox + x0 + 142, oy + y, w - 142, 16, rgba(255, 255, 255));
		y += 22;
	}
	const int btnArea = 34 + 6 + 26 + 4;
	const int bottom = y0 + h - btnArea;
	// BRAUCHT
	fillBox(ox + x0, oy + y, ox + x0 + w, oy + y + 1, rgba(34, 50, 79));
	txt("BRAUCHT", font_small, ox + x0, oy + y + 3, w, 16, COL_LABEL);
	y += 20;
	if (r.pPRList.empty())
	{
		txt("nichts – von Anfang an möglich", font_small, ox + x0 + 4, oy + y, w - 4, 18, COL_SUB);
		y += 20;
	}
	int shownReq = 0;
	for (const auto p : r.pPRList)
	{
		if (p >= topics.size() || !topics[p].shown) { continue; }
		if (y + 22 > bottom - 60)
		{
			txt(astringf("… und %d weitere", static_cast<int>(r.pPRList.size()) - shownReq), font_small, ox + x0 + 4, oy + y, w - 4, 16, COL_SUB);
			y += 18;
			break;
		}
		const NodeState ps = stateOf(p);
		const bool hv = hover(x0, y, x0 + w, y + 20);
		fillBox(ox + x0, oy + y, ox + x0 + w, oy + y + 20, hv ? rgba(35, 52, 96, 180) : rgba(20, 30, 58, 140));
		iV_Box(ox + x0, oy + y, ox + x0 + w - 1, oy + y + 19, rgba(34, 50, 79));
		const char *mark = ps == NodeState::Researched ? "✔" : ps == NodeState::Available ? "◆" : ps == NodeState::InProgress ? "▶" : "■";
		const PIELIGHT mc = ps == NodeState::Researched ? rgba(95, 211, 138) : ps == NodeState::Available ? COL_ACCENT : ps == NodeState::InProgress ? COL_GOLD : rgba(111, 120, 168);
		txt(mark, font_small, ox + x0 + 5, oy + y, 14, 20, mc);
		std::string where = topics[p].cat != topics[i].cat ? std::string("↗ ") + CAT_NAME[topics[p].cat] : std::string();
		const int ww = where.empty() ? 0 : std::min(w / 2, textW(where, font_small) + 6);
		txt(nameOf(p), font_small, ox + x0 + 21, oy + y, w - 26 - ww, 20, rgba(200, 212, 240));
		if (!where.empty()) { txt(where, font_small, ox + x0 + w - ww - 2, oy + y, ww, 20, rgba(255, 159, 110)); }
		hot(x0, y, x0 + w, y + 20, 40000 + p, [this, p] { select(p, true); });
		y += 22;
		++shownReq;
	}
	// SCHALTET FREI
	y += 4;
	fillBox(ox + x0, oy + y, ox + x0 + w, oy + y + 1, rgba(34, 50, 79));
	txt("SCHALTET FREI", font_small, ox + x0, oy + y + 3, w, 16, COL_LABEL);
	y += 20;
	std::vector<std::string> gives;
	if (topics[i].known)
	{
		for (const auto *c : r.componentResults) { if (c) { gives.push_back(getLocalizedStatsName(c)); } }
		for (const auto st : r.pStructureResults) { if (st < numStructureStats) { gives.push_back(getLocalizedStatsName(&asStructureStats[st])); } }
		for (const auto &ph : describeResearchEffects(r)) { gives.push_back(ph.text.toUtf8()); }
	}
	if (gives.empty()) { gives.push_back(nameOf(i)); }
	int gx = x0;
	for (const auto &g : gives)
	{
		const int gw = std::min(w, textW(g, font_small) + 12);
		if (gx + gw > x0 + w) { gx = x0; y += 22; }
		if (y + 20 > bottom - 4) { break; }
		fillBox(ox + gx, oy + y, ox + gx + gw, oy + y + 20, rgba(11, 26, 48));
		iV_Box(ox + gx, oy + y, ox + gx + gw - 1, oy + y + 19, rgba(63, 143, 196));
		txt(g, font_small, ox + gx + 6, oy + y, gw - 10, 20, rgba(200, 239, 243));
		gx += gw + 5;
	}

	// Knoepfe
	const int by = y0 + h - btnArea + 4;
	std::string label;
	bool active = canAct();
	const size_t steps = (ctx.player < MAX_PLAYERS) ? missingSteps(ctx.player, i).size() : 0;
	switch (s)
	{
	case NodeState::Researched: label = "Bereits erforscht"; active = false; break;
	case NodeState::InProgress: label = astringf("Läuft – %d %%", percentOf(i)); active = false; break;
	case NodeState::Available: label = "Jetzt erforschen"; break;
	case NodeState::Disabled: label = "Nicht verfügbar"; active = false; break;
	default:
		if (ctx.player < MAX_PLAYERS && s_goals[ctx.player].goal == static_cast<int>(i))
		{
			label = astringf("Ziel aktiv – %u Schritte offen", static_cast<unsigned>(steps));
			active = false;
		}
		else
		{
			label = astringf("Ganzen Weg erforschen (%u Schritte)", static_cast<unsigned>(steps));
		}
		break;
	}
	if (!canAct()) { label = "Nur ansehen"; active = false; }
	// (Konzept B5 "mit Energie beschleunigen bis sofort"): laufendes Thema im Feldzug sofort fertig kaufen
	int instantCost = -1;
	if (cq() && s == NodeState::InProgress && canAct())
	{
		instantCost = modcqunits::finishNowCost(rid(i));
		if (instantCost >= 0)
		{
			const int kasse = modcqunits::power();
			active = kasse >= instantCost;
			label = astringf("%d %% · sofort fertig: %d Energie", percentOf(i), instantCost);
		}
	}
	{
		const int bh = 34;
		const bool hv = active && hover(x0, by, x0 + w, by + bh);
		if (active)
		{
			gradientBox(ox + x0, oy + by, ox + x0 + w, oy + by + bh, hv ? rgba(96, 110, 170) : rgba(77, 90, 150), hv ? rgba(48, 58, 120) : rgba(38, 48, 106), 8);
			glowFrame(ox + x0, oy + by, ox + x0 + w - 1, oy + by + bh - 1, COL_ACCENT, 5, 0.35f + 0.3f * pulse(1800));
		}
		else
		{
			gradientBox(ox + x0, oy + by, ox + x0 + w, oy + by + bh, rgba(40, 44, 66), rgba(30, 34, 52), 6);
			iV_Box(ox + x0, oy + by, ox + x0 + w - 1, oy + by + bh - 1, rgba(70, 76, 110));
		}
		const iV_fonts bf = textW(label, font_regular_bold) <= w - 14 ? font_regular_bold : textW(label, font_regular) <= w - 14 ? font_regular : font_small;
		txt(label, bf, ox + x0 + 6, oy + by, w - 12, bh, active ? COL_TITLE : (s == NodeState::Reachable || s == NodeState::Locked) ? COL_GOLD : rgba(150, 156, 190), true);
		if (active && instantCost >= 0)
		{
			hot(x0, by, x0 + w, by + bh, 50000, [this, i] {
				if (modcqunits::finishNow(rid(i)))
				{
					addConsoleMessage(astringf("Forschung sofort abgeschlossen: %s", nameOf(i).c_str()).c_str(), DEFAULT_JUSTIFY, SYSTEM_MESSAGE);
					refresh(true);
				}
			});
		}
		else if (active) { hot(x0, by, x0 + w, by + bh, 50000, [this, i] { researchNow(i); }); }
	}
	if (ctx.player < MAX_PLAYERS)
	{
		const bool starred = s_goals[ctx.player].stars.count(i) != 0;
		const bool isGoal = s_goals[ctx.player].goal == static_cast<int>(i);
		const int sy = by + 34 + 6;
		if (isGoal)
		{
			chip(ox, oy, x0, sy, w, 26, "Forschungsziel aufheben", false, font_small, 50002, [] { writeGoal(selectedPlayer, -1); }, COL_GOLD);
		}
		else
		{
			chip(ox, oy, x0, sy, w, 26, starred ? "Ziel-Stern entfernen (★)" : "Als Ziel merken (★)", starred, font_small, 50001, [this, i] { toggleStar(i); }, COL_GOLD);
		}
	}
}

// ---------------------------------------------------------------------- Laborleiste
void WzModResearchView::Impl::drawLabs(int ox, int oy, int x0, int y0, int w, int h)
{
	txt(cq() ? "FELDZUG" : "LABORE", font_regular_bold, ox + x0, oy + y0, 70, h, COL_GOLD);
	int x = x0 + 74;
	int goalW = 0;
	const int goal = ctx.player < MAX_PLAYERS ? s_goals[ctx.player].goal : -1;
	if (goal >= 0) { goalW = std::min(w / 3, 300); }
	const int right = x0 + w - goalW - (goalW ? 8 : 0);
	if (cq())
	{
		// Feldzug: Forschungsplaetze statt Labore (Forschungsbasen geben weitere Plaetze)
		// (Konzept B5 "Energie beschleunigt Forschung"): Schalter rechts - kostet je belegtem Platz und Tag Energie, solange genug uebrig bleibt
		const int turboW = std::min(230, std::max(150, w / 7));
		const bool turbo = modcqunits::boost();
		chip(ox, oy, right - turboW, y0, turboW, h, turbo ? astringf("Energie-Turbo AN · %d E/Platz/Tag", modcqunits::BOOST_COST) : std::string("Energie-Turbo aus · Klick: schneller"),
		     turbo, font_small, 60100, [] { modcqunits::setBoost(!modcqunits::boost()); }, COL_GOLD);
		const int slotsRight = right - turboW - 8;
		const auto sl = modcqunits::slots();
		const int n = std::max(1, static_cast<int>(sl.size()));
		const int bw = std::max(60, (slotsRight - x - (n - 1) * 6) / n);
		for (size_t k = 0; k < sl.size(); ++k)
		{
			const int bx = x + static_cast<int>(k) * (bw + 6);
			const bool idle = sl[k].id.empty();
			const bool hv = hover(bx, y0, bx + bw, y0 + h);
			fillBox(ox + bx, oy + y0, ox + bx + bw, oy + y0 + h, hv ? rgba(35, 52, 96, 180) : rgba(20, 30, 58, 140));
			if (idle) { glowFrame(ox + bx, oy + y0, ox + bx + bw - 1, oy + y0 + h - 1, COL_ACCENT, 2, 0.3f + 0.3f * pulse(1600)); }
			else { iV_Box(ox + bx, oy + y0, ox + bx + bw - 1, oy + y0 + h - 1, rgba(90, 74, 32)); }
			std::string label;
			if (idle) { label = astringf("Platz %d · frei", static_cast<int>(k) + 1); }
			else
			{
				const int ti = indexOfId(sl[k].id);
				const std::string nm = ti >= 0 ? nameOf(static_cast<uint16_t>(ti)) : sl[k].name;
				label = sl[k].paid ? astringf("Platz %d · %s %d %% · noch %d Tage", static_cast<int>(k) + 1, nm.c_str(), sl[k].percent, sl[k].daysLeft)
				                   : astringf("Platz %d · %s · startet am nächsten Tag (Energie)", static_cast<int>(k) + 1, nm.c_str());
			}
			txt(label, font_small, ox + bx + 6, oy + y0 + 2, bw - 10, h / 2 + 2, idle ? COL_ACCENT : COL_GOLD);
			fillBox(ox + bx + 6, oy + y0 + h - 9, ox + bx + bw - 6, oy + y0 + h - 5, rgba(26, 36, 64));
			if (!idle) { fillBox(ox + bx + 6, oy + y0 + h - 9, ox + bx + 6 + (bw - 12) * std::clamp(sl[k].percent, 0, 100) / 100, oy + y0 + h - 5, COL_GOLD); }
			const int ti = indexOfId(sl[k].id);
			if (ti >= 0) { hot(bx, y0, bx + bw, y0 + h, 60000 + static_cast<int>(k), [this, ti] { if (static_cast<size_t>(ti) < topics.size() && topics[static_cast<size_t>(ti)].shown) { select(ti, true); } }); }
		}
	}
	else if (ctx.source != ResearchTreeContext::Source::LivePlayerState)
	{
		txt("Rückblick auf eine beendete Partie", font_small, ox + x, oy + y0, right - x, h, COL_SUB);
	}
	else
	{
		const auto labs = researchLabsFor(ctx.player);
		if (labs.empty())
		{
			txt("Noch kein Forschungslabor gebaut", font_small, ox + x, oy + y0, right - x, h, COL_SUB);
		}
		const int n = std::max(1, static_cast<int>(labs.size()));
		const int bw = std::max(60, (right - x - (n - 1) * 6) / n);
		for (size_t k = 0; k < labs.size(); ++k)
		{
			const auto &lab = labs[k];
			const int bx = x + static_cast<int>(k) * (bw + 6);
			if (bx + bw > right + 2) { break; }
			const bool idle = lab.idle;
			const PIELIGHT border = idle ? COL_ACCENT : lab.onHold ? rgba(120, 120, 140) : rgba(90, 74, 32);
			const bool hv = hover(bx, y0, bx + bw, y0 + h);
			fillBox(ox + bx, oy + y0, ox + bx + bw, oy + y0 + h, hv ? rgba(35, 52, 96, 180) : rgba(20, 30, 58, 140));
			if (idle) { glowFrame(ox + bx, oy + y0, ox + bx + bw - 1, oy + y0 + h - 1, border, 2, 0.3f + 0.3f * pulse(1600)); }
			else { iV_Box(ox + bx, oy + y0, ox + bx + bw - 1, oy + y0 + h - 1, border); }
			std::string label;
			if (idle) { label = astringf("Labor %d · frei – Klick startet Auswahl", static_cast<int>(k) + 1); }
			else if (lab.onHold) { label = astringf("Labor %d · angehalten · %s", static_cast<int>(k) + 1, lab.currentSubject.toUtf8().c_str()); }
			else if (lab.waitingForPower) { label = astringf("Labor %d · wartet auf Energie · %s", static_cast<int>(k) + 1, lab.currentSubject.toUtf8().c_str()); }
			else { label = astringf("Labor %d · %s %d %%", static_cast<int>(k) + 1, lab.currentSubject.toUtf8().c_str(), lab.currentPercent); }
			txt(label, font_small, ox + bx + 6, oy + y0 + 2, bw - 10, h / 2 + 2, idle ? COL_ACCENT : COL_GOLD);
			fillBox(ox + bx + 6, oy + y0 + h - 9, ox + bx + bw - 6, oy + y0 + h - 5, rgba(26, 36, 64));
			if (!idle) { fillBox(ox + bx + 6, oy + y0 + h - 9, ox + bx + 6 + (bw - 12) * std::clamp(lab.currentPercent, 0, 100) / 100, oy + y0 + h - 5, COL_GOLD); }
			const uint32_t fid = lab.facilityId;
			const uint16_t subj = lab.subjectIndex;
			if (idle) { hot(bx, y0, bx + bw, y0 + h, 60000 + static_cast<int>(k), [this, fid] { startAtLab(fid); }); }
			else { hot(bx, y0, bx + bw, y0 + h, 60000 + static_cast<int>(k), [this, subj] { if (subj < topics.size() && topics[subj].shown) { select(subj, true); } }); }
		}
	}
	if (goal >= 0)
	{
		const int gx = x0 + w - goalW;
		const size_t steps = missingSteps(ctx.player, static_cast<uint16_t>(goal)).size();
		fillBox(ox + gx, oy + y0, ox + gx + goalW, oy + y0 + h, rgba(42, 36, 20, 200));
		glowFrame(ox + gx, oy + y0, ox + gx + goalW - 1, oy + y0 + h - 1, COL_GOLD, 2, 0.4f);
		txt(astringf("Ziel: %s · %u offen", nameOf(static_cast<uint16_t>(goal)).c_str(), static_cast<unsigned>(steps)), font_small, ox + gx + 8, oy + y0, goalW - 34, h, COL_GOLD);
		hot(gx, y0, gx + goalW - 26, y0 + h, 61000, [this, goal] { select(goal, true); });
		chip(ox, oy, gx + goalW - 24, y0 + (h - 20) / 2, 20, 20, "x", false, font_small, 61001, [this] { writeGoal(ctx.player, -1); });
	}
}

// ---------------------------------------------------------------------- alles
void WzModResearchView::Impl::displayAll(int ox, int oy, int W, int H)
{
	hots.clear();
	const std::set<uint16_t> goals = goalSet();
	drawFrame(ox, oy, W, H);
	const int pad = 14;
	const int headH = std::clamp(H / 12, 40, 54);
	drawHeader(ox, oy, W, headH, goals);
	const int labsH = 34;
	const int bodyY = 8 + headH + 10;
	const int bodyH = H - bodyY - labsH - 20;
	const int navW = std::clamp(W * 14 / 100, 132, 210);
	const int detW = std::clamp(W * 21 / 100, 196, 290);
	const int cx0 = pad + navW + 12;
	const int cx1 = W - pad - detW - 12;
	drawNav(ox, oy, pad, bodyY, navW, bodyH, goals);
	fillBox(ox + pad + navW + 5, oy + bodyY, ox + pad + navW + 7, oy + bodyY + bodyH, rgba(49, 90, 132));
	drawCenter(ox, oy, cx0, bodyY, cx1 - cx0, bodyH, goals);
	fillBox(ox + cx1 + 5, oy + bodyY, ox + cx1 + 7, oy + bodyY + bodyH, rgba(49, 90, 132));
	drawDetail(ox, oy, W - pad - detW, bodyY, detW, bodyH);
	const int ly = H - labsH - 10;
	fillBox(ox + pad, oy + ly - 6, ox + W - pad, oy + ly - 4, rgba(54, 98, 142));
	drawLabs(ox, oy, pad, ly, W - 2 * pad, labsH);
}

// ====================================================================== Widget
WzModResearchView::WzModResearchView() : m_impl(std::make_unique<Impl>()) {}
WzModResearchView::~WzModResearchView() = default;

std::shared_ptr<WzModResearchView> WzModResearchView::make(const ResearchTreeContext& context)
{
	auto view = std::make_shared<WzModResearchView>();
	Impl &im = *view->m_impl;
	im.ctx = context;
	resetGoalsIfNewGame();
	im.build();
	im.cat = s_lastCat;
	if (s_lastSelected >= 0 && s_lastSelected < static_cast<int>(im.topics.size()) && im.topics[s_lastSelected].shown)
	{
		im.select(s_lastSelected, true);
	}
	else
	{
		// erste laufende, sonst erste moegliche Forschung waehlen
		int pick = -1;
		for (const int wantCat : {im.cat, -1})
		{
			for (const NodeState want : {NodeState::InProgress, NodeState::Available})
			{
				for (size_t i = 0; i < im.topics.size() && pick < 0; ++i)
				{
					if (im.topics[i].shown && (wantCat < 0 || im.topics[i].cat == wantCat) && im.stateOf(static_cast<uint16_t>(i)) == want) { pick = static_cast<int>(i); }
				}
			}
		}
		if (pick >= 0) { im.select(pick, true); }
	}

	im.searchBox = std::make_shared<W_EDITBOX>();
	view->attach(im.searchBox);
	im.searchBox->setPlaceholder("z. B. Bunker, Lancer …");
	im.searchBox->FontID = font_small;
	im.searchBox->setPlaceholderTextColor(rgba(110, 118, 150));
	im.searchBox->setBoxColours(rgba(74, 79, 106), rgba(140, 230, 255), rgba(10, 12, 20));
	std::weak_ptr<WzModResearchView> weak = view;
	im.searchBox->setOnEscapeHandler([weak](W_EDITBOX &box) {
		box.setString(WzString());
		box.stopEditing();
		if (auto v = weak.lock()) { v->m_impl->escapeHandled = true; v->m_impl->search.clear(); }
	});
	im.searchBox->setOnReturnHandler([](W_EDITBOX &box) { box.stopEditing(); });
	return view;
}

bool WzModResearchView::backOut()
{
	if (m_impl->escapeHandled)
	{
		m_impl->escapeHandled = false;
		return true;
	}
	if (m_impl->searchBox && !m_impl->searchBox->getString().isEmpty())
	{
		m_impl->searchBox->setString(WzString());
		m_impl->search.clear();
		return true;
	}
	if (m_impl->filter != Filter::All)
	{
		m_impl->filter = Filter::All;
		return true;
	}
	return false;
}

void WzModResearchView::focusSearch()
{
	if (m_impl->searchBox && !m_impl->searchBox->isEditing())
	{
		W_CONTEXT context = W_CONTEXT::ZeroContext();
		m_impl->searchBox->clicked(&context);
	}
}

void WzModResearchView::geometryChanged()
{
	m_impl->text.clear();
}

void WzModResearchView::run(W_CONTEXT *)
{
	if (cq() && selectedPlayer < MAX_PLAYERS) { s_goals[selectedPlayer].goal = indexOfId(modcqunits::goal()); }
	m_impl->refresh(false);
	if (m_impl->searchBox)
	{
		const std::string now = m_impl->searchBox->getString().toLower().toUtf8();
		if (now != m_impl->search)
		{
			m_impl->search = now;
			m_impl->scrollY = 0;
			// zur ersten Kategorie mit Treffern springen, wenn die aktuelle keine hat
			if (!m_impl->search.empty())
			{
				const std::set<uint16_t> goals = m_impl->goalSet();
				auto hits = [&](int c) {
					for (size_t i = 0; i < m_impl->topics.size(); ++i)
					{
						if (m_impl->topics[i].shown && m_impl->topics[i].cat == c && m_impl->passesFilter(static_cast<uint16_t>(i), goals)) { return true; }
					}
					return false;
				};
				if (!hits(m_impl->cat))
				{
					for (int c = 0; c < C_NUM; ++c) { if (hits(c)) { m_impl->cat = c; m_impl->laneFilter = -1; break; } }
				}
			}
		}
	}
}

void WzModResearchView::display(int xOffset, int yOffset)
{
	m_impl->displayAll(xOffset + x(), yOffset + y(), width(), height());
}

std::shared_ptr<WIDGET> WzModResearchView::findMouseTargetRecursive(W_CONTEXT *psContext, WIDGET_KEY key, bool wasPressed)
{
	auto result = WIDGET::findMouseTargetRecursive(psContext, key, wasPressed);
	m_impl->mouseX = psContext->mx - x();
	m_impl->mouseY = psContext->my - y();
	const uint32_t frame = frameGetFrameNumber();
	const int wheel = getMouseWheelSpeed().y;
	if (wheel != 0 && frame != m_impl->lastWheelFrame)
	{
		m_impl->lastWheelFrame = frame;
		if (m_impl->mouseX >= m_impl->viewX0 && m_impl->mouseX < m_impl->viewX1 && m_impl->mouseY >= m_impl->viewY0 && m_impl->mouseY < m_impl->viewY1)
		{
			const int maxScroll = std::max(0, m_impl->contentH - (m_impl->viewY1 - m_impl->viewY0));
			int target = m_impl->scrollY;
			const auto &sn = m_impl->snaps;
			if (wheel < 0)
			{
				const auto it = std::upper_bound(sn.begin(), sn.end(), m_impl->scrollY);
				target = (it != sn.end()) ? *it : maxScroll;
			}
			else
			{
				const auto it = std::lower_bound(sn.begin(), sn.end(), m_impl->scrollY);
				target = (it != sn.begin()) ? *std::prev(it) : 0;
			}
			m_impl->scrollY = std::clamp(target, 0, maxScroll);
		}
	}
	return result;
}

void WzModResearchView::clicked(W_CONTEXT *psContext, WIDGET_KEY key)
{
	m_impl->pressedHot = -1;
	if (key != WKEY_PRIMARY) { return; }
	const int lx = psContext->mx - x(), ly = psContext->my - y();
	for (int k = static_cast<int>(m_impl->hots.size()) - 1; k >= 0; --k)
	{
		const Hot &h = m_impl->hots[k];
		if (lx >= h.x0 && lx < h.x1 && ly >= h.y0 && ly < h.y1) { m_impl->pressedHot = h.id; break; }
	}
}

void WzModResearchView::released(W_CONTEXT *psContext, WIDGET_KEY key)
{
	if (key != WKEY_PRIMARY) { return; }
	const int lx = psContext->mx - x(), ly = psContext->my - y();
	for (int k = static_cast<int>(m_impl->hots.size()) - 1; k >= 0; --k)
	{
		const Hot h = m_impl->hots[k];   // Kopie: die Handlung kann die Liste ersetzen
		if (!(lx >= h.x0 && lx < h.x1 && ly >= h.y0 && ly < h.y1)) { continue; }
		if (m_impl->pressedHot != -1 && m_impl->pressedHot != h.id) { break; }
		const bool dbl = h.dbl && m_impl->lastClickId == h.id && realTime - m_impl->lastClickTime < 450;
		m_impl->lastClickId = h.id;
		m_impl->lastClickTime = realTime;
		if (dbl)
		{
			m_impl->lastClickId = -1;
			h.dbl();
		}
		else if (h.click)
		{
			h.click();
		}
		break;
	}
	m_impl->pressedHot = -1;
}

// ====================================================================== Ziele
namespace modresearchgoals
{
void tick()
{
	if (realTime - s_goalLastTick < 700) { return; }
	s_goalLastTick = realTime;
	resetGoalsIfNewGame();
	if (selectedPlayer >= MAX_PLAYERS || s_goals[selectedPlayer].goal < 0) { return; }
	if (bMultiPlayer && selectedPlayer < NetPlay.players.size() && NetPlay.players[selectedPlayer].isSpectator) { return; }
	feedGoal(selectedPlayer);
}
}
