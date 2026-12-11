// SPDX-License-Identifier: GPL-2.0-or-later
// MOD (10.12.): Anhaenger-Erweiterung - siehe modtrailer.h
#include "modtrailer.h"

#include <cmath>
#include <string>
#include <unordered_map>

#include "lib/framework/frame.h"
#include "lib/framework/trig.h"
#include "lib/gamelib/gtime.h"
#include "lib/netplay/sync_debug.h"
#include "lib/sound/audio.h"
#include "lib/sound/audio_id.h"

#include "console.h"
#include "droid.h"
#include "effects.h"
#include "game_world.h"
#include "map.h"
#include "modlayer.h"
#include "objmem.h"
#include "power.h"
#include "stats.h"

namespace modtrailer
{
namespace
{
const char *const PREFIX = "CompBody_RRTransportTrain";

/// Rumpf-Index der Vorlage mit n Anhaengern (n == 2: die Grundvorlage ohne Zahl), -1 wenn es sie nicht gibt
int bodyFor(int n)
{
	const std::string want = n == 2 ? std::string(PREFIX) : std::string(PREFIX) + std::to_string(n);
	for (size_t i = 0; i < asBodyStats.size(); ++i)
	{
		if (asBodyStats[i].id.toStdString() == want) { return static_cast<int>(i); }
	}
	return -1;
}

void swapBody(DROID *d, int bodyIndex, bool lost = false)
{
	d->asBits[COMP_BODY] = static_cast<uint16_t>(bodyIndex);
	modDroidRecalcBody(d, lost);
}

std::unordered_map<uint32_t, uint32_t> s_lastBody;   // Lebenspunkte im letzten Spielschritt (nur Zuege)
}

bool isTrain(const DROID *psDroid)
{
	const BODY_STATS *b = psDroid != nullptr ? psDroid->getBodyStats() : nullptr;
	return b != nullptr && b->id.startsWith(PREFIX);
}

int count(const DROID *psDroid)
{
	if (!isTrain(psDroid)) { return 0; }
	const std::string id = psDroid->getBodyStats()->id.toStdString();
	const std::string tail = id.substr(std::string(PREFIX).size());
	if (tail.empty()) { return 2; }
	return std::max(0, atoi(tail.c_str()));
}

bool add(DROID *psDroid)
{
	if (!isTrain(psDroid) || psDroid->died) { return false; }
	const int n = count(psDroid);
	if (n >= MAX_TRAILERS) { addConsoleMessage("Anhänger: mehr geht nicht", DEFAULT_JUSTIFY, SYSTEM_MESSAGE); return false; }
	const int body = bodyFor(n + 1);
	if (body < 0) { return false; }
	if (getPowerMinusQueued(psDroid->player) < ADD_COST) { addConsoleMessage("Anhänger: zu wenig Energie", DEFAULT_JUSTIFY, SYSTEM_MESSAGE); return false; }
	usePower(psDroid->player, ADD_COST);
	swapBody(psDroid, body);
	s_lastBody[psDroid->id] = psDroid->body;
	syncDebug("trailer add %u -> %d", psDroid->id, n + 1);
	return true;
}

bool remove(DROID *psDroid)
{
	if (!isTrain(psDroid) || psDroid->died) { return false; }
	const int n = count(psDroid);
	if (n <= 1) { return false; }
	const int body = bodyFor(n - 1);
	if (body < 0) { return false; }
	addPower(psDroid->player, REMOVE_REFUND);
	swapBody(psDroid, body);
	s_lastBody[psDroid->id] = psDroid->body;
	syncDebug("trailer remove %u -> %d", psDroid->id, n - 1);
	return true;
}

void tick(GameWorld &world)
{
	for (unsigned p = 0; p < MAX_PLAYERS; ++p)
	{
		for (DROID *d : world.objects.droids[p])
		{
			if (!isTrain(d) || d->died) { continue; }
			auto it = s_lastBody.find(d->id);
			const uint32_t before = it != s_lastBody.end() ? it->second : d->body;
			s_lastBody[d->id] = d->body;
			const int n = count(d);
			// unter Beschuss (Lebenspunkte gesunken) und unter der Haelfte: der letzte Anhaenger ist hin
			if (n <= 1 || d->body >= before || d->body * 2 >= d->originalBody) { continue; }
			const int body = bodyFor(n - 1);
			if (body < 0) { continue; }
			// Explosion etwa dort, wo der letzte Anhaenger faehrt (hinter dem Zug)
			const float dir = UNDEG(d->rot.direction);
			const int back = 102 + 100 * (n - 1);
			Vector3i pos(d->pos.x - static_cast<int>(std::sin(dir) * static_cast<float>(back)), 0, d->pos.y - static_cast<int>(std::cos(dir) * static_cast<float>(back)));   // rueckwaerts wie die Spur in component.cpp
			pos.y = map_Height(gameWorld.map, pos.x, pos.z) + 30;
			if (modlayer::layerOf(d) == modlayer::current() && d->visibleForLocalDisplay())
			{
				addEffect(&pos, EFFECT_EXPLOSION, EXPLOSION_TYPE_MEDIUM, false, nullptr, 0, gameTime - deltaGameTime + 1);
				audio_PlayStaticTrack(pos.x, pos.z, ID_SOUND_EXPLOSION);
			}
			swapBody(d, body, true);
			s_lastBody[d->id] = d->body;
			syncDebug("trailer lost %u -> %d", d->id, n - 1);
		}
	}
	if (s_lastBody.size() > 512)
	{
		for (auto it = s_lastBody.begin(); it != s_lastBody.end();)
		{
			const DROID *d = nullptr;
			for (unsigned p = 0; p < MAX_PLAYERS && d == nullptr; ++p) { d = IdToDroid(world.objects, it->first, p); }
			it = (d == nullptr || d->died) ? s_lastBody.erase(it) : std::next(it);
		}
	}
}

void reset()
{
	s_lastBody.clear();
}
}
