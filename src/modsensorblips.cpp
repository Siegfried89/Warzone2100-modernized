// SPDX-License-Identifier: GPL-2.0-or-later
// MOD (Nutzer 11.12. 03:54): Sensor-Kontakte als leuchtende Kreise - siehe modsensorblips.h
#include "modsensorblips.h"
#include <algorithm>
#include <cmath>
#include <unordered_set>
#include <vector>
#include "lib/framework/frame.h"
#include "lib/framework/physfs_ext.h"
#include "lib/framework/wzapp.h"
#include "lib/gamelib/gtime.h"
#include "lib/ivis_opengl/bitimage.h"
#include "lib/ivis_opengl/pieblitfunc.h"
#include "lib/ivis_opengl/piematrix.h"
#include "lib/ivis_opengl/piestate.h"
#include "lib/sound/audio.h"
#include "ai.h"
#include "droid.h"
#include "game_world.h"
#include "modlayer.h"
#include "multiplay.h"
#include "objmem.h"
#include "structure.h"
#include "visibility.h"

namespace modsensorblips
{
namespace
{
int s_mode = 2;
IMAGEFILE *s_img = nullptr;
bool s_tried = false;
struct Src { int x, y; int64_t r2; bool wide; };
std::vector<Src> s_src;
uint32_t s_lastScan = 0, s_lastPip = 0;
std::unordered_set<uint32_t> s_known;
int s_sndPip = -2;
enum { IMG_GREEN = 0, IMG_RED, IMG_BLUE, IMG_YELLOW, IMG_COLOURS };
// (Nutzer 11.12. 19:02 "Normale sensoren geben nur die normalen kreis sensorsignale. Weitspektrumsenoren sollen die signale in Dreieck
// (Flugzeuge) quadrate (Panzer) I (Infanterie/Cyborgs) Rauten (Vorschlag?) umwandeln."): Formen der .img in Viererblocks je Farbe;
// Vorschlag Raute = Unterstuetzung (Bau, Reparatur, Sensor, Kommando, Stoersender)
enum { SH_CIRCLE = 0, SH_TRIANGLE, SH_SQUARE, SH_I, SH_DIAMOND };

bool imagesReady()
{
	if (!s_tried)
	{
		s_tried = true;
		if (PHYSFS_exists("images/modsensorblips.img")) { s_img = iV_LoadImageFile("images/modsensorblips.img"); }
	}
	return s_img != nullptr && s_img->imageDefs.size() >= IMG_COLOURS;
}

bool sensorStructure(const STRUCTURE *s)
{
	if (s->status != SS_BUILT) { return false; }
	if (s->pStructureType->type == REF_HQ) { return true; }   // rotierender Sensor des Kommandozentrums
	return s->pStructureType->pSensor != nullptr && s->pStructureType->pSensor->location == LOC_TURRET;
}

void scanSources(unsigned player)
{
	s_src.clear();
	for (const STRUCTURE *s : gameWorld.objects.structures[player])
	{
		if (!sensorStructure(s)) { continue; }
		const int64_t r = objSensorRange(s) * 16 / 10;
		const bool wide = s->pStructureType->pSensor != nullptr && s->pStructureType->pSensor->type == SUPER_SENSOR;
		if (r > 0) { s_src.push_back(Src{s->pos.x, s->pos.y, r * r, wide}); }
	}
	for (const DROID *d : gameWorld.objects.droids[player])
	{
		if (d->droidType != DROID_SENSOR) { continue; }
		const int64_t r = objSensorRange(d) * 16 / 10;
		const SENSOR_STATS *st = d->getSensorStats();
		if (r > 0) { s_src.push_back(Src{d->pos.x, d->pos.y, r * r, st != nullptr && st->type == SUPER_SENSOR}); }
	}
}

/// 0 = nicht erfasst, 1 = erfasst, 2 = von einem Weitspektrum-Sensor erfasst (Art der Einheit erkennbar)
int detected(int x, int y)
{
	int best = 0;
	for (const Src &s : s_src)
	{
		const int64_t dx = x - s.x, dy = y - s.y;
		if (dx * dx + dy * dy <= s.r2)
		{
			if (s.wide) { return 2; }
			best = 1;
		}
	}
	return best;
}

int shapeOf(const DROID *d)
{
	if (d->isVtol() || d->isTransporter()) { return SH_TRIANGLE; }
	if (d->isCyborg() || d->droidType == DROID_PERSON) { return SH_I; }
	switch (d->droidType)
	{
	case DROID_CONSTRUCT: case DROID_REPAIR: case DROID_SENSOR: case DROID_COMMAND: case DROID_ECM: return SH_DIAMOND;
	default: return SH_SQUARE;
	}
}
}

int mode()
{
	return s_mode;
}

void setMode(int m)
{
	s_mode = std::clamp(m, 0, MODE_COUNT - 1);
}

const char *modeName(int m)
{
	switch (m)
	{
	case 0: return "Aus";
	case 1: return "Nur fremde Einheiten";
	default: return "Alle (auch eigene)";
	}
}

void drawOverlay(const glm::mat4 &perspectiveViewMatrix)
{
	if (s_mode == 0 || selectedPlayer >= MAX_PLAYERS || !imagesReady()) { return; }
	const unsigned me = selectedPlayer;
	if (s_lastScan == 0 || realTime - s_lastScan > 250u || realTime < s_lastScan)
	{
		s_lastScan = realTime;
		scanSources(me);
	}
	if (s_src.empty()) { s_known.clear(); return; }
	const modlayer::Layer view = modlayer::current();
	const int scav = scavengerPlayer();
	std::unordered_set<uint32_t> now;
	bool newEnemy = false;
	const float pulse = 0.82f + 0.18f * std::sin(static_cast<float>(realTime % 100000u) / 1000.f * 4.f);
	for (unsigned p = 0; p < MAX_PLAYERS; ++p)
	{
		const bool own = p == me;
		if (own && s_mode < 2) { continue; }
		const bool ally = !own && aiCheckAlliances(p, me);
		const bool neutral = !own && !ally && static_cast<int>(p) == scav;
		const int img = own ? IMG_GREEN : (ally ? IMG_BLUE : (neutral ? IMG_YELLOW : IMG_RED));
		for (const DROID *d : gameWorld.objects.droids[p])
		{
			if (d->died || modlayer::layerOf(d) != view) { continue; }
			const int det = detected(d->pos.x, d->pos.y);
			if (det == 0) { continue; }
			if (!own && !ally)
			{
				now.insert(d->id);
				if (s_known.find(d->id) == s_known.end() && !neutral) { newEnemy = true; }
			}
			const Vector3i pos(d->pos.x, d->pos.z + 24, -d->pos.y);
			Vector2i sc(0, 0);
			if (pie_RotateProjectWithPerspective(&pos, perspectiveViewMatrix, &sc) <= 0) { continue; }
			if (sc.x < -20 || sc.y < -20 || sc.x > pie_GetVideoBufferWidth() + 20 || sc.y > pie_GetVideoBufferHeight() + 20) { continue; }
			// sichtbare Einheiten nur ein zarter Ring, Kontakte im Nebel / hinter Huegeln voll leuchtend
			const bool seen = d->visibleForLocalDisplay();
			const int size = seen ? 12 : 16;
			const unsigned char alpha = static_cast<unsigned char>((seen ? 95.f : 235.f) * pulse);
			const size_t want = static_cast<size_t>((det == 2 ? shapeOf(d) : SH_CIRCLE) * IMG_COLOURS + img);
			const size_t idx = want < s_img->imageDefs.size() ? want : static_cast<size_t>(img);
			iV_DrawImageFileAnisotropic(s_img, static_cast<UWORD>(idx), sc.x - size / 2, sc.y - size / 2,
			                            Vector2f(static_cast<float>(size), static_cast<float>(size)), defaultProjectionMatrix(), alpha);
		}
	}
	if (newEnemy && (s_lastPip == 0 || realTime - s_lastPip > 4000u || realTime < s_lastPip))
	{
		s_lastPip = realTime;
		if (s_sndPip == -2) { s_sndPip = audio_GetTrackID("modsensor_pip.ogg"); }
		if (s_sndPip >= 0) { audio_PlayTrack(s_sndPip); }
	}
	s_known.swap(now);
}

void reset()
{
	s_src.clear();
	s_known.clear();
	s_lastScan = 0;
	s_lastPip = 0;
}

void shutdown()
{
	reset();
	if (s_img != nullptr) { iV_FreeImageFile(s_img); s_img = nullptr; }
	s_tried = false;
}
}
