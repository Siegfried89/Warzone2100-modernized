// SPDX-License-Identifier: GPL-2.0-or-later
// MOD: Fraktions-Technik (siehe modfactech.h)

#include "modfactech.h"

#include "lib/framework/frame.h"
#include "lib/netplay/netplay.h"

#include "component.h"
#include "factionid.h"
#include "multiplay.h"
#include "multiint.h"
#include "statsdef.h"
#include "lib/framework/wzstring.h"
#include "lib/netplay/sync_debug.h"
#include "stats.h"
#include "template.h"
#include "gamestate_harness.h"

#include <cstring>
#include <random>
#include <utility>
#include <vector>

namespace modfactech
{
namespace
{
/// Fraktion eines Original-Rumpfes, -1 = kein Fraktions-Rumpf (frei fuer alle)
int bodyFaction(const BODY_STATS *b)
{
	struct Entry { const char *id; int faction; };
	static const Entry kBodies[] = {
		{"Body1REC", FACTION_PROJECT}, {"Body5REC", FACTION_PROJECT}, {"Body11ABT", FACTION_PROJECT},
		{"Body13SUP", FACTION_PROJECT}, {"Body14SUP", FACTION_PROJECT},
		{"Body4ABT", FACTION_NEW_PARADIGM}, {"Body8MBT", FACTION_NEW_PARADIGM}, {"Body12SUP", FACTION_NEW_PARADIGM},
		{"Body2SUP", FACTION_COLLECTIVE}, {"Body6SUPP", FACTION_COLLECTIVE}, {"Body9REC", FACTION_COLLECTIVE},
		{"Body3MBT", FACTION_NEXUS}, {"Body7ABT", FACTION_NEXUS}, {"Body10MBT", FACTION_NEXUS},
		// (17.11. 16:10) New-Paradigm-Soldaten (Ex-Soldaten und Soeldner: Helm, Wuestentarn, Weste - npsoldier.py)
		// (Wunsch 18.11. 13:21 "die Soldaten-Infanteriemodelle auch bei den Scavengers ausbildbar machen"): Soeldner - fuer alle frei,
		// also auch in der Scav-Fabrik; deshalb hier nicht mehr an New Paradigm gebunden.
	};
	const std::string id = (b->modVariantOf.isEmpty() ? b->id : b->modVariantOf).toUtf8();   // (06.12.) umgefaerbte Fassung wie das Original
	for (const Entry &e : kBodies)
	{
		if (id == e.id)
		{
			return e.faction;
		}
	}
	return -1;
}

/// (Wunsch 22.11. 20:01 "Alle Fraktionsinfanterie NUR fuer ihre jeweiligen Fraktionen verfuegbar machen"): Fraktion eines
/// Infanterie-Rumpfes, -1 = keine Fraktions-Infanterie
int infantryFaction(const BODY_STATS *b)
{
	const std::string id = b->id.toUtf8();
	if (id.rfind("B1BaBa", 0) == 0) { return FACTION_NORMAL; }                 // Scavengers: alle Scav-Infanteristen
	if (id.rfind("B1NPSoldier", 0) == 0) { return FACTION_NEW_PARADIGM; }
	if (id.rfind("B1NPRifleman", 0) == 0) { return FACTION_NEW_PARADIGM; }   // (05.12.) lockerer NP-Schuetze (Tanktop, Wuestentarnhose)
	if (id.rfind("B1NPRanger", 0) == 0) { return FACTION_NEW_PARADIGM; }     // (05.12.) NP-Waldkaempfer (gruenes Flecktarn, grauer Helm)
	if (id.rfind("B1NexusTrooper", 0) == 0) { return FACTION_NEXUS; }
	if (id.rfind("B1CollectiveWarrior", 0) == 0) { return FACTION_COLLECTIVE; }
	if (id.rfind("B1ProjectTrooper", 0) == 0) { return FACTION_PROJECT; }
	return -1;
}
}

int templateFaction(const DROID_TEMPLATE *psTempl)
{
	if (psTempl == nullptr) { return -1; }
	const std::string id = psTempl->id.toUtf8();
	const BODY_STATS *b = psTempl->getBodyStats();
	const std::string bid = b != nullptr ? b->id.toUtf8() : std::string();
	if (id.rfind("MF", 0) == 0 || bid.find("MF") != std::string::npos) { return FACTION_GROUP_MF; }
	if (b != nullptr)
	{
		const int inf = infantryFaction(b);
		if (inf >= 0) { return inf; }
		const int bf = bodyFaction(b);
		if (bf >= 0) { return bf; }
		if (b->bodyClass.compare("Babas") == 0) { return FACTION_NORMAL; }   // Scav-Fahrzeuge (Jeep, Buggy, Bus ...)
	}
	struct Pre { const char *p; int f; };
	static const Pre kPre[] = {
		{"BaBa", FACTION_NORMAL}, {"Baba", FACTION_NORMAL}, {"Barba", FACTION_NORMAL}, {"Scav", FACTION_NORMAL},
		{"CO-", FACTION_COLLECTIVE}, {"NX-", FACTION_NEXUS}, {"NP-", FACTION_NEW_PARADIGM}, {"Cyb", FACTION_PROJECT},
	};
	for (const Pre &e : kPre)
	{
		if (id.rfind(e.p, 0) == 0) { return e.f; }
	}
	return -1;
}

bool bodyAllowed(unsigned player, const BODY_STATS *psBody)
{
	if (psBody == nullptr || player >= MAX_PLAYERS)
	{
		return true;
	}
	// Fraktions-Infanterie: nur die eigene Fraktion (auch die Scavengers bekommen nur ihre Scav-Infanterie). Die Kampagnen-Gegner bleiben
	// frei, ihre Missionen setzen ihre Einheiten selbst ein.
	// (Wunsch 23.11. 18:38 "Die Infanteristen sind teilweise den falschen Fraktionen zugeordnet - ich hatte Project-Soldaten anstatt Scav"):
	// in der Kampagne bildet der Spieler die Infanterie seiner Fraktion aus der Einstellung aus (Standard: Scavengers) - vorher fest Project
	const int inf = infantryFaction(psBody);
	if (inf >= 0)
	{
		if (!bMultiPlayer)
		{
			if (player != 0) { return true; }
			const int f = static_cast<int>(NetPlay.players[0].faction);
			return inf == ((f >= 0 && f <= static_cast<int>(MAX_FACTION_ID)) ? f : static_cast<int>(FACTION_NORMAL));
		}
		return static_cast<int>(NetPlay.players[player].faction) == inf;
	}
	// Scavengers (und alle Spieler ohne gewaehlte Fraktion, z. B. die Kampagnen-Gegner) bleiben unbeschraenkt
	if (NetPlay.players[player].faction == FACTION_NORMAL)
	{
		return true;
	}
	const int owner = bodyFaction(psBody);
	if (owner < 0)
	{
		return true;
	}
	return static_cast<int>(NetPlay.players[player].faction) == owner;
}

void prepareStart()
{
	// nur beim Host; das Ergebnis wird verschickt. Testlaeufe (--gamestate-test-seed) wuerfeln mit dem Testwert,
	// sonst bekaemen die Computer-Spieler bei jedem Lauf andere Fraktionen und kein Lauf liesse sich wiederholen
	const auto testSeed = gamestate::harness::testGameSeed();
	std::mt19937 rng(testSeed.has_value() ? testSeed.value() : std::random_device{}());
	bool used[MAX_PLAYERS] = {};
	for (unsigned i = 0; i < game.maxPlayers && i < MAX_PLAYERS; ++i)
	{
		const PLAYER &p = NetPlay.players[i];
		used[i] = p.allocated || p.ai >= 0;
	}
	for (unsigned i = 0; i < game.maxPlayers && i < MAX_PLAYERS; ++i)
	{
		PLAYER &p = NetPlay.players[i];
		if (!p.allocated && p.ai >= 0 && p.faction == FACTION_NORMAL)
		{
			p.faction = static_cast<FactionID>(rng() % (static_cast<unsigned>(MAX_FACTION_ID) + 1u));
			NETBroadcastPlayerInfo(i);
		}
	}
	for (unsigned i = 0; i < game.maxPlayers && i < MAX_PLAYERS; ++i)
	{
		// (26.11. 20:54) Menschen behalten die Farbe aus dem Hauptmenue (die Auswahl im Gefechts-Menue gibt es nicht mehr)
		if (!used[i] || NetPlay.players[i].allocated || NetPlay.players[i].faction == FACTION_NORMAL)
		{
			continue;
		}
		const int want = factionColour(NetPlay.players[i].faction);
		if (getPlayerColour(i) == want)
		{
			continue;
		}
		bool taken = false;
		for (unsigned j = 0; j < game.maxPlayers && j < MAX_PLAYERS; ++j)
		{
			if (j != i && used[j] && getPlayerColour(j) == want) { taken = true; break; }
		}
		if (!taken)
		{
			setPlayerColour(i, want);
			NETBroadcastPlayerInfo(i);
		}
	}
}

namespace
{
/// Fraktions-Ruempfe je Gewichtsklasse (leicht, mittel, schwer)
const char *const kClassBodies[][3] = {
	{"Body1REC", "Body5REC", "Body11ABT"},   // Project
	{"Body4ABT", "Body8MBT", "Body12SUP"},   // New Paradigm
	{"Body2SUP", "Body6SUPP", "Body9REC"},   // Kollektiv
	{"Body3MBT", "Body7ABT", "Body10MBT"},   // Nexus
};

int classRow(int faction)
{
	switch (faction)
	{
	case FACTION_PROJECT: return 0;
	case FACTION_NEW_PARADIGM: return 1;
	case FACTION_COLLECTIVE: return 2;
	case FACTION_NEXUS: return 3;
	default: return -1;
	}
}

/// Indizes in asBodyStats (neu ermittelt, wenn die Werte neu geladen wurden)
int s_index[4][3];
const BODY_STATS *s_indexFor = nullptr;
size_t s_indexSize = 0;

/// (06.12.) umgefaerbte Rumpf-Fassungen (body.json "variantOf"): Paare (Fassung, Original)
std::vector<std::pair<int, int>> s_variants;

void ensureIndex()
{
	if (s_indexFor == asBodyStats.data() && s_indexSize == asBodyStats.size()) { return; }
	s_indexFor = asBodyStats.data();
	s_indexSize = asBodyStats.size();
	for (int r = 0; r < 4; ++r)
	{
		for (int c = 0; c < 3; ++c) { s_index[r][c] = getCompFromName(COMP_BODY, WzString::fromUtf8(kClassBodies[r][c])); }
	}
	s_variants.clear();
	for (size_t v = 0; v < asBodyStats.size(); ++v)
	{
		if (asBodyStats[v].modVariantOf.isEmpty()) { continue; }
		const int src = getCompFromName(COMP_BODY, asBodyStats[v].modVariantOf);
		if (src >= 0) { s_variants.emplace_back(static_cast<int>(v), src); }
	}
}
}

int equivalentBody(unsigned player, int bodyIndex)
{
	if (player >= MAX_PLAYERS || bodyIndex < 0 || static_cast<size_t>(bodyIndex) >= asBodyStats.size()) { return -1; }
	const int row = classRow(static_cast<int>(NetPlay.players[player].faction));
	if (row < 0 || bodyAllowed(player, &asBodyStats[bodyIndex])) { return -1; }
	ensureIndex();
	const int size = static_cast<int>(asBodyStats[bodyIndex].size);
	// gleiche Gewichtsklasse; superschwere Ruempfe (Wyvern, Dragon) gibt es nur beim Project - dann den schweren
	for (int c = 2; c >= 0; --c)
	{
		const int idx = s_index[row][c];
		if (idx < 0) { continue; }
		if (static_cast<int>(asBodyStats[idx].size) == size || (size > static_cast<int>(SIZE_HEAVY) && c == 2)) { return idx; }
	}
	return -1;
}

void tick()
{
	if (!bMultiPlayer || asBodyStats.empty()) { return; }
	ensureIndex();
	for (unsigned p = 0; p < MAX_PLAYERS; ++p)
	{
		const int row = classRow(static_cast<int>(NetPlay.players[p].faction));
		if (row <= 0) { continue; }   // Scavengers frei, Project hat die Vorlage-Ruempfe selbst
		for (int c = 0; c < 3; ++c)
		{
			const int pro = s_index[0][c], own = s_index[row][c];
			if (pro < 0 || own < 0) { continue; }
			if (apCompLists[p][COMP_BODY][pro] == AVAILABLE && apCompLists[p][COMP_BODY][own] != AVAILABLE && apCompLists[p][COMP_BODY][own] != REDUNDANT)
			{
				apCompLists[p][COMP_BODY][own] = AVAILABLE;
				syncDebug("modfactech: player %u body %d available", p, own);
			}
		}
	}
	// (Nutzer 11.12. 03:54 Biowaffe, Kettenvarianten): eigene Teile werden mit ihrem Vorbild frei (Bio-Schleimwerfer mit dem Flammenwerfer,
	// die vier neuen Kettenformen mit den Ketten)
	{
		static const char *const kFollow[][2] = { { "ModBioSlimer", "Flame1Mk1" }, { "TrackTrapezLow", "tracked01" }, { "TrackTrapezHigh", "tracked01" },
		                                          { "TrackRhomboid", "tracked01" }, { "TrackTapered", "tracked01" },
		                                          { "ModLandingCraft", "Naval" }, { "ModLandingCraft", "hover01" },   // Landungsboot mit Schiffs-/Luftkissenantrieb
		                                          { "ModSpiderWalker", "tracked01" }, { "ModAmphibLegs", "hover01" },   // (11.12.) Spinnenbeine
		                                          { "ModSquareJets", "V-Tol" }, { "ModBurrowTracks", "tracked01" } };   // (11.12.) Duesen-Gondeln, Grabepanzer
		for (const auto &f : kFollow)
		{
			// leise Suche (getCompFromID meldet fehlende Teile als Fehler - alte Mod-Pakete ohne das Teil)
			const COMPONENT_STATS *co = getCompStatsFromName(WzString::fromUtf8(f[0])), *cs = getCompStatsFromName(WzString::fromUtf8(f[1]));
			if (co == nullptr || cs == nullptr || co->compType >= COMP_NUMCOMPONENTS || cs->compType >= COMP_NUMCOMPONENTS) { continue; }
			const COMPONENT_TYPE ct = co->compType, cst = cs->compType;   // (11.12.) auch ueber Arten hinweg (Rumpf folgt Antrieb)
			const int own = static_cast<int>(co->index), src = static_cast<int>(cs->index);
			for (unsigned p = 0; p < MAX_PLAYERS; ++p)
			{
				if (apCompLists[p][cst][src] == AVAILABLE && apCompLists[p][ct][own] != AVAILABLE && apCompLists[p][ct][own] != REDUNDANT)
				{
					apCompLists[p][ct][own] = AVAILABLE;
					syncDebug("modfactech: player %u comp %d/%d available", p, static_cast<int>(ct), own);
				}
			}
		}
	}
	// (06.12.) umgefaerbte Fassungen folgen ihrem Original (auch den Fraktions-Ruempfen, die oben erst frei wurden)
	for (unsigned p = 0; p < MAX_PLAYERS; ++p)
	{
		for (const auto &vs : s_variants)
		{
			if (apCompLists[p][COMP_BODY][vs.second] == AVAILABLE && apCompLists[p][COMP_BODY][vs.first] != AVAILABLE && apCompLists[p][COMP_BODY][vs.first] != REDUNDANT)
			{
				apCompLists[p][COMP_BODY][vs.first] = AVAILABLE;
				syncDebug("modfactech: player %u variant body %d available", p, vs.first);
			}
		}
	}
}

int factionColour(int faction)
{
	switch (faction)
	{
	case FACTION_NEXUS: return 3;
	case FACTION_COLLECTIVE: return 2;
	case FACTION_NEW_PARADIGM: return 8;
	case FACTION_PROJECT: return 0;
	default: return 1;
	}
}
}
