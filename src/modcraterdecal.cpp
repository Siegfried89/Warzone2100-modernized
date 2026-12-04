// SPDX-License-Identifier: GPL-2.0-or-later
// MOD (04.12.): Mars-Krater als Bodenbild - siehe modcraterdecal.h
#include "modcraterdecal.h"

#include "lib/framework/frame.h"
#include "lib/gamelib/gtime.h"
#include "modlayer.h"
#include "modlayermap.h"

#include <algorithm>

namespace modcraterdecal
{
namespace
{
constexpr size_t MAX_ITEMS = 1500;           // mehr nicht: die aeltesten verschwinden zuerst
constexpr uint32_t FADE_AFTER = 360000;      // ab 6 Minuten ...
constexpr uint32_t FADE_MS = 180000;         // ... in 3 Minuten ausblenden
constexpr uint32_t APPEAR_MS = 350;          // unter der Staubwolke einblenden (kein "Aufploppen")
std::vector<Item> s_items;
size_t s_head = 0;                           // Ringspeicher, wenn voll
}

void add(int worldX, int worldY, int size, unsigned radius)
{
	const unsigned h = static_cast<unsigned>(worldX) * 73856093u ^ static_cast<unsigned>(worldY) * 19349663u ^ gameTime * 83492791u;
	Item it;
	it.x = worldX;
	it.y = worldY;
	size = std::clamp(size, 1, 3);
	// Halbmesser: leichte Kanone ~0,5 Feld Durchmesser, Moerser/mittlere Kanone ~1 Feld, Haubitze/Bombe bis ~1,7 Felder
	static const int BASE[4] = {0, 30, 50, 76};
	static const int SPREAD[4] = {0, 12, 20, 30};
	const int r = BASE[size] + static_cast<int>(h % static_cast<unsigned>(SPREAD[size] + 1)) + std::min(24, static_cast<int>(radius) / 8);
	it.r = static_cast<uint16_t>(r);
	it.form = static_cast<uint8_t>((h >> 7) % 16u);
	it.rotDeg = static_cast<uint16_t>((h >> 11) % 360u);
	it.layer = modlayermap::resident().id;
	it.born = gameTime;
	if (s_items.size() < MAX_ITEMS) { s_items.push_back(it); return; }
	s_items[s_head] = it;
	s_head = (s_head + 1) % MAX_ITEMS;
}

const std::vector<Item> &items() { return s_items; }

float alphaOf(const Item &it)
{
	if (gameTime < it.born) { return 0.f; }
	const uint32_t age = gameTime - it.born;
	float a = std::min(1.f, static_cast<float>(age) / static_cast<float>(APPEAR_MS));
	if (age > FADE_AFTER) { a *= std::max(0.f, 1.f - static_cast<float>(age - FADE_AFTER) / static_cast<float>(FADE_MS)); }
	return a;
}

void reset()
{
	s_items.clear();
	s_head = 0;
}

void saveFull(std::vector<int64_t> &out)
{
	// nur noch sichtbare, in Ringspeicher-Reihenfolge (aelteste zuerst)
	const size_t n = s_items.size();
	int64_t id = 0;
	for (size_t k = 0; k < n; ++k)
	{
		const Item &it = s_items[(s_head + k) % n];
		if (alphaOf(it) <= 0.f && gameTime >= it.born) { continue; }
		out.push_back(30); out.push_back(id); out.push_back(it.x);
		out.push_back(31); out.push_back(id); out.push_back(it.y);
		out.push_back(32); out.push_back(id); out.push_back(static_cast<int64_t>(it.r) * 65536 + it.form * 256 + it.layer);
		out.push_back(33); out.push_back(id); out.push_back(static_cast<int64_t>(it.rotDeg) * 4294967296LL + it.born);
		++id;
	}
}

void loadFull(const std::vector<int64_t> &in)
{
	reset();
	std::vector<Item> got;
	for (size_t i = 0; i + 3 <= in.size(); i += 3)
	{
		const int64_t tag = in[i], id = in[i + 1], v = in[i + 2];
		if (tag < 30 || tag > 33 || id < 0 || id >= static_cast<int64_t>(MAX_ITEMS)) { continue; }
		if (static_cast<size_t>(id) >= got.size()) { got.resize(static_cast<size_t>(id) + 1); }
		Item &it = got[static_cast<size_t>(id)];
		if (tag == 30) { it.x = static_cast<int>(v); }
		else if (tag == 31) { it.y = static_cast<int>(v); }
		else if (tag == 32) { it.r = static_cast<uint16_t>(std::clamp<int64_t>(v / 65536, 8, 400)); it.form = static_cast<uint8_t>((v / 256) % 16); it.layer = static_cast<uint8_t>(v % 256); }
		else { it.rotDeg = static_cast<uint16_t>((v / 4294967296LL) % 360); it.born = static_cast<uint32_t>(v % 4294967296LL); }
	}
	s_items = std::move(got);
}
}
