// SPDX-License-Identifier: GPL-2.0-or-later
// MOD: Ruinen zerstoerter Bauwerke (siehe modruin.h)
#include "modruin.h"
#include "modclock.h"

#include <algorithm>
#include <map>
#include <unordered_map>
#include <vector>

#include "lib/framework/frame.h"
#include "lib/framework/fixedpoint.h"
#include "lib/gamelib/gtime.h"
#include "lib/ivis_opengl/imd.h"
#include "lib/ivis_opengl/ivisdef.h"

#include "effects.h"
#include "feature.h"
#include "game_world.h"
#include "map.h"
#include "modlayer.h"
#include "multiplay.h"
#include "objmem.h"
#include "order.h"
#include "structure.h"

namespace modruin
{
namespace
{
struct Pending
{
	Vector2i pos;
	Vector2i size;      // Grundflaeche in Feldern (gedreht)
	int statsIdx;
	uint16_t dir;
	int player;
};
struct Info
{
	int statsIdx = -1;   // altes Bauwerk (-1 = unbekannt, z. B. nach dem Laden)
	Vector2i pos{0, 0};
	uint16_t dir = 0;
	int player = -1;
	unsigned born = 0;
	Vector2i fpos{0, 0};   // (30.11.) nur Anzeige (Rauch): Lage und Breite der Ruine, beim Durchgang gesetzt - nicht im Spielstand
	int spread = 0;
};
std::vector<Pending> s_pending;
std::map<uint32_t, Info> s_info;                       // Merkmal-Kennung -> altes Bauwerk (sortiert: feste Reihenfolge)
std::unordered_map<uint32_t, unsigned> s_nextSmoke;   // Anzeige: naechster Rauch je Ruine (Echtzeit)
constexpr unsigned SMOKE_MS = 35000;                   // (04.12.: vorher 4 Minuten) gut eine halbe Minute schwarzer Rauch
constexpr unsigned LIFE_MS = 900000;                   // 15 Minuten, dann weg

bool leavesRuin(const STRUCTURE *s)
{
	if (s->status != SS_BUILT || modlayer::layerOf(s) != modlayer::SURFACE) { return false; }
	const STRUCTURE_STATS *st = s->pStructureType;
	if (st->id.startsWith("A0Settle") || st->id.startsWith("A0Rail") || st->id.startsWith("A0Bridge") || st->id.startsWith("A0Road")
	    || st->id.contains(WzString::fromUtf8("Mine")) || st->passable) { return false; }
	switch (st->type)
	{
	case REF_FACTORY_MODULE: case REF_RESEARCH_MODULE: case REF_POWER_MODULE: case REF_RESOURCE_EXTRACTOR: case REF_DEMOLISH:
		return false;
	default:
		return true;
	}
}

FEATURE_STATS *ruinStats(Vector2i size)
{
	size.x = std::clamp(size.x, 1, 3);
	size.y = std::clamp(size.y, 1, 3);
	const WzString name = WzString::fromUtf8("ModRuin_" + std::to_string(size.x) + "x" + std::to_string(size.y));
	const int idx = getFeatureStatFromName(name);
	return idx >= 0 ? &asFeatureStats[idx] : nullptr;
}

const iIMDShape *blackSmoke()
{
	static const iIMDShape *shape = nullptr;
	static unsigned gen = 0;
	if (modelCacheStale(gen))
	{
		const iIMDBaseShape *b = modelGet(WzString::fromUtf8("fxsmokeblk.pie"));
		shape = b ? b->displayModel() : nullptr;
	}
	return shape;
}
}

bool isRuinStats(const FEATURE_STATS *s)
{
	if (s == nullptr) { return false; }
	// (30.11.) je Merkmal-Typ einmal nachsehen (frueher ein Textvergleich je Merkmal und Spielschritt - zehntausend Merkmale)
	static std::vector<uint8_t> s_isRuin;
	static const FEATURE_STATS *s_base = nullptr;
	if (s_base != asFeatureStats.data() || s_isRuin.size() != asFeatureStats.size())
	{
		s_base = asFeatureStats.data();
		s_isRuin.assign(asFeatureStats.size(), 0);
		for (size_t i = 0; i < asFeatureStats.size(); ++i) { s_isRuin[i] = asFeatureStats[i].id.startsWith("ModRuin_") ? 1 : 0; }
	}
	const ptrdiff_t i = s - s_base;
	if (i >= 0 && static_cast<size_t>(i) < s_isRuin.size()) { return s_isRuin[static_cast<size_t>(i)] != 0; }
	return s->id.startsWith("ModRuin_");
}

bool isRuinTile(const MAPTILE *t)
{
	if (t == nullptr || t->psObject == nullptr || t->psObject->type != OBJ_FEATURE) { return false; }
	return isRuinStats(static_cast<const FEATURE *>(t->psObject)->psStats);
}

void onDestroyed(const STRUCTURE *psDel)
{
	if (psDel == nullptr || !leavesRuin(psDel)) { return; }
	Pending p;
	p.pos = psDel->pos.xy();
	p.size = psDel->size();
	p.statsIdx = static_cast<int>(psDel->pStructureType - asStructureStats);
	p.dir = psDel->rot.direction;
	p.player = static_cast<int>(psDel->player);
	s_pending.push_back(p);
}

bool rebuildOrder(const DROID *psDroid, const BASE_OBJECT *psObj, DroidOrder &out)
{
	if (psDroid == nullptr || psObj == nullptr || psObj->type != OBJ_FEATURE || !psDroid->isConstructionDroid()) { return false; }
	if (!isRuinStats(static_cast<const FEATURE *>(psObj)->psStats)) { return false; }
	const auto it = s_info.find(psObj->id);
	if (it == s_info.end() || it->second.statsIdx < 0 || it->second.statsIdx >= static_cast<int>(numStructureStats)) { return false; }
	STRUCTURE_STATS *st = &asStructureStats[it->second.statsIdx];
	const ItemAvailability ia = static_cast<ItemAvailability>(apStructTypeLists[psDroid->player][it->second.statsIdx]);
	if (ia != AVAILABLE && ia != REDUNDANT) { return false; }
	out = DroidOrder(DORDER_BUILD, st, it->second.pos, it->second.dir);
	return true;
}

void clearSite(STRUCTURE_STATS *psStats, Vector2i pos, uint16_t direction)
{
	if (psStats == nullptr) { return; }
	const StructureBounds b = getStructureBounds(psStats, pos, direction);
	std::vector<FEATURE *> gone;
	for (int j = 0; j < b.size.y; ++j)
	{
		for (int i = 0; i < b.size.x; ++i)
		{
			if (!tileOnMap(gameWorld.map, b.map.x + i, b.map.y + j)) { continue; }
			MAPTILE *t = mapTile(gameWorld.map, b.map.x + i, b.map.y + j);
			if (isRuinTile(t))
			{
				FEATURE *f = static_cast<FEATURE *>(t->psObject);
				if (std::find(gone.begin(), gone.end(), f) == gone.end()) { gone.push_back(f); }
			}
		}
	}
	for (FEATURE *f : gone)
	{
		s_info.erase(f->id);
		removeFeature(f, gameWorld);
	}
}

void tick()
{
	if (!s_pending.empty())
	{
		std::vector<Pending> todo;
		todo.swap(s_pending);
		for (const Pending &p : todo)
		{
			// MOD (28.11.): eigene Ruine je Bauwerk (Merkmal "ModRuin_M_<Bauwerk>", z. B. die Mayday-Truemmerbilder), sonst die allgemeine
			FEATURE_STATS *fs = nullptr;
			if (p.statsIdx >= 0 && p.statsIdx < static_cast<int>(numStructureStats))
			{
				const int own = getFeatureStatFromName(WzString::fromUtf8("ModRuin_M_") + asStructureStats[p.statsIdx].id);
				if (own >= 0) { fs = &asFeatureStats[own]; }
			}
			const bool ownRuin = fs != nullptr;
			if (fs == nullptr) { fs = ruinStats(p.size); }
			if (fs == nullptr) { continue; }
			// Feld frei? (Ruine nur dort, wo das Bauwerk stand und nichts Neues steht)
			const StructureBounds b = getStructureBounds(fs, p.pos);
			bool free = true;
			for (int j = 0; j < b.size.y && free; ++j)
			{
				for (int i = 0; i < b.size.x && free; ++i)
				{
					free = tileOnMap(gameWorld.map, b.map.x + i, b.map.y + j) && mapTile(gameWorld.map, b.map.x + i, b.map.y + j)->psObject == nullptr;
				}
			}
			if (!free) { continue; }
			FEATURE *f = buildFeature(gameWorld, fs, p.pos.x, p.pos.y, false);
			if (f == nullptr) { continue; }
			// eigene Ruine liegt so wie das Bauwerk stand; (Wunsch 01.12. 19:45 "Die Mauerruinen sollen aneinander gereiht sein. Hier sind sie
			// 90 Grad versetzt") die allgemeine quadratische Ruine ebenso - eine Mauer in Kartenrichtung y (90 Grad) hinterliess sonst quer
			// liegende Truemmer; nicht quadratische Ruinen sind schon nach der gedrehten Grundflaeche gewaehlt
			if (ownRuin || p.size.x == p.size.y) { f->rot.direction = p.dir; }
			Info in;
			in.statsIdx = p.statsIdx; in.pos = p.pos; in.dir = p.dir; in.player = p.player; in.born = gameTime;
			in.fpos = f->pos.xy(); in.spread = 40 + 30 * std::max(fs->baseWidth, fs->baseBreadth);
			s_info[f->id] = in;
		}
	}
	// Ablauf (15 Minuten) und Ruinen ohne Eintrag (aus Spielstaenden ohne Ruinen-Zustand): Spielzustand, feste Reihenfolge.
	// (30.11.) Einmal je Spielsekunde an festen Spielzeiten (frueher in jedem Spielschritt ueber alle Merkmale - auf grossen Karten
	// zehntausend); die 15 Minuten enden damit auf die Sekunde genau, eine geladene Partie prueft zu denselben Zeiten.
	if (modclock::every(1000, 400))
	{
		std::vector<FEATURE *> expired;
		// Rauch nur fuer Ruinen, die es noch gibt (die Eintraege bleiben - z. B. Ruinen der Heimatbasis waehrend eines Auswaertseinsatzes)
		for (auto &kv : s_info) { kv.second.spread = 0; }
		for (FEATURE *f : gameWorld.objects.features[0])
		{
			if (f->died || !isRuinStats(f->psStats)) { continue; }
			auto it = s_info.find(f->id);
			if (it == s_info.end()) { Info in; in.born = gameTime; it = s_info.emplace(f->id, in).first; }
			it->second.fpos = f->pos.xy();
			it->second.spread = 40 + 30 * std::max(f->psStats->baseWidth, f->psStats->baseBreadth);
			// (01.12.) quer liegende Mauertruemmer aus aelteren Spielstaenden geraderuecken (nur Anzeige)
			if (it->second.statsIdx >= 0 && f->psStats->baseWidth == f->psStats->baseBreadth) { f->rot.direction = it->second.dir; }
			if (gameTime - it->second.born > LIFE_MS) { expired.push_back(f); }
		}
		for (FEATURE *f : expired)
		{
			s_info.erase(f->id);
			removeFeature(f, gameWorld);
		}
	}
	// schwarzer Rauch der frischen Ruinen (nur Anzeige; Lage aus dem letzten Durchgang)
	const iIMDShape *smoke = blackSmoke();
	if (smoke == nullptr) { return; }
	for (auto it = s_info.begin(); it != s_info.end(); ++it)
	{
		if (it->second.spread <= 0) { continue; }
		const unsigned age = gameTime - it->second.born;
		if (age > SMOKE_MS) { continue; }
		MAPTILE *tile = mapTile(gameWorld.map, map_coord(it->second.fpos.x), map_coord(it->second.fpos.y));
		if (tile == nullptr || !TEST_TILE_VISIBLE_TO_SELECTEDPLAYER(tile)) { continue; }
		unsigned &next = s_nextSmoke[it->first];
		if (realTime < next) { continue; }
		next = realTime + 220 + age / 120;   // am Anfang dicht, dann rasch seltener (04.12.: weniger Rauch)
		const int spread = it->second.spread;
		const Vector2i fp = it->second.fpos;
		const int fz = map_Height(gameWorld.map, fp.x, fp.y);
		Vector3i pos(fp.x + (rand() % (2 * spread)) - spread, fz + 40 + rand() % 30, fp.y + (rand() % (2 * spread)) - spread);
		addEffect(&pos, EFFECT_SMOKE, SMOKE_TYPE_BILLOW, true, smoke, 0);
	}
	if (s_nextSmoke.size() > 1024) { s_nextSmoke.clear(); }
}

void reset()
{
	s_pending.clear();
	s_info.clear();
	s_nextSmoke.clear();
}

// (30.11.) Spielstand: Ruinen (altes Bauwerk, Entstehungszeit - frueher begann nach dem Laden jede Ruine ihre 15 Minuten neu, und
// "wieder aufbauen" kannte das alte Bauwerk nicht mehr) und noch anzulegende Ruinen.
void saveFull(std::vector<int64_t> &out)
{
	auto put = [&out](int tag, int64_t id, int64_t v) { out.push_back(tag); out.push_back(id); out.push_back(v); };
	for (const auto &kv : s_info)
	{
		const Info &in = kv.second;
		const int64_t id = kv.first;
		put(10, id, in.born); put(11, id, in.statsIdx); put(12, id, in.pos.x); put(13, id, in.pos.y); put(14, id, in.dir); put(15, id, in.player);
	}
	for (size_t k = 0; k < s_pending.size(); ++k)
	{
		const Pending &p = s_pending[k];
		const int64_t i = static_cast<int64_t>(k);
		put(20, i, p.pos.x); put(21, i, p.pos.y); put(22, i, p.size.x); put(23, i, p.size.y); put(24, i, p.statsIdx); put(25, i, p.dir); put(26, i, p.player);
	}
}

void loadFull(const std::vector<int64_t> &in)
{
	s_info.clear();
	s_pending.clear();
	std::map<int64_t, Pending> pend;
	for (size_t i = 0; i + 3 <= in.size(); i += 3)
	{
		const int64_t tag = in[i], id = in[i + 1], v = in[i + 2];
		const int iv = static_cast<int>(v);
		if (tag >= 10 && tag <= 15)
		{
			Info &info = s_info[static_cast<uint32_t>(id)];
			switch (tag)
			{
			case 10: info.born = static_cast<unsigned>(std::max<int64_t>(0, v)); break;
			case 11: info.statsIdx = (iv >= 0 && iv < static_cast<int>(numStructureStats)) ? iv : -1; break;
			case 12: info.pos.x = iv; break;
			case 13: info.pos.y = iv; break;
			case 14: info.dir = static_cast<uint16_t>(v); break;
			case 15: info.player = (iv >= 0 && iv < MAX_PLAYERS) ? iv : -1; break;
			}
		}
		else if (tag >= 20 && tag <= 26)
		{
			Pending &p = pend.try_emplace(id, Pending{Vector2i(0, 0), Vector2i(1, 1), -1, 0, -1}).first->second;
			switch (tag)
			{
			case 20: p.pos.x = iv; break;
			case 21: p.pos.y = iv; break;
			case 22: p.size.x = std::clamp(iv, 1, 3); break;
			case 23: p.size.y = std::clamp(iv, 1, 3); break;
			case 24: p.statsIdx = (iv >= 0 && iv < static_cast<int>(numStructureStats)) ? iv : -1; break;
			case 25: p.dir = static_cast<uint16_t>(v); break;
			case 26: p.player = (iv >= 0 && iv < MAX_PLAYERS) ? iv : -1; break;
			}
		}
	}
	for (auto &kv : pend) { s_pending.push_back(kv.second); }
}
}
