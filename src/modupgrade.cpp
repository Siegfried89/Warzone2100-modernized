// SPDX-License-Identifier: GPL-2.0-or-later
// MOD: Ausbau-Bauwerke wie Module (siehe modupgrade.h)
#include <nlohmann/json.hpp> // vor den WZ-Headern
#include "modupgrade.h"

#include "lib/framework/frame.h"
#include "lib/framework/file.h"

#include "structure.h"
#include "stats.h"
#include "structuredef.h"
#include "map.h"
#include "game_world.h"
#include "objmem.h"
#include "power.h"
#include "lib/gamelib/gtime.h"
#include "lib/netplay/sync_debug.h"

#include <algorithm>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <vector>

namespace modupgrade
{
namespace
{
bool s_loaded = false;
std::unordered_map<std::string, std::string> s_base;   // Ausbau-ID -> Grundbauwerk-ID
// (24.11.) Grundbauwerk-ID -> (gesetztes Bauwerk -> Ergebnis)
std::unordered_map<std::string, std::vector<std::pair<std::string, std::string>>> s_combine;

void load()
{
	s_loaded = true;
	std::vector<char> buf;
	if (!loadFileToBufferVector("stats/structupgrades.json", buf, false, false) || buf.empty()) { return; }
	nlohmann::json j = nlohmann::json::parse(buf.begin(), buf.end(), nullptr, false);
	if (j.is_discarded() || !j.is_object()) { return; }
	for (auto it = j.begin(); it != j.end(); ++it)
	{
		if (it.value().is_string()) { s_base[it.key()] = it.value().get<std::string>(); }
	}
	buf.clear();
	if (!loadFileToBufferVector("stats/structcombine.json", buf, false, false) || buf.empty()) { return; }
	nlohmann::json c = nlohmann::json::parse(buf.begin(), buf.end(), nullptr, false);
	if (c.is_discarded() || !c.is_object()) { return; }
	for (auto it = c.begin(); it != c.end(); ++it)
	{
		if (!it.value().is_object()) { continue; }
		for (auto jt = it.value().begin(); jt != it.value().end(); ++jt)
		{
			if (jt.value().is_string()) { s_combine[it.key()].emplace_back(jt.key(), jt.value().get<std::string>()); }
		}
	}
}

STRUCTURE_STATS *statsOf(const std::string &id)
{
	for (UDWORD i = 0; i < numStructureStats; ++i) { if (asStructureStats[i].id.toStdString() == id) { return &asStructureStats[i]; } }
	return nullptr;
}

const std::string *baseOf(const STRUCTURE_STATS *psStats)
{
	if (psStats == nullptr) { return nullptr; }
	if (!s_loaded) { load(); }
	if (s_base.empty()) { return nullptr; }
	const auto it = s_base.find(psStats->id.toStdString());
	return it != s_base.end() ? &it->second : nullptr;
}
}

bool isUpgrade(const STRUCTURE_STATS *psStats)
{
	return baseOf(psStats) != nullptr;
}

bool canReplace(const STRUCTURE_STATS *psNew, const STRUCTURE *psOld, unsigned player)
{
	const std::string *base = baseOf(psNew);
	if (base == nullptr || psOld == nullptr || psOld->died || psOld->pStructureType == nullptr) { return false; }
	if (psOld->status != SS_BUILT || player >= MAX_PLAYERS || psOld->player != player) { return false; }   // nur das eigene, fertige Grundbauwerk
	return psOld->pStructureType->id.toStdString() == *base;
}

STRUCTURE_STATS *combineResult(const STRUCTURE_STATS *psPlaced, const STRUCTURE *psOld, unsigned player)
{
	if (psPlaced == nullptr || psOld == nullptr || psOld->died || psOld->pStructureType == nullptr) { return nullptr; }
	if (psOld->status != SS_BUILT || player >= MAX_PLAYERS || psOld->player != player) { return nullptr; }
	if (!s_loaded) { load(); }
	if (s_combine.empty()) { return nullptr; }
	const auto ct = s_combine.find(psOld->pStructureType->id.toStdString());
	if (ct == s_combine.end()) { return nullptr; }
	const std::string placed = psPlaced->id.toStdString();
	for (const auto &pr : ct->second)
	{
		if (pr.first == placed) { return statsOf(pr.second); }
	}
	return nullptr;
}

STRUCTURE_STATS *combineAt(const STRUCTURE_STATS *psPlaced, int worldX, int worldY, unsigned player)
{
	if (psPlaced == nullptr || !worldOnMap(gameWorld.map, worldX, worldY)) { return nullptr; }
	if (!s_loaded) { load(); }
	if (s_combine.empty()) { return nullptr; }
	const MAPTILE *psTile = worldTile(gameWorld.map, worldX, worldY);
	if (psTile == nullptr || !TileHasStructure(psTile)) { return nullptr; }
	return combineResult(psPlaced, static_cast<const STRUCTURE *>(psTile->psObject), player);
}

bool combinesInto(const STRUCTURE_STATS *psPlaced, const STRUCTURE_STATS *psResult)
{
	if (psPlaced == nullptr || psResult == nullptr) { return false; }
	if (!s_loaded) { load(); }
	const std::string placed = psPlaced->id.toStdString(), result = psResult->id.toStdString();
	for (const auto &kv : s_combine)
	{
		for (const auto &pr : kv.second) { if (pr.first == placed && pr.second == result) { return true; } }
	}
	return false;
}

// ------------------------------------------------------------------------------------------------------------------------------
// MOD (Nutzer 11.12. 19:02 "Neues upgrade system (fuer absoulut alles): Von nun an muss und kann man nicht mehr die Gebaeudeupgrades
// (module) per Construction Fahrzeuge bauen- sondern man klickt auf das Gebaeude und man kann sie so upgraden ... Auch dowgraden geht
// wieder (kostet wieder ...)"): Bauwerks-Familien (stats/modstructfamilies.json + Paare aus structupgrades.json). Umbau ohne Baufahrzeug:
// das alte Bauwerk wird durch das neue (im Bau) ersetzt und baut sich selbst fertig (SELF_RATE Baupunkte je Sekunde); beim Aufwerten
// gibt es 80 % des alten Preises zurueck, beim Abwerten nichts (kein Hin-und-her-Ausnutzen). Module ebenso per Klick.
namespace
{
constexpr int SELF_RATE = 30;   // Baupunkte je Sekunde (etwa drei Baufahrzeuge)
bool s_famLoaded = false;
std::vector<std::vector<std::string>> s_fam;
std::unordered_map<std::string, int> s_famOf;
std::unordered_set<std::string> s_heads;
const STRUCTURE *s_forceOld = nullptr;
struct SelfBuild { uint32_t id; unsigned player; uint32_t last; int carry; };
std::vector<SelfBuild> s_self;

std::string stripTurn(std::string id)
{
	for (const char *suf : { "R180", "R270", "R90" })
	{
		const size_t n = std::char_traits<char>::length(suf);
		if (id.size() > n && id.compare(id.size() - n, n, suf) == 0) { id.resize(id.size() - n); break; }
	}
	return id;
}

void loadFamilies()
{
	s_famLoaded = true;
	if (!s_loaded) { load(); }
	std::vector<char> buf;
	if (loadFileToBufferVector("stats/modstructfamilies.json", buf, false, false) && !buf.empty())
	{
		nlohmann::json j = nlohmann::json::parse(buf.begin(), buf.end(), nullptr, false);
		if (!j.is_discarded() && j.is_object() && j.contains("families") && j["families"].is_array())
		{
			for (const auto &f : j["families"])
			{
				if (!f.is_object() || !f.contains("members") || !f["members"].is_array()) { continue; }
				std::vector<std::string> mem;
				for (const auto &m : f["members"]) { if (m.is_string()) { mem.push_back(m.get<std::string>()); } }
				if (f.contains("heads") && f["heads"].is_array())
				{
					for (const auto &h : f["heads"]) { if (h.is_string()) { s_heads.insert(h.get<std::string>()); } }
				}
				const int fi = static_cast<int>(s_fam.size());
				for (const std::string &m : mem) { if (!s_famOf.count(m)) { s_famOf[m] = fi; } }
				s_fam.push_back(std::move(mem));
			}
		}
	}
	// Paare aus structupgrades.json (Ausbau -> Grundbauwerk): in die Familie des einen, sonst eine neue
	for (const auto &kv : s_base)
	{
		const auto a = s_famOf.find(kv.first), b = s_famOf.find(kv.second);
		if (a != s_famOf.end() && b != s_famOf.end()) { continue; }
		int fi;
		if (a != s_famOf.end()) { fi = a->second; }
		else if (b != s_famOf.end()) { fi = b->second; }
		else { fi = static_cast<int>(s_fam.size()); s_fam.emplace_back(); }
		for (const std::string &m : { kv.second, kv.first })
		{
			if (s_famOf.count(m)) { continue; }
			s_famOf[m] = fi;
			s_fam[static_cast<size_t>(fi)].push_back(m);
		}
	}
	debug(LOG_INFO, "MOD Ausbau: %zu Bauwerks-Familien", s_fam.size());
}

int familyOf(const STRUCTURE_STATS *st)
{
	if (st == nullptr) { return -1; }
	if (!s_famLoaded) { loadFamilies(); }
	const auto it = s_famOf.find(stripTurn(st->id.toStdString()));
	return it != s_famOf.end() ? it->second : -1;
}

bool available(const STRUCTURE_STATS *st, unsigned player)
{
	if (st == nullptr || player >= MAX_PLAYERS || apStructTypeLists[player] == nullptr) { return false; }
	const int idx = static_cast<int>(st - asStructureStats);
	return idx >= 0 && static_cast<UDWORD>(idx) < numStructureStats && apStructTypeLists[player][idx] == AVAILABLE;
}

STRUCTURE_STATS *moduleStatsFor(STRUCTURE_TYPE moduleType)
{
	for (UDWORD i = 0; i < numStructureStats; ++i) { if (asStructureStats[i].type == moduleType) { return &asStructureStats[i]; } }
	return nullptr;
}
}

std::vector<STRUCTURE_STATS *> switchOptions(const STRUCTURE *psOld, unsigned player)
{
	std::vector<STRUCTURE_STATS *> out;
	if (psOld == nullptr || psOld->died || psOld->status != SS_BUILT || psOld->player != player || isSelfBuilding(psOld)) { return out; }
	const int fi = familyOf(psOld->pStructureType);
	if (fi < 0) { return out; }
	const std::string cur = stripTurn(psOld->pStructureType->id.toStdString());
	for (const std::string &m : s_fam[static_cast<size_t>(fi)])
	{
		if (m == cur) { continue; }
		STRUCTURE_STATS *st = statsOf(m);
		if (st == nullptr || !available(st, player)) { continue; }
		// gleiche Grundflaeche (sonst passt der Umbau nicht auf den Platz)
		if (st->baseWidth != psOld->pStructureType->baseWidth || st->baseBreadth != psOld->pStructureType->baseBreadth) { continue; }
		if (std::find(out.begin(), out.end(), st) == out.end()) { out.push_back(st); }
	}
	std::sort(out.begin(), out.end(), [](const STRUCTURE_STATS *a, const STRUCTURE_STATS *b) {
		return a->powerToBuild < b->powerToBuild;
	});
	return out;
}

STRUCTURE_STATS *moduleFor(const STRUCTURE *ps, unsigned player)
{
	if (ps == nullptr || ps->died || ps->status != SS_BUILT || ps->player != player || isSelfBuilding(ps)) { return nullptr; }
	STRUCTURE_TYPE mt;
	int maxCap;
	switch (ps->pStructureType->type)
	{
	case REF_FACTORY: case REF_VTOL_FACTORY: mt = REF_FACTORY_MODULE; maxCap = SIZE_SUPER_HEAVY; break;
	case REF_RESEARCH: mt = REF_RESEARCH_MODULE; maxCap = 1; break;
	case REF_POWER_GEN: mt = REF_POWER_MODULE; maxCap = 1; break;
	default: return nullptr;
	}
	// nur wo das Bauwerk Modul-Ansichten hat (eigene Kraftwerke/Fabriken des Mods ohne Modul: nicht anbieten)
	if (ps->pStructureType->pIMD.size() < 2) { return nullptr; }
	if (ps->capacity >= maxCap) { return nullptr; }
	STRUCTURE_STATS *m = moduleStatsFor(mt);
	return available(m, player) ? m : nullptr;
}

int switchCost(const STRUCTURE_STATS *psOld, const STRUCTURE_STATS *psNew, unsigned player)
{
	if (psOld == nullptr || psNew == nullptr || player >= MAX_PLAYERS) { return 0; }
	const int pn = psNew->powerToBuild, po = psOld->powerToBuild;
	return pn >= po ? std::max(0, pn - po * 8 / 10) : pn;
}

bool hiddenInBuildMenu(const STRUCTURE_STATS *st, unsigned player)
{
	if (st == nullptr) { return false; }
	if (st->type == REF_FACTORY_MODULE || st->type == REF_POWER_MODULE || st->type == REF_RESEARCH_MODULE) { return true; }
	const int fi = familyOf(st);
	if (fi < 0) { return false; }
	const std::string id = stripTurn(st->id.toStdString());
	if (s_heads.count(id)) { return false; }
	// Familien mit festen Koepfen: alle anderen nur per Umbau
	for (const std::string &m : s_fam[static_cast<size_t>(fi)]) { if (s_heads.count(m)) { return true; } }
	// sonst: nur das billigste verfuegbare Mitglied steht im Baumenue
	const STRUCTURE_STATS *cheapest = nullptr;
	for (const std::string &m : s_fam[static_cast<size_t>(fi)])
	{
		const STRUCTURE_STATS *ms = statsOf(m);
		if (ms == nullptr || !available(ms, player)) { continue; }
		if (cheapest == nullptr || ms->powerToBuild < cheapest->powerToBuild) { cheapest = ms; }
	}
	return cheapest != nullptr && cheapest != st && stripTurn(cheapest->id.toStdString()) != id;
}

bool forcedReplace(const STRUCTURE *psOld)
{
	return psOld != nullptr && psOld == s_forceOld;
}

bool isSelfBuilding(const STRUCTURE *ps)
{
	if (ps == nullptr) { return false; }
	for (const SelfBuild &b : s_self) { if (b.id == ps->id) { return true; } }
	return false;
}

void startSwitch(STRUCTURE *psOld, STRUCTURE_STATS *psNew)
{
	if (psOld == nullptr || psNew == nullptr) { return; }
	const unsigned player = psOld->player;
	const std::vector<STRUCTURE_STATS *> opts = switchOptions(psOld, player);
	if (std::find(opts.begin(), opts.end(), psNew) == opts.end()) { return; }   // nicht (mehr) erlaubt
	const int po = psOld->pStructureType->powerToBuild, pn = psNew->powerToBuild;
	const Vector3i pos = psOld->pos;
	const uint16_t dir = psOld->rot.direction;
	const bool wasSelected = psOld->selected;
	s_forceOld = psOld;
	STRUCTURE *ps = buildStructureDir(gameWorld, psNew, pos.x, pos.y, dir, player, false, generateSynchronisedObjectId());
	s_forceOld = nullptr;
	if (ps == nullptr) { return; }
	if (pn >= po) { addPower(static_cast<int>(player), po * 8 / 10); }   // Aufwerten: 80 % des alten Preises zurueck
	ps->body = (ps->body + 9) / 10;
	ps->selected = wasSelected;
	s_self.push_back(SelfBuild{ps->id, player, gameTime, 0});
	syncDebug("modupgrade: %s -> %s (Spieler %u)", psOld->pStructureType->id.toUtf8().c_str(), psNew->id.toUtf8().c_str(), player);
}

void startModule(STRUCTURE *ps)
{
	if (ps == nullptr) { return; }
	STRUCTURE_STATS *m = moduleFor(ps, ps->player);
	if (m == nullptr) { return; }
	STRUCTURE *res = buildStructureDir(gameWorld, m, ps->pos.x, ps->pos.y, ps->rot.direction, ps->player, false, generateSynchronisedObjectId());
	if (res == nullptr) { return; }
	s_self.push_back(SelfBuild{res->id, res->player, gameTime, 0});
	syncDebug("modupgrade: Modul an %s (Spieler %u)", res->pStructureType->id.toUtf8().c_str(), static_cast<unsigned>(res->player));
}

void tick()
{
	for (size_t i = 0; i < s_self.size();)
	{
		SelfBuild &b = s_self[i];
		STRUCTURE *ps = IdToStruct(b.id, b.player);
		if (ps == nullptr || ps->died || ps->status == SS_BUILT)
		{
			s_self.erase(s_self.begin() + static_cast<std::ptrdiff_t>(i));
			continue;
		}
		const uint32_t dt = gameTime > b.last ? gameTime - b.last : 0;
		b.last = gameTime;
		const int total = static_cast<int>(dt) * SELF_RATE + b.carry;
		const int pts = total / 1000;
		b.carry = total % 1000;
		if (pts > 0) { structureBuild(gameWorld, ps, nullptr, pts, SELF_RATE); }
		++i;
	}
}

void reset()
{
	s_self.clear();
	s_forceOld = nullptr;
}
}
