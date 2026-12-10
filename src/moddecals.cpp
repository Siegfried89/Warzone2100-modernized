// SPDX-License-Identifier: GPL-2.0-or-later
// MOD (07.12.): Boden-Decals wie Supreme Commander - siehe moddecals.h
#include "moddecals.h"
#include "modlayer.h"

#include "lib/framework/frame.h"
#include "lib/gamelib/gtime.h"
#include "lib/ivis_opengl/gfx_api.h"
#include "lib/ivis_opengl/gfx_pipelines.h"
#include "lib/ivis_opengl/pietypes.h"
#include "game_world.h"
#include "map.h"
#include "terrain.h"

#include <algorithm>
#include <cmath>
#include <vector>

namespace moddecals
{
namespace
{
enum Kind { CRACKS = 0, GRAVEL, ROCK, SOIL, EROSION, SCORCH, RIPPLES, BRUSH,
            FISSURE, CRACKSTAR, HAIRLINE, STAIN, PEBBLES, ROCKCRACK, LICHEN, SEABED, KIND_COUNT };   // (10.12.) 16 Sorten, Atlas 4 x 4
constexpr int GRID = 6;              // Netz je Decal: 6 x 6 Vierecke, folgt dem Gelaende
constexpr int GROUP_TILES = 8;       // Sichtkegel-Gruppen: 8 x 8 Kacheln
constexpr float LIFT = 1.2f;         // ueber dem Boden (keine Tiefenkaempfe)

struct Decal { float x, y, size, rot; int kind; float len = 1.f; };   // len: Laenge/Breite (lange Spalten)
struct Group { size_t indexOffset = 0, indexCount = 0; glm::vec3 bmin {0.f}, bmax {0.f}; };

std::vector<Decal> s_decals;
std::vector<Group> s_groups;
gfx_api::buffer *s_pos = nullptr, *s_uv = nullptr, *s_idx = nullptr;
gfx_api::texture *s_tex = nullptr, *s_nm = nullptr;
bool s_texTried = false;
const MAPTILE *s_mapKey = nullptr;
int s_mapW = 0, s_mapH = 0;
bool s_dirty = true;
unsigned s_lastBuild = 0;

uint32_t hash32(uint32_t x)
{
	x ^= x >> 16; x *= 0x7feb352du; x ^= x >> 15; x *= 0x846ca68bu; x ^= x >> 16;
	return x;
}
float rnd01(uint32_t &s) { s = hash32(s + 0x9e3779b9u); return static_cast<float>(s & 0xffffffu) / 16777216.f; }

float groundAt(float x, float y)
{
	const int ix = std::clamp(static_cast<int>(x), 0, world_coord(gameWorld.map.width) - 1);
	const int iy = std::clamp(static_cast<int>(y), 0, world_coord(gameWorld.map.height) - 1);
	const int z = map_Height(gameWorld.map, ix, iy);
	return static_cast<float>(z) + getTerrainVisualObjectHeightDelta(gameWorld.map, ix, iy, z);
}

bool ensureTextures()
{
	if (!s_texTried)
	{
		s_texTried = true;
		// ueber den normalen Textur-Weg (Mipmaps, Formate, ggf. Kompression wie alle Spieltexturen)
		s_tex = gfx_api::context::get().loadTextureFromFile("modtex/page-2923-moddecal.png", gfx_api::texture_type::game_texture);
		s_nm = gfx_api::context::get().loadTextureFromFile("modtex/page-2923-moddecal_nm.png", gfx_api::texture_type::normal_map);
		if (s_tex == nullptr || s_nm == nullptr) { debug(LOG_WARNING, "Boden-Decals: Texturen fehlen"); }
	}
	return s_tex != nullptr && s_nm != nullptr;
}

void freeBuffers()
{
	delete s_pos; s_pos = nullptr;
	delete s_uv; s_uv = nullptr;
	delete s_idx; s_idx = nullptr;
	s_groups.clear();
}

/// Decals der Karte verteilen: nach Gelaendeart, Hangneigung und Naehe zu Klippen; je Karte fest (Pruefsumme der Hoehen als Saat)
void place()
{
	s_decals.clear();
	const WorldMapState &m = gameWorld.map;
	if (m.width < 4 || m.height < 4) { return; }
	uint32_t seed = static_cast<uint32_t>(m.width) * 73856093u ^ static_cast<uint32_t>(m.height) * 19349663u;
	for (int i = 0; i < 32; i++) { seed = hash32(seed + static_cast<uint32_t>(m.tiles[static_cast<size_t>((i * 7919) % (m.width * m.height))].height)); }
	auto tileH = [&](int x, int y) { return static_cast<float>(m.tiles[static_cast<size_t>(std::clamp(y, 0, m.height - 1)) * m.width + std::clamp(x, 0, m.width - 1)].height); };
	auto ter = [&](int x, int y) { return terrainType(&m.tiles[static_cast<size_t>(std::clamp(y, 0, m.height - 1)) * m.width + std::clamp(x, 0, m.width - 1)]); };
	for (int ty = 1; ty < m.height - 1; ty++)
	{
		for (int tx = 1; tx < m.width - 1; tx++)
		{
			const int t = ter(tx, ty);
			uint32_t s = hash32(seed ^ static_cast<uint32_t>(tx * 92821 + ty * 68917));
			if (t == TER_WATER)
			{
				// (10.12.) Risse im Meeresgrund wie bei Supreme Commander - nur im Flachwasser nahe der Kueste (dort schimmert der Grund durch)
				bool shore = false;
				for (int dy = -2; dy <= 2 && !shore; dy++) { for (int dx = -2; dx <= 2; dx++) { if (ter(tx + dx, ty + dy) != TER_WATER) { shore = true; break; } } }
				if (shore && rnd01(s) < 0.06f)
				{
					Decal d;
					d.kind = SEABED;
					d.x = static_cast<float>(world_coord(tx)) + rnd01(s) * TILE_UNITS;
					d.y = static_cast<float>(world_coord(ty)) + rnd01(s) * TILE_UNITS;
					d.size = TILE_UNITS * (2.0f + 1.6f * rnd01(s));
					d.len = 1.6f;
					d.rot = rnd01(s) * 6.2831853f;
					s_decals.push_back(d);
				}
				continue;
			}
			if (t == TER_CLIFFFACE || t == TER_ROAD) { continue; }
			const float gx = (tileH(tx + 1, ty) - tileH(tx - 1, ty)) / static_cast<float>(2 * TILE_UNITS);
			const float gy = (tileH(tx, ty + 1) - tileH(tx, ty - 1)) / static_cast<float>(2 * TILE_UNITS);
			const float slope = std::sqrt(gx * gx + gy * gy);
			bool nearCliff = false;
			for (int dy = -2; dy <= 2 && !nearCliff; dy++) { for (int dx = -2; dx <= 2; dx++) { if (ter(tx + dx, ty + dy) == TER_CLIFFFACE) { nearCliff = true; break; } } }
			// Wahrscheinlichkeiten je Sorte (je Kachel)
			float p[KIND_COUNT] = {};
			const bool sandy = t == TER_SAND || t == TER_SANDYBRUSH;
			const bool dry = sandy || t == TER_BAKEDEARTH || t == TER_REDBRUSH || t == TER_PINKROCK;
			const bool green = t == TER_GREENMUD || t == TER_SANDYBRUSH;
			// (Wunsch 07.12. 17:47 "bitte mehr und supreme commanderlike decals. Vor allem die unregelmaessigen Risse im Boden"): dichter,
			// dazu lange Spalten, verzweigte Risse, Haarrisse, Flecken, Kiesel, zersprungener Fels, Flechten
			const bool rocky = t == TER_PINKROCK || t == TER_RUBBLE || nearCliff;
			const bool cold = t == TER_SLUSH || t == TER_SHEETICE;
			p[CRACKS] = (dry && slope < 0.15f) ? 0.04f : 0.01f;
			p[GRAVEL] = 0.035f + (nearCliff ? 0.06f : 0.f) + (t == TER_RUBBLE ? 0.08f : 0.f);
			p[ROCK] = nearCliff ? 0.08f : (slope > 0.25f ? 0.035f : 0.008f);
			p[SOIL] = green || t == TER_REDBRUSH ? 0.04f : 0.015f;
			p[EROSION] = slope > 0.18f ? 0.10f : 0.f;
			p[RIPPLES] = sandy ? 0.035f : 0.f;
			p[BRUSH] = green ? 0.045f : (t == TER_REDBRUSH ? 0.035f : 0.f);
			p[FISSURE] = (slope < 0.3f ? (dry ? 0.018f : 0.008f) : 0.004f) + (nearCliff ? 0.02f : 0.f);
			p[CRACKSTAR] = dry ? 0.03f : 0.012f;
			p[HAIRLINE] = slope < 0.2f ? (dry ? 0.03f : 0.015f) : 0.006f;
			p[STAIN] = 0.012f;
			p[PEBBLES] = 0.03f + (rocky ? 0.03f : 0.f) + (sandy ? 0.01f : 0.f);
			p[ROCKCRACK] = rocky ? 0.06f : (slope > 0.3f ? 0.02f : 0.f);
			p[LICHEN] = (green || cold || rocky) && !sandy ? 0.03f : 0.f;
			for (int k = 0; k < KIND_COUNT; k++)
			{
				if (p[k] <= 0.f || rnd01(s) >= p[k]) { continue; }
				Decal d;
				d.kind = k;
				d.x = static_cast<float>(world_coord(tx)) + rnd01(s) * TILE_UNITS;
				d.y = static_cast<float>(world_coord(ty)) + rnd01(s) * TILE_UNITS;
				const float sz[KIND_COUNT] = { 2.2f, 1.6f, 2.0f, 2.4f, 2.4f, 2.0f, 2.6f, 1.8f, 2.2f, 2.6f, 2.8f, 1.8f, 1.6f, 2.2f, 2.2f, 3.0f };
				d.size = TILE_UNITS * sz[k] * (0.7f + 0.6f * rnd01(s));
				d.rot = rnd01(s) * 6.2831853f;
				if (k == FISSURE) { d.len = 1.8f + 1.0f * rnd01(s); }   // lange Spalten: laenglich gelegt (der Riss laeuft entlang u)
				// Erosionsrinnen laufen hangabwaerts (Feld-v = Gefaelle)
				if (k == EROSION && slope > 1e-4f) { d.rot = std::atan2(gy, gx) - 1.5707963f; d.size *= 1.0f + slope; }
				s_decals.push_back(d);
			}
		}
	}
	debug(LOG_INFO, "MOD Boden-Decals: %zu verteilt", s_decals.size());
}

/// Netze aller Decals bauen, nach Gruppen sortiert (je Gruppe ein Zeichenaufruf)
void build()
{
	freeBuffers();
	const WorldMapState &m = gameWorld.map;
	const int gw = (m.width + GROUP_TILES - 1) / GROUP_TILES, gh = (m.height + GROUP_TILES - 1) / GROUP_TILES;
	std::vector<std::vector<size_t>> byGroup(static_cast<size_t>(gw * gh));
	for (size_t i = 0; i < s_decals.size(); i++)
	{
		const int g = std::clamp(map_coord(static_cast<int>(s_decals[i].x)) / GROUP_TILES, 0, gw - 1) + gw * std::clamp(map_coord(static_cast<int>(s_decals[i].y)) / GROUP_TILES, 0, gh - 1);
		byGroup[static_cast<size_t>(g)].push_back(i);
	}
	std::vector<glm::vec3> pos;
	std::vector<glm::vec2> uv;
	std::vector<uint32_t> idx;
	pos.reserve(s_decals.size() * (GRID + 1) * (GRID + 1));
	uv.reserve(pos.capacity());
	idx.reserve(s_decals.size() * GRID * GRID * 6);
	constexpr float CELL_U = 0.25f, CELL_V = 0.25f, INSET = 1.5f / 512.f;
	for (const auto &list : byGroup)
	{
		if (list.empty()) { continue; }
		Group grp;
		grp.indexOffset = idx.size();
		grp.bmin = glm::vec3(1e9f);
		grp.bmax = glm::vec3(-1e9f);
		for (size_t di : list)
		{
			const Decal &d = s_decals[di];
			const glm::vec2 ax(std::cos(d.rot), std::sin(d.rot)), ay(-std::sin(d.rot), std::cos(d.rot));
			const float u0 = static_cast<float>(d.kind % 4) * CELL_U, v0 = static_cast<float>(d.kind / 4) * CELL_V;
			const uint32_t base = static_cast<uint32_t>(pos.size());
			const int nu = GRID * std::max(1, static_cast<int>(std::lround(d.len)));   // lange Spalten: mehr Unterteilung entlang u
			for (int j = 0; j <= GRID; j++)
			{
				for (int i = 0; i <= nu; i++)
				{
					const float lu = static_cast<float>(i) / nu, lv = static_cast<float>(j) / GRID;
					const glm::vec2 w = glm::vec2(d.x, d.y) + ax * ((lu - 0.5f) * d.size * d.len) + ay * ((lv - 0.5f) * d.size);
					const glm::vec3 p(w.x, groundAt(w.x, w.y) + LIFT, -w.y);
					pos.push_back(p);
					uv.push_back(glm::vec2(u0 + INSET + lu * (CELL_U - 2.f * INSET), v0 + INSET + lv * (CELL_V - 2.f * INSET)));
					grp.bmin = glm::min(grp.bmin, p);
					grp.bmax = glm::max(grp.bmax, p);
				}
			}
			for (int j = 0; j < GRID; j++)
			{
				for (int i = 0; i < nu; i++)
				{
					const uint32_t a = base + static_cast<uint32_t>(j * (nu + 1) + i), b = a + 1, c = a + static_cast<uint32_t>(nu) + 1, e = c + 1;
					idx.insert(idx.end(), { a, c, b, b, c, e });
				}
			}
		}
		grp.indexCount = idx.size() - grp.indexOffset;
		s_groups.push_back(grp);
	}
	if (pos.empty()) { return; }
	auto &ctx = gfx_api::context::get();
	s_pos = ctx.create_buffer_object(gfx_api::buffer::usage::vertex_buffer, gfx_api::context::buffer_storage_hint::static_draw, "modDecalPos");
	s_uv = ctx.create_buffer_object(gfx_api::buffer::usage::vertex_buffer, gfx_api::context::buffer_storage_hint::static_draw, "modDecalUV");
	s_idx = ctx.create_buffer_object(gfx_api::buffer::usage::index_buffer, gfx_api::context::buffer_storage_hint::static_draw, "modDecalIdx");
	if (s_pos == nullptr || s_uv == nullptr || s_idx == nullptr) { freeBuffers(); return; }
	s_pos->upload(pos.size() * sizeof(glm::vec3), pos.data());
	s_uv->upload(uv.size() * sizeof(glm::vec2), uv.data());
	s_idx->upload(idx.size() * sizeof(uint32_t), idx.data());
}

bool inFrustum(const glm::vec4 planes[6], const Group &g)
{
	for (int k = 0; k < 6; k++)
	{
		const glm::vec4 &pl = planes[k];
		const glm::vec3 pv(pl.x >= 0.f ? g.bmax.x : g.bmin.x, pl.y >= 0.f ? g.bmax.y : g.bmin.y, pl.z >= 0.f ? g.bmax.z : g.bmin.z);
		if (pl.x * pv.x + pl.y * pv.y + pl.z * pv.z + pl.w < 0.f) { return false; }
	}
	return true;
}
}

void draw(const glm::mat4 &perspectiveViewMatrix, const glm::mat4 &viewMatrix, const Vector3f &sunPos)
{
	if (modlayer::current() != modlayer::SURFACE || gameWorld.map.tiles == nullptr) { return; }
	if (!ensureTextures()) { return; }
	if (s_mapKey != gameWorld.map.tiles.get() || s_mapW != gameWorld.map.width || s_mapH != gameWorld.map.height)
	{
		s_mapKey = gameWorld.map.tiles.get();
		s_mapW = gameWorld.map.width;
		s_mapH = gameWorld.map.height;
		place();
		s_dirty = true;
	}
	if (s_dirty && realTime - s_lastBuild > 1000)
	{
		build();
		s_dirty = false;
		s_lastBuild = realTime;
	}
	if (s_groups.empty() || s_pos == nullptr) { return; }
	glm::vec4 planes[6];
	for (int k = 0; k < 3; k++)
	{
		const glm::vec4 rk(perspectiveViewMatrix[0][k], perspectiveViewMatrix[1][k], perspectiveViewMatrix[2][k], perspectiveViewMatrix[3][k]);
		const glm::vec4 r3(perspectiveViewMatrix[0][3], perspectiveViewMatrix[1][3], perspectiveViewMatrix[2][3], perspectiveViewMatrix[3][3]);
		planes[k * 2] = r3 + rk;
		planes[k * 2 + 1] = r3 - rk;
	}
	auto &ctx = gfx_api::context::get();
	gfx_api::ModDecalPSO::get().bind();
	gfx_api::ModDecalPSO::get().bind_textures(s_tex, s_nm);
	ctx.bind_index_buffer(*s_idx, gfx_api::index_type::u32);
	gfx_api::ModDecalPSO::get().bind_vertex_buffers(s_pos, s_uv);
	gfx_api::constant_buffer_type<SHADER_MODDECAL> cb {};
	cb.ModelViewProjectionMatrix = perspectiveViewMatrix;
	cb.ModelViewMatrix = viewMatrix;
	const glm::vec3 sun = glm::normalize(glm::vec3(sunPos.x, sunPos.y, sunPos.z));
	cb.sunDir = glm::vec4(sun, 1.6f);   // zur Sonne hin (wie groundLightDir im Gelaende); Relief-Staerke
	cb.params = glm::vec4(5200.f, 7600.f, 1.f, ctx.linearLightingEnabled() ? 1.f : 0.f);
	gfx_api::ModDecalPSO::get().bind_constants(cb);
	for (const Group &g : s_groups)
	{
		if (!inFrustum(planes, g)) { continue; }
		gfx_api::ModDecalPSO::get().draw_elements(g.indexCount, g.indexOffset * sizeof(uint32_t));
	}
	gfx_api::ModDecalPSO::get().unbind_vertex_buffers(s_pos, s_uv);
	ctx.unbind_index_buffer(*s_idx);
}

void reset()
{
	freeBuffers();
	s_decals.clear();
	s_mapKey = nullptr;
	s_dirty = true;
	delete s_tex; s_tex = nullptr;
	delete s_nm; s_nm = nullptr;
	s_texTried = false;
}

void addScorch(int worldX, int worldY, float size)
{
	Decal d;
	d.kind = SCORCH;
	d.x = static_cast<float>(worldX);
	d.y = static_cast<float>(worldY);
	d.size = size;
	d.rot = static_cast<float>(hash32(static_cast<uint32_t>(worldX * 31 + worldY)) % 6283u) / 1000.f;
	s_decals.push_back(d);
	s_dirty = true;
}
}
