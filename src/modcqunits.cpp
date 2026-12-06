// SPDX-License-Identifier: GPL-2.0-or-later
// MOD: Feldzug - Forschung und Entwuerfe (siehe modcqunits.h)
#include <nlohmann/json.hpp> // Must come before WZ includes

#include "modcqunits.h"

#include <algorithm>
#include <functional>
#include <iterator>
#include <map>
#include <memory>
#include <set>
#include <unordered_map>

#include "lib/framework/frame.h"
#include "lib/netplay/netplay.h"

#include "objmem.h"
#include "research.h"
#include "template.h"
#include "wzjsonhelpers.h"

namespace modcqunits
{
namespace
{
// ---------------------------------------------------------------- Tabellen (einmal gelesen)
struct Tables
{
	bool loaded = false;
	std::vector<Topic> topics;
	std::unordered_map<std::string, size_t> byId;
	std::unordered_map<std::string, std::vector<std::string>> compTopics;   // Bauteil -> Themen, die es freischalten
	std::unordered_map<std::string, int> weaponKind;                       // 0 direkt, 1 indirekt (Artillerie), 2 nur Luft
	std::unordered_map<std::string, std::string> bodyClass;
	std::unordered_map<std::string, std::string> propType;                 // Antrieb -> "Lift" (Flugzeuge), "Wheeled" ...
	nlohmann::json templates;                                              // stats/templates.json
};
Tables &tables()
{
	static Tables t;
	if (t.loaded) { return t; }
	t.loaded = true;
	auto rj = wzLoadJsonObjectFromFile("stats/research.json", true);
	if (rj.has_value() && rj->is_object())
	{
		for (auto it = rj->begin(); it != rj->end(); ++it)
		{
			if (!it->is_object()) { continue; }
			Topic tp;
			tp.id = it.key();
			tp.name = it->value("name", it.key());
			tp.points = it->value("researchPoints", 0);
			tp.power = it->value("researchPower", 0);
			for (const char *k : {"requiredResearch", "resultComponents"})
			{
				auto a = it->find(k);
				if (a == it->end() || !a->is_array()) { continue; }
				for (const auto &v : *a)
				{
					if (!v.is_string()) { continue; }
					(std::string(k) == "requiredResearch" ? tp.req : tp.comps).push_back(v.get<std::string>());
				}
			}
			t.byId[tp.id] = t.topics.size();
			for (const std::string &c : tp.comps) { t.compTopics[c].push_back(tp.id); }
			t.topics.push_back(std::move(tp));
		}
	}
	auto wj = wzLoadJsonObjectFromFile("stats/weapons.json", true);
	if (wj.has_value() && wj->is_object())
	{
		for (auto it = wj->begin(); it != wj->end(); ++it)
		{
			if (!it->is_object()) { continue; }
			bool airOnly = false;
			auto f = it->find("flags");
			if (f != it->end())
			{
				if (f->is_string()) { airOnly = f->get<std::string>().find("AirOnly") != std::string::npos; }
				else if (f->is_array()) { for (const auto &x : *f) { airOnly = airOnly || (x.is_string() && x.get<std::string>() == "AirOnly"); } }
			}
			const std::string mv = it->value("movement", std::string("DIRECT"));
			t.weaponKind[it.key()] = airOnly ? 2 : (mv.find("INDIRECT") != std::string::npos ? 1 : 0);
		}
	}
	auto bj = wzLoadJsonObjectFromFile("stats/body.json", true);
	if (bj.has_value() && bj->is_object())
	{
		for (auto it = bj->begin(); it != bj->end(); ++it) { if (it->is_object()) { t.bodyClass[it.key()] = it->value("class", std::string()); } }
	}
	auto pj = wzLoadJsonObjectFromFile("stats/propulsion.json", true);
	if (pj.has_value() && pj->is_object())
	{
		for (auto it = pj->begin(); it != pj->end(); ++it) { if (it->is_object()) { t.propType[it.key()] = it->value("type", std::string()); } }
	}
	auto tj = wzLoadJsonObjectFromFile("stats/templates.json", true);
	if (tj.has_value() && tj->is_object()) { t.templates = std::move(*tj); }
	debug(LOG_INFO, "Feldzug: %zu Forschungsthemen gelesen", t.topics.size());
	return t;
}

// ---------------------------------------------------------------- Stand
struct Slot
{
	std::string id;
	int pts = 0;
	bool paid = false;
};
struct State
{
	std::set<std::string> done;
	std::vector<Slot> slots = std::vector<Slot>(SLOTS);
	std::string goal;
	bool boost = false;   // (05.12. B5) Energie beschleunigt die Forschung
};
State s_st;
bool s_battle = false;

// Vorschlaege: die Verbands-Vorlagen der frueheren Technikstufen (stats/templates.json) - Kampffahrzeuge mit Ketten, Halbketten und
// Raedern bekommen den Unterboden-Antrieb (UBP), Cyborgs und Schwebe-/Beinfahrzeuge bleiben
const char *const PROPOSALS[] = {
	// Infanterie (Cyborgs)
	"Cyb-Chain-GROUND", "Cyb-Cannon-GROUND", "Cyb-Flamer-GROUND", "Cyb-Gren", "Cyb-Hvy-Mcannon", "Cyb-Hvy-A-T", "Cyb-RotMG-GROUND",
	"Cyb-Hvy-HPV", "Cyb-Rocket-GROUND", "Cyb-Hvy-RailGunner", "Cyb-Hvy-PulseLsr", "MP-Cyb-Needle-GRD", "Cyb-Laser1-GROUND", "MP-Cyb-ATmiss-GRD",
	"Cyb-Hvy-TK",
	// Schuetzenpanzer / Transportpanzer / Panzer
	// (Wunsch 06.12. "halbwegs realistisch: Underbody-Ketten/Raeder, Zwillings-MG -> BMP/BTR/APC; Python + Underbody-Kette + leichte/mittlere
	// Kanone = Schuetzenpanzer"): eigene Vorlagen in data/base/diffs/collapse/stats/templates.json (mit Unterboden-Antrieb, siehe loadDesigns)
	"CQ-APC-TwinMG-Trk", "CQ-BTR-TwinMG-Whl", "CQ-BTR-HMG-Whl", "CQ-BMP-LtCan-Trk", "CQ-BMP-MedCan-Trk",
	"CobraHMGHalfTrack", "P6-M-QMG1-HT", "CobraMedCnTrks", "CobraHvyCnTrks", "CobraTrkLancer", "PythonHvyCnTrks", "PythonTKTracks",
	"P0cam3PyHPVcanTrk", "PythonMedCnTrks", "PhytonHTrackAssGun", "A-Veng-Trk-Rail", "A-Veng-Trk-Scourge", "A-Tiger-Trk-HC",
	"SK-Retre-Track-RailGun", "SK-Retre-Track-PulseLsr",
	// Artillerie
	"CobraMortarHalfTrack", "CobraHvyMortarHalftrack", "CobraMRLHalftrack", "CobraSensorHalftrack", "SK-Scorp-Hover-Bombard", "CobraMRLTracks",
	"SK-Retre-Htrk-Pepper",
	// Flak
	"P0cam3PyFlakHT",
	// (Nutzer 04.12. 22:57 "neue Strikeforce-Variante: Luftstaffel") Flugzeuge
	"P6-L-LTAT-V", "P6-L-Bomb1-V", "CO-L-RotMG-VTOL", "SK-Bug-VTOL-BB", "SK-Panther-VTOL-TK", "SK-Scorpion-VTOL-Hbomb", "SK-Retal-VTOL-Scourge",
	"NX-L-Rail1-VTOL", "SK-Retre-VTOL-PulseLsr", "SK-Retre-VTOL-HBB",
};

// Startstand eines neuen Feldzugs (= fruehere Technikstufe 1) und Umrechnung alter Spielstaende (Stufe 2, ab 3 alle Vorschlaege)
const char *const TIER1[] = {"Cyb-Chain-GROUND", "Cyb-Cannon-GROUND", "Cyb-Flamer-GROUND", "Cyb-Gren", "CobraHMGHalfTrack", "P6-M-QMG1-HT",
	"CobraMedCnTrks", "CobraHvyCnTrks", "CobraTrkLancer", "CobraMortarHalfTrack", "CobraHvyMortarHalftrack", "CobraMRLHalftrack",
	"CobraSensorHalftrack", "P0cam3PyFlakHT"};
const char *const TIER2[] = {"Cyb-Hvy-Mcannon", "Cyb-Hvy-A-T", "Cyb-RotMG-GROUND", "Cyb-Hvy-HPV", "Cyb-Rocket-GROUND", "PhytonHTrackAssGun",
	"PythonHvyCnTrks", "PythonTKTracks", "P0cam3PyHPVcanTrk", "PythonMedCnTrks", "SK-Scorp-Hover-Bombard", "CobraMRLTracks"};

std::vector<Design> s_designs;
bool s_designsLoaded = false;

std::string str(const nlohmann::json &j, const char *k)
{
	auto it = j.find(k);
	return it != j.end() && it->is_string() ? it->get<std::string>() : std::string();
}

bool realPart(const std::string &s) { return !s.empty() && s.rfind("ZNULL", 0) != 0; }

int chainPoints(const std::string &id, std::set<std::string> &seen)
{
	if (!seen.insert(id).second) { return 0; }
	const Topic *t = topic(id);
	if (t == nullptr) { return 0; }
	int p = t->points;
	for (const std::string &r : t->req) { p += chainPoints(r, seen); }
	return p;
}

std::vector<std::string> partsOf(const Design &d)
{
	std::vector<std::string> v = {d.body, d.prop, d.sensor, d.construct, d.repair, d.ecm, d.brain};
	v.insert(v.end(), d.weapons.begin(), d.weapons.end());
	v.erase(std::remove_if(v.begin(), v.end(), [](const std::string &s) { return !realPart(s); }), v.end());
	return v;
}

/// guenstigstes Thema, das ein Bauteil freischaltet ("" = braucht keine Forschung)
std::string cheapestUnlocker(const std::string &comp)
{
	Tables &t = tables();
	auto it = t.compTopics.find(comp);
	if (it == t.compTopics.end()) { return std::string(); }
	std::string best;
	int bestPts = 0;
	for (const std::string &id : it->second)
	{
		if (researched(id)) { return id; }
		int p = 0;
		for (const std::string &s : missingSteps(id)) { const Topic *tp = topic(s); p += tp != nullptr ? tp->points : 0; }
		if (best.empty() || p < bestPts) { best = id; bestPts = p; }
	}
	return best;
}

bool partUnlocked(const std::string &comp)
{
	Tables &t = tables();
	auto it = t.compTopics.find(comp);
	if (it == t.compTopics.end()) { return true; }
	for (const std::string &id : it->second) { if (researched(id)) { return true; } }
	return false;
}

Design designFrom(const nlohmann::json &j, const std::string &key, bool proposal)
{
	Tables &t = tables();
	Design d;
	d.key = key;
	d.name = str(j, "name");
	d.type = str(j, "type");
	d.body = str(j, "body");
	d.prop = str(j, "propulsion");
	d.sensor = str(j, "sensor");
	d.construct = str(j, "construct");
	d.repair = str(j, "repair");
	d.ecm = str(j, "ecm");
	d.brain = str(j, "brain");
	auto w = j.find("weapons");
	if (w != j.end() && w->is_array()) { for (const auto &x : *w) { if (x.is_string()) { d.weapons.push_back(x.get<std::string>()); } } }
	d.proposal = proposal;
	// Art: Flugzeug-Antrieb -> Luftstaffel; Cyborg-Rumpf -> Infanterie; nur Luftziele -> Flak; indirekt feuernd oder Sensor -> Artillerie;
	// Bau/Reparatur -> Sonstiges
	const std::string bc = t.bodyClass.count(d.body) ? t.bodyClass[d.body] : std::string();
	int kind = -1;
	for (const std::string &wn : d.weapons) { auto k = t.weaponKind.find(wn); if (k != t.weaponKind.end()) { kind = std::max(kind, k->second == 0 ? 0 : k->second); } }
	const std::string pt = t.propType.count(d.prop) ? t.propType[d.prop] : std::string();
	// Bau-/Reparatureinheiten ohne Waffe -> Sonstiges (Kampf-Cyborgs der Mod tragen zusaetzlich einen Spaten fuer Graeben)
	if ((realPart(d.construct) || realPart(d.repair)) && d.weapons.empty()) { d.cat = CAT_OTHER; }
	else if (pt == "Lift" && !d.weapons.empty() && d.prop != "SpaceDrive") { d.cat = CAT_AIR; }
	else if (bc == "Cyborgs" || d.type.rfind("CYBORG", 0) == 0) { d.cat = CAT_INF; }
	else if (kind == 2) { d.cat = CAT_AA; }
	else if (kind == 1 || (d.weapons.empty() && realPart(d.sensor))) { d.cat = CAT_ARTY; }
	else if (d.weapons.empty()) { d.cat = CAT_OTHER; }
	else { d.cat = CAT_ARMOUR; }
	std::set<std::string> seen;
	for (const std::string &p : partsOf(d))
	{
		auto it = t.compTopics.find(p);
		if (it == t.compTopics.end() || it->second.empty()) { continue; }
		d.depth += chainPoints(it->second.front(), seen);
	}
	return d;
}

void loadDesigns()
{
	s_designsLoaded = true;
	s_designs.clear();
	Tables &t = tables();
	std::set<std::string> have;
	for (const char *id : PROPOSALS)
	{
		auto it = t.templates.find(id);
		if (it == t.templates.end() || !it->is_object()) { continue; }
		nlohmann::json j = *it;
		const std::string prop = str(j, "propulsion");
		const std::string bc = t.bodyClass.count(str(j, "body")) ? t.bodyClass[str(j, "body")] : std::string();
		const bool ubp = bc == "Droids" && (prop == "tracked01" || prop == "HalfTrack" || prop == "wheeled01");
		if (ubp)
		{
			j["propulsion"] = prop + "-Under";
			j["name"] = str(j, "name") + " (UBP)";
		}
		Design d = designFrom(j, std::string(ubp ? "ubp:" : "tpl:") + id, true);
		if (d.cat == CAT_OTHER || !have.insert(d.body + "|" + d.prop + "|" + (d.weapons.empty() ? d.sensor : d.weapons[0])).second) { continue; }
		s_designs.push_back(std::move(d));
	}
	// eigene Entwuerfe (Stern im Einheiten-Designer, userdata/mp/templates.json)
	auto uj = wzLoadJsonObjectFromFile("userdata/mp/templates.json", true);
	if (uj.has_value() && uj->is_object())
	{
		auto arr = uj->find("templates");
		if (arr != uj->end() && arr->is_array())
		{
			int n = 0;
			for (const auto &j : *arr)
			{
				if (!j.is_object()) { continue; }
				Design d = designFrom(j, "user:" + std::to_string(n++), false);
				if (d.cat == CAT_OTHER || d.body.empty() || d.prop.empty()) { continue; }
				s_designs.push_back(std::move(d));
			}
		}
	}
	debug(LOG_INFO, "Feldzug: %zu Entwuerfe", s_designs.size());
}

nlohmann::json templateJson(const Design &d)
{
	nlohmann::json j = nlohmann::json::object();
	j["name"] = d.name;
	j["type"] = d.type.empty() ? std::string("DROID") : d.type;
	j["body"] = d.body;
	j["propulsion"] = d.prop;
	if (!d.weapons.empty()) { j["weapons"] = d.weapons; }
	if (realPart(d.sensor)) { j["sensor"] = d.sensor; }
	if (realPart(d.construct)) { j["construct"] = d.construct; }
	if (realPart(d.repair)) { j["repair"] = d.repair; }
	if (realPart(d.ecm)) { j["ecm"] = d.ecm; }
	if (realPart(d.brain)) { j["brain"] = d.brain; }
	return j;
}
} // namespace

// ---------------------------------------------------------------- Forschung
const Topic *topic(const std::string &id)
{
	Tables &t = tables();
	auto it = t.byId.find(id);
	return it == t.byId.end() ? nullptr : &t.topics[it->second];
}

size_t topicCount()
{
	return tables().topics.size();
}

std::vector<std::string> topicIds()
{
	std::vector<std::string> out;
	for (const Topic &t : tables().topics) { out.push_back(t.id); }
	return out;
}

int daysFor(const Topic &t)
{
	return std::max(1, (t.points + RP_PER_SLOT_DAY - 1) / RP_PER_SLOT_DAY);
}

void reset()
{
	loadLegacyTech(1);   // Startstand: was die Verbaende der frueheren Stufe 1 brauchten (Cobra, Ketten, MG, Kanonen, Moerser, Flak, Cyborgs)
}

void loadState(const std::string &json)
{
	s_st = State();
	try
	{
		const nlohmann::json j = nlohmann::json::parse(json);
		for (const auto &d : j.value("done", nlohmann::json::array())) { if (d.is_string()) { s_st.done.insert(d.get<std::string>()); } }
		size_t k = 0;
		const auto saved = j.value("slots", nlohmann::json::array());
		s_st.slots.resize(std::clamp<size_t>(saved.size(), static_cast<size_t>(SLOTS), static_cast<size_t>(MAX_SLOTS)));   // (05.12. B5) mit Forschungsbasen mehr Plaetze
		for (const auto &s : saved)
		{
			if (k >= s_st.slots.size() || !s.is_object()) { break; }
			s_st.slots[k].id = s.value("id", std::string());
			s_st.slots[k].pts = s.value("pts", 0);
			s_st.slots[k].paid = s.value("paid", false);
			if (topic(s_st.slots[k].id) == nullptr) { s_st.slots[k] = Slot(); }
			++k;
		}
		s_st.goal = j.value("goal", std::string());
		s_st.boost = j.value("boost", false);
	}
	catch (const std::exception &e)
	{
		debug(LOG_ERROR, "Feldzug: Forschungsstand nicht lesbar: %s", e.what());
	}
}

std::set<std::string> tierSet(int tech);

void loadLegacyTech(int tech)
{
	s_st = State();
	s_st.done = tierSet(tech);
}

std::set<std::string> tierSet(int tech)
{
	std::set<std::string> out;
	std::vector<const char *> ids(std::begin(TIER1), std::end(TIER1));
	if (tech >= 2) { ids.insert(ids.end(), std::begin(TIER2), std::end(TIER2)); }
	if (tech >= 3) { ids.insert(ids.end(), std::begin(PROPOSALS), std::end(PROPOSALS)); }
	Tables &t = tables();
	for (const char *id : ids)
	{
		auto it = t.templates.find(id);
		if (it == t.templates.end() || !it->is_object()) { continue; }
		const Design d = designFrom(*it, "", true);
		for (const std::string &p : partsOf(d))
		{
			const std::string u = cheapestUnlocker(p);
			if (u.empty()) { continue; }
			// ganze Kette (ohne Ruecksicht auf den aktuellen Stand)
			std::vector<std::string> stack = {u};
			while (!stack.empty())
			{
				const std::string cur = stack.back();
				stack.pop_back();
				const Topic *tp = topic(cur);
				if (tp == nullptr || !out.insert(cur).second) { continue; }
				for (const std::string &r : tp->req) { stack.push_back(r); }
			}
		}
	}
	if (tech >= 4) { for (const Topic &tp : t.topics) { out.insert(tp.id); } }
	return out;
}

std::string saveState()
{
	nlohmann::json j = nlohmann::json::object();
	j["done"] = std::vector<std::string>(s_st.done.begin(), s_st.done.end());
	nlohmann::json sl = nlohmann::json::array();
	for (const Slot &s : s_st.slots) { sl.push_back({{"id", s.id}, {"pts", s.pts}, {"paid", s.paid}}); }
	j["slots"] = sl;
	j["goal"] = s_st.goal;
	j["boost"] = s_st.boost;
	return j.dump();
}

bool researched(const std::string &id)
{
	return s_st.done.count(id) != 0;
}

size_t researchedCount()
{
	return s_st.done.size();
}

bool inSlot(const std::string &id)
{
	for (const Slot &s : s_st.slots) { if (s.id == id) { return true; } }
	return false;
}

bool canStart(const std::string &id)
{
	const Topic *t = topic(id);
	if (t == nullptr || researched(id) || inSlot(id)) { return false; }
	for (const std::string &r : t->req) { if (topic(r) != nullptr && !researched(r)) { return false; } }
	return true;
}

bool startTopic(const std::string &id)
{
	if (!canStart(id)) { return false; }
	for (Slot &s : s_st.slots)
	{
		if (s.id.empty()) { s = Slot(); s.id = id; return true; }
	}
	return false;
}

std::string goal()
{
	return s_st.goal;
}

void setGoal(const std::string &id)
{
	s_st.goal = topic(id) != nullptr ? id : std::string();
}

std::vector<std::string> missingSteps(const std::string &id)
{
	std::vector<std::string> out;
	if (topic(id) == nullptr) { return out; }
	std::set<std::string> seen;
	std::map<std::string, int> depth;
	std::vector<std::string> stack = {id};
	while (!stack.empty())
	{
		const std::string cur = stack.back();
		stack.pop_back();
		if (researched(cur) || !seen.insert(cur).second) { continue; }
		const Topic *t = topic(cur);
		if (t == nullptr) { continue; }
		out.push_back(cur);
		for (const std::string &r : t->req) { stack.push_back(r); }
	}
	// Voraussetzungen zuerst: nach Tiefe (laengste Kette zu einem freien Thema)
	std::function<int(const std::string &)> dep = [&](const std::string &x) -> int {
		auto it = depth.find(x);
		if (it != depth.end()) { return it->second; }
		depth[x] = 0;
		const Topic *t = topic(x);
		int d = 0;
		if (t != nullptr) { for (const std::string &r : t->req) { if (!researched(r) && topic(r) != nullptr) { d = std::max(d, dep(r) + 1); } } }
		depth[x] = d;
		return d;
	};
	std::stable_sort(out.begin(), out.end(), [&](const std::string &a, const std::string &b) { return dep(a) < dep(b); });
	return out;
}

std::vector<SlotInfo> slots()
{
	std::vector<SlotInfo> v;
	for (const Slot &s : s_st.slots)
	{
		SlotInfo i;
		i.id = s.id;
		const Topic *t = topic(s.id);
		if (t != nullptr)
		{
			i.name = t->name;
			i.percent = t->points > 0 ? std::clamp(s.pts * 100 / t->points, 0, 100) : 100;
			const int rate = RP_PER_SLOT_DAY + (s_st.boost ? BOOST_RP : 0);   // (05.12. B5) mit Beschleunigung schneller
			i.daysLeft = std::max(0, (t->points - s.pts + rate - 1) / rate);
			i.paid = s.paid;
		}
		v.push_back(i);
	}
	return v;
}

std::vector<std::string> advanceDay(int &power)
{
	std::vector<std::string> finished;
	// freie Plaetze aus dem Ziel belegen
	if (!s_st.goal.empty())
	{
		if (researched(s_st.goal)) { s_st.goal.clear(); }
		else
		{
			for (const std::string &step : missingSteps(s_st.goal))
			{
				if (canStart(step) && !startTopic(step)) { break; }
			}
		}
	}
	for (Slot &s : s_st.slots)
	{
		const Topic *t = topic(s.id);
		if (t == nullptr) { s = Slot(); continue; }
		if (!s.paid)
		{
			if (power < t->power) { continue; }   // wartet auf Energie
			power -= t->power;
			s.paid = true;
		}
		s.pts += RP_PER_SLOT_DAY;
		if (s_st.boost && power - BOOST_COST >= BOOST_RESERVE) { power -= BOOST_COST; s.pts += BOOST_RP; }   // (05.12. B5) Energie beschleunigt
		if (s.pts >= t->points)
		{
			s_st.done.insert(s.id);
			finished.push_back(t->name);
			s = Slot();
		}
	}
	if (!s_st.goal.empty() && researched(s_st.goal)) { s_st.goal.clear(); }
	return finished;
}

void setExtraSlots(int n)
{
	const size_t want = static_cast<size_t>(std::clamp(SLOTS + n, SLOTS, MAX_SLOTS));
	if (s_st.slots.size() == want) { return; }
	if (s_st.slots.size() > want)
	{
		// Forschungsbasis verloren: die hinteren Plaetze fallen weg - ihre Themen gehen auf freie vordere Plaetze, sonst verloren
		for (size_t k = want; k < s_st.slots.size(); ++k)
		{
			if (s_st.slots[k].id.empty()) { continue; }
			for (size_t f = 0; f < want; ++f) { if (s_st.slots[f].id.empty()) { s_st.slots[f] = s_st.slots[k]; break; } }
		}
	}
	s_st.slots.resize(want);
}

int slotCount() { return static_cast<int>(s_st.slots.size()); }

int *s_power = nullptr;
void bindPower(int *p) { s_power = p; }
int power() { return s_power != nullptr ? *s_power : -1; }

int finishNowCost(const std::string &id)
{
	for (const Slot &s : s_st.slots)
	{
		if (s.id != id || id.empty()) { continue; }
		const Topic *t = topic(id);
		if (t == nullptr) { return -1; }
		const int remaining = std::max(0, t->points - s.pts);
		return (remaining * INSTANT_PER_100RP + 99) / 100 + (s.paid ? 0 : t->power);
	}
	return -1;
}

bool finishNow(const std::string &id)
{
	const int cost = finishNowCost(id);
	if (cost < 0 || s_power == nullptr || *s_power < cost) { return false; }
	*s_power -= cost;
	for (Slot &s : s_st.slots) { if (s.id == id) { s = Slot(); } }
	s_st.done.insert(id);
	if (!s_st.goal.empty() && researched(s_st.goal)) { s_st.goal.clear(); }
	return true;
}
bool boost() { return s_st.boost; }
void setBoost(bool on) { s_st.boost = on; }

int techLevel()
{
	if (researched("R-Vehicle-Body13") || researched("R-Vehicle-Body14")) { return 4; }
	if (researched("R-Vehicle-Body09") || researched("R-Vehicle-Body10")) { return 3; }
	if (researched("R-Vehicle-Body11") || researched("R-Vehicle-Body12")) { return 2; }
	return 1;
}

// ---------------------------------------------------------------- Entwuerfe
const std::vector<Design> &designs()
{
	if (!s_designsLoaded) { loadDesigns(); }
	return s_designs;
}

void reloadDesigns()
{
	s_designsLoaded = false;
}

bool unlocked(const Design &d)
{
	for (const std::string &p : partsOf(d)) { if (!partUnlocked(p)) { return false; } }
	return true;
}

std::vector<std::string> missingFor(const Design &d, int *steps)
{
	std::vector<std::string> out;
	std::set<std::string> all;
	for (const std::string &p : partsOf(d))
	{
		if (partUnlocked(p)) { continue; }
		const std::string u = cheapestUnlocker(p);
		if (u.empty() || std::find(out.begin(), out.end(), u) != out.end()) { continue; }
		out.push_back(u);
		for (const std::string &s : missingSteps(u)) { all.insert(s); }
	}
	if (steps != nullptr) { *steps = static_cast<int>(all.size()); }
	return out;
}

std::vector<const Design *> armyDesigns(int armyType)
{
	std::vector<const Design *> byCat[CAT_OTHER];
	for (const Design &d : designs())
	{
		if (d.cat < CAT_OTHER && unlocked(d)) { byCat[d.cat].push_back(&d); }
	}
	for (auto &v : byCat) { std::stable_sort(v.begin(), v.end(), [](const Design *a, const Design *b) { return a->depth > b->depth; }); }
	auto top = [&](int cat, size_t n) {
		std::vector<const Design *> v(byCat[cat].begin(), byCat[cat].begin() + static_cast<std::ptrdiff_t>(std::min(n, byCat[cat].size())));
		return v;
	};
	std::vector<const Design *> mainList;
	if (armyType == 5)
	{
		// Luftstaffel: nur Flugzeuge (ohne Flugzeug-Entwurf keine Staffel)
		mainList = top(CAT_AIR, 3);
		if (mainList.empty()) { return {}; }
		std::vector<const Design *> air;
		for (int k = 0; k < 10; ++k) { air.push_back(mainList[static_cast<size_t>(k) % mainList.size()]); }
		return air;
	}
	if (armyType == 4)
	{
		for (int c : {CAT_ARMOUR, CAT_INF, CAT_ARTY}) { for (const Design *d : top(c, 2)) { mainList.push_back(d); } }
	}
	else
	{
		const int cat = armyType == 0 ? CAT_INF : (armyType == 2 ? CAT_ARTY : (armyType == 3 ? CAT_AA : CAT_ARMOUR));
		mainList = top(cat, 3);
	}
	if (mainList.empty()) { mainList = top(CAT_ARMOUR, 3); }
	if (mainList.empty()) { mainList = top(CAT_INF, 3); }
	if (mainList.empty()) { return {}; }
	std::vector<const Design *> out;
	for (int k = 0; k < 8; ++k) { out.push_back(mainList[static_cast<size_t>(k) % mainList.size()]); }
	const auto aa = top(CAT_AA, 1);
	out.push_back(aa.empty() ? mainList[0] : aa[0]);
	const auto sup = top(armyType == 1 ? CAT_INF : CAT_ARMOUR, 1);
	out.push_back(sup.empty() ? mainList[0] : sup[0]);
	return out;
}

std::vector<const Design *> lockedFor(int armyType)
{
	std::vector<std::pair<int, const Design *>> v;
	for (const Design &d : designs())
	{
		if (d.cat >= CAT_OTHER || unlocked(d)) { continue; }
		const bool fits = armyType == 4 ? (d.cat != CAT_AIR) : (d.cat == (armyType == 0 ? CAT_INF : armyType == 2 ? CAT_ARTY : armyType == 3 ? CAT_AA : armyType == 5 ? CAT_AIR : CAT_ARMOUR));
		if (!fits) { continue; }
		int steps = 0;
		missingFor(d, &steps);
		v.push_back({steps, &d});
	}
	std::stable_sort(v.begin(), v.end(), [](const std::pair<int, const Design *> &a, const std::pair<int, const Design *> &b) { return a.first < b.first; });
	std::vector<const Design *> out;
	for (const auto &p : v) { out.push_back(p.second); }
	return out;
}

bool buildTemplate(const Design &d, DROID_TEMPLATE &out)
{
	if (!loadTemplateCommon(templateJson(d), out)) { return false; }
	out.id = WzString::fromUtf8("cq-" + d.key);
	out.name = WzString::fromUtf8(d.name);
	truncateTemplateName(out.name);
	return true;
}

// ---------------------------------------------------------------- Schlacht
void setBattle(bool active) { s_battle = active; }
bool battleActive() { return s_battle; }
bool researchMode() { return s_battle; }

void applyToGame(unsigned player)
{
	if (player >= MAX_PLAYERS) { return; }
	int applied = 0;
	for (const std::string &id : s_st.done)
	{
		RESEARCH *r = getResearch(id.c_str());
		if (r == nullptr || r->index >= asPlayerResList[player].size() || IsResearchCompleted(&asPlayerResList[player][r->index])) { continue; }
		researchResult(r->index, static_cast<UBYTE>(player), false, nullptr, false);
		++applied;
	}
	// Fabriken: nur die freien Entwuerfe (dazu bleiben Lastwagen und Bau-Cyborgs)
	enumerateTemplates(static_cast<int>(player), [](DROID_TEMPLATE *t) {
		if (t->droidType != DROID_CONSTRUCT && t->droidType != DROID_CYBORG_CONSTRUCT) { t->hidden = true; }
		return true;
	});
	int added = 0;
	for (const Design &d : designs())
	{
		if (!unlocked(d)) { continue; }
		DROID_TEMPLATE tmpl;
		if (!buildTemplate(d, tmpl)) { continue; }
		tmpl.multiPlayerID = generateNewObjectId();
		tmpl.prefab = false;
		tmpl.stored = false;
		tmpl.enabled = true;
		tmpl.hidden = false;
		addTemplate(static_cast<int>(player), std::make_unique<DROID_TEMPLATE>(tmpl));
		++added;
	}
	rebuildLocalTemplates(player);
	debug(LOG_INFO, "Feldzug: %d Forschungen eingetragen, %d Entwuerfe in den Fabriken", applied, added);
}

void applyTier(unsigned player, int tier)
{
	if (player >= MAX_PLAYERS || tier <= 1) { return; }
	int n = 0;
	for (const std::string &id : tierSet(tier))
	{
		RESEARCH *r = getResearch(id.c_str());
		if (r == nullptr || r->index >= asPlayerResList[player].size() || IsResearchCompleted(&asPlayerResList[player][r->index])) { continue; }
		researchResult(r->index, static_cast<UBYTE>(player), false, nullptr, false);
		++n;
	}
	debug(LOG_INFO, "Feldzug: Gegner %u mit Technikstufe %d (%d Forschungen)", player, tier, n);
}
}
