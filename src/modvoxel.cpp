// SPDX-License-Identifier: GPL-2.0-or-later
// MOD (Nutzer 11.12. 19:02/19:08/19:09): Blockvolumen unter der Oberflaeche - siehe modvoxel.h
#include "modvoxel.h"

#include "lib/framework/frame.h"
#include "lib/framework/wzstring.h"
#include "lib/ivis_opengl/imd.h"
#include "lib/ivis_opengl/ivisdef.h"
#include "lib/ivis_opengl/piedef.h"
#include "lib/ivis_opengl/piepalette.h"
#include "game_world.h"
#include "map.h"
#include "modceiling.h"
#include "modlayermap.h"
#include "display3d.h"
#include "terrain.h"
#include "modterrainmacro.h"

#ifndef GLM_ENABLE_EXPERIMENTAL
	#define GLM_ENABLE_EXPERIMENTAL
#endif
#include <glm/gtx/transform.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <string>
#include <unordered_map>
#include <unordered_set>

namespace modvoxel
{
namespace
{
constexpr int N1 = CHUNK + 1;                 // Gitterpunkte je Brocken-Kante (die Randpunkte teilen sich Nachbarn)
constexpr float FALLOFF = 90.f;              // Breite des Uebergangs Fels -> Luft um eine Grabung (Welt-Einheiten)
constexpr float NOISE_AMP = 0.46f;            // Unregelmaessigkeit der Felswand (Anteil des Uebergangs: rund +-50 Einheiten)
const char *const kPage = "page-2993-voxrock";

struct Chunk
{
	std::array<uint8_t, N1 * N1 * N1> air{};  // Luft je Gitterpunkt (0 Fels .. 255 frei)
	bool dirty = true;
	bool used = false;                         // hat ueberhaupt Luft
	iIMDBaseShape *model = nullptr;
	int tris = 0;
};
struct Op { float x, y, z, r; };
struct Rub { float x, y, z, s; uint32_t seed; };
struct Vol
{
	std::unordered_map<uint64_t, Chunk> chunks;
	std::unordered_set<uint32_t> holes;        // Kachel-Nummer y * 65536 + x
	std::vector<Op> ops;                       // alle Grabungen (Spielstand: werden beim Laden wiederholt)
	std::vector<Rub> rub;                      // Geroell
};
bool isUnder(modlayer::Layer l) { return l.kind() == modlayer::UNDERGROUND || l.kind() == modlayer::DEEP; }
std::unordered_map<int, Vol> s_vol;            // Ebenen-Nummer -> Volumen

int floorDiv(int a, int b) { return a >= 0 ? a / b : -((-a + b - 1) / b); }

uint64_t keyOf(int cx, int cy, int cz)
{
	return (static_cast<uint64_t>(static_cast<uint32_t>(cx) & 0xFFFFFu) << 40) | (static_cast<uint64_t>(static_cast<uint32_t>(cy) & 0xFFFFFu) << 20)
	       | (static_cast<uint64_t>(static_cast<uint32_t>(cz + 0x80000)) & 0xFFFFFu);
}
void unkey(uint64_t k, int &cx, int &cy, int &cz)
{
	cx = static_cast<int>((k >> 40) & 0xFFFFFu);
	cy = static_cast<int>((k >> 20) & 0xFFFFFu);
	cz = static_cast<int>(k & 0xFFFFFu) - 0x80000;
}

int idx(int a, int b, int c) { return (c * N1 + b) * N1 + a; }

/// Luft am Gitterpunkt (i, j, k) (Welt i * BLOCK, j * BLOCK, Hoehe k * BLOCK) - fehlender Brocken = Fels
float cornerAir(const Vol &v, int i, int j, int k)
{
	const int cx = floorDiv(i, CHUNK), cy = floorDiv(j, CHUNK), cz = floorDiv(k, CHUNK);
	const auto it = v.chunks.find(keyOf(cx, cy, cz));
	if (it == v.chunks.end()) { return 0.f; }
	return static_cast<float>(it->second.air[static_cast<size_t>(idx(i - cx * CHUNK, j - cy * CHUNK, k - cz * CHUNK))]) / 255.f;
}

/// Gitterpunkt setzen (Maximum) - in jedem Brocken, der den Punkt enthaelt (Randpunkte gehoeren bis zu acht Brocken)
void raiseCorner(Vol &v, int i, int j, int k, uint8_t a)
{
	const int cx0 = floorDiv(i, CHUNK), cy0 = floorDiv(j, CHUNK), cz0 = floorDiv(k, CHUNK);
	for (int dz = 0; dz >= -1; --dz)
	{
		for (int dy = 0; dy >= -1; --dy)
		{
			for (int dx = 0; dx >= -1; --dx)
			{
				const int cx = cx0 + dx, cy = cy0 + dy, cz = cz0 + dz;
				const int li = i - cx * CHUNK, lj = j - cy * CHUNK, lk = k - cz * CHUNK;
				if (li < 0 || lj < 0 || lk < 0 || li > CHUNK || lj > CHUNK || lk > CHUNK) { continue; }
				Chunk &c = v.chunks[keyOf(cx, cy, cz)];
				uint8_t &s = c.air[static_cast<size_t>(idx(li, lj, lk))];
				if (a > s) { s = a; c.dirty = true; c.used = true; }
			}
		}
	}
}

// --- 3D-Gradientenrauschen (fest, auf allen Rechnern gleich) -------------------------------------------------------------
uint32_t hash3(int x, int y, int z)
{
	uint32_t h = static_cast<uint32_t>(x) * 0x8DA6B343u ^ static_cast<uint32_t>(y) * 0xD8163841u ^ static_cast<uint32_t>(z) * 0xCB1AB31Fu;
	h ^= h >> 13; h *= 0x5BD1E995u; h ^= h >> 15;
	return h;
}
float grad(int x, int y, int z, float fx, float fy, float fz)
{
	switch (hash3(x, y, z) % 12u)
	{
	case 0: return fx + fy; case 1: return -fx + fy; case 2: return fx - fy; case 3: return -fx - fy;
	case 4: return fx + fz; case 5: return -fx + fz; case 6: return fx - fz; case 7: return -fx - fz;
	case 8: return fy + fz; case 9: return -fy + fz; case 10: return fy - fz; default: return -fy - fz;
	}
}
float fade(float t) { return t * t * t * (t * (t * 6.f - 15.f) + 10.f); }
float gnoise(float x, float y, float z)
{
	const int ix = static_cast<int>(std::floor(x)), iy = static_cast<int>(std::floor(y)), iz = static_cast<int>(std::floor(z));
	const float fx = x - static_cast<float>(ix), fy = y - static_cast<float>(iy), fz = z - static_cast<float>(iz);
	const float u = fade(fx), w = fade(fy), s = fade(fz);
	auto L = [](float a, float b, float t) { return a + (b - a) * t; };
	const float x00 = L(grad(ix, iy, iz, fx, fy, fz), grad(ix + 1, iy, iz, fx - 1, fy, fz), u);
	const float x10 = L(grad(ix, iy + 1, iz, fx, fy - 1, fz), grad(ix + 1, iy + 1, iz, fx - 1, fy - 1, fz), u);
	const float x01 = L(grad(ix, iy, iz + 1, fx, fy, fz - 1), grad(ix + 1, iy, iz + 1, fx - 1, fy, fz - 1), u);
	const float x11 = L(grad(ix, iy + 1, iz + 1, fx, fy - 1, fz - 1), grad(ix + 1, iy + 1, iz + 1, fx - 1, fy - 1, fz - 1), u);
	return L(L(x00, x10, w), L(x01, x11, w), s);
}
/// Unregelmaessigkeit des Felses (-1 .. 1): grosse Buckel, mittlere Brocken, feine Kanten
float rockNoise(float x, float y, float z)
{
	// (11.12. 20:58) dazu grobe Brocken in Blockgroesse: die Wand bricht auch quer zu langen Stufen
	return 0.52f * gnoise(x / 170.f, y / 170.f, z / 150.f) + 0.26f * gnoise(x / 61.f + 17.f, y / 61.f, z / 55.f) + 0.14f * gnoise(x / 27.f, y / 27.f + 5.f, z / 25.f)
	       + 0.10f * gnoise(x / 13.f + 3.f, y / 13.f, z / 12.f);
}

/// Luft des Gelaendes: ueber dem Boden frei; im Untergrund ist ueber der Hoehlendecke wieder Fels (dort bricht der Bohrer durch)
float terrainAir(float z, float h, bool under = false, float ceil = 0.f)
{
	float a = std::clamp((z - h) / static_cast<float>(BLOCK) + 0.5f, 0.f, 1.f);
	if (under) { a = std::min(a, std::clamp((ceil - z) / static_cast<float>(BLOCK) + 0.5f, 0.f, 1.f)); }
	return a;
}
/// gegrabene Luft an einem Weltpunkt (dreilinear aus den Gitterpunkten), ohne Gelaende
float dugAir(const Vol &v, const glm::vec3 &p)
{
	const float fx = p.x / BLOCK, fy = p.y / BLOCK, fz = p.z / BLOCK;
	const int i = static_cast<int>(std::floor(fx)), j = static_cast<int>(std::floor(fy)), k = static_cast<int>(std::floor(fz));
	const float u = fx - static_cast<float>(i), w = fy - static_cast<float>(j), s = fz - static_cast<float>(k);
	float a = 0.f;
	for (int q = 0; q < 8; ++q)
	{
		const float wt = ((q & 1) ? u : 1.f - u) * (((q >> 1) & 1) ? w : 1.f - w) * (((q >> 2) & 1) ? s : 1.f - s);
		if (wt > 0.f) { a += wt * cornerAir(v, i + (q & 1), j + ((q >> 1) & 1), k + ((q >> 2) & 1)); }
	}
	return a;
}

/// Feld mit Rauschen (Iso 0,5; groesser = Luft) aus Gitter-Luft a, Gelaendeluft t
float fieldOf(float a, float t, float n)
{
	const float an = a + NOISE_AMP * n * std::min(1.f, 4.f * a * (1.f - a) * 1.6f);
	return std::max(t, an);
}

int layerIndexOfView() { return modlayermap::viewLayer().index(); }

// --- Netz eines Brockens (Surface Nets) --------------------------------------------------------------------------------
struct MeshOut
{
	std::vector<glm::vec3> pts;    // PIE-Raum (x, Hoehe, -y) relativ zum Brocken-Ursprung
	std::vector<glm::vec3> nrm;
	std::vector<std::array<int, 3>> tris;
	std::vector<float> dk;         // Abdunkelung je Ecke (Tiefe unter der Oberflaeche; Shader: Texturkoordinate v)
};
// (Nutzer 11.12. 21:32 "Nimm die Variante dreiviertel zur glatten Form und Bloecke"): die Eckpunkte liegen zu 3/4 auf der glatten
// Flaeche, zu 1/4 in der Blockmitte; glatte Normalen
constexpr float ROUNDING = 0.75f;

void meshChunk(modlayer::Layer l, const Vol &v, int cx, int cy, int cz, MeshOut &out)
{
	constexpr int M = 2;                       // Rand (Nachbarzellen und Gradienten)
	constexpr int G = CHUNK + 2 * M;           // Gitter -M .. CHUNK+M-1
	const int i0 = cx * CHUNK, j0 = cy * CHUNK, k0 = cz * CHUNK;
	std::vector<float> F(static_cast<size_t>(G * G * G));
	auto gi = [](int a, int b, int c) { return static_cast<size_t>(((c + M) * G + (b + M)) * G + (a + M)); };
	const bool under = isUnder(l);
	std::vector<float> H(static_cast<size_t>(G * G)), C(static_cast<size_t>(G * G), 0.f);
	for (int b = -M; b < CHUNK + M; ++b)
	{
		for (int a = -M; a < CHUNK + M; ++a)
		{
			H[static_cast<size_t>((b + M) * G + (a + M))] = static_cast<float>(modlayermap::heightAt(l, (i0 + a) * BLOCK, (j0 + b) * BLOCK));
			if (under) { C[static_cast<size_t>((b + M) * G + (a + M))] = modceiling::heightAt(static_cast<float>((i0 + a) * BLOCK), static_cast<float>((j0 + b) * BLOCK)); }
		}
	}
	for (int c = -M; c < CHUNK + M; ++c)
	{
		for (int b = -M; b < CHUNK + M; ++b)
		{
			for (int a = -M; a < CHUNK + M; ++a)
			{
				const float x = static_cast<float>((i0 + a) * BLOCK), y = static_cast<float>((j0 + b) * BLOCK), z = static_cast<float>((k0 + c) * BLOCK);
				const float air = cornerAir(v, i0 + a, j0 + b, k0 + c);
				const float t = terrainAir(z, H[static_cast<size_t>((b + M) * G + (a + M))], under, C[static_cast<size_t>((b + M) * G + (a + M))]);
				F[gi(a, b, c)] = fieldOf(air, t, air > 0.f ? rockNoise(x, y, z) : 0.f);
			}
		}
	}
	auto Fv = [&](int a, int b, int c) { return F[gi(a, b, c)]; };
	auto gradAt = [&](int a, int b, int c) {
		const int a0 = std::max(a - 1, -M), a1 = std::min(a + 1, CHUNK + M - 1);
		const int b0 = std::max(b - 1, -M), b1 = std::min(b + 1, CHUNK + M - 1);
		const int c0 = std::max(c - 1, -M), c1 = std::min(c + 1, CHUNK + M - 1);
		return glm::vec3((Fv(a1, b, c) - Fv(a0, b, c)) / static_cast<float>(a1 - a0), (Fv(a, b1, c) - Fv(a, b0, c)) / static_cast<float>(b1 - b0),
		                 (Fv(a, b, c1) - Fv(a, b, c0)) / static_cast<float>(c1 - c0));
	};
	// Zell-Punkte: Zellen -1 .. CHUNK-1 (untere Ecke)
	constexpr int CN = CHUNK + 1;
	std::vector<int> vid(static_cast<size_t>(CN * CN * CN), -1);
	auto vi = [](int a, int b, int c) { return static_cast<size_t>(((c + 1) * CN + (b + 1)) * CN + (a + 1)); };
	static const int E[12][2] = { {0, 1}, {2, 3}, {4, 5}, {6, 7}, {0, 2}, {1, 3}, {4, 6}, {5, 7}, {0, 4}, {1, 5}, {2, 6}, {3, 7} };
	for (int c = -1; c < CHUNK; ++c)
	{
		for (int b = -1; b < CHUNK; ++b)
		{
			for (int a = -1; a < CHUNK; ++a)
			{
				float f[8];
				int mask = 0;
				for (int q = 0; q < 8; ++q)
				{
					f[q] = Fv(a + (q & 1), b + ((q >> 1) & 1), c + ((q >> 2) & 1));
					if (f[q] >= 0.5f) { mask |= 1 << q; }
				}
				if (mask == 0 || mask == 255) { continue; }
				glm::vec3 sum(0.f), gsum(0.f);
				int n = 0;
				for (const auto &e : E)
				{
					const bool sa = (mask >> e[0]) & 1, sb = (mask >> e[1]) & 1;
					if (sa == sb) { continue; }
					const float t = std::clamp((0.5f - f[e[0]]) / (f[e[1]] - f[e[0]]), 0.f, 1.f);
					const glm::vec3 pa(static_cast<float>(e[0] & 1), static_cast<float>((e[0] >> 1) & 1), static_cast<float>((e[0] >> 2) & 1));
					const glm::vec3 pb(static_cast<float>(e[1] & 1), static_cast<float>((e[1] >> 1) & 1), static_cast<float>((e[1] >> 2) & 1));
					sum += pa + (pb - pa) * t;
					++n;
				}
				glm::vec3 local = glm::mix(glm::vec3(0.5f), sum / static_cast<float>(n), ROUNDING);   // 0..1 in der Zelle
				// (Nutzer 11.12. 20:58 "kann man die voxel (vor allem bei den langen stufen) und auch sonst, nicht noch unregelmaessiger
				// brechen?"): jeder Eckpunkt wird fest nach seiner Zelle versetzt (auf allen Brocken gleich -> keine Luecken), die Staerke
				// schwankt von Stelle zu Stelle (mal fast glatt, mal stark gebrochen) - lange gerade Stufen zerfallen in schiefe Stuecke
				{
					const int gx = i0 + a, gy = j0 + b, gz = k0 + c;
					const uint32_t h1 = hash3(gx, gy, gz), h2 = hash3(gx + 7919, gy - 104729, gz + 1299709);
					const glm::vec3 j(static_cast<float>(h1 & 1023u) / 1023.f - 0.5f, static_cast<float>((h1 >> 10) & 1023u) / 1023.f - 0.5f, static_cast<float>(h2 & 1023u) / 1023.f - 0.5f);
					const float amt = 0.35f + 0.55f * (0.5f + 0.5f * gnoise(static_cast<float>(gx) / 5.3f, static_cast<float>(gy) / 5.3f, static_cast<float>(gz) / 5.3f));
					local = glm::clamp(local + j * amt, glm::vec3(0.02f), glm::vec3(0.98f));
				}
				// Normale: Gradient (zur Luft) an den acht Ecken, dreilinear an der Stelle
				for (int q = 0; q < 8; ++q)
				{
					const float wx = (q & 1) ? local.x : 1.f - local.x, wy = ((q >> 1) & 1) ? local.y : 1.f - local.y, wz = ((q >> 2) & 1) ? local.z : 1.f - local.z;
					gsum += gradAt(a + (q & 1), b + ((q >> 1) & 1), c + ((q >> 2) & 1)) * (wx * wy * wz);
				}
				// Welt (x, y, Hoehe) -> PIE-Raum (x, Hoehe, -y) relativ zum Brocken
				const glm::vec3 w((static_cast<float>(a) + local.x) * BLOCK, (static_cast<float>(b) + local.y) * BLOCK, (static_cast<float>(c) + local.z) * BLOCK);
				vid[vi(a, b, c)] = static_cast<int>(out.pts.size());
				float sinkY = 0.f, dark = 0.f;
				if (!under)
				{
					// Ecken nahe der Gelaendeflaeche knapp darunter: wo das Gelaende steht, deckt es sie (kein Flimmern); in der Oeffnung
					// (Gelaende verworfen) sieht man die Lippe, die in die Roehre abfaellt
					const int px = i0 * BLOCK + static_cast<int>(w.x), py = j0 * BLOCK + static_cast<int>(w.y);
					const float hz = static_cast<float>(k0 * BLOCK) + w.z;
					const float depth = static_cast<float>(modlayermap::heightAt(l, px, py)) - hz;
					if (std::abs(depth) < 12.f) { sinkY = 7.f; }
					// (Nutzer 11.12. 23:12 Lochrand "man soll quasi durch das loch theoretisch durchsehen koennen"): mit der Tiefe weniger
					// Himmelslicht - der Schacht wird nach unten dunkel, das Loch liest sich als Loch (Lippe hell, Grund fast schwarz)
					const float t = std::clamp((depth - 10.f) / 260.f, 0.f, 1.f);
					dark = 0.9f * t * t * (3.f - 2.f * t);
				}
				out.dk.push_back(dark);
				out.pts.emplace_back(w.x, static_cast<float>(k0 * BLOCK) + w.z - sinkY, -w.y);
				glm::vec3 gn(gsum.x, gsum.z, -gsum.y);
				const float len = glm::length(gn);
				out.nrm.push_back(len > 1e-6f ? gn / len : glm::vec3(0.f, 1.f, 0.f));
			}
		}
	}
	// Vierecke an jeder Kante mit Vorzeichenwechsel (untere Ecke im Brocken)
	auto visibleTri = [&](int ta, int tb, int tc) {
		// Gelaendeflaeche selbst nur in durchbrochenen Kacheln (sonst zeichnet das Gelaende), alles darunter immer
		const glm::vec3 m = (out.pts[static_cast<size_t>(ta)] + out.pts[static_cast<size_t>(tb)] + out.pts[static_cast<size_t>(tc)]) / 3.f;
		const float wx = static_cast<float>(i0 * BLOCK) + m.x, wy = static_cast<float>(j0 * BLOCK) - m.z;
		if (under)
		{
			// Untergrund: nur der Schacht ueber der Decke und der Rand des Durchbruchs (Boden und Waende zeichnet das Gelaende)
			if (m.y < modceiling::heightAt(wx, wy) - 40.f) { return false; }
			if (v.holes.count(static_cast<uint32_t>(map_coord(static_cast<int>(wy))) * 65536u + static_cast<uint32_t>(map_coord(static_cast<int>(wx)))) > 0) { return true; }
			return dugAir(v, glm::vec3(wx, wy, m.y)) > 0.03f;
		}
		const float h = static_cast<float>(modlayermap::heightAt(l, static_cast<int>(wx), static_cast<int>(wy)));
		if (m.y < h - 10.f) { return true; }
		// Lippe der Oeffnung (das Gelaende verwirft dort seine Bildpunkte): sobald eine Ecke im Loch oder knapp daneben liegt
		if (v.holes.empty()) { return false; }
		// (11.12. 23:50: schwarze Rauten am Lochrand - das Gelaende verwirft nach dem weich ueberblendeten Abstandsfeld etwas mehr Flaeche,
		// als die Ecken hier "offen" sahen; dort fehlte jede Flaeche) -> Lippe grosszuegig zeichnen: Ecken und ein Ring von 28 Einheiten
		// um die Mitte; unter dem Gelaende liegt sie ohnehin verdeckt (abgesenkt)
		for (const int q : {ta, tb, tc})
		{
			const glm::vec3 &P = out.pts[static_cast<size_t>(q)];
			const float px = static_cast<float>(i0 * BLOCK) + P.x, py = static_cast<float>(j0 * BLOCK) - P.z;
			if (surfaceOpen(l, px, py) > 0.02f) { return true; }
		}
		for (int k = 0; k < 8; ++k)
		{
			const float a = static_cast<float>(k) * 0.7853982f;
			if (surfaceOpen(l, wx + 28.f * std::cos(a), wy + 28.f * std::sin(a)) > 0.02f) { return true; }
		}
		return false;
	};
	for (int c = 0; c < CHUNK; ++c)
	{
		for (int b = 0; b < CHUNK; ++b)
		{
			for (int a = 0; a < CHUNK; ++a)
			{
				const float f0 = Fv(a, b, c);
				for (int ax = 0; ax < 3; ++ax)
				{
					const int da = ax == 0, db = ax == 1, dc = ax == 2;
					const float f1 = Fv(a + da, b + db, c + dc);
					if ((f0 >= 0.5f) == (f1 >= 0.5f)) { continue; }
					// die vier Zellen um die Kante
					int cell[4][3];
					if (ax == 0) { const int t[4][3] = { {a, b - 1, c - 1}, {a, b, c - 1}, {a, b, c}, {a, b - 1, c} }; std::copy(&t[0][0], &t[0][0] + 12, &cell[0][0]); }
					else if (ax == 1) { const int t[4][3] = { {a - 1, b, c - 1}, {a, b, c - 1}, {a, b, c}, {a - 1, b, c} }; std::copy(&t[0][0], &t[0][0] + 12, &cell[0][0]); }
					else { const int t[4][3] = { {a - 1, b - 1, c}, {a, b - 1, c}, {a, b, c}, {a - 1, b, c} }; std::copy(&t[0][0], &t[0][0] + 12, &cell[0][0]); }
					int q[4];
					bool ok = true;
					for (int k = 0; k < 4; ++k)
					{
						q[k] = vid[vi(cell[k][0], cell[k][1], cell[k][2])];
						if (q[k] < 0) { ok = false; break; }
					}
					if (!ok) { continue; }
					// Luftseite: Richtung der Kante, wenn das obere Ende Luft ist; im PIE-Raum (x, Hoehe, -y)
					glm::vec3 airDir = ax == 0 ? glm::vec3(1.f, 0.f, 0.f) : (ax == 1 ? glm::vec3(0.f, 0.f, -1.f) : glm::vec3(0.f, 1.f, 0.f));
					if (f0 >= 0.5f) { airDir = -airDir; }
					auto emit = [&](int ta, int tb, int tc) {
						const glm::vec3 &A = out.pts[static_cast<size_t>(ta)], &B = out.pts[static_cast<size_t>(tb)], &C = out.pts[static_cast<size_t>(tc)];
						const glm::vec3 nn = glm::cross(B - A, C - A);
						if (glm::length(nn) < 1e-4f) { return; }
						if (!visibleTri(ta, tb, tc)) { return; }
						const bool fwd = glm::dot(nn, airDir) >= 0.f;
						if (fwd) { out.tris.push_back({ta, tb, tc}); }
						else { out.tris.push_back({ta, tc, tb}); }
						// (12.12. schwarze Spalten im Tunnel): durch Rundung und Versatz der Eckpunkte klappen einzelne Dreiecke um - von der
						// Luftseite sieht man dann ihre Rueckseite (weggeschnitten, man blickt ins Leere). Weicht die Flaeche stark von der
						// Richtung zur Luft (Gradient an den Ecken) ab, wird sie zusaetzlich andersherum eingetragen (beidseitig sichtbar).
						const glm::vec3 gN = out.nrm[static_cast<size_t>(ta)] + out.nrm[static_cast<size_t>(tb)] + out.nrm[static_cast<size_t>(tc)];
						const glm::vec3 oN = (fwd ? nn : -nn) / glm::length(nn);
						if (glm::length(gN) > 1e-4f && glm::dot(oN, gN / glm::length(gN)) < 0.25f)
						{
							if (fwd) { out.tris.push_back({ta, tc, tb}); }
							else { out.tris.push_back({ta, tb, tc}); }
						}
					};
					emit(q[0], q[1], q[2]);
					emit(q[0], q[2], q[3]);
				}
			}
		}
	}
}

std::string pieText(const MeshOut &m)
{
	std::string o;
	o.reserve(m.tris.size() * 150 + m.pts.size() * 40 + 256);
	char buf[256];
	o += "PIE 3\nTYPE 200\n";
	snprintf(buf, sizeof(buf), "TEXTURE 0 %s.png 0 0\nNORMALMAP 0 %s_nm.png\nSPECULARMAP 0 %s_spec.png\nLEVELS 1\nLEVEL 1\n", kPage, kPage, kPage);
	o += buf;
	snprintf(buf, sizeof(buf), "POINTS %zu\n", m.pts.size());
	o += buf;
	for (const glm::vec3 &p : m.pts) { snprintf(buf, sizeof(buf), "\t%.2f %.2f %.2f\n", p.x, p.y, p.z); o += buf; }
	snprintf(buf, sizeof(buf), "NORMALS %zu\n", m.tris.size());
	o += buf;
	for (size_t ti = 0; ti < m.tris.size(); ++ti)
	{
		const auto &t = m.tris[ti];
		const glm::vec3 &a = m.nrm[static_cast<size_t>(t[0])], &b = m.nrm[static_cast<size_t>(t[1])], &c = m.nrm[static_cast<size_t>(t[2])];
		snprintf(buf, sizeof(buf), "\t%.4f %.4f %.4f %.4f %.4f %.4f %.4f %.4f %.4f\n", a.x, a.y, a.z, b.x, b.y, b.z, c.x, c.y, c.z);
		o += buf;
	}
	snprintf(buf, sizeof(buf), "POLYGONS %zu\n", m.tris.size());
	o += buf;
	for (size_t ti = 0; ti < m.tris.size(); ++ti)
	{
		const auto &t = m.tris[ti];
		// (Nutzer 11.12. 20:58/21:39 Naehte; "wie machen das spiele wie subnautica?"): die Textur wird im Shader aus drei Richtungen nach der
		// Weltlage aufgetragen und nach der Flaechenneigung ueberblendet (tcmask_instanced.frag, Kennung u < -5) - keine Naehte mehr.
		// u ist die Kennung (leicht verschieden, damit die Tangentenrechnung nicht entartet).
		// v traegt die Abdunkelung nach der Tiefe (die dritte Ecke +0,02, damit die Tangentenrechnung nicht entartet)
		const float d0 = m.dk[static_cast<size_t>(t[0])], d1 = m.dk[static_cast<size_t>(t[1])], d2 = m.dk[static_cast<size_t>(t[2])] + 0.02f;
		snprintf(buf, sizeof(buf), "\t200 3 %d %d %d -10 %.3f -9.9 %.3f -10 %.3f\n", t[0], t[1], t[2], d0, d1, d2);
		o += buf;
	}
	return o;
}

void markHoles(modlayer::Layer l, Vol &v, const glm::vec3 &p, float r)
{
	if (isUnder(l))
	{
		// Untergrund: Felder der Hoehlendecke, die die Grabung von oben erreicht (Durchbruch)
		const int ax0 = map_coord(static_cast<int>(p.x - r - FALLOFF)), ax1 = map_coord(static_cast<int>(p.x + r + FALLOFF));
		const int ay0 = map_coord(static_cast<int>(p.y - r - FALLOFF)), ay1 = map_coord(static_cast<int>(p.y + r + FALLOFF));
		for (int ty = std::max(0, ay0); ty <= ay1; ++ty)
		{
			for (int tx = std::max(0, ax0); tx <= ax1; ++tx)
			{
				const uint32_t key = static_cast<uint32_t>(ty) * 65536u + static_cast<uint32_t>(tx);
				if (v.holes.count(key)) { continue; }
				bool hit = false;
				for (int sy = 0; sy < 4 && !hit; ++sy)
				{
					for (int sx = 0; sx < 4 && !hit; ++sx)
					{
						const float wx = static_cast<float>(world_coord(tx)) + (static_cast<float>(sx) + 0.5f) * TILE_UNITS / 4.f;
						const float wy = static_cast<float>(world_coord(ty)) + (static_cast<float>(sy) + 0.5f) * TILE_UNITS / 4.f;
						hit = dugAir(v, glm::vec3(wx, wy, modceiling::heightAt(wx, wy) + 6.f)) >= 0.5f;
					}
				}
				if (hit)
				{
					v.holes.insert(key);
					for (auto &kv : v.chunks) { kv.second.dirty = true; }   // selten (einmal je Durchbruch-Feld)
				}
			}
		}
		return;
	}
	// Kacheln, in denen die Grabung die Gelaendeoberflaeche erreicht (Mitte oder eine der vier Viertelstellen offen)
	const int tx0 = map_coord(static_cast<int>(p.x - r - FALLOFF)), tx1 = map_coord(static_cast<int>(p.x + r + FALLOFF));
	const int ty0 = map_coord(static_cast<int>(p.y - r - FALLOFF)), ty1 = map_coord(static_cast<int>(p.y + r + FALLOFF));
	bool any = false;
	for (int ty = std::max(0, ty0); ty <= ty1; ++ty)
	{
		for (int tx = std::max(0, tx0); tx <= tx1; ++tx)
		{
			const float wx = static_cast<float>(world_coord(tx) + TILE_UNITS / 2), wy = static_cast<float>(world_coord(ty) + TILE_UNITS / 2);
			// Kachel beruehrt das Loch (grob: irgendwo in der Kachel offen) - fuer die Sichtbarkeit der Felskante
			if (surfaceOpen(l, wx, wy) > 0.02f || surfaceOpen(l, wx - 40.f, wy - 40.f) > 0.02f || surfaceOpen(l, wx + 40.f, wy + 40.f) > 0.02f
			    || surfaceOpen(l, wx - 40.f, wy + 40.f) > 0.02f || surfaceOpen(l, wx + 40.f, wy - 40.f) > 0.02f)
			{
				v.holes.insert(static_cast<uint32_t>(ty) * 65536u + static_cast<uint32_t>(tx));
				any = true;
			}
		}
	}
	if (any && l == modlayermap::viewLayer())
	{
		// Abstandsfeld in der Makrokarte neu (Rand 2 Felder fuer den Ring aus aufgeworfener Erde)
		modterrainmacro::markDirty(std::max(0, tx0 - 2), std::max(0, ty0 - 2), tx1 + 3, ty1 + 3);
	}
}

void digInto(modlayer::Layer l, Vol &v, const glm::vec3 &p, float r)
{
	// Radius je Stelle leicht verschieden (grosse Unregelmaessigkeit), Uebergang ueber FALLOFF
	const float rr = r * (1.f + 0.16f * gnoise(p.x / 300.f, p.y / 300.f, p.z / 300.f));
	const float reach = rr + FALLOFF;
	const int i0 = static_cast<int>(std::floor((p.x - reach) / BLOCK)), i1 = static_cast<int>(std::ceil((p.x + reach) / BLOCK));
	const int j0 = static_cast<int>(std::floor((p.y - reach) / BLOCK)), j1 = static_cast<int>(std::ceil((p.y + reach) / BLOCK));
	const int k0 = static_cast<int>(std::floor((p.z - reach) / BLOCK)), k1 = static_cast<int>(std::ceil((p.z + reach) / BLOCK));
	for (int k = k0; k <= k1; ++k)
	{
		for (int j = j0; j <= j1; ++j)
		{
			for (int i = i0; i <= i1; ++i)
			{
				const glm::vec3 q(static_cast<float>(i * BLOCK), static_cast<float>(j * BLOCK), static_cast<float>(k * BLOCK));
				const float d = glm::length(q - p);
				const float a = std::clamp((rr - d) / FALLOFF + 0.5f, 0.f, 1.f);
				if (a <= 0.f) { continue; }
				raiseCorner(v, i, j, k, static_cast<uint8_t>(std::lround(a * 255.f)));
			}
		}
	}
	markHoles(l, v, p, rr);
}
}

void dig(modlayer::Layer l, const glm::vec3 &p, float r)
{
	if (r <= 1.f) { return; }
	Vol &v = s_vol[l.index()];
	v.ops.push_back({p.x, p.y, p.z, r});
	digInto(l, v, p, r);
}

void addRubble(modlayer::Layer l, const glm::vec3 &p, float scale, uint32_t seed)
{
	Vol &v = s_vol[l.index()];
	if (v.rub.size() < 1500) { v.rub.push_back({p.x, p.y, p.z, scale, seed}); }
}

bool ceilingHole(int tileX, int tileY)
{
	if (s_vol.empty() || !isUnder(modlayermap::viewLayer())) { return false; }
	const auto it = s_vol.find(layerIndexOfView());
	return it != s_vol.end() && it->second.holes.count(static_cast<uint32_t>(tileY) * 65536u + static_cast<uint32_t>(tileX)) > 0;
}

float openness(modlayer::Layer l, const glm::vec3 &p)
{
	const bool under = isUnder(l);
	const float t = terrainAir(p.z, static_cast<float>(modlayermap::heightAt(l, static_cast<int>(p.x), static_cast<int>(p.y))), under,
	                           under ? modceiling::heightAt(p.x, p.y) : 0.f);
	const auto it = s_vol.find(l.index());
	if (it == s_vol.end()) { return t; }
	return std::max(t, dugAir(it->second, p));
}

float surfaceOpen(modlayer::Layer l, float worldX, float worldY)
{
	if (isUnder(l)) { return 0.f; }
	const auto it = s_vol.find(l.index());
	if (it == s_vol.end() || it->second.ops.empty()) { return 0.f; }
	const float h = static_cast<float>(modlayermap::heightAt(l, static_cast<int>(worldX), static_cast<int>(worldY)));
	const glm::vec3 q(worldX, worldY, h - 6.f);
	const float a = dugAir(it->second, q);
	if (a <= 0.f) { return 0.f; }
	// dieselbe Unregelmaessigkeit wie die Felswand (fieldOf)
	return std::clamp(a + NOISE_AMP * rockNoise(q.x, q.y, q.z) * std::min(1.f, 4.f * a * (1.f - a) * 1.6f), 0.f, 1.f);
}

bool anySurfaceHoles(modlayer::Layer l)
{
	if (isUnder(l)) { return false; }
	const auto it = s_vol.find(l.index());
	return it != s_vol.end() && !it->second.holes.empty();
}

bool any(modlayer::Layer l)
{
	const auto it = s_vol.find(l.index());
	return it != s_vol.end() && !it->second.ops.empty();
}

void draw(const glm::mat4 &viewMatrix)
{
	if (s_vol.empty()) { return; }
	const modlayer::Layer l = modlayermap::viewLayer();
	auto it = s_vol.find(l.index());
	if (it == s_vol.end()) { return; }
	Vol &v = it->second;
	const bool under = isUnder(l);
	// Netze: die naechsten zur Kamera zuerst (der Bohrer legt je Spielschritt nur wenige Brocken frei)
	constexpr int kBudget = 32;
	std::vector<std::pair<float, uint64_t>> todo;
	for (auto &kv : v.chunks)
	{
		if (!kv.second.used || !kv.second.dirty) { continue; }
		int cx, cy, cz;
		unkey(kv.first, cx, cy, cz);
		const float span = static_cast<float>(CHUNK * BLOCK);
		const glm::vec3 c((static_cast<float>(cx) + 0.5f) * span, (static_cast<float>(cz) + 0.5f) * span, (static_cast<float>(cy) + 0.5f) * span);
		const glm::vec3 d = c - glm::vec3(static_cast<float>(playerPos.p.x), static_cast<float>(playerPos.p.y), static_cast<float>(playerPos.p.z));
		todo.emplace_back(glm::dot(d, d), kv.first);
	}
	std::sort(todo.begin(), todo.end());
	for (size_t n = 0; n < todo.size() && static_cast<int>(n) < kBudget; ++n)
	{
		Chunk &c = v.chunks[todo[n].second];
		int cx, cy, cz;
		unkey(todo[n].second, cx, cy, cz);
		c.dirty = false;
		MeshOut m;
		meshChunk(l, v, cx, cy, cz, m);
		c.tris = static_cast<int>(m.tris.size());
		if (c.tris > 0 && m.pts.size() < 65000)
		{
			char name[96];
			snprintf(name, sizeof(name), "modvox_%d_%d_%d_%d.pie", l.index(), cx, cy, cz);
			c.model = modelRegisterFromText(WzString::fromUtf8(name), pieText(m));
		}
		else
		{
			c.model = nullptr;
		}
	}
	// (Nutzer 11.12. 21:39 "die farbe im Tunnel soll viel dunkelbrauner (und dunkler) werden"): tief unter der Oberflaeche das
	// Hoehlen-Material (fast kein Grundlicht - hell wird der Fels nur von Scheinwerfern und Lampen); nahe der Oeffnung normales Tageslicht
	auto deepAt = [&](float wx, float wy, float topZ) {
		return under || topZ < static_cast<float>(modlayermap::heightAt(l, static_cast<int>(wx), static_cast<int>(wy))) - 80.f;
	};
	// Untergrund: der Schacht liegt UEBER der Hoehlendecke - von oben (gewohnte Draufsicht) ist er wie die Decke unsichtbar, sonst
	// verdeckte er die Hoehle. Gezeichnet wird er nur, wenn die Kamera unter der Decke oder selbst im Schacht ist.
	bool showShaft = true;
	if (under)
	{
		const glm::vec3 eye(glm::inverse(viewMatrix)[3]);
		showShaft = eye.y < modceiling::heightAt(eye.x, -eye.z) + 2.f || dugAir(v, glm::vec3(eye.x, -eye.z, eye.y)) > 0.25f;
	}
	for (int pass = 0; pass < 2; ++pass)
	{
		// (kein Hoehlen-Material: das wird nur von Punktlichtern je Bildpunkt hell - ohne diese Einstellung war der Tunnel schwarz.
		// Stattdessen gedaempftes Grundlicht; Scheinwerfer und Lampen kommen dazu)
		const PIELIGHT rockCol = pass == 1 ? pal_RGBA(205, 196, 186, 255) : WZCOL_WHITE;
		const PIELIGHT rubCol = pass == 1 ? pal_RGBA(140, 120, 100, 255) : pal_RGBA(165, 142, 116, 255);
		for (auto &kv : v.chunks)
		{
			Chunk &c = kv.second;
			if (!showShaft || !c.used || c.model == nullptr || c.tris == 0 || c.model->displayModel() == nullptr) { continue; }
			int cx, cy, cz;
			unkey(kv.first, cx, cy, cz);
			const float span = static_cast<float>(CHUNK * BLOCK);
			const bool deep = deepAt((static_cast<float>(cx) + 0.5f) * span, (static_cast<float>(cy) + 0.5f) * span, static_cast<float>(cz + 1) * span);
			if (deep != (pass == 1)) { continue; }
			const glm::mat4 M = glm::translate(glm::vec3(static_cast<float>(cx * CHUNK * BLOCK), 0.f, -static_cast<float>(cy * CHUNK * BLOCK)));
			pie_Draw3DShape(c.model->displayModel(), 0, 0, rockCol, pass == 1 ? 0 : pie_SHADOW, 0, M, viewMatrix);
		}
		// Geroell (Nutzer 11.12. 21:39 "ich sehe noch nirgends viele brocken herumliegen. Da muesste es eigentlich liegen")
		if (!v.rub.empty())
		{
			// (12.12., Gemini-Rat zum Lochrand) kantige Bruchstuecke mit flachen Bruchflaechen statt der weichen Deko-Brocken (rubble_gen.py)
			constexpr int NCHUNK = 6;
			static const iIMDBaseShape *s_rock[NCHUNK] = {};
			static unsigned s_gen = 0;
			if (modelCacheStale(s_gen))
			{
				static const char *const names[NCHUNK] = { "modchunk1.pie", "modchunk2.pie", "modchunk3.pie", "modchunk4.pie", "modchunk5.pie", "modchunk6.pie" };
				for (int k = 0; k < NCHUNK; ++k) { s_rock[k] = modelGet(WzString::fromUtf8(names[k])); }
			}
			for (const Rub &r : v.rub)
			{
				if (deepAt(r.x, r.y, r.z + 30.f) != (pass == 1)) { continue; }
				if (!showShaft && r.z > modceiling::heightAt(r.x, r.y) - 20.f) { continue; }
				const iIMDBaseShape *b = s_rock[r.seed % static_cast<unsigned>(NCHUNK)];
				if (b == nullptr || b->displayModel() == nullptr) { continue; }
				const float yaw = static_cast<float>((r.seed >> 4) % 628u) / 100.f, tilt = (static_cast<float>((r.seed >> 14) % 100u) / 100.f - 0.5f) * 0.5f;
				const glm::mat4 M = glm::translate(glm::vec3(r.x, r.z, -r.y)) * glm::rotate(yaw, glm::vec3(0.f, 1.f, 0.f)) * glm::rotate(tilt, glm::vec3(1.f, 0.f, 0.f))
				                    * glm::scale(glm::vec3(r.s));
				// je Brocken +-15 % Helligkeit, jeder zehnte leicht roetlich/ocker (Gemini-Rat)
				const float br = 0.85f + 0.3f * static_cast<float>((r.seed >> 20) % 101u) / 100.f;
				const bool ochre = ((r.seed >> 8) % 10u) == 0u;
				const auto ch = [&](uint8_t c, float m) { return static_cast<uint8_t>(std::clamp(static_cast<float>(c) * br * m, 0.f, 255.f)); };
				const PIELIGHT col = pal_RGBA(ch(rubCol.byte.r, ochre ? 1.12f : 1.f), ch(rubCol.byte.g, ochre ? 0.95f : 1.f), ch(rubCol.byte.b, ochre ? 0.78f : 1.f), 255);
				pie_Draw3DShape(b->displayModel(), 0, 0, col, pass == 1 ? 0 : pie_SHADOW, 0, M, viewMatrix);
			}
		}
	}
}

void reset()
{
	s_vol.clear();
}

void saveFull(std::vector<int64_t> &out)
{
	for (const auto &kv : s_vol)
	{
		for (const Op &o : kv.second.ops)
		{
			out.push_back(kv.first);
			out.push_back(static_cast<int64_t>(std::lround(o.x))); out.push_back(static_cast<int64_t>(std::lround(o.y)));
			out.push_back(static_cast<int64_t>(std::lround(o.z))); out.push_back(static_cast<int64_t>(std::lround(o.r)));
		}
		for (const Rub &r : kv.second.rub)
		{
			out.push_back(-1 - kv.first);
			out.push_back(static_cast<int64_t>(std::lround(r.x))); out.push_back(static_cast<int64_t>(std::lround(r.y)));
			out.push_back(static_cast<int64_t>(std::lround(r.z))); out.push_back(static_cast<int64_t>(std::lround(r.s * 1000.f)) * 4294967296ll + r.seed);
		}
	}
}

void loadFull(const std::vector<int64_t> &in)
{
	s_vol.clear();
	for (size_t i = 0; i + 5 <= in.size(); i += 5)
	{
		if (in[i] < 0)
		{
			addRubble(modlayer::Layer::fromIndex(static_cast<int>(-1 - in[i])), glm::vec3(static_cast<float>(in[i + 1]), static_cast<float>(in[i + 2]), static_cast<float>(in[i + 3])),
			          static_cast<float>(in[i + 4] / 4294967296ll) / 1000.f, static_cast<uint32_t>(in[i + 4] & 0xFFFFFFFFll));
			continue;
		}
		const modlayer::Layer l = modlayer::Layer::fromIndex(static_cast<int>(in[i]));
		dig(l, glm::vec3(static_cast<float>(in[i + 1]), static_cast<float>(in[i + 2]), static_cast<float>(in[i + 3])), static_cast<float>(in[i + 4]));
	}
}
}
