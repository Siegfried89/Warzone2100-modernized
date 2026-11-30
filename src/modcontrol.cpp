// SPDX-License-Identifier: GPL-2.0-or-later
// MOD: Vorrang fuer Spieler-Befehle (siehe modcontrol.h)

#include "modcontrol.h"

#include "lib/framework/frame.h"
#include "lib/gamelib/gtime.h"
#include "droid.h"
#include "orderdef.h"

#include <algorithm>
#include <unordered_map>

namespace modcontrol
{
namespace
{
std::unordered_map<uint32_t, unsigned> s_last;   // Einheit -> Spielzeit des letzten Spieler-Befehls (nur Abfrage, keine Reihenfolge-Abhaengigkeit)
}

void onPlayerOrder(const DROID *d)
{
	if (d == nullptr) { return; }
	s_last[d->id] = gameTime;
	if (s_last.size() > 4096)
	{
		for (auto it = s_last.begin(); it != s_last.end();)
		{
			it = (gameTime - it->second > GRACE_MS) ? s_last.erase(it) : std::next(it);
		}
	}
}

bool manual(const DROID *d)
{
	if (d == nullptr) { return false; }
	auto it = s_last.find(d->id);
	if (it == s_last.end()) { return false; }
	if (gameTime - it->second < GRACE_MS) { return true; }
	// der Befehl laeuft noch (Fahrt, Angriff, Bau ...): weiterhin Spieler-Kontrolle
	return d->order.type != DORDER_NONE && d->order.type != DORDER_GUARD && d->order.type != DORDER_HOLD;
}

unsigned sincePlayerOrder(const DROID *d)
{
	if (d == nullptr) { return 0xffffffffu; }
	auto it = s_last.find(d->id);
	if (it == s_last.end()) { return 0xffffffffu; }
	return gameTime - it->second;
}

void reset()
{
	s_last.clear();
}
void saveFull(std::vector<int64_t> &out)
{
	std::vector<std::pair<uint32_t, unsigned>> v(s_last.begin(), s_last.end());
	std::sort(v.begin(), v.end());
	for (const auto &kv : v) { out.push_back(10); out.push_back(kv.first); out.push_back(kv.second); }
}
void loadFull(const std::vector<int64_t> &in)
{
	for (size_t i = 0; i + 3 <= in.size(); i += 3)
	{
		if (in[i] == 10) { s_last[static_cast<uint32_t>(in[i + 1])] = static_cast<unsigned>(std::max<int64_t>(0, in[i + 2])); }
	}
}
}
