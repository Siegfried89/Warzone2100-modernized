// SPDX-License-Identifier: GPL-2.0-or-later
// MOD: Formationsbefehle (Ring um den Kommandanten, Linie, Keil, Kolonne, Artillerie-Staffel hinter dem Sensor)

#include "modformation.h"

#include "lib/framework/frame.h"
#include "lib/framework/math_ext.h"
#include "lib/netplay/netplay.h"

#include "console.h"
#include "droid.h"
#include "fpath.h"
#include "game_world.h"
#include "geometry.h"
#include "map.h"
#include "modlayerdig.h"
#include "move.h"
#include "order.h"
#include "projectile.h"
#include "stats.h"

#include <algorithm>
#include <cmath>
#include <vector>

namespace modformation
{

namespace
{

constexpr float SPACING = 56.f;          // Abstand zwischen Einheiten (Welteinheiten, Kachel = 128)
int s_moveForm = FORM_COMPACT;
constexpr float ARTY_BACK = 9.f * 128.f; // Artillerie bleibt so weit hinter dem Sensor
constexpr float ARTY_SPREAD = 80.f;

struct Vec { float x, y; };

bool isArtillery(const DROID *d)
{
	if (d->numWeaps == 0 || d->asWeaps[0].nStat == 0 || d->asWeaps[0].nStat >= asWeaponStats.size())
	{
		return false;
	}
	return !proj_Direct(&asWeaponStats[d->asWeaps[0].nStat]);
}

/// (19.11. 00:13 "Bei Formationen sollen immer die Panzer an der Spitze oder in der Mitte sein"): Rang je Einheit, kleiner = weiter vorn
/// bzw. weiter in der Mitte. 0 Panzer (Kette/Halbkette mit Waffe), 1 andere Kampffahrzeuge (Raeder, Luftkissen, Combots), 2 Cyborgs und
/// Infanterie, 3 Hilfsfahrzeuge (Sensor, Bau, Reparatur, Stoersender), 4 Artillerie (indirekt) ganz hinten/aussen.
int rankOf(const DROID *d)
{
	if (isArtillery(d)) { return 4; }
	switch (d->droidType)
	{
	case DROID_PERSON: case DROID_CYBORG: case DROID_CYBORG_SUPER: return 2;
	case DROID_SENSOR: case DROID_CONSTRUCT: case DROID_REPAIR: case DROID_ECM: case DROID_CYBORG_CONSTRUCT: case DROID_CYBORG_REPAIR:
	case DROID_TRANSPORTER: case DROID_SUPERTRANSPORTER: return 3;
	default: break;
	}
	if (d->numWeaps == 0) { return 3; }
	const PROPULSION_STATS *p = d->getPropulsionStats();
	if (p != nullptr && (p->propulsionType == PROPULSION_TYPE_TRACKED || p->propulsionType == PROPULSION_TYPE_HALF_TRACKED)) { return 0; }
	return 1;
}

/// Panzer zuerst, innerhalb eines Rangs die schwersten (meiste Trefferpunkte) zuerst; bei Gleichstand nach Nummer (auf allen Rechnern gleich)
void sortForFormation(std::vector<DROID *> &v)
{
	std::stable_sort(v.begin(), v.end(), [](const DROID *a, const DROID *b) {
		const int ra = rankOf(a), rb = rankOf(b);
		if (ra != rb) { return ra < rb; }
		if (a->originalBody != b->originalBody) { return a->originalBody > b->originalBody; }
		return a->id < b->id;
	});
}

/// Plaetze einer Reihe von der Mitte nach aussen: 0, +1, -1, +2, -2 ... (Index in die Reihe 0..n-1)
std::vector<size_t> centreOut(size_t n)
{
	std::vector<size_t> idx(n);
	for (size_t i = 0; i < n; ++i) { idx[i] = i; }
	const float mid = (static_cast<float>(n) - 1.f) * 0.5f;
	std::stable_sort(idx.begin(), idx.end(), [mid](size_t a, size_t b) {
		const float da = std::fabs(static_cast<float>(a) - mid), db = std::fabs(static_cast<float>(b) - mid);
		if (da != db) { return da < db; }
		return a > b;
	});
	return idx;
}

Vec forwardOf(const DROID *d)
{
	return { static_cast<float>(iSinR(d->rot.direction, 1000)) / 1000.f, static_cast<float>(iCosR(d->rot.direction, 1000)) / 1000.f };
}

void place(DROID *d, Vec p)
{
	const float maxX = static_cast<float>(world_coord(gameWorld.map.width)) - 128.f;
	const float maxY = static_cast<float>(world_coord(gameWorld.map.height)) - 128.f;
	p.x = std::min(std::max(p.x, 128.f), maxX);
	p.y = std::min(std::max(p.y, 128.f), maxY);
	orderDroidLoc(d, DORDER_MOVE, static_cast<UDWORD>(p.x), static_cast<UDWORD>(p.y), ModeQueue);
}

} // namespace

int moveForm()
{
	return s_moveForm;
}

bool formationMover(const DROID *d)
{
	return d != nullptr && !d->died && !d->isVtol() && !d->isTransporter() && !modlayerdig::isDrill(d);
}

uint16_t autoDirection(const std::vector<DROID *> &movers, Vector2i target)
{
	if (movers.empty()) { return 0; }
	int64_t sx = 0, sy = 0;
	for (const DROID *d : movers) { sx += d->pos.x; sy += d->pos.y; }
	const int cx = static_cast<int>(sx / static_cast<int64_t>(movers.size())), cy = static_cast<int>(sy / static_cast<int64_t>(movers.size()));
	if (iHypot(target.x - cx, target.y - cy) < 2 * TILE_UNITS)
	{
		return movers.front()->rot.direction;   // schon fast am Ziel: bisherige Blickrichtung behalten
	}
	return calcDirection(cx, cy, target.x, target.y);
}

std::vector<Vector2i> layout(const std::vector<DROID *> &movers, Vector2i target, uint16_t dir, int form)
{
	const size_t n = movers.size();
	std::vector<Vector2i> out(n, target);
	if (n == 0) { return out; }
	// Reihenfolge: Panzer zuerst (vorn bzw. in der Mitte), Artillerie zuletzt (hinten)
	std::vector<DROID *> order(movers.begin(), movers.end());
	sortForFormation(order);
	int maxRad = 0;
	for (const DROID *d : order) { maxRad = std::max(maxRad, moveObjRadius(d)); }
	const float sp = std::max(60.f, 2.f * static_cast<float>(maxRad) + 22.f);
	const Vec f { static_cast<float>(iSinR(dir, 4096)) / 4096.f, static_cast<float>(iCosR(dir, 4096)) / 4096.f };
	const Vec r { f.y, -f.x };
	// Plaetze relativ (a = nach vorn, b = nach rechts), in Einheiten-Reihenfolge
	std::vector<Vec> rel(n, Vec { 0.f, 0.f });
	auto rows = [&](size_t perRow) {
		perRow = std::max<size_t>(1, std::min(perRow, n));
		for (size_t start = 0, row = 0; start < n; start += perRow, ++row)
		{
			const size_t cnt = std::min(perRow, n - start);
			const std::vector<size_t> slot = centreOut(cnt);
			for (size_t k = 0; k < cnt; ++k)
			{
				rel[start + k] = { -static_cast<float>(row) * sp, (static_cast<float>(slot[k]) - (cnt - 1) * 0.5f) * sp };
			}
		}
	};
	switch (form)
	{
	case FORM_LINE:
	{
		const size_t lines = (n + 11) / 12;
		rows((n + lines - 1) / lines);
		break;
	}
	case FORM_WEDGE:
		for (size_t i = 1; i < n; ++i)
		{
			const float k = static_cast<float>((i + 1) / 2);
			const float side = (i % 2 == 1) ? 1.f : -1.f;
			rel[i] = { -k * sp * 0.8f, side * k * sp * 0.9f };
		}
		break;
	case FORM_COLUMN:
		rows(n <= 6 ? 1 : (n <= 16 ? 2 : 3));
		break;
	default:   // kompakter Block, breiter als tief
		rows(static_cast<size_t>(std::ceil(std::sqrt(static_cast<float>(n) * 2.f))));
		break;
	}
	// (SupCom: Drehpunkt zu weit vorn -> kleine Mausbewegung schwenkt den ganzen Verband) - Drehpunkt ist hier die Mitte der Formation
	Vec mid { 0.f, 0.f };
	for (const Vec &v : rel) { mid.x += v.x; mid.y += v.y; }
	mid.x /= static_cast<float>(n);
	mid.y /= static_cast<float>(n);
	const float maxX = static_cast<float>(world_coord(gameWorld.map.width)) - 128.f;
	const float maxY = static_cast<float>(world_coord(gameWorld.map.height)) - 128.f;
	std::vector<std::pair<Vector2i, int>> used;
	for (size_t i = 0; i < n; ++i)
	{
		const DROID *d = order[i];
		const float a = rel[i].x - mid.x, b = rel[i].y - mid.y;
		const Vector2i want(static_cast<int>(std::lround(std::min(std::max(target.x + f.x * a + r.x * b, 128.f), maxX))),
		                    static_cast<int>(std::lround(std::min(std::max(target.y + f.y * a + r.y * b, 128.f), maxY))));
		const int rad = std::max(6, moveObjRadius(d));
		const PROPULSION_TYPE prop = d->getPropulsionStats()->propulsionType;
		auto ok = [&](Vector2i c) {
			if (c.x < 128 || c.y < 128 || c.x > maxX || c.y > maxY) { return false; }
			if (fpathBlockingTile(gameWorld.map, map_coord(c.x), map_coord(c.y), prop)) { return false; }
			for (const auto &u : used)
			{
				const Vector2i dd = c - u.first;
				const int64_t need = rad + u.second + 4;
				if (int64_t(dd.x) * dd.x + int64_t(dd.y) * dd.y < need * need) { return false; }
			}
			return true;
		};
		Vector2i got = want;
		if (!ok(want))
		{
			bool found = false;
			for (int ring = 1; ring <= 8 && !found; ++ring)
			{
				const int steps = 8 * ring;
				for (int s = 0; s < steps && !found; ++s)
				{
					const float ang = 6.2831853f * static_cast<float>(s) / static_cast<float>(steps);
					const Vector2i c(want.x + static_cast<int>(std::lround(std::cos(ang) * ring * sp * 0.5f)),
					                 want.y + static_cast<int>(std::lround(std::sin(ang) * ring * sp * 0.5f)));
					if (ok(c)) { got = c; found = true; }
				}
			}
		}
		used.emplace_back(got, rad);
		// zurueck in die Reihenfolge des Aufrufers
		for (size_t j = 0; j < n; ++j)
		{
			if (movers[j] == d) { out[j] = got; break; }
		}
	}
	return out;
}

const char *tip(Type t)
{
	switch (t)
	{
	case RING: return _("Formation: ring around the commander");
	case LINE: return _("Formation: line abreast");
	case WEDGE: return _("Formation: wedge");
	case COLUMN: return _("Formation: column");
	case ARTY: return _("Formation: artillery far behind the sensor unit");
	default: return "";
	}
}

void apply(Type type)
{
	if (selectedPlayer >= MAX_PLAYERS)
	{
		return;
	}
	std::vector<DROID *> sel;
	for (DROID *d : gameWorld.objects.droids[selectedPlayer])
	{
		if (d != nullptr && d->selected)
		{
			sel.push_back(d);
		}
	}
	// (Wunsch 06.12. "Formationen viel besser"): die gewaehlte Form gilt ab jetzt auch fuer Fahrbefehle mehrerer Einheiten
	switch (type)
	{
	case LINE: s_moveForm = FORM_LINE; break;
	case WEDGE: s_moveForm = FORM_WEDGE; break;
	case COLUMN: s_moveForm = FORM_COLUMN; break;
	default: s_moveForm = FORM_COMPACT; break;
	}
	if (sel.size() < 2)
	{
		return;
	}

	// Anker: Kommandant, sonst Sensor, sonst Schwerpunkt
	DROID *anchor = nullptr, *sensor = nullptr;
	Vec c { 0.f, 0.f };
	for (DROID *d : sel)
	{
		c.x += d->pos.x;
		c.y += d->pos.y;
		if (d->droidType == DROID_COMMAND && !anchor) { anchor = d; }
		if (d->droidType == DROID_SENSOR && !sensor) { sensor = d; }
	}
	c.x /= sel.size();
	c.y /= sel.size();
	DROID *lead = anchor ? anchor : (sensor ? sensor : sel.front());
	if (anchor) { c = { static_cast<float>(anchor->pos.x), static_cast<float>(anchor->pos.y) }; }
	Vec f = forwardOf(lead);
	const Vec r { f.y, -f.x }; // rechts von der Blickrichtung

	std::vector<DROID *> rest;
	for (DROID *d : sel)
	{
		if (d != anchor) { rest.push_back(d); }
	}
	sortForFormation(rest);   // Panzer an die Spitze (Keil, Kolonne) bzw. in die Mitte (Ring innen, Linie mittig)
	const size_t n = rest.size();

	switch (type)
	{
	case RING:
	{
		size_t i = 0;
		for (int ring = 1; i < n; ++ring)
		{
			const float rad = SPACING * ring;
			const size_t cap = std::max<size_t>(4, static_cast<size_t>(6.2831853f * rad / SPACING));
			const size_t cnt = std::min(cap, n - i);
			for (size_t k = 0; k < cnt; ++k, ++i)
			{
				const float a = 6.2831853f * k / cnt + ring * 0.5f;
				place(rest[i], { c.x + rad * std::cos(a), c.y + rad * std::sin(a) });
			}
		}
		break;
	}
	case LINE:
	{
		const std::vector<size_t> slot = centreOut(n);
		for (size_t i = 0; i < n; ++i)
		{
			const float o = (static_cast<float>(slot[i]) - (n - 1) * 0.5f) * SPACING;
			place(rest[i], { c.x + r.x * o + f.x * SPACING, c.y + r.y * o + f.y * SPACING });
		}
		break;
	}
	case WEDGE:
		for (size_t i = 0; i < n; ++i)
		{
			const float row = static_cast<float>(i / 2 + 1);
			const float side = (i % 2 == 0) ? 1.f : -1.f;
			place(rest[i], { c.x + r.x * side * row * SPACING * 0.8f - f.x * row * SPACING * 0.8f,
			                 c.y + r.y * side * row * SPACING * 0.8f - f.y * row * SPACING * 0.8f });
		}
		break;
	case COLUMN:
		for (size_t i = 0; i < n; ++i)
		{
			const float o = static_cast<float>(i + 1) * SPACING;
			place(rest[i], { c.x - f.x * o, c.y - f.y * o });
		}
		break;
	case ARTY:
	{
		// Schnelle Einheiten vor dem Sensor in einer Linie, Artillerie weit dahinter und nebeneinander
		const Vec s = sensor ? Vec { static_cast<float>(sensor->pos.x), static_cast<float>(sensor->pos.y) } : c;
		std::vector<DROID *> arty, front;
		for (DROID *d : rest)
		{
			(isArtillery(d) ? arty : front).push_back(d);
		}
		const std::vector<size_t> slot = centreOut(front.size());
		for (size_t i = 0; i < front.size(); ++i)
		{
			const float o = (static_cast<float>(slot[i]) - (front.size() - 1) * 0.5f) * SPACING;
			place(front[i], { s.x + r.x * o + f.x * 2.f * SPACING, s.y + r.y * o + f.y * 2.f * SPACING });
		}
		for (size_t i = 0; i < arty.size(); ++i)
		{
			const float o = (static_cast<float>(i) - (arty.size() - 1) * 0.5f) * ARTY_SPREAD;
			place(arty[i], { s.x - f.x * ARTY_BACK + r.x * o, s.y - f.y * ARTY_BACK + r.y * o });
		}
		break;
	}
	default: break;
	}
	console("%s", tip(type));
}

} // namespace modformation
