// SPDX-License-Identifier: GPL-2.0-or-later

/*
	This file is part of Warzone 2100.
	Copyright (C) 1999-2004  Eidos Interactive
	Copyright (C) 2005-2026  Warzone 2100 Project (https://github.com/Warzone2100)

	Warzone 2100 is free software; you can redistribute it and/or modify
	it under the terms of the GNU General Public License as published by
	the Free Software Foundation; either version 2 of the License, or
	(at your option) any later version.

	Warzone 2100 is distributed in the hope that it will be useful,
	but WITHOUT ANY WARRANTY; without even the implied warranty of
	MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the
	GNU General Public License for more details.

	You should have received a copy of the GNU General Public License
	along with Warzone 2100; if not, write to the Free Software
	Foundation, Inc., 51 Franklin St, Fifth Floor, Boston, MA 02110-1301 USA
*/

/*!
 * \file imdload.c
 *
 * Load IMD (.pie) files
 */

#include <string>
#include <unordered_map>
#include <cstring>
#include <unordered_set>
#include <array>
#include <limits>

#include "lib/framework/frame.h"
#include "lib/framework/string_ext.h"
#include "lib/framework/fixedpoint.h"
#include "lib/framework/file.h"
#include "lib/framework/physfs_ext.h"
#include "lib/framework/loading_task.h"
#include "modpagemaps.h"
#include "lib/framework/resource_loading_controller.h"
#include "lib/framework/debug.h"
#include "lib/framework/wzparallel.h"

#include "mikktspace.h"
#include "cgltf.h"   // MOD (12.12.): .glb-Modelle
#include <nlohmann/json.hpp>
#include "lib/ivis_opengl/piematrix.h"
#include "lib/ivis_opengl/pienormalize.h"
#include "lib/ivis_opengl/piestate.h"
#include "lib/ivis_opengl/piepalette.h"

#include "ivisdef.h" // for imd structures
#include "imd.h" // for imd structures
#include "tex.h" // texture page loading

#include <glm/vec4.hpp>
#include <glm/mat3x3.hpp>
#include <glm/mat4x4.hpp>
#include <glm/gtc/type_ptr.hpp>
#include <chrono>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <mutex>
#include <thread>
#include <condition_variable>

// MOD (Engine-Umbau Runde 3, Tempo): Zahlen der Modelldateien lesen wie sscanf("%f"/"%u"/"%x"), aber ohne dessen Aufwand je Aufruf
// (Formatstring auswerten, Ersatz-Datei aufbauen): strtof/strtoul sind genau die Umwandlungen, die sscanf intern benutzt, und
// ueberspringen fuehrende Leerzeichen genauso - das Ergebnis ist dasselbe.
namespace
{
// (Runde 5, Tempo) schneller Weg fuer gewoehnliche Dezimalzahlen (bis 15 Ziffern, Zehnerexponent +-22): Ganzzahl-Mantisse und EINE
// Multiplikation/Division in double sind exakt gerundet; die Umwandlung nach float ist es auch, ausser der Wert liegt fast genau auf
// der Mitte zwischen zwei floats - dann (und fuer alles Ungewoehnliche: inf, nan, hex, viele Ziffern) rechnet strtof. Ergebnis und
// Leseposition sind bitgleich mit strtof (geprueft an allen 28 Mio. Zahlen der Mod-Modelle und 20 Mio. Zufallszahlen).
inline bool modReadFloat(const char *&p, float &out)
{
	static const double kPow10[] = {1e0, 1e1, 1e2, 1e3, 1e4, 1e5, 1e6, 1e7, 1e8, 1e9, 1e10, 1e11, 1e12, 1e13, 1e14, 1e15, 1e16, 1e17, 1e18, 1e19, 1e20, 1e21, 1e22};
	const char *s = p;
	while (*s == ' ' || *s == '\t' || *s == '\n' || *s == '\r' || *s == '\v' || *s == '\f') { ++s; }
	bool neg = false;
	if (*s == '+' || *s == '-') { neg = (*s == '-'); ++s; }
	uint64_t m = 0;
	int digits = 0, fracDigits = 0, sig = 0;
	bool any = false;
	while (*s >= '0' && *s <= '9')
	{
		any = true;
		if (sig > 0 || *s != '0') { if (++sig > 15) { goto slow; } }
		m = m * 10 + static_cast<uint64_t>(*s - '0'); ++s; ++digits;
	}
	if (*s == '.')
	{
		++s;
		while (*s >= '0' && *s <= '9')
		{
			any = true;
			if (sig > 0 || *s != '0') { if (++sig > 15) { goto slow; } }
			m = m * 10 + static_cast<uint64_t>(*s - '0'); ++s; ++fracDigits;
		}
	}
	if (!any) { goto slow; }   // kein Ziffer: "inf", "nan", ".", Fehler - strtof entscheidet
	{
		int e10 = -fracDigits;
		if ((*s == 'e' || *s == 'E') && ((s[1] >= '0' && s[1] <= '9') || ((s[1] == '+' || s[1] == '-') && s[2] >= '0' && s[2] <= '9')))
		{
			const char *q = s + 1;
			bool eneg = false;
			if (*q == '+' || *q == '-') { eneg = (*q == '-'); ++q; }
			int ev = 0;
			while (*q >= '0' && *q <= '9') { if (ev < 10000) { ev = ev * 10 + (*q - '0'); } ++q; }
			e10 += eneg ? -ev : ev;
			s = q;
		}
		if ((*s == 'x' || *s == 'X') && m == 0) { goto slow; }   // Hex ("0x...")
		if (e10 < -22 || e10 > 22) { goto slow; }
		const double d = (m == 0) ? 0.0 : (e10 >= 0 ? static_cast<double>(m) * kPow10[e10] : static_cast<double>(m) / kPow10[-e10]);
		float f = static_cast<float>(d);
		if (static_cast<double>(f) != d && std::isfinite(f))
		{
			const float g = std::nextafter(f, d > static_cast<double>(f) ? INFINITY : -INFINITY);
			const double mid = (static_cast<double>(f) + static_cast<double>(g)) * 0.5;
			if (std::fabs(d - mid) <= std::fabs(mid) * 1e-15) { goto slow; }   // fast genau auf der Mitte: doppelt gerundet waere falsch
		}
		if (!std::isfinite(f)) { goto slow; }
		out = neg ? -f : f;
		p = s;
		return true;
	}
slow:
	char *end = nullptr;
	const float v = strtof(p, &end);
	if (end == p) { return false; }
	out = v;
	p = end;
	return true;
}

inline bool modReadU32(const char *&p, uint32_t &out, int base)
{
	char *end = nullptr;
	const unsigned long v = strtoul(p, &end, base);
	if (end == p) { return false; }
	out = static_cast<uint32_t>(v);
	p = end;
	return true;
}
}

using Vector4f = glm::vec4;

// The maximum polygons for a model is influenced by several factors:
// 1. The vertexCount *must* be less than UINT16_MAX (65535), because this special vertex index value is treated as restarting the assembly of primitives in some cases (example: Vulkan on MoltenVK) - NOTE: we currently use index_type::u16 for our model VBO_INDEX buffers
// 2. Given how the game world and models are displayed, using a very large number of polygons is effectively a waste
// MOD (28.11. 21:32 "immer alles fixen"): grosse Mod-Modelle (SupCom-Rumpfe bis knapp 19000 Flaechen / 36000 Punkte) wurden mit "exceeds
// maximum supported (8192)" abgewiesen und fehlten im Spiel - Grenze auf das, was die 16-Bit-Indizes zulassen (Schatten zeichnet in Paketen)
#define MAX_PIE_POLYGONS 21844 // floor((UINT16_MAX-1) / 3)
static_assert(MAX_PIE_POLYGONS <= ((UINT16_MAX-1) / 3), "MAX_PIE_POLYGONS must not currently exceed floor((UINT16_MAX-1) / 3)");
#define MAX_PIE_POINTS (MAX_PIE_POLYGONS * 3)
#define MAX_PIE_CONNECTORS 256
#define MAX_PIE_ANIM_FRAMES 1024

// Scale animation numbers from int to float
#define INT_SCALE       1000

typedef std::unordered_map<std::string, std::unique_ptr<iIMDBaseShape>> ModelMap;
static ModelMap models;
static std::unordered_set<std::string> modelsBeingLoaded;
static size_t currentTilesetIdx = 0;

static size_t modelLoadingErrors = 0;
static thread_local bool t_modelWorker = false;        // (30.11.) this thread reads models ahead (modModelPrefetch)
static thread_local bool t_modelNeedsMain = false;     // ... and met something only the main thread may do (EVENT: another model)
/// count a model loading error - not on the prefetch threads: a model that fails there is read again on the main thread,
/// which reports and counts it
static inline void modNoteModelLoadingError()
{
	if (!t_modelWorker) { ++modelLoadingErrors; }
}
/// (30.11.) GPU data of one model level read on a prefetch thread (uploaded on the main thread)
struct ModLevelGpuData
{
	bool tangentsOk = false;
	std::vector<gfx_api::gfxFloat> tangents, vertices, normals, texcoords;
	std::vector<uint16_t> indices;
};
static thread_local std::vector<ModLevelGpuData> *t_modelPendingGpu = nullptr;   // set while a prefetch thread reads a model

static void modUploadLevelBuffers(iIMDShape &s, const WzString &filename, const std::string &key, bool tangentsOk,
	const std::vector<gfx_api::gfxFloat> &levelTangents, const std::vector<gfx_api::gfxFloat> &levelVertices, const std::vector<gfx_api::gfxFloat> &levelNormals,
	const std::vector<uint16_t> &levelIndices, const std::vector<gfx_api::gfxFloat> &levelTexcoords);
static size_t modelTextureLoadingFailures = 0;

static std::unique_ptr<iIMDShape> iV_ProcessIMD(const WzString &filename, const char **ppFileData, const char *FileDataEnd, bool skipGPUData, bool skipDuplicateLoadChecks = false);
static std::unique_ptr<iIMDShape> iV_ProcessModel(const WzString &filename, const char *data, const char *dataEnd, bool skipGPUData, bool skipDuplicateLoadChecks);
static bool _imd_load_level_textures(const iIMDShape& s, size_t tilesetIdx, iIMDShapeTextures& output);
static std::unique_ptr<iIMDShape> tryLoadDisplayModelInternal(const WzString &path, const WzString &filename, bool skipGPUupload, bool skipDuplicateLoadChecks = false);

iIMDShape::~iIMDShape()
{
	freeInternalResources();
}

void iIMDShape::freeInternalResources()
{
	m_modGlowTwin.reset();   // MOD (06.12.): der Leuchtkarten-Zwilling leiht sich die Puffer - zuerst weg
	free(shadowEdgeList);
	shadowEdgeList = nullptr;
	for (auto& buffer : buffers)
	{
		if (!modBorrowedBuffers) { delete buffer; }
		buffer = nullptr;
	}
}

const iIMDShape *iIMDShape::modGlowShape() const
{
	const iIMDShapeTextures &t = getTextures();
	if (t.glowpage == iV_TEX_INVALID || modBorrowedBuffers) { return nullptr; }
	if (!m_modGlowTwin)
	{
		auto g = std::make_unique<iIMDShape>();
		g->min = min; g->max = max; g->sradius = sradius; g->radius = radius; g->crossSection = crossSection; g->ocen = ocen;
		g->flags = flags & ~static_cast<unsigned>(iV_IMD_ADDITIVE);
		g->numFrames = numFrames; g->animInterval = animInterval;
		g->polys = polys;
		g->buffers = buffers;
		g->vertexCount = vertexCount;
		g->interpolate = interpolate;
		g->modelName = modelName + "#glow";
		g->modelLevel = modelLevel;
		g->modBorrowedBuffers = true;
		g->m_textures->initialized = true;
		m_modGlowTwin = std::move(g);
	}
	m_modGlowTwin->m_textures->texpage = t.glowpage;   // folgt dem Original (Kachelsatz-Wechsel, neu geladene Texturen)
	return m_modGlowTwin.get();
}

iIMDShape& iIMDShape::operator=(iIMDShape&& other) noexcept
{
	if (this != &other)
	{
		// Release existing resources
		freeInternalResources();
		other.m_modGlowTwin.reset();   // MOD (06.12.): Zwilling haengt an den Puffern des alten Besitzers
		std::swap(modBorrowedBuffers, other.modBorrowedBuffers);

		// Transfer resources from other
		std::swap(min, other.min);
		std::swap(max, other.max);
		std::swap(sradius, other.sradius);
		std::swap(radius, other.radius);
		std::swap(crossSection, other.crossSection);
		std::swap(ocen, other.ocen);
		std::swap(connectors, other.connectors);
		std::swap(flags, other.flags);
		std::swap(modPartCenter, other.modPartCenter);
		std::swap(modPartRadius, other.modPartRadius);
		std::swap(numFrames, other.numFrames);
		std::swap(animInterval, other.animInterval);
		std::swap(shadowEdgeList, other.shadowEdgeList);
		std::swap(nShadowEdges, other.nShadowEdges);
		std::swap(points, other.points);
		std::swap(polys, other.polys);
		std::swap(altShadowPoints, other.altShadowPoints);
		std::swap(altShadowPolys, other.altShadowPolys);
		if (!altShadowPoints.empty() && !altShadowPolys.empty())
		{
			pShadowPoints = &altShadowPoints;
			pShadowPolys = &altShadowPolys;
		}
		else
		{
			pShadowPoints = &points;
			pShadowPolys = &polys;
		}
		std::swap(buffers, other.buffers);
		std::swap(vertexCount, other.vertexCount);
		std::swap(objanimdata, other.objanimdata);
		std::swap(objanimframes, other.objanimframes);
		std::swap(objanimtime, other.objanimtime);
		std::swap(objanimcycles, other.objanimcycles);
		std::swap(objanimpie, other.objanimpie);
		std::swap(interpolate, other.interpolate);
		std::swap(modelName, other.modelName);
		std::swap(modelLevel, other.modelLevel);
		std::swap(tilesetTextureFiles, other.tilesetTextureFiles);
		std::swap(next, other.next);
		std::swap(m_textures, other.m_textures);

		// Reset other's resources
		other.shadowEdgeList = nullptr;
		for (auto& buffer : other.buffers)
		{
			buffer = nullptr;
		}
	}
	return *this;
}

const iIMDShapeTextures& iIMDShape::getTextures() const
{
	if (!m_textures->initialized)
	{
		// Load the textures on-demand
		if (!_imd_load_level_textures(*this, currentTilesetIdx, *m_textures))
		{
			++modelTextureLoadingFailures;
		}
		m_textures->initialized = true;
	}

	return *m_textures.get();
}

PIELIGHT iIMDShape::getTeamColourForModel(int team) const
{
	if (team >= MOD_TEAM_STRUCTURE)
	{
		// MOD (05.12.): Gebaeude - Alpha 2/255 (Shader modCamoStructure: Muster nur als Farbton, die Textur bleibt hell und farbig)
		const int t = team - MOD_TEAM_STRUCTURE;
		if (modIsCamoColour(t))
		{
			PIELIGHT c = pal_GetTeamColour(t);
			c.byte.r = static_cast<uint8_t>(t);
			c.byte.a = 2;
			return c;
		}
		return pal_GetTeamColour(t);
	}
	if (modIsCamoColour(team))
	{
		// MOD (18.11./05.12.): jede Spielerfarbe ausser "keine Farbe" ist ein Tarnmuster - Alpha 1/255 meldet dem Shader "Tarnmuster statt
		// fester Farbe", der Rotanteil die Nummer des Musters (modcamo.glsl / modcamotable.h)
		PIELIGHT c = pal_GetTeamColour(team);
		c.byte.r = static_cast<uint8_t>(team);
		c.byte.a = 1;
		return c;
	}
	return pal_GetTeamColour(team);
}

void iIMDShape::reloadTexturesIfLoaded()
{
	if (!m_textures->initialized)
	{
		return;
	}
	m_textures->texpage = iV_TEX_INVALID;
	m_textures->tcmaskpage = iV_TEX_INVALID;
	m_textures->normalpage = iV_TEX_INVALID;
	m_textures->specularpage = iV_TEX_INVALID;
	_imd_load_level_textures(*this, currentTilesetIdx, *m_textures);
	m_textures->initialized = true;
}

iIMDBaseShape::iIMDBaseShape(std::unique_ptr<iIMDShape> a, const WzString &path, const WzString &filename)
: min(a->min)
, max(a->max)
, sradius(a->sradius)
, radius(a->radius)
, ocen(a->ocen)
, connectors(a->connectors)
, path(path)
, filename(filename)
, m_displayModel(std::move(a))
{ }

iIMDBaseShape::~iIMDBaseShape()
{
	// currently nothing else to do
}

static void fixupDisplayModelForBaseModel(const iIMDBaseShape& baseModel, const std::unique_ptr<iIMDShape>& newDisplayModel)
{
	// first, some sanity checks
	const auto& baseModelConnectors = baseModel.connectors;
	if (newDisplayModel->connectors.size() < baseModelConnectors.size())
	{
		// override models should not have fewer connectors than the base model
		size_t prior_override_model_connectors_count = newDisplayModel->connectors.size();
		// to avoid crashes later, copy over the extra connectors from the base model
		for (size_t i = newDisplayModel->connectors.size(); i < baseModelConnectors.size(); ++i)
		{
			newDisplayModel->connectors.push_back(baseModelConnectors[i]);
		}
		// also output a log entry, so someone can know to fix the graphics override model
		const WzString& filename = baseModel.filename;
		debug(LOG_INFO, "Graphics override model %s is missing connectors (override connectors: %zu, base model connectors: %zu)", filename.toUtf8().c_str(), prior_override_model_connectors_count, baseModelConnectors.size());
	}
}

void iIMDBaseShape::replaceDisplayModel(std::unique_ptr<iIMDShape> newDisplayModel)
{
	fixupDisplayModelForBaseModel(*this, newDisplayModel);

	m_displayModel = std::move(newDisplayModel);
}

bool iIMDBaseShape::debugReloadDisplayModel()
{
	return debugReloadDisplayModelInternal(true);
}

bool iIMDBaseShape::debugReloadDisplayModelInternal(bool recurseAnimPie)
{
	ASSERT_OR_RETURN(false , m_displayModel != nullptr, "No display model??");

	// first, try to load a graphics override - at the same path but with a prefix
	auto newDisplayModel = tryLoadDisplayModelInternal(WZ_CURRENT_GRAPHICS_OVERRIDES_PREFIX "/" + path, filename, false, true);

	if (!newDisplayModel)
	{
		// load model from base path
		newDisplayModel = tryLoadDisplayModelInternal(path, filename, false, true);
	}

	if (!newDisplayModel)
	{
		debug(LOG_ERROR, "Failed to reload display model?: %s%s", path.toUtf8().c_str(), filename.toUtf8().c_str());
		return false;
	}

	fixupDisplayModelForBaseModel(*this, newDisplayModel);

	// swap out the display model - use move assignment to avoid invalidating any cached pointers to the displaymodel iIMDShape* (as this function is likely called at runtime)
	*m_displayModel = std::move(*newDisplayModel);

	// also reload the display models for any objanimpie in the newDisplayModel (as tryLoadDisplayModelInternal will not force-reload them if their names are equal to a previously-loaded model)
	if (recurseAnimPie)
	{
		for (int i = 0; i < ANIM_EVENT_COUNT; i++)
		{
			if (m_displayModel->objanimpie[i] != nullptr)
			{
				(m_displayModel->objanimpie[i])->debugReloadDisplayModelInternal(false);
			}
		}
	}

	return true;
}

size_t getModelLoadingErrorCount()
{
	return modelLoadingErrors;
}

size_t getModelTextureLoadingFailuresCount()
{
	return modelTextureLoadingFailures;
}

static unsigned s_modelGeneration = 1;
static uint64_t s_modModelLoadUs = 0;   // MOD (29.11.): Zeit fuer das Einlesen von Modellen seit dem letzten Bericht
static uint64_t s_modModelLoads = 0;
unsigned modelGeneration()
{
	return s_modelGeneration;
}

namespace
{
void modModelPrefetchEnd();
extern bool s_mmSession;
}

void modelShutdown()
{
	modModelPrefetchEnd();   // (30.11.) before the models go: nothing may still be read ahead
	s_mmSession = false;
	++s_modelGeneration;   // MOD (18.11.): gemerkte Modellzeiger sind ab jetzt ungueltig
	models.clear();
	modelsBeingLoaded.clear();
	modelLoadingErrors = 0;
	modelTextureLoadingFailures = 0;
}

void modelReloadAllModelTextures()
{
	std::unordered_set<size_t> texPagesToReloadFromDisk;
	enumerateLoadedModels([&texPagesToReloadFromDisk](const std::string &modelName, iIMDBaseShape &s){
		for (iIMDShape *pDisplayShape = s.mutableDisplayModel(); pDisplayShape != nullptr; pDisplayShape = pDisplayShape->next.get())
		{
			const iIMDShapeTextures& textures = pDisplayShape->getTextures();
			if (!textures.initialized)
			{
				continue;
			}
			std::array<size_t, 4> pages = {textures.texpage, textures.tcmaskpage, textures.normalpage, textures.specularpage};
			for (auto page : pages)
			{
				if (page != iV_TEX_INVALID)
				{
					texPagesToReloadFromDisk.insert(page);
				}
			}
		}
	});
	debugReloadTexturesFromDisk(texPagesToReloadFromDisk);
}

bool debugReloadDisplayModelsForBaseModel(iIMDBaseShape& baseModel)
{
	return baseModel.debugReloadDisplayModel();
}

void debugReloadAllDisplayModels()
{
	enumerateLoadedModels([](const std::string &modelName, iIMDBaseShape &s){
		s.debugReloadDisplayModelInternal(false);
	});
}

void modelUpdateTilesetIdx(size_t tilesetIdx)
{
	if (tilesetIdx == currentTilesetIdx)
	{
		return;
	}
	currentTilesetIdx = tilesetIdx;
	// reload all initialized model textures
	enumerateLoadedModels([](const std::string &modelName, iIMDBaseShape &s){
		for (iIMDShape *pDisplayShape = s.mutableDisplayModel(); pDisplayShape != nullptr; pDisplayShape = pDisplayShape->next.get())
		{
			pDisplayShape->reloadTexturesIfLoaded();
		}
	});
}

void enumerateLoadedModels(const std::function<void (const std::string& modelName, iIMDBaseShape& model)>& func)
{
	for (auto& keyvaluepair : models)
	{
		func(keyvaluepair.first, *keyvaluepair.second.get());
	}
}

// MARK: - (30.11.) Models read ahead on helper threads
//
// Loading a game reads ~2000 model files (~100 MB of text with the mod) one after the other on the main thread - about a third of
// the load. The order is the same every time (the order of the stats), so it is written down at the end of a load
// (cache/modmodels-*.txt) and the next load reads the files in that order on helper threads, a few dozen ahead: file and text
// become the finished model with its GPU arrays. The main thread takes a model when it asks for it and makes its GPU buffers.
// A model that cannot be read ahead (animation events load further models, a graphics override exists, an error) is read on the
// main thread as before, and so is any model the list does not have.
namespace
{
struct ModModelSlot
{
	std::string path, filename;    // as tryLoad passes them
	bool started = false, done = false, ok = false, taken = false;
	std::unique_ptr<iIMDShape> shape;
	std::vector<ModLevelGpuData> gpu;
};
std::vector<ModModelSlot> s_mmSlots;
std::unordered_map<std::string, size_t> s_mmIndex;    // path + filename -> slot
std::mutex s_mmMx;
std::condition_variable s_mmCv;
size_t s_mmNext = 0, s_mmFront = 0;
constexpr size_t MOD_MM_AHEAD = 64;
bool s_mmStop = false;
std::vector<std::thread> s_mmThreads;
bool s_mmSession = false;                                         // since the first model after modelShutdown
bool s_mmRecording = false;
std::string s_mmListFile;
std::vector<std::pair<std::string, std::string>> s_mmListRead;   // the list this session started with
std::vector<std::pair<std::string, std::string>> s_mmRecord;     // models this session read from files, in order
size_t s_mmUsed = 0;

/// read the model of slot i (the slot is marked started; its path and name do not change meanwhile) and store the result
void modModelReadSlot(size_t i)
{
	const bool wasWorker = t_modelWorker;
	t_modelWorker = true;
	const std::string path = s_mmSlots[i].path, filename = s_mmSlots[i].filename;
	std::unique_ptr<iIMDShape> shape;
	std::vector<ModLevelGpuData> gpu;
	bool ok = false;
	const WzString wzPath = WzString::fromUtf8(path), wzName = WzString::fromUtf8(filename);
	if (!PHYSFS_exists(WzString(WZ_CURRENT_GRAPHICS_OVERRIDES_PREFIX "/") + wzPath + wzName) && PHYSFS_exists(wzPath + wzName))
	{
		char *pFileData = nullptr;
		UDWORD size = 0;
		if (loadFile((path + filename).c_str(), &pFileData, &size, false))
		{
			t_modelNeedsMain = false;
			t_modelPendingGpu = &gpu;
			const char *pData = pFileData;
			shape = iV_ProcessModel(wzName, pData, pFileData + size, false, true);
			t_modelPendingGpu = nullptr;
			free(pFileData);
			size_t levels = 0;
			for (const iIMDShape *l = shape.get(); l != nullptr; l = l->next.get()) { ++levels; }
			ok = shape != nullptr && !t_modelNeedsMain && levels == gpu.size();
		}
	}
	t_modelWorker = wasWorker;
	if (!ok) { shape.reset(); }
	{
		std::lock_guard<std::mutex> lk(s_mmMx);
		ModModelSlot &slot = s_mmSlots[i];
		slot.shape = std::move(shape);
		slot.gpu = std::move(gpu);
		slot.ok = ok;
		slot.done = true;
	}
	s_mmCv.notify_all();
}

/// next slot nobody has begun (s_mmMx held); false if there is none within reach
bool modModelClaimNext(size_t &i)
{
	while (s_mmNext < s_mmSlots.size() && s_mmNext < s_mmFront + MOD_MM_AHEAD)
	{
		i = s_mmNext++;
		if (s_mmSlots[i].taken) { continue; }   // the main thread got there first
		s_mmSlots[i].started = true;
		return true;
	}
	return false;
}

void modModelWorker()
{
	t_modelWorker = true;
	for (;;)
	{
		size_t i = 0;
		{
			std::unique_lock<std::mutex> lk(s_mmMx);
			s_mmCv.wait(lk, [] { return s_mmStop || s_mmNext >= s_mmSlots.size() || s_mmNext < s_mmFront + MOD_MM_AHEAD; });
			if (s_mmStop || s_mmNext >= s_mmSlots.size()) { return; }
			if (!modModelClaimNext(i)) { continue; }
		}
		modModelReadSlot(i);
	}
}

std::filesystem::path modModelListPath(const std::string &firstModel)
{
	const char *wd = PHYSFS_getWriteDir();
	if (wd == nullptr || *wd == '\0') { return {}; }
	uint64_t h = 1469598103934665603ull;
	for (unsigned char c : firstModel) { h = (h ^ c) * 1099511628211ull; }
	char name[64];
	snprintf(name, sizeof(name), "/cache/modmodels-%016llx.txt", static_cast<unsigned long long>(h));
	const std::string s = std::string(wd) + name;
	return std::filesystem::path(std::u8string(reinterpret_cast<const char8_t *>(s.data()), s.size()));
}

bool modModelFolderKnown(const std::string &folder);

/// first model after modelShutdown: read the list of the last such load and start reading ahead
void modModelSessionBegin(const std::string &firstModel)
{
	s_mmSession = true;
	s_mmRecording = true;
	s_mmRecord.clear();
	s_mmListRead.clear();
	s_mmUsed = 0;
	const std::filesystem::path listPath = modModelListPath(firstModel);
	s_mmListFile = listPath.empty() ? std::string() : listPath.string();
	if (listPath.empty()) { return; }
	{
		std::ifstream in(listPath);
		std::string line;
		while (std::getline(in, line))
		{
			const size_t bar = line.find('|');
			if (bar == std::string::npos) { continue; }
			std::string folder = line.substr(0, bar), name = line.substr(bar + 1);
			if (name.empty() || !modModelFolderKnown(folder)) { continue; }
			s_mmListRead.emplace_back(std::move(folder), std::move(name));
		}
	}
	const unsigned workers = wzparallel::workerCount() - 1;   // the main thread makes the GPU buffers
	if (s_mmListRead.size() < 50 || workers == 0) { return; }
	s_mmSlots.resize(s_mmListRead.size());
	for (size_t i = 0; i < s_mmListRead.size(); ++i)
	{
		s_mmSlots[i].path = s_mmListRead[i].first;
		s_mmSlots[i].filename = s_mmListRead[i].second;
		s_mmIndex.emplace(s_mmSlots[i].path + s_mmSlots[i].filename, i);
	}
	s_mmNext = 0; s_mmFront = 0; s_mmStop = false;
	for (unsigned t = 0; t < workers; ++t) { s_mmThreads.emplace_back(modModelWorker); }
}

/// end of reading ahead (bulk loading done, or the models are freed): stop the helpers, write the list for the next load
void modModelPrefetchEnd()
{
	{
		std::lock_guard<std::mutex> lk(s_mmMx);
		s_mmStop = true;
	}
	s_mmCv.notify_all();
	for (auto &th : s_mmThreads) { th.join(); }
	const bool wasReading = !s_mmThreads.empty();
	s_mmThreads.clear();
	if (wasReading)
	{
		debug(LOG_INFO, "MOD-Ladezeit: %zu von %zu Modellen im Voraus gelesen", s_mmUsed, s_mmSlots.size());
	}
	s_mmSlots.clear();
	s_mmIndex.clear();
	s_mmNext = 0; s_mmFront = 0; s_mmStop = false;
	if (s_mmRecording && s_mmRecord.size() >= 50 && !s_mmListFile.empty() && s_mmRecord != s_mmListRead)
	{
		const std::filesystem::path path = std::filesystem::path(std::u8string(reinterpret_cast<const char8_t *>(s_mmListFile.data()), s_mmListFile.size()));
		std::error_code ec;
		std::filesystem::create_directories(path.parent_path(), ec);
		std::filesystem::path tmp = path;
		tmp += ".tmp";
		bool written = false;
		{
			std::ofstream o(tmp, std::ios::trunc);
			for (const auto &e : s_mmRecord) { o << e.first << '|' << e.second << '\n'; }
			written = static_cast<bool>(o);
		}
		if (written) { std::filesystem::rename(tmp, path, ec); }
		if (!written || ec) { std::filesystem::remove(tmp, ec); }
	}
	s_mmRecording = false;
	s_mmRecord.clear();
}

/// the model read ahead for path + filename (with its GPU buffers made now), or nullptr: read it as usual
std::unique_ptr<iIMDShape> modModelTake(const std::string &path, const std::string &filename, bool skipDuplicateLoadChecks)
{
	if (s_mmThreads.empty()) { return nullptr; }
	std::unique_ptr<iIMDShape> shape;
	std::vector<ModLevelGpuData> gpu;
	{
		std::unique_lock<std::mutex> lk(s_mmMx);
		const auto it = s_mmIndex.find(path + filename);
		if (it == s_mmIndex.end()) { return nullptr; }
		ModModelSlot &slot = s_mmSlots[it->second];
		if (slot.taken) { return nullptr; }
		slot.taken = true;
		s_mmFront = std::max(s_mmFront, it->second + 1);
		s_mmCv.notify_all();
		if (!slot.started) { return nullptr; }   // not begun yet: quicker to read it here
		// while a helper reads it: read a later model meanwhile (on few cores the main thread would otherwise only wait)
		while (!slot.done)
		{
			size_t k = 0;
			if (!s_mmStop && modModelClaimNext(k))
			{
				lk.unlock();
				modModelReadSlot(k);
				lk.lock();
				continue;
			}
			s_mmCv.wait(lk, [&slot] { return slot.done; });
		}
		if (!slot.ok) { return nullptr; }
		shape = std::move(slot.shape);
		gpu = std::move(slot.gpu);
	}
	// what _imd_load_level does on the main thread for each level: the duplicate check, then the GPU buffers
	size_t n = 0;
	for (iIMDShape *l = shape.get(); l != nullptr; l = l->next.get(), ++n)
	{
		const std::string key = l->modelName.toStdString();
		if (!skipDuplicateLoadChecks)
		{
			ASSERT(models.count(key) == 0, "Duplicate model load for %s!", key.c_str());
		}
		const ModLevelGpuData &g = gpu[n];
		modUploadLevelBuffers(*l, WzString::fromUtf8(filename), key, g.tangentsOk, g.tangents, g.vertices, g.normals, g.indices, g.texcoords);
	}
	++s_mmUsed;
	return shape;
}
} // namespace

static std::unique_ptr<iIMDShape> tryLoadDisplayModelInternal(const WzString &path, const WzString &filename, bool skipGPUupload, bool skipDuplicateLoadChecks)
{
	if (!skipGPUupload)
	{
		if (std::unique_ptr<iIMDShape> pre = modModelTake(path.toStdString(), filename.toStdString(), skipDuplicateLoadChecks))
		{
			return pre;
		}
	}
	if (PHYSFS_exists(path + filename))
	{
		char *pFileData = nullptr, *fileEnd;
		UDWORD size = 0;
		if (!loadFile(WzString(path + filename).toUtf8().c_str(), &pFileData, &size))
		{
			debug(LOG_ERROR, "Failed to load model file: %s", WzString(path + filename).toUtf8().c_str());
			return nullptr;
		}
		fileEnd = pFileData + size;
		const char *pFileDataPt = pFileData;
		auto result = iV_ProcessModel(filename, pFileDataPt, fileEnd, skipGPUupload, skipDuplicateLoadChecks);
		free(pFileData);
		return result;
	}
	return nullptr;
}

bool tryLoad(const WzString &path, const WzString &filename)
{
	if (!PHYSFS_exists(path + filename))
	{
		// base model does not exist
		return false;
	}

	// first, try to load a graphics override - at the same path but with a prefix
	auto graphics_override_model = tryLoadDisplayModelInternal(WZ_CURRENT_GRAPHICS_OVERRIDES_PREFIX "/" + path, filename, false);

	// try to load base model
	auto baseModel = tryLoadDisplayModelInternal(path, filename, (graphics_override_model != nullptr));
	if (!baseModel)
	{
		return false;
	}

	// create BaseShape from full (base) model (first level)
	// the iIMDBaseShape then "owns" the display model iIMDShape
	auto modelName = baseModel->modelName;
	auto baseInsertResult = models.insert(ModelMap::value_type(modelName.toUtf8(), std::make_unique<iIMDBaseShape>(std::move(baseModel), path, filename)));
	ASSERT_OR_RETURN(false, baseInsertResult.second, "%s: Loaded duplicate model? (%s)", filename.toUtf8().c_str(), modelName.toUtf8().c_str());
	// do NOT use baseModel after this point!

	if (!graphics_override_model)
	{
		// no graphics override - just use the base model as the display model (the default)
		return true;
	}

	// there *is* a graphics override version of this model - swap out the base model's displayModel for the graphics override model
	baseInsertResult.first->second->replaceDisplayModel(std::move(graphics_override_model));
	return true;
}

// MOD (23.11. 01:35, Verbundrumpfe aus dem Rumpf-Baukasten): Modell aus PIE-Text anlegen bzw. ersetzen
iIMDBaseShape *modelRegisterFromText(const WzString &filename, const std::string &pieText)
{
	const WzString name(filename.toLower());
	const char *pData = pieText.c_str();
	const char *pEnd = pData + pieText.size();
	auto it = models.find(name.toStdString());
	const bool exists = (it != models.end());
	auto shape = iV_ProcessIMD(name, &pData, pEnd, false, exists);
	if (!shape)
	{
		debug(LOG_ERROR, "Verbundrumpf-Modell %s konnte nicht erzeugt werden", name.toUtf8().c_str());
		return exists ? it->second.get() : nullptr;
	}
	if (!exists)
	{
		auto res = models.insert(ModelMap::value_type(name.toStdString(), std::make_unique<iIMDBaseShape>(std::move(shape), WzString::fromUtf8("components/bodies/"), name)));
		return res.first->second.get();
	}
	iIMDBaseShape *base = it->second.get();
	base->min = shape->min;
	base->max = shape->max;
	base->sradius = shape->sradius;
	base->radius = shape->radius;
	base->ocen = shape->ocen;
	base->connectors = shape->connectors;
	base->m_displayModel = std::move(shape);
	return base;
}

const WzString &modelName(const iIMDShape *model)
{
	if (model != nullptr)
	{
		ASSERT(!model->modelName.isEmpty(), "An IMD pointer could not be backtraced to a filename!");
		if (model->modelName.isEmpty())
		{
			debug(LOG_INFO, "Found one");
		}
		return model->modelName;
	}
	ASSERT(false, "Null IMD pointer??");
	static WzString error;
	return error;
}

/// (30.11.) model folders in the order modelGet searches them; index file name -> first folder that has it
static const char *const MODEL_FOLDERS[] = { "structs/", "misc/", "effects/", "components/prop/", "components/weapons/", "components/bodies/",
	"features/", "misc/micnum/", "misc/minum/", "misc/mivnum/", "misc/researchimds/" };

namespace
{
bool modModelFolderKnown(const std::string &folder)
{
	for (const char *f : MODEL_FOLDERS) { if (folder == f) { return true; } }
	return false;
}
}

static size_t modelFolderStart(const std::string &name)
{
	static std::unordered_map<std::string, size_t> s_index;
	static std::string s_indexKey;
	// rebuilt when the search path changed (mods, overrides, data folders)
	std::string key;
	if (char **sp = PHYSFS_getSearchPath())
	{
		for (char **i = sp; *i != nullptr; ++i) { key += *i; key += '\n'; }
		PHYSFS_freeList(sp);
	}
	if (key != s_indexKey)
	{
		s_index.clear();
		s_indexKey = key;
		for (size_t f = 0; f < sizeof(MODEL_FOLDERS) / sizeof(MODEL_FOLDERS[0]); ++f)
		{
			const std::string dir(MODEL_FOLDERS[f], strlen(MODEL_FOLDERS[f]) - 1);   // without the trailing slash
			if (!PHYSFS_exists(dir.c_str())) { continue; }
			WZ_PHYSFS_enumerateFiles(dir.c_str(), [f](const char *file) -> bool {
				s_index.emplace(file, f);   // the first folder in search order keeps the name
				return true;
			});
		}
	}
	const auto it = s_index.find(name);
	return it == s_index.end() ? 0 : it->second;   // unknown: search all folders as before
}

iIMDBaseShape *modelGet(const WzString &filename)
{
	WzString name(filename.toLower());
	auto it = models.find(name.toStdString());
	if (it != models.end())
	{
		return it->second.get(); // cached
	}
	if (!s_mmSession)
	{
		modModelSessionBegin(name.toStdString());   // (30.11.) first model since the models were freed: read the rest ahead
	}
	if (!modelsBeingLoaded.insert(name.toStdString()).second)
	{
		debug(LOG_ERROR, "Recursive model reference: %s", name.toUtf8().c_str());
		modNoteModelLoadingError();
		return nullptr;
	}
	// MOD (29.11. Engine-Umbau): ein fehlendes/kaputtes Modell wird nur EINMAL gesucht und gemeldet (vorher in jedem Bild erneut: 4 Fehlerzeilen
	// je Versuch, Hunderte Versuche - Ladezeit und Log-Flut). Die Liste gilt bis zum naechsten Neuladen der Modelle.
	static std::unordered_set<std::string> s_modMissing;
	static unsigned s_modMissingGen = 0;
	if (s_modMissingGen != s_modelGeneration) { s_modMissing.clear(); s_modMissingGen = s_modelGeneration; }
	if (s_modMissing.count(name.toStdString()) != 0) { modelsBeingLoaded.erase(name.toStdString()); return nullptr; }
	const auto modT0 = std::chrono::steady_clock::now();   // MOD (29.11.): Ladezeit der Modelle messen (Bericht beim Textur-Vorladen)
	struct ModModelTimer { std::chrono::steady_clock::time_point t0; ~ModModelTimer() { s_modModelLoadUs += static_cast<uint64_t>(std::chrono::duration_cast<std::chrono::microseconds>(std::chrono::steady_clock::now() - t0).count()); ++s_modModelLoads; } } modModelTimer{modT0};
	// (30.11.) Tempo: which of the model folders holds a file is looked up in an index of the folders (built once per search path)
	// instead of asking every folder in turn - each question went through every mounted directory on disk (about ten failing
	// file system lookups per model, ~40000 for the mod's models; slow on Windows). Anything the index does not know still
	// takes the old way, so the result is the same.
	// The folders before the first one holding the file cannot load it, so the search starts there.
	bool loaded = false;
	for (size_t f = modelFolderStart(name.toStdString()); !loaded && f < sizeof(MODEL_FOLDERS) / sizeof(MODEL_FOLDERS[0]); ++f)
	{
		loaded = tryLoad(MODEL_FOLDERS[f], name);
		if (loaded && s_mmRecording) { s_mmRecord.emplace_back(MODEL_FOLDERS[f], name.toStdString()); }   // order for the next load
	}
	modelsBeingLoaded.erase(name.toStdString());
	if (loaded)
	{
		return models.at(name.toStdString()).get();
	}
	debug(LOG_ERROR, "Could not find: %s", name.toUtf8().c_str());
	s_modMissing.insert(name.toStdString());
	return nullptr;
}

struct IMD_Line
{
	std::string lineContents;
	const char *pNextLineBegin = nullptr; // a pointer to the data after this line (including past any newline characters)

	void reset()
	{
		lineContents.clear();
		pNextLineBegin = nullptr;
	}
};

static bool _imd_get_next_line(const char *pFileData, const char *FileDataEnd, IMD_Line& output)
{
	if (pFileData == nullptr) { output.reset(); return false; }
	// (30.11.) A line that is only a comment used to send this into an endless loop (it went on from the newline after the comment
	// and never left its retry loop - a model file with a "# ..." line hung the game while loading), and the line returned after
	// a comment line would have started at the comment. Lines without a leading comment are read exactly as before.
	const char *pLineBegin = pFileData;
	for (;;)
	{
		const char *pLineEnd = nullptr;
		const char *pNextLineBegin = nullptr;
		const char *pLineCommentStarted = nullptr;
		bool foundNonWhitespace = false; // found non whitespace, non-comment characters

		for (const char* pCurr = pLineBegin; pCurr != FileDataEnd; ++pCurr)
		{
			if (*pCurr == '\n' || *pCurr == '\r')
			{
				if (!pLineEnd) { pLineEnd = pCurr; }
			}
			else if (pLineEnd != nullptr)
			{
				// found a prior newline, and now found the beginning of the next line
				pNextLineBegin = pCurr;
				break;
			}
			else if (*pCurr == '#')
			{
				if (!pLineCommentStarted)
				{
					// whitespace before a '#' that effectively starts a line is ignored
					pLineCommentStarted = foundNonWhitespace ? pCurr : pLineBegin;
				}
			}
			else if (*pCurr != ' ' && *pCurr != '\t')
			{
				// found non-whitespace character
				if (!pLineCommentStarted)
				{
					foundNonWhitespace = true;
				}
			}
		}

		if (pNextLineBegin == nullptr)
		{
			pNextLineBegin = FileDataEnd;
		}

		if (pLineCommentStarted && pLineCommentStarted == pLineBegin)
		{
			// skip lines that begin with a '#'
			if (!pLineEnd)
			{
				// last line was a comment - ignore
				output.reset();
				return false;
			}
			pLineBegin = pNextLineBegin;
			continue;
		}

		if (pLineCommentStarted)
		{
			pLineEnd = pLineCommentStarted;
		}

		if (!pLineEnd)
		{
			if (foundNonWhitespace)
			{
				// last line had actual data on it
				pLineEnd = FileDataEnd;
				pNextLineBegin = FileDataEnd;
			}
			else
			{
				output.reset();
				return false; // no more lines
			}
		}
		output.lineContents.assign(pLineBegin, (pLineEnd - pLineBegin));
		output.pNextLineBegin = pNextLineBegin;
		return true;
	}
}

typedef std::unordered_map<std::string, std::string> LevelTextureFilesMapping;
typedef std::array<LevelTextureFilesMapping, 3> LevelTextureFiles;

struct LevelSettings
{
	// TYPE
	optional<uint32_t> imd_flags;

	// INTERPOLATE
	optional<bool> interpolate;

	// TEXTURES
	LevelTextureFiles tilesetTextureFiles;
};

static bool _imd_load_texture_command(const WzString &filename, const IMD_Line &lineToProcess, const char* command, int value, int cnt, const char* expectedCommand, LevelSettings &levelSettings)
{
	if (strcmp(command, expectedCommand) != 0)
	{
		return false;
	}

	if (value < 0 || value >= levelSettings.tilesetTextureFiles.size())
	{
		debug(LOG_ERROR, "%s: %s first parameter (%d) is invalid", filename.toUtf8().c_str(), expectedCommand, value);
		return false;
	}

	const char* pRestOfLine = lineToProcess.lineContents.c_str() + cnt;
	char buffer[PATH_MAX] = {};

	/* the first parameter for textures is always ignored; which is why we ignore
	 * value read in above */

	if (sscanf(pRestOfLine, "%255s%n", buffer, &cnt) != 1)
	{
		debug(LOG_ERROR, "%s: Texture info corrupt: %s", filename.toUtf8().c_str(), buffer);
		return false;
	}

	// verify the extension is .png
	std::string outputFilename = buffer;
	if (!strEndsWith(outputFilename, ".png"))
	{
		debug(LOG_ERROR, "%s: Only png textures supported", filename.toUtf8().c_str());
		outputFilename.clear();
		return false;
	}

	levelSettings.tilesetTextureFiles[value][expectedCommand] = outputFilename;

	pRestOfLine += cnt;

	// ignoring old texture width / height directives (which were only for TEXTURE lines)

	return true;
}

/// MOD (07.12. "Normalenkarten fuer alle Gebaeude und Einheiten"): Modelle auf unveraenderten WZ-Seiten ohne eigene Karten bekommen die
/// erzeugte Farbe mit Verschattung, Normalen- und Glanzkarte (modpagemaps). Die Teamfarben-Maske haengt an der Seitennummer und bleibt.
static void modAutoPageMaps(LevelSettings &levelSettings)
{
	for (auto &tf : levelSettings.tilesetTextureFiles)
	{
		auto t = tf.find("TEXTURE");
		if (t == tf.end() || tf.count("NORMALMAP") != 0 || tf.count("SPECULARMAP") != 0) { continue; }
		std::string colour, normal, glint;
		if (!modpagemaps::ensure(t->second, colour, normal, glint)) { continue; }
		t->second = colour;
		tf["NORMALMAP"] = normal;
		tf["SPECULARMAP"] = glint;
	}
}

static bool _imd_load_level_settings(const WzString &filename, const char **ppFileData, const char *FileDataEnd, int pieVersion, bool globalScope, LevelSettings &levelSettings)
{
	const char *pFileData = *ppFileData;
	char buffer[PATH_MAX] = {'\0'};
	int cnt = 0, value = 0, scanResult = 0;
	unsigned uvalue = 0;

	// Every line always starts with <string> <number>
	// The commands that this function handles (per-level options) are:
	// - TYPE
	// - INTERPOLATE
	// - TEXTURE
	// - TCMASK
	// - NORMALMAP
	// - SPECULARMAP
	// They are expected in the order above (although all lines are optional, except TYPE - which is currently required at the global scope)
	IMD_Line lineToProcess;

	// TYPE <hex number>
	if (!_imd_get_next_line(pFileData, FileDataEnd, lineToProcess))
	{
		if (globalScope)
		{
			// TYPE is required in the global scope
			debug(LOG_ERROR, "%s: Expecting TYPE: %s", filename.toUtf8().c_str(), buffer);
			return false;
		}
		else
		{
			return true;
		}
	}
	if ((scanResult = sscanf(lineToProcess.lineContents.c_str(), "%255s %x", buffer, &uvalue)) != 2 || strncmp(buffer, "TYPE", 4) != 0)
	{
		if (globalScope)
		{
			// TYPE is required in the global scope
			debug(LOG_ERROR, "%s: Expecting TYPE: %s", filename.toUtf8().c_str(), buffer);
			return false;
		}
		else
		{
			// non-global scope does not require it - just continue looking for other commands
			lineToProcess.pNextLineBegin = pFileData; // reset to re-examine this line with the standard directive format
		}
	}
	else
	{
		// found TYPE
		levelSettings.imd_flags = uvalue;
	}

	auto getNextPossibleLevelSettingLine = [&]() -> bool {
		pFileData = lineToProcess.pNextLineBegin;
		*ppFileData = pFileData;
		if (!_imd_get_next_line(pFileData, FileDataEnd, lineToProcess))
		{
			// no more lines
			return false;
		}
		scanResult = sscanf(lineToProcess.lineContents.c_str(), "%255s %d%n", buffer, &value, &cnt);
		if (scanResult != 2)
		{
			// does not fit format of level settings commands
			return false;
		}
		return true;
	};

	if (!getNextPossibleLevelSettingLine())
	{
		return true;
	}

	// INTERPOLATE
	if (strncmp(buffer, "INTERPOLATE", 11) == 0)
	{
		levelSettings.interpolate = (value > 0);
		if (!getNextPossibleLevelSettingLine())
		{
			return true;
		}
	}

	do {
		// TEXTURE
		if (_imd_load_texture_command(filename, lineToProcess, buffer, value, cnt, "TEXTURE", levelSettings))
		{
			if (!getNextPossibleLevelSettingLine())
			{
				return true;
			}
			if (pieVersion >= PIE_VER_4)
			{
				continue; // loop to allow multiple TEXTURE, TCMASK, NORMALMAP, and SPECULARMAP commands
			}
		}

		if (pieVersion >= PIE_VER_4)
		{
			// TCMASK (WZ 4.4+ only - earlier versions automatically generated a filename based on the TEXTURE filename)
			if (_imd_load_texture_command(filename, lineToProcess, buffer, value, cnt, "TCMASK", levelSettings))
			{
				if (!getNextPossibleLevelSettingLine())
				{
					return true;
				}
				if (pieVersion >= PIE_VER_4)
				{
					continue; // loop to allow multiple TEXTURE, TCMASK, NORMALMAP, and SPECULARMAP commands
				}
			}
		}

		// NORMALMAP
		if (_imd_load_texture_command(filename, lineToProcess, buffer, value, cnt, "NORMALMAP", levelSettings))
		{
			if (!getNextPossibleLevelSettingLine())
			{
				return true;
			}
			continue; // loop to allow multiple TEXTURE, TCMASK, NORMALMAP, and SPECULARMAP commands (MOD: in PIE 3 in beliebiger Reihenfolge)
		}

		// SPECULARMAP
		if (_imd_load_texture_command(filename, lineToProcess, buffer, value, cnt, "SPECULARMAP", levelSettings))
		{
			if (!getNextPossibleLevelSettingLine())
			{
				return true;
			}
			continue; // loop to allow multiple TEXTURE, TCMASK, NORMALMAP, and SPECULARMAP commands (MOD: in PIE 3 in beliebiger Reihenfolge)
		}

		// not one of the expected commands - exit loop
		break;

	} while (true); // there may be multiple TEXTURE, TCMASK, NORMALMAP, and SPECULARMAP commands when pieVersion >= PIE_VER_4
	// MOD (20.11., Ziel "flexibler laden, weniger Fehlermeldungen"): auch in PIE 3 duerfen NORMALMAP und SPECULARMAP in beliebiger Reihenfolge
	// stehen - bisher blieb eine NORMALMAP-Zeile nach SPECULARMAP liegen und das Modell brach mit "Expecting 'LEVELS' directive" ab
	modAutoPageMaps(levelSettings);

	return true;
}

/*!
 * Load shape level polygons
 * \param ppFileData Pointer to the data (usually read from a file)
 * \param s Pointer to shape level
 * \return false on error (memory allocation failure/bad file format), true otherwise
 */
// MOD (Wunsch 19.11. 21:02 "das Spiel erlaubt nur Dreiecke ... bitte moeglich machen, dass beides erkannt wird und geht"):
// Polygone mit 3 bis MOD_MAX_POLY_POINTS Ecken (Vierecke usw.) werden beim Laden in Dreiecke zerlegt (Faecher um die erste Ecke).
// Die zusaetzlichen Dreiecke kommen hinten an die Polygonliste; Dateien mit reinen Dreiecken laden genau wie bisher.
#define MOD_MAX_POLY_POINTS 32

static bool _imd_load_polys(const WzString &filename, const char **ppFileData, const char *FileDataEnd, iIMDShape *s, int pieVersion, const uint32_t npoints, bool shadowPolys = false)
{
	const char *pFileData = *ppFileData;
	IMD_Line lineToProcess;

	s->numFrames = 0;
	s->animInterval = 0;

	std::vector<iIMDPoly> modExtraTris;   // MOD: weitere Dreiecke aus Vielecken
	const size_t numPolyLines = s->polys.size();

	for (unsigned i = 0; i < numPolyLines; i++)
	{
		iIMDPoly *poly = &s->polys[i];
		unsigned int flags, npnts;
		int cnt;

		if (!_imd_get_next_line(pFileData, FileDataEnd, lineToProcess))
		{
			// no more lines
			debug(LOG_ERROR, "File corrupt - could not read next polygon line (EOF)");
			return false;
		}

		const char* pRestOfLine = lineToProcess.lineContents.c_str();
		{
			uint32_t f32 = 0, n32 = 0;
			if (!modReadU32(pRestOfLine, f32, 16) || !modReadU32(pRestOfLine, n32, 10))
			{
				debug(LOG_ERROR, "(_load_polys) [poly %u] error loading flags and npoints", i);
				return false;
			}
			flags = f32;
			npnts = n32;
		}

		if (shadowPolys)
		{
			ASSERT_OR_RETURN(false, flags == 0, "Invalid polygon flags (%d) for SHADOWPOLYGONS", flags);
		}

		poly->flags = flags;
		ASSERT_OR_RETURN(false, npnts >= 3 && npnts <= MOD_MAX_POLY_POINTS, "Invalid polygon size (%d)", npnts);
		uint32_t pindex[MOD_MAX_POLY_POINTS] = {};
		for (unsigned k = 0; k < npnts; ++k)
		{
			if (!modReadU32(pRestOfLine, pindex[k], 10))
			{
				debug(LOG_ERROR, "failed reading polygon %d, point %u", i, k);
				return false;
			}
			// sanity check
			ASSERT_OR_RETURN(false, (pindex[k] < npoints), "Point index (%" PRIu32 ") exceeds max index (%" PRIu32 ")", pindex[k], (npoints - 1));
		}

		// texture coord routine
		Vector2f texCoord[MOD_MAX_POLY_POINTS];
		if (poly->flags & iV_IMD_TEX)
		{
			int nFrames, pbRate;
			float tWidth, tHeight;

			if (poly->flags & iV_IMD_TEXANIM)
			{
				if (sscanf(pRestOfLine, "%d %d %f %f%n", &nFrames, &pbRate, &tWidth, &tHeight, &cnt) != 4)
				{
					debug(LOG_ERROR, "(_load_polys) [poly %u] error reading texanim data", i);
					return false;
				}
				pRestOfLine += cnt;

				ASSERT(tWidth > 0.0001f, "%s: texture width = %f", filename.toUtf8().c_str(), tWidth);
				ASSERT(tHeight > 0.f, "%s: texture height = %f (width=%f)", filename.toUtf8().c_str(), tHeight, tWidth);
				ASSERT(nFrames > 1, "%s: animation frames = %d", filename.toUtf8().c_str(), nFrames);
				ASSERT(pbRate > 0, "%s: animation interval = %d ms", filename.toUtf8().c_str(), pbRate);

				/* Must have same number of frames and same playback rate for all polygons */
				if (s->numFrames == 0)
				{
					s->numFrames = nFrames;
					s->animInterval = pbRate;
				}
				else
				{
					ASSERT(s->numFrames == nFrames,
					       "%s: varying number of frames within one PIE level: %d != %d",
					       filename.toUtf8().c_str(), nFrames, s->numFrames);
					ASSERT(s->animInterval == pbRate,
					       "%s: varying animation intervals within one PIE level: %d != %d",
					       filename.toUtf8().c_str(), pbRate, s->animInterval);
				}

				poly->texAnim.x = tWidth;
				poly->texAnim.y = tHeight;

				if (pieVersion < PIE_FLOAT_VER)
				{
					poly->texAnim.x /= OLD_TEXTURE_SIZE_FIX;
					poly->texAnim.y /= OLD_TEXTURE_SIZE_FIX;
				}
			}
			else
			{
				nFrames = 1;
				pbRate = 1;
				tWidth = 0.f;
				tHeight = 0.f;
				poly->texAnim.x = 0;
				poly->texAnim.y = 0;
			}

			for (unsigned j = 0; j < npnts; j++)
			{
				float VertexU, VertexV;

				if (!modReadFloat(pRestOfLine, VertexU) || !modReadFloat(pRestOfLine, VertexV))
				{
					debug(LOG_ERROR, "(_load_polys) [poly %u] error reading tex outline", i);
					return false;
				}

				if (pieVersion < PIE_FLOAT_VER)
				{
					VertexU /= OLD_TEXTURE_SIZE_FIX;
					VertexV /= OLD_TEXTURE_SIZE_FIX;
				}

				texCoord[j] = Vector2f(VertexU, VertexV);
			}
		}
		else
		{
			ASSERT_OR_RETURN(false, !(poly->flags & iV_IMD_TEXANIM), "Polygons with texture animation must have textures!");
		}

		// Dreiecke: (0, 1, 2) an diese Stelle, (0, k, k+1) fuer k >= 2 hinten an
		for (unsigned k = 1; k + 1 < npnts; ++k)
		{
			iIMDPoly tri = *poly;
			tri.pindex[0] = pindex[0]; tri.pindex[1] = pindex[k]; tri.pindex[2] = pindex[k + 1];
			tri.texCoord[0] = texCoord[0]; tri.texCoord[1] = texCoord[k]; tri.texCoord[2] = texCoord[k + 1];
			// calc poly normal
			tri.normal = pie_SurfaceNormal3fv(s->points[tri.pindex[0]], s->points[tri.pindex[1]], s->points[tri.pindex[2]]);
			if (k == 1)
			{
				*poly = tri;
			}
			else
			{
				modExtraTris.push_back(tri);
			}
		}

		pFileData = lineToProcess.pNextLineBegin;
	}

	if (!modExtraTris.empty())
	{
		ASSERT_OR_RETURN(false, s->polys.size() + modExtraTris.size() <= static_cast<size_t>((UINT16_MAX - 1) / 3), "%s: too many triangles after splitting polygons (%zu)", filename.toUtf8().c_str(), s->polys.size() + modExtraTris.size());
		s->polys.insert(s->polys.end(), modExtraTris.begin(), modExtraTris.end());
	}

	*ppFileData = pFileData;

	return true;
}


static bool ReadPoints(const char **ppFileData, const char *FileDataEnd, iIMDShape &s)
{
	const char *pFileData = *ppFileData;
	IMD_Line lineToProcess;
	lineToProcess.pNextLineBegin = pFileData;

	for (Vector3f &points : s.points)
	{
		if (!_imd_get_next_line(pFileData, FileDataEnd, lineToProcess))
		{
			// no more lines
			debug(LOG_ERROR, "File corrupt - could not read points (EOF)");
			return false;
		}
		{
			const char *pp = lineToProcess.lineContents.c_str();
			if (!modReadFloat(pp, points.x) || !modReadFloat(pp, points.y) || !modReadFloat(pp, points.z))
			{
				debug(LOG_ERROR, "File corrupt - could not read points");
				return false;
			}
		}
		pFileData = lineToProcess.pNextLineBegin;
	}

	*ppFileData = pFileData;

	return true;
}

static void _imd_calc_bounds(iIMDShape &s, bool allLevels = false)
{
	int32_t xmax, ymax, zmax;
	double dx, dy, dz, rad_sq, rad, old_to_p_sq, old_to_p, old_to_new;
	double xspan, yspan, zspan, maxspan;
	Vector3f dia1, dia2, cen;
	Vector3f vxmin(0, 0, 0), vymin(0, 0, 0), vzmin(0, 0, 0),
	         vxmax(0, 0, 0), vymax(0, 0, 0), vzmax(0, 0, 0);

	s.max.x = s.max.y = s.max.z = -FP12_MULTIPLIER;
	s.min.x = s.min.y = s.min.z = FP12_MULTIPLIER;

	vxmax.x = vymax.y = vzmax.z = -FP12_MULTIPLIER;
	vxmin.x = vymin.y = vzmin.z = FP12_MULTIPLIER;

	// set up bounding data for minimum number of vertices
	const iIMDShape *pShapeLevel = &s;
	do {
		for (const Vector3f &p : pShapeLevel->points)
		{
			if (p.x > s.max.x)
			{
				s.max.x = static_cast<int>(p.x);
			}
			if (p.x < s.min.x)
			{
				s.min.x = static_cast<int>(p.x);
			}

			if (p.y > s.max.y)
			{
				s.max.y = static_cast<int>(p.y);
			}
			if (p.y < s.min.y)
			{
				s.min.y = static_cast<int>(p.y);
			}

			if (p.z > s.max.z)
			{
				s.max.z = static_cast<int>(p.z);
			}
			if (p.z < s.min.z)
			{
				s.min.z = static_cast<int>(p.z);
			}

			// for tight sphere calculations
			if (p.x < vxmin.x)
			{
				vxmin.x = p.x;
				vxmin.y = p.y;
				vxmin.z = p.z;
			}

			if (p.x > vxmax.x)
			{
				vxmax.x = p.x;
				vxmax.y = p.y;
				vxmax.z = p.z;
			}

			if (p.y < vymin.y)
			{
				vymin.x = p.x;
				vymin.y = p.y;
				vymin.z = p.z;
			}

			if (p.y > vymax.y)
			{
				vymax.x = p.x;
				vymax.y = p.y;
				vymax.z = p.z;
			}

			if (p.z < vzmin.z)
			{
				vzmin.x = p.x;
				vzmin.y = p.y;
				vzmin.z = p.z;
			}

			if (p.z > vzmax.z)
			{
				vzmax.x = p.x;
				vzmax.y = p.y;
				vzmax.z = p.z;
			}
		}

		pShapeLevel = pShapeLevel->next.get();
	} while (allLevels && pShapeLevel != nullptr);

	// no need to scale an IMD shape (only FSD)
	xmax = MAX(s.max.x, -s.min.x);
	ymax = MAX(s.max.y, -s.min.y);
	zmax = MAX(s.max.z, -s.min.z);

	s.radius = MAX(xmax, MAX(ymax, zmax));
	s.sradius = static_cast<int>(sqrtf(xmax * xmax + ymax * ymax + zmax * zmax));

	// the two largest spans
	const int spanX = s.max.x - s.min.x;
	const int spanY = s.max.y - s.min.y;
	const int spanZ = s.max.z - s.min.z;
	const int longestSpan = MAX(spanX, MAX(spanY, spanZ));
	const int shortestSpan = MIN(spanX, MIN(spanY, spanZ));
	const int middleSpan = spanX + spanY + spanZ - longestSpan - shortestSpan;
	s.crossSection = static_cast<int>(sqrtf(static_cast<float>(longestSpan) * static_cast<float>(MAX(middleSpan, 1))));

// START: tight bounding sphere

	// set xspan = distance between 2 points xmin & xmax (squared)
	dx = vxmax.x - vxmin.x;
	dy = vxmax.y - vxmin.y;
	dz = vxmax.z - vxmin.z;
	xspan = dx * dx + dy * dy + dz * dz;

	// same for yspan
	dx = vymax.x - vymin.x;
	dy = vymax.y - vymin.y;
	dz = vymax.z - vymin.z;
	yspan = dx * dx + dy * dy + dz * dz;

	// and ofcourse zspan
	dx = vzmax.x - vzmin.x;
	dy = vzmax.y - vzmin.y;
	dz = vzmax.z - vzmin.z;
	zspan = dx * dx + dy * dy + dz * dz;

	// set points dia1 & dia2 to maximally separated pair
	// assume xspan biggest
	dia1 = vxmin;
	dia2 = vxmax;
	maxspan = xspan;

	if (yspan > maxspan)
	{
		maxspan = yspan;
		dia1 = vymin;
		dia2 = vymax;
	}

	if (zspan > maxspan)
	{
		dia1 = vzmin;
		dia2 = vzmax;
	}

	// dia1, dia2 diameter of initial sphere
	cen.x = (dia1.x + dia2.x) / 2.f;
	cen.y = (dia1.y + dia2.y) / 2.f;
	cen.z = (dia1.z + dia2.z) / 2.f;

	// calc initial radius
	dx = dia2.x - cen.x;
	dy = dia2.y - cen.y;
	dz = dia2.z - cen.z;

	rad_sq = dx * dx + dy * dy + dz * dz;
	rad = sqrt((double)rad_sq);

	// second pass (find tight sphere)
	// MOD (20.11.): mit allLevels ueber die Punkte aller Ebenen (bisher nur die erste)
	std::vector<Vector3f> allLevelPoints;
	if (allLevels)
	{
		for (const iIMDShape *lvl = &s; lvl != nullptr; lvl = lvl->next.get()) { allLevelPoints.insert(allLevelPoints.end(), lvl->points.begin(), lvl->points.end()); }
	}
	for (const Vector3f &p : (allLevels ? allLevelPoints : s.points))
	{
		dx = p.x - cen.x;
		dy = p.y - cen.y;
		dz = p.z - cen.z;
		old_to_p_sq = dx * dx + dy * dy + dz * dz;

		// do r**2 first
		if (old_to_p_sq > rad_sq)
		{
			// this point outside current sphere
			old_to_p = sqrt((double)old_to_p_sq);
			// radius of new sphere
			rad = (rad + old_to_p) / 2.;
			// rad**2 for next compare
			rad_sq = rad * rad;
			old_to_new = old_to_p - rad;
			// centre of new sphere
			cen.x = static_cast<float>((rad * cen.x + old_to_new * p.x) / old_to_p);
			cen.y = static_cast<float>((rad * cen.y + old_to_new * p.y) / old_to_p);
			cen.z = static_cast<float>((rad * cen.z + old_to_new * p.z) / old_to_p);
		}
	}

	s.ocen = cen;

// END: tight bounding sphere
}

static bool _imd_load_points(const char **ppFileData, const char *FileDataEnd, iIMDShape &s, uint32_t npoints)
{
	ASSERT_OR_RETURN(false, npoints <= MAX_PIE_POINTS, "'POINTS' directive count (%" PRIu32") exceeds maximum supported (%d)", npoints, MAX_PIE_POINTS);
	//load the points then pass through a second time to setup bounding datavalues
	s.points.resize(npoints);

	// Read in points and remove duplicates (!)
	if (ReadPoints(ppFileData, FileDataEnd, s) == false)
	{
		s.points.clear();
		return false;
	}

	_imd_calc_bounds(s);

	return true;
}


/*!
 * Load shape level connectors
 * \param ppFileData Pointer to the data (usually read from a file)
 * \param s Pointer to shape level
 * \return false on error (memory allocation failure/bad file format), true otherwise
 * \pre ppFileData loaded
 * \pre s allocated
 * \post s->connectors populated
 */
bool _imd_load_connectors(const char **ppFileData, const char *FileDataEnd, unsigned int numConnectors, iIMDShape &s)
{
	const char *pFileData = *ppFileData;
	int cnt;
	IMD_Line lineToProcess;
	lineToProcess.pNextLineBegin = pFileData;
	Vector3i newVector(0, 0, 0);

	ASSERT_OR_RETURN(false, numConnectors <= MAX_PIE_CONNECTORS, "'CONNECTORS' directive count (%u) exceeds maximum supported (%d)", numConnectors, MAX_PIE_CONNECTORS);
	s.connectors.reserve(numConnectors);
	for (unsigned int i = 0; i < numConnectors; ++i)
	{
		if (!_imd_get_next_line(pFileData, FileDataEnd, lineToProcess))
		{
			// no more lines
			debug(LOG_ERROR, "(_load_connectors) file corrupt - could not read any more lines (EOF)");
			return false;
		}
		// MOD (12.12.): Anschlusspunkte mit Nachkommastellen in jeder Form ("0 -2.4 25.2" - der AR-Jeep scheiterte daran, weil das
		// alte Muster nach einer ganzen Zahl ohne Nachkommateil keinen Punkt fand) - als Kommazahlen lesen und runden
		float fx = 0.f, fy = 0.f, fz = 0.f;
		if (sscanf(lineToProcess.lineContents.c_str(), "%f %f %f%n", &fx, &fy, &fz, &cnt) != 3)
		{
			debug(LOG_ERROR, "(_load_connectors) file corrupt -M");
			return false;
		}
		newVector = Vector3i(static_cast<int>(fx), static_cast<int>(fy), static_cast<int>(fz));
		pFileData = lineToProcess.pNextLineBegin;
		s.connectors.push_back(newVector);
	}

	*ppFileData = pFileData;

	return true;
}

static std::string _imd_get_level_tileset_texture_file(const char* type, const LevelTextureFilesMapping& levelTilesetSettings, const LevelTextureFilesMapping& globalTilesetSettings)
{
	// 1.) try the level tileset settings
	auto it_level_tileset_texture = levelTilesetSettings.find(type);
	if (it_level_tileset_texture != levelTilesetSettings.end() && !it_level_tileset_texture->second.empty())
	{
		return it_level_tileset_texture->second;
	}
	// 2.) fall back to the global tileset settings
	auto it_global_tileset_texture = globalTilesetSettings.find(type);
	if (it_global_tileset_texture != globalTilesetSettings.end() && !it_global_tileset_texture->second.empty())
	{
		return it_global_tileset_texture->second;
	}
	return {};
}

static void _imd_determine_tileset_texture_files(iIMDShape& s, const LevelSettings &globalLevelSettings, const LevelSettings &levelSettings)
{
	for (size_t tilesetIdx = 0; tilesetIdx < s.tilesetTextureFiles.size(); ++tilesetIdx)
	{
		const auto& globalTilesetSettings = globalLevelSettings.tilesetTextureFiles[tilesetIdx];
		const auto& levelTilesetSettings = levelSettings.tilesetTextureFiles[tilesetIdx];

		s.tilesetTextureFiles[tilesetIdx].texfile = _imd_get_level_tileset_texture_file("TEXTURE", levelTilesetSettings, globalTilesetSettings);
		s.tilesetTextureFiles[tilesetIdx].tcmaskfile = _imd_get_level_tileset_texture_file("TCMASK", levelTilesetSettings, globalTilesetSettings);
		s.tilesetTextureFiles[tilesetIdx].normalfile = _imd_get_level_tileset_texture_file("NORMALMAP", levelTilesetSettings, globalTilesetSettings);
		s.tilesetTextureFiles[tilesetIdx].specfile = _imd_get_level_tileset_texture_file("SPECULARMAP", levelTilesetSettings, globalTilesetSettings);
	}
}

struct ImdResolvedLevelTextureFiles
{
	std::string diffuseFile;
	optional<std::string> tcmaskFile;
	optional<std::string> normalFile;
	optional<std::string> specularFile;
	optional<std::string> glowFile;   // MOD (06.12.)
};

/// MOD (Nutzer 06.12. 17:27 "Fuer alle Sachen im Spiel Glowmaps moeglich machen"): Leuchtkarte zur Diffus-Textur - "<name>_glow.png" daneben
/// (texpages/, modtex/ oder Grafik-Ersetzungen); schwarz = kein Leuchten, Farbe = leuchtet in dieser Farbe, auch nachts
static optional<std::string> modGlowFileFor(const std::string &diffuse)
{
	static std::unordered_map<std::string, optional<std::string>> s_cache;
	static std::mutex s_cacheMutex;
	std::lock_guard<std::mutex> lock(s_cacheMutex);
	auto it = s_cache.find(diffuse);
	if (it != s_cache.end()) { return it->second; }
	optional<std::string> result;
	const size_t dot = diffuse.find_last_of('.');
	const std::string stem = dot == std::string::npos ? diffuse : diffuse.substr(0, dot);
	if (stem.size() < 5 || stem.compare(stem.size() - 5, 5, "_glow") != 0)
	{
		const std::string name = stem + "_glow.png";
		static const char *const dirs[] = { WZ_CURRENT_GRAPHICS_OVERRIDES_PREFIX "/texpages/", "modtex/", "texpages/" };
		for (const char *dirC : dirs)
		{
			const std::string dir(dirC);
			const std::string ktx = dir + stem + "_glow.ktx2";
			if (PHYSFS_exists((dir + name).c_str()) || PHYSFS_exists(ktx.c_str())) { result = name; break; }
		}
	}
	s_cache.emplace(diffuse, result);
	return result;
}

static bool imdResolveLevelTextureFiles(const iIMDShape& s, size_t tilesetIdx, ImdResolvedLevelTextureFiles& resolved)
{
	const auto& defaultSettings = s.tilesetTextureFiles[0];
	const auto& tilesetSettings = s.tilesetTextureFiles[tilesetIdx];

	const TilesetTextureFiles* pLevelSettingsToUseForTextures = (!tilesetSettings.texfile.empty()) ? &tilesetSettings : &defaultSettings;
	if (pLevelSettingsToUseForTextures->texfile.empty())
	{
		return false;
	}

	resolved.diffuseFile = pLevelSettingsToUseForTextures->texfile;

	const TilesetTextureFiles* pLevelSettingsToUseForTCMask = (!tilesetSettings.tcmaskfile.empty()) ? &tilesetSettings : &defaultSettings;
	if (!pLevelSettingsToUseForTCMask->tcmaskfile.empty())
	{
		resolved.tcmaskFile = pLevelSettingsToUseForTCMask->tcmaskfile;
	}
	else if (s.flags & iV_IMD_TCMASK)
	{
		// BACKWARDS-COMPATIBILITY (PIE 2/3 compatibility)
		std::string tcmask_name = pie_MakeTexPageTCMaskName(pLevelSettingsToUseForTextures->texfile.c_str());
		tcmask_name += ".png";
		resolved.tcmaskFile = std::move(tcmask_name);
	}

	const TilesetTextureFiles* pLevelSettingsToUseForNormals = (!tilesetSettings.normalfile.empty()) ? &tilesetSettings : &defaultSettings;
	if (!pLevelSettingsToUseForNormals->normalfile.empty())
	{
		resolved.normalFile = pLevelSettingsToUseForNormals->normalfile;
	}

	const TilesetTextureFiles* pLevelSettingsToUseForSpecular = (!tilesetSettings.specfile.empty()) ? &tilesetSettings : &defaultSettings;
	if (!pLevelSettingsToUseForSpecular->specfile.empty())
	{
		resolved.specularFile = pLevelSettingsToUseForSpecular->specfile;
	}

	resolved.glowFile = modGlowFileFor(resolved.diffuseFile);   // MOD (06.12.): Leuchtkarte neben der Textur
	return true;
}

static void imdAssignLoadedLevelTexturePages(iIMDShapeTextures& output, size_t texpage, const optional<size_t>& tcmaskpage, const optional<size_t>& normalpage, const optional<size_t>& specpage, const optional<size_t>& glowpage)
{
	output.texpage = texpage;
	output.tcmaskpage = tcmaskpage.value_or(iV_TEX_INVALID);
	output.normalpage = normalpage.value_or(iV_TEX_INVALID);
	output.specularpage = specpage.value_or(iV_TEX_INVALID);
	output.glowpage = glowpage.value_or(iV_TEX_INVALID);
}

static bool _imd_load_level_textures(const iIMDShape& s, size_t tilesetIdx, iIMDShapeTextures& output)
{
	ImdResolvedLevelTextureFiles resolved;
	if (!imdResolveLevelTextureFiles(s, tilesetIdx, resolved))
	{
		return true;
	}

	const WzString &filename = s.modelName;
	optional<size_t> texpage = iV_GetTexture(resolved.diffuseFile.c_str(), gfx_api::texture_type::game_texture);
	if (!texpage.has_value())   // MOD (17.11. 21:47): fehlerhafte Mod-Textur bricht nicht mehr alles ab
	{
		debug(LOG_ERROR, "%s could not load tex page %s - model stays untextured", filename.toUtf8().c_str(), resolved.diffuseFile.c_str());
		return true;
	}

	optional<size_t> tcmaskpage;
	if (resolved.tcmaskFile.has_value())
	{
		debug(LOG_TEXTURE, "Loading tcmask %s for %s", resolved.tcmaskFile->c_str(), filename.toUtf8().c_str());
		tcmaskpage = iV_GetTexture(resolved.tcmaskFile->c_str(), gfx_api::texture_type::alpha_mask);
		if (!tcmaskpage.has_value()) { debug(LOG_ERROR, "%s could not load tcmask %s - drawn without team colour", filename.toUtf8().c_str(), resolved.tcmaskFile->c_str()); }
	}

	optional<size_t> normalpage;
	if (resolved.normalFile.has_value())
	{
		debug(LOG_TEXTURE, "Loading normal map %s for %s", resolved.normalFile->c_str(), filename.toUtf8().c_str());
		normalpage = iV_GetTexture(resolved.normalFile->c_str(), gfx_api::texture_type::normal_map);
		if (!normalpage.has_value()) { debug(LOG_ERROR, "%s could not load normal map %s - ignored", filename.toUtf8().c_str(), resolved.normalFile->c_str()); }
	}

	optional<size_t> specpage;
	if (resolved.specularFile.has_value())
	{
		debug(LOG_TEXTURE, "Loading specular map %s for %s", resolved.specularFile->c_str(), filename.toUtf8().c_str());
		specpage = iV_GetTexture(resolved.specularFile->c_str(), gfx_api::texture_type::specular_map);
		if (!specpage.has_value()) { debug(LOG_ERROR, "%s could not load specular map %s - ignored", filename.toUtf8().c_str(), resolved.specularFile->c_str()); }
	}

	optional<size_t> glowpage;
	if (resolved.glowFile.has_value())
	{
		glowpage = iV_GetTexture(resolved.glowFile->c_str(), gfx_api::texture_type::game_texture);
		if (!glowpage.has_value()) { debug(LOG_ERROR, "%s could not load glow map %s - ignored", filename.toUtf8().c_str(), resolved.glowFile->c_str()); }
	}

	imdAssignLoadedLevelTexturePages(output, texpage.value(), tcmaskpage, normalpage, specpage, glowpage);
	return true;
}

LoadingTask<> imdLoadLevelTexturesTask(
	ResourceLoadingController& controller,
	const iIMDShape& s,
	size_t tilesetIdx,
	iIMDShapeTextures& output)
{
	ImdResolvedLevelTextureFiles resolved;
	if (!imdResolveLevelTextureFiles(s, tilesetIdx, resolved))
	{
		co_return load_ok();
	}

	const WzString &filename = s.modelName;
	const auto texpageResult = co_await iV_GetTextureTask(controller, resolved.diffuseFile.c_str(), gfx_api::texture_type::game_texture);
	// MOD (17.11. 21:47): eine fehlerhafte Mod-Textur darf nicht das Laden der ganzen Karte abbrechen ("Failed to load level data or map")
	if (!(texpageResult.has_value() && texpageResult->has_value()))
	{
		debug(LOG_ERROR, "%s could not load tex page %s - model stays untextured", filename.toUtf8().c_str(), resolved.diffuseFile.c_str());
		co_return load_ok();
	}
	optional<size_t> texpage = texpageResult.value();
	optional<size_t> tcmaskpage;
	optional<size_t> normalpage;
	optional<size_t> specpage;

	if (resolved.tcmaskFile.has_value())
	{
		debug(LOG_TEXTURE, "Loading tcmask %s for %s", resolved.tcmaskFile->c_str(), filename.toUtf8().c_str());
		const auto tcmaskpageResult = co_await iV_GetTextureTask(controller, resolved.tcmaskFile->c_str(), gfx_api::texture_type::alpha_mask);
		if (tcmaskpageResult.has_value() && tcmaskpageResult->has_value()) { tcmaskpage = tcmaskpageResult.value(); }
		else { debug(LOG_ERROR, "%s could not load tcmask %s - drawn without team colour", filename.toUtf8().c_str(), resolved.tcmaskFile->c_str()); }   // MOD: nicht abbrechen
	}

	if (resolved.normalFile.has_value())
	{
		debug(LOG_TEXTURE, "Loading normal map %s for %s", resolved.normalFile->c_str(), filename.toUtf8().c_str());
		const auto normalpageResult = co_await iV_GetTextureTask(controller, resolved.normalFile->c_str(), gfx_api::texture_type::normal_map);
		if (normalpageResult.has_value() && normalpageResult->has_value()) { normalpage = normalpageResult.value(); }
		else { debug(LOG_ERROR, "%s could not load normal map %s - ignored", filename.toUtf8().c_str(), resolved.normalFile->c_str()); }   // MOD: nicht abbrechen
	}

	if (resolved.specularFile.has_value())
	{
		debug(LOG_TEXTURE, "Loading specular map %s for %s", resolved.specularFile->c_str(), filename.toUtf8().c_str());
		const auto specpageResult = co_await iV_GetTextureTask(controller, resolved.specularFile->c_str(), gfx_api::texture_type::specular_map);
		if (specpageResult.has_value() && specpageResult->has_value()) { specpage = specpageResult.value(); }
		else { debug(LOG_ERROR, "%s could not load specular map %s - ignored", filename.toUtf8().c_str(), resolved.specularFile->c_str()); }   // MOD: nicht abbrechen
	}

	optional<size_t> glowpage;
	if (resolved.glowFile.has_value())
	{
		const auto glowpageResult = co_await iV_GetTextureTask(controller, resolved.glowFile->c_str(), gfx_api::texture_type::game_texture);
		if (glowpageResult.has_value() && glowpageResult->has_value()) { glowpage = glowpageResult.value(); }
		else { debug(LOG_ERROR, "%s could not load glow map %s - ignored", filename.toUtf8().c_str(), resolved.glowFile->c_str()); }
	}

	imdAssignLoadedLevelTexturePages(output, texpage.value(), tcmaskpage, normalpage, specpage, glowpage);
	co_return load_ok();
}

/// MOD (23.11., Wunsch 17:56 "keine signifikante positive Aenderung bei den Ladezeiten"): Modell-Ebene, deren Texturseiten alle schon
/// geladen sind, sofort zuweisen - ohne die Lade-Koroutinen (je Ebene bis zu fuenf Koroutinen mit Verwaltung im Lade-Steuerwerk; bei
/// Tausenden Modell-Ebenen kostete das Sekunden, waehrend die eigentliche Texturarbeit nur ~0,25 s brauchte)
static bool imdTryAssignLoadedTexturesSync(const iIMDShape& s, size_t tilesetIdx, iIMDShapeTextures& output, bool &nothingToLoad)
{
	nothingToLoad = false;
	ImdResolvedLevelTextureFiles resolved;
	if (!imdResolveLevelTextureFiles(s, tilesetIdx, resolved)) { nothingToLoad = true; return true; }
	const optional<size_t> tex = iV_FindLoadedTexture(resolved.diffuseFile);
	if (!tex.has_value()) { return false; }
	optional<size_t> tc, nm, sp, gl;
	if (resolved.tcmaskFile.has_value()) { tc = iV_FindLoadedTexture(*resolved.tcmaskFile); if (!tc.has_value()) { return false; } }
	if (resolved.normalFile.has_value()) { nm = iV_FindLoadedTexture(*resolved.normalFile); if (!nm.has_value()) { return false; } }
	if (resolved.specularFile.has_value()) { sp = iV_FindLoadedTexture(*resolved.specularFile); if (!sp.has_value()) { return false; } }
	if (resolved.glowFile.has_value()) { gl = iV_FindLoadedTexture(*resolved.glowFile); if (!gl.has_value()) { return false; } }
	imdAssignLoadedLevelTexturePages(output, tex.value(), tc, nm, sp, gl);
	return true;
}

LoadingTask<> preloadAllModelTexturesTask(ResourceLoadingController& controller)
{
	modModelPrefetchEnd();   // (30.11.) the models of the level are loaded: stop reading ahead, note the order for the next load
	debug(LOG_INFO, "MOD-Ladezeit Modelle einlesen (seit dem letzten Bericht): %llu Modelle, %llu ms", static_cast<unsigned long long>(s_modModelLoads), static_cast<unsigned long long>(s_modModelLoadUs / 1000));
	s_modModelLoads = 0; s_modModelLoadUs = 0;
	gfx_api::modTexLoadStatsReset();   // MOD (20.11.): Ladezeit je Texturart messen (Bericht unten)
	const auto modT0 = std::chrono::steady_clock::now();
	size_t modModels = 0, modLevelsFast = 0, modLevelsSlow = 0, modYields = 0;
	{
		// MOD (22.11.): alle gleich benoetigten Texturseiten in Ladereihenfolge sammeln - Hilfsfaeden entpacken die PNGs im Voraus
		std::vector<std::pair<std::string, gfx_api::texture_type>> pages;
		for (auto& keyvaluepair : models)
		{
			for (iIMDShape *pShape = keyvaluepair.second->mutableDisplayModel(); pShape != nullptr; pShape = pShape->next.get())
			{
				ImdResolvedLevelTextureFiles r;
				if (pShape->m_textures->initialized || !imdResolveLevelTextureFiles(*pShape, currentTilesetIdx, r)) { continue; }
				pages.emplace_back(r.diffuseFile, gfx_api::texture_type::game_texture);
				if (r.tcmaskFile.has_value()) { pages.emplace_back(*r.tcmaskFile, gfx_api::texture_type::alpha_mask); }
				if (r.normalFile.has_value()) { pages.emplace_back(*r.normalFile, gfx_api::texture_type::normal_map); }
				if (r.specularFile.has_value()) { pages.emplace_back(*r.specularFile, gfx_api::texture_type::specular_map); }
			}
		}
		iV_PrefetchTexturePages(pages);
	}
	const auto modTPrefetch = std::chrono::steady_clock::now();
	struct ModPrefetchGuard { ~ModPrefetchGuard() { iV_PrefetchTexturePagesEnd(); } } modPrefetchGuard;   // auch bei Abbruch
	auto modLastYield = std::chrono::steady_clock::now();
	for (auto& keyvaluepair : models)
	{
		iIMDBaseShape& baseModel = *keyvaluepair.second.get();
		++modModels;
		for (iIMDShape *pDisplayShape = baseModel.mutableDisplayModel(); pDisplayShape != nullptr; pDisplayShape = pDisplayShape->next.get())
		{
			if (pDisplayShape->m_textures->initialized)
			{
				continue;
			}

			bool nothing = false;
			if (imdTryAssignLoadedTexturesSync(*pDisplayShape, currentTilesetIdx, *pDisplayShape->m_textures, nothing))
			{
				pDisplayShape->m_textures->initialized = true;
				++modLevelsFast;
				continue;
			}
			++modLevelsSlow;
			if (!(co_await imdLoadLevelTexturesTask(controller, *pDisplayShape, currentTilesetIdx, *pDisplayShape->m_textures)))
			{
				++modelTextureLoadingFailures;
				continue;
			}
			pDisplayShape->m_textures->initialized = true;
		}

		// (23.11.) nicht nach jedem Modell abgeben, sondern alle 30 ms (der Ladebildschirm bleibt fluessig)
		const auto now = std::chrono::steady_clock::now();
		if (now - modLastYield > std::chrono::milliseconds(30))
		{
			co_await controller.yieldFrame();
			++modYields;
			modLastYield = std::chrono::steady_clock::now();
		}
	}
	{
		const auto ms = [](std::chrono::steady_clock::duration d) { return static_cast<unsigned>(std::chrono::duration_cast<std::chrono::milliseconds>(d).count()); };
		debug(LOG_INFO, "MOD-Ladezeit Modell-Texturen Ablauf: Sammeln %u ms, Schleife %u ms | Modelle %zu, Ebenen sofort %zu, Ebenen geladen %zu, Abgaben %zu",
		      ms(modTPrefetch - modT0), ms(std::chrono::steady_clock::now() - modTPrefetch), modModels, modLevelsFast, modLevelsSlow, modYields);
	}

	iV_PrefetchTexturePagesEnd();
	{
		// MOD (20.11.): Bericht "wo bleibt die Zeit" - je Texturart Anzahl, Megapixel und ms fuer Dekodieren / Vorbereiten / Hochladen /
		// Mipmaps rechnen / Mipmaps hochladen (nur neu geladene Texturen; schon geladene kosten nichts)
		static const char *const NAMES[6] = { "Oberflaeche", "Farbe", "Maske", "Normalen", "Glanz", "Hoehe" };
		std::string rep;
		uint64_t sum = 0;
		for (size_t t = 0; t < 6; ++t)
		{
			const gfx_api::ModTexLoadStats &st = gfx_api::modTexLoadStats()[t];
			if (st.count == 0) { continue; }
			const uint64_t all = st.decodeUs + st.prepUs + st.upload0Us + st.mipResizeUs + st.mipUploadUs;
			sum += all;
			rep += astringf(" | %s %u (%.1f MPix): %u ms = PNG %u + Vorb. %u + Hochl. %u + Mip %u + Mip-Hochl. %u", NAMES[t], st.count,
			                static_cast<double>(st.pixels) / 1e6, static_cast<unsigned>(all / 1000), static_cast<unsigned>(st.decodeUs / 1000),
			                static_cast<unsigned>(st.prepUs / 1000), static_cast<unsigned>(st.upload0Us / 1000), static_cast<unsigned>(st.mipResizeUs / 1000),
			                static_cast<unsigned>(st.mipUploadUs / 1000));
		}
		debug(LOG_INFO, "MOD-Ladezeit Modell-Texturen: zusammen %u ms%s", static_cast<unsigned>(sum / 1000), rep.c_str());
	}

	if (modelTextureLoadingFailures > 0)
	{
		co_return load_fail();
	}

	co_return load_ok();
}

// performance hack (30.11.: one set per thread - models are also read on the prefetch threads, see modModelPrefetch)
static thread_local std::vector<gfx_api::gfxFloat> vertices;
static thread_local std::vector<gfx_api::gfxFloat> normals;
static thread_local std::vector<gfx_api::gfxFloat> texcoords; // texcoords + texAnim
static thread_local std::vector<gfx_api::gfxFloat> tangents;
static thread_local std::vector<uint16_t> indices; // size is npolys * 3 * numFrames
static thread_local uint16_t vertexCount = 0;

// MOD (Engine-Umbau Runde 2, Tempo): Eckpunkte zusammenlegen ueber eine Hash-Tabelle statt jeden neuen Punkt mit allen bisherigen
// zu vergleichen (das war quadratisch: ein Drittel der ganzen Ladezeit). Gleiches Ergebnis wie vorher: derselbe Punkt bekommt den
// ersten (kleinsten) passenden Index; -0.0 und 0.0 gelten wie beim Vergleich mit == als gleich, Punkte mit NaN werden nie zusammengelegt.
namespace
{
struct WeldKey
{
	std::array<uint32_t, 10> v;
	bool operator==(const WeldKey &o) const { return v == o.v; }
};
struct WeldKeyHash
{
	size_t operator()(const WeldKey &k) const
	{
		uint64_t h = 1469598103934665603ull;   // FNV-1a ueber die zehn Werte
		for (uint32_t x : k.v) { h = (h ^ x) * 1099511628211ull; }
		return static_cast<size_t>(h ^ (h >> 29));
	}
};
thread_local std::unordered_map<WeldKey, uint16_t, WeldKeyHash> s_weldIndex;

/// false, wenn ein Wert NaN ist (dann gibt es keinen gleichen Punkt)
inline bool makeWeldKey(WeldKey &k, const float (&f)[10])
{
	for (size_t n = 0; n < 10; ++n)
	{
		float x = f[n];
		if (x != x) { return false; }
		if (x == 0.f) { x = 0.f; }   // -0.0 -> 0.0
		uint32_t bits;
		memcpy(&bits, &x, sizeof(bits));
		k.v[n] = bits;
	}
	return true;
}
}

static bool ReadNormals(const char **ppFileData, const char *FileDataEnd, std::vector<Vector3f> &pie_level_normals, uint32_t num_normal_lines)
{
	const char *pFileData = *ppFileData;
	IMD_Line lineToProcess;
	lineToProcess.pNextLineBegin = pFileData;
	Vector3f *pNormals = nullptr;
	const char *pRestOfLine = nullptr;

	for (size_t normalLine = 0; normalLine < num_normal_lines; ++normalLine)
	{
		if (!_imd_get_next_line(pFileData, FileDataEnd, lineToProcess))
		{
			// no more lines
			debug(LOG_ERROR, "File corrupt - could not read normals (EOF)");
			return false;
		}
		pNormals = &pie_level_normals[normalLine * 3];
		pRestOfLine = lineToProcess.lineContents.c_str();
		for (size_t i = 0; i < 3; ++i)
		{
			if (!modReadFloat(pRestOfLine, pNormals[i].x) || !modReadFloat(pRestOfLine, pNormals[i].y) || !modReadFloat(pRestOfLine, pNormals[i].z))
			{
				debug(LOG_ERROR, "File corrupt - could not read normal(%zu) from normals line: %zu", i, normalLine);
				return false;
			}
		}
		pFileData = lineToProcess.pNextLineBegin;
	}

	*ppFileData = pFileData;

	return true;
}

static bool _imd_load_normals(const char **ppFileData, const char *FileDataEnd, std::vector<Vector3f> &pie_level_normals, uint32_t num_normal_lines)
{
   ASSERT_OR_RETURN(false, num_normal_lines <= MAX_PIE_POLYGONS, "'NORMALS' directive count (%" PRIu32") exceeds maximum supported (%" PRIu32")", num_normal_lines, MAX_PIE_POLYGONS);

   // We only support triangles!
   pie_level_normals.resize(static_cast<size_t>(num_normal_lines) * 3);

   if (ReadNormals(ppFileData, FileDataEnd, pie_level_normals, num_normal_lines) == false)
   {
	   pie_level_normals.clear();
	   return false;
   }

   return true;
}

static inline uint16_t addVertex(iIMDShape &s, size_t i, const iIMDPoly *p, size_t polyIdx, std::vector<Vector3f> &pie_level_normals, bool weld)
{
	const Vector3f* normal;
	bool lookup = false;

 	// Do not weld for for models with normals, those are presumed to be correct. Otherwise, it will break tangents
 	// (MOD: also not for models without file normals that have a normal map - they get tangents too, see _imd_load_level)
 	if (pie_level_normals.empty())
 	{
		normal = &p->normal;
		lookup = weld;
	}
	else if (polyIdx * 3 + i < pie_level_normals.size())
	{
		normal = &pie_level_normals[polyIdx * 3 + i];
	}
	else
	{
		normal = &p->normal;   // MOD: Zusatz-Dreieck aus einem Vieleck (keine eigene Normale in der Datei)
	}

	const Vector3f &pt = s.points[p->pindex[i]];
	// lookup ist je Ebene fest: ohne Zusammenlegen braucht es weder Schluessel noch Tabelle
	WeldKey key{};
	bool keyOk = false;
	if (lookup)
	{
		const float f[10] = {p->texCoord[i].x, p->texCoord[i].y, p->texAnim.x, p->texAnim.y, pt.x, pt.y, pt.z, normal->x, normal->y, normal->z};
		keyOk = makeWeldKey(key, f);
	}
	if (keyOk)
	{
		// See if we already have this defined, if so, return reference to it.
		auto it = s_weldIndex.find(key);
		if (it != s_weldIndex.end()) { return it->second; }
	}

	// We don't have it, add it.
	normals.emplace_back(normal->x);
 	normals.emplace_back(normal->y);
 	normals.emplace_back(normal->z);
	texcoords.emplace_back(p->texCoord[i].x);
	texcoords.emplace_back(p->texCoord[i].y);
	texcoords.emplace_back(p->texAnim.x);
	texcoords.emplace_back(p->texAnim.y);
	vertices.emplace_back(pt.x);
	vertices.emplace_back(pt.y);
	vertices.emplace_back(pt.z);
	if (keyOk) { s_weldIndex.emplace(key, vertexCount); }   // der erste Punkt mit diesen Werten behaelt seinen Index
	vertexCount++;

	return vertexCount - 1;
}

// MikkTSpace tangent generation
//
// MikkTSpace is the reference implementation used by Blender, Substance, xNormal,
// and Marmoset, so tangent frames now agree between the tools that bake normal
// maps and the engine that renders them.
//
// WZ texture coordinates have V pointing DOWN the image (PNGs are uploaded
// without a vertical flip - see png_util_*.cpp), while MikkTSpace assumes the
// standard convention. We therefore hand it V-flipped coordinates below. T is
// unaffected by that flip, and B = dP/dv changes sign, which reproduces exactly
// the -dP/dv bitangent the shaders need for ordinary OpenGL-convention
// ("green up") normal maps. Doing it this way keeps the standard convention
// end-to-end and lets the shader use the plain
//     bitangent = w * cross(normal, tangent)
// reconstruction, with w taken straight from MikkTSpace's fSign.

static inline size_t mikkVertexIndex(int iFace, int iVert)
{
	return static_cast<size_t>(indices[static_cast<size_t>(iFace) * 3 + static_cast<size_t>(iVert)]);
}

static int mikkGetNumFaces(const SMikkTSpaceContext *)
{
	return static_cast<int>(indices.size() / 3);
}

static int mikkGetNumVerticesOfFace(const SMikkTSpaceContext *, const int)
{
	return 3; // the loader triangulates on read
}

static void mikkGetPosition(const SMikkTSpaceContext *, float fvPosOut[], const int iFace, const int iVert)
{
	const size_t i = mikkVertexIndex(iFace, iVert);
	fvPosOut[0] = vertices[i * 3 + 0];
	fvPosOut[1] = vertices[i * 3 + 1];
	fvPosOut[2] = vertices[i * 3 + 2];
}

static void mikkGetNormal(const SMikkTSpaceContext *, float fvNormOut[], const int iFace, const int iVert)
{
	const size_t i = mikkVertexIndex(iFace, iVert);
	fvNormOut[0] = normals[i * 3 + 0];
	fvNormOut[1] = normals[i * 3 + 1];
	fvNormOut[2] = normals[i * 3 + 2];
}

static void mikkGetTexCoord(const SMikkTSpaceContext *, float fvTexcOut[], const int iFace, const int iVert)
{
	const size_t i = mikkVertexIndex(iFace, iVert);
	fvTexcOut[0] = texcoords[i * 4 + 0];
	fvTexcOut[1] = 1.f - texcoords[i * 4 + 1]; // V flip - see the note above
}

static void mikkSetTSpaceBasic(const SMikkTSpaceContext *, const float fvTangent[], const float fSign, const int iFace, const int iVert)
{
	const size_t i = mikkVertexIndex(iFace, iVert);
	tangents[i * 4 + 0] = fvTangent[0];
	tangents[i * 4 + 1] = fvTangent[1];
	tangents[i * 4 + 2] = fvTangent[2];
	tangents[i * 4 + 3] = fSign;
}

// Returns false if tangents could not be generated, in which case the caller
// should not upload a tangent buffer (the model then renders without them)
// MOD (Engine-Umbau Runde 5, Tempo): Zwischenspeicher fuer Tangenten (MikkTSpace). Das Berechnen der Tangenten grosser Modelle war nach
// dem Einlesen der groesste Posten beim Laden der Werte (gut 13 % der Startzeit). Ergebnis je Modell-Ebene unter cache/modtan/,
// Schluessel = Pruefsumme ueber Eckpunkte, Normalen, Texturkoordinaten und Indizes (genau die Eingaben von MikkTSpace) - aendert sich
// das Modell, gibt es einen neuen Eintrag. Kleine Modelle rechnen weiter direkt (schneller als eine Datei zu oeffnen). Jeder Fehler
// heisst "neu rechnen"; geschrieben wird unter einem Zwischennamen.
namespace
{
constexpr uint32_t MOD_TANCACHE_VERSION = 1;
constexpr char MOD_TANCACHE_MAGIC[8] = {'W', 'Z', 'T', 'A', 'N', 'G', 'C', 'H'};
constexpr uint16_t MOD_TANCACHE_MIN_VERTICES = 400;

template<typename T>
void modTanMix(uint64_t &h, const std::vector<T> &v)
{
	auto mix = [&h](uint64_t w) { h ^= w; h *= 1099511628211ull; h ^= h >> 31; };
	const unsigned char *p = reinterpret_cast<const unsigned char *>(v.data());
	const size_t size = v.size() * sizeof(T);
	size_t i = 0;
	for (; i + 8 <= size; i += 8) { uint64_t w; memcpy(&w, p + i, 8); mix(w); }
	uint64_t tail = 0;
	for (size_t k = 0; i < size; ++i, ++k) { tail |= static_cast<uint64_t>(p[i]) << (8 * k); }
	mix(tail);
	mix(static_cast<uint64_t>(size));
}

std::filesystem::path modTanCacheDir()
{
	const char *wd = PHYSFS_getWriteDir();
	if (wd == nullptr || *wd == '\0') { return {}; }
	const std::string s = std::string(wd) + "/cache/modtan";
	return std::filesystem::path(std::u8string(reinterpret_cast<const char8_t *>(s.data()), s.size()));
}

std::filesystem::path modTanCachePath(uint64_t key)
{
	const std::filesystem::path dir = modTanCacheDir();
	if (dir.empty()) { return {}; }
	char name[32];
	snprintf(name, sizeof(name), "%016llx.bin", static_cast<unsigned long long>(key));
	return dir / name;
}

/// einmal je Programmlauf: mehr als 256 MB -> die am laengsten nicht benutzten Eintraege loeschen (bis unter 128 MB)
void modTanCacheTrimOnce()
{
	static std::once_flag s_once;
	std::call_once(s_once, [] {
		const std::filesystem::path dir = modTanCacheDir();
		std::error_code ec;
		if (dir.empty() || !std::filesystem::is_directory(dir, ec)) { return; }
		struct E { std::filesystem::path p; std::filesystem::file_time_type t; uintmax_t size; };
		std::vector<E> all;
		uintmax_t total = 0;
		for (const auto &de : std::filesystem::directory_iterator(dir, ec))
		{
			std::error_code e2;
			if (!de.is_regular_file(e2)) { continue; }
			const uintmax_t sz = de.file_size(e2);
			if (e2) { continue; }
			if (de.path().filename().string().find(".tmp") != std::string::npos) { std::filesystem::remove(de.path(), e2); continue; }
			all.push_back({de.path(), de.last_write_time(e2), sz});
			total += sz;
		}
		constexpr uintmax_t LIMIT = 256ull << 20, TARGET = 128ull << 20;
		if (total <= LIMIT) { return; }
		std::sort(all.begin(), all.end(), [](const E &a, const E &b) { return a.t < b.t; });
		for (const E &e : all)
		{
			if (total <= TARGET) { break; }
			std::error_code e2;
			if (std::filesystem::remove(e.p, e2)) { total -= e.size; }
		}
	});
}

bool modTanCacheRead(uint64_t key, std::vector<gfx_api::gfxFloat> &out)
{
	modTanCacheTrimOnce();
	const std::filesystem::path path = modTanCachePath(key);
	if (path.empty()) { return false; }
	std::ifstream in(path, std::ios::binary);
	if (!in) { return false; }
	char magic[8];
	uint32_t ver = 0;
	uint64_t k = 0, n = 0;
	in.read(magic, 8);
	in.read(reinterpret_cast<char *>(&ver), 4);
	in.read(reinterpret_cast<char *>(&k), 8);
	in.read(reinterpret_cast<char *>(&n), 8);
	if (!in || memcmp(magic, MOD_TANCACHE_MAGIC, 8) != 0 || ver != MOD_TANCACHE_VERSION || k != key || n != out.size()) { return false; }
	in.read(reinterpret_cast<char *>(out.data()), static_cast<std::streamsize>(out.size() * sizeof(gfx_api::gfxFloat)));
	if (!in) { return false; }
	in.close();
	std::error_code ec;
	std::filesystem::last_write_time(path, std::filesystem::file_time_type::clock::now(), ec);   // fuer das Aufraeumen: zuletzt benutzt
	return true;
}

void modTanCacheWrite(uint64_t key, const std::vector<gfx_api::gfxFloat> &t)
{
	const std::filesystem::path path = modTanCachePath(key);
	if (path.empty()) { return; }
	std::error_code ec;
	std::filesystem::create_directories(path.parent_path(), ec);
	std::filesystem::path tmp = path;
	tmp += "." + std::to_string(std::hash<std::thread::id>{}(std::this_thread::get_id())) + ".tmp";   // (30.11.) several threads may write
	{
		std::ofstream o(tmp, std::ios::binary | std::ios::trunc);
		if (!o) { return; }
		const uint32_t ver = MOD_TANCACHE_VERSION;
		const uint64_t n = t.size();
		o.write(MOD_TANCACHE_MAGIC, 8);
		o.write(reinterpret_cast<const char *>(&ver), 4);
		o.write(reinterpret_cast<const char *>(&key), 8);
		o.write(reinterpret_cast<const char *>(&n), 8);
		o.write(reinterpret_cast<const char *>(t.data()), static_cast<std::streamsize>(t.size() * sizeof(gfx_api::gfxFloat)));
		if (!o) { o.close(); std::filesystem::remove(tmp, ec); return; }
	}
	std::filesystem::rename(tmp, path, ec);
	if (ec) { std::filesystem::remove(tmp, ec); }
}
}

static bool generateTangents()
{
	if (indices.empty() || vertexCount == 0)
	{
		return false;
	}

	// MikkTSpace returns its results UNINDEXED, and explicitly warns that
	// writing them through a pre-existing index list is wrong when that list
	// merges vertices. It is safe here only because addVertex() disables
	// welding whenever file normals are present, which is exactly the condition
	// under which tangents are generated - so `indices` is the identity
	// permutation and each (face, corner) maps to its own unique vertex.
	// Check it rather than trust it, so that enabling welding later fails
	// loudly (instead of producing quietly wrong tangent frames).
	ASSERT_OR_RETURN(false, indices.size() == static_cast<size_t>(vertexCount),
	                 "Tangent generation requires unwelded vertices (%zu indices, %u vertices)",
	                 indices.size(), static_cast<unsigned>(vertexCount));

	SMikkTSpaceInterface mikkInterface = {};
	mikkInterface.m_getNumFaces = mikkGetNumFaces;
	mikkInterface.m_getNumVerticesOfFace = mikkGetNumVerticesOfFace;
	mikkInterface.m_getPosition = mikkGetPosition;
	mikkInterface.m_getNormal = mikkGetNormal;
	mikkInterface.m_getTexCoord = mikkGetTexCoord;
	mikkInterface.m_setTSpaceBasic = mikkSetTSpaceBasic;

	SMikkTSpaceContext mikkContext = {};
	mikkContext.m_pInterface = &mikkInterface;
	mikkContext.m_pUserData = nullptr;

	// Degenerate triangles (zero area, or collapsed UVs) are handled internally:
	// their vertices inherit the tangent space of neighbouring good triangles.
	// (This is why no explicit guard against a zero UV determinant is needed here.)
	if (!genTangSpaceDefault(&mikkContext))
	{
		debug(LOG_WARNING, "MikkTSpace tangent generation failed");
		return false;
	}

	return true;
}

/*!
 * Load shape levels recursively
 * \param ppFileData Pointer to the data (usually read from a file)
 * \param FileDataEnd ???
 * \param nlevels Number of levels to load
 * \return pointer to iFSDShape structure (or NULL on error)
 * \pre ppFileData loaded
 * \post s allocated
 */
/// the level's GPU buffers (what _imd_load_level always did at its end)
static void modUploadLevelBuffers(iIMDShape &s, const WzString &filename, const std::string &key, bool tangentsOk,
	const std::vector<gfx_api::gfxFloat> &levelTangents, const std::vector<gfx_api::gfxFloat> &levelVertices, const std::vector<gfx_api::gfxFloat> &levelNormals,
	const std::vector<uint16_t> &levelIndices, const std::vector<gfx_api::gfxFloat> &levelTexcoords)
{
	if (tangentsOk)
	{
		if (!s.buffers[VBO_TANGENT])
			s.buffers[VBO_TANGENT] = gfx_api::context::get().create_buffer_object(gfx_api::buffer::usage::vertex_buffer, gfx_api::context::buffer_storage_hint::static_draw, "tangent buffer");
		s.buffers[VBO_TANGENT]->upload(levelTangents.size() * sizeof(gfx_api::gfxFloat), levelTangents.data());
	}

	if (!s.buffers[VBO_VERTEX])
		s.buffers[VBO_VERTEX] = gfx_api::context::get().create_buffer_object(gfx_api::buffer::usage::vertex_buffer, gfx_api::context::buffer_storage_hint::static_draw, "vertex buffer");
	if (levelVertices.empty())
	{
		debug(LOG_ERROR, "_imd_load_level: file corrupt? - no vertices?: %s (key: %s)", filename.toUtf8().c_str(), key.c_str());
	}
	s.buffers[VBO_VERTEX]->upload(levelVertices.size() * sizeof(gfx_api::gfxFloat), levelVertices.data());

	if (!s.buffers[VBO_NORMAL])
		s.buffers[VBO_NORMAL] = gfx_api::context::get().create_buffer_object(gfx_api::buffer::usage::vertex_buffer, gfx_api::context::buffer_storage_hint::static_draw, "normals buffer");
	if (levelNormals.empty())
	{
		debug(LOG_ERROR, "_imd_load_level: file corrupt? - no normals?: %s (key: %s)", filename.toUtf8().c_str(), key.c_str());
	}
	s.buffers[VBO_NORMAL]->upload(levelNormals.size() * sizeof(gfx_api::gfxFloat), levelNormals.data());

	if (!s.buffers[VBO_INDEX])
		s.buffers[VBO_INDEX] = gfx_api::context::get().create_buffer_object(gfx_api::buffer::usage::index_buffer, gfx_api::context::buffer_storage_hint::static_draw, "index buffer");
	if (levelIndices.empty())
	{
		debug(LOG_ERROR, "_imd_load_level: file corrupt? - no indices?: %s (key: %s)", filename.toUtf8().c_str(), key.c_str());
	}
	s.buffers[VBO_INDEX]->upload(levelIndices.size() * sizeof(uint16_t), levelIndices.data());

	if (!s.buffers[VBO_TEXCOORD])
		s.buffers[VBO_TEXCOORD] = gfx_api::context::get().create_buffer_object(gfx_api::buffer::usage::vertex_buffer, gfx_api::context::buffer_storage_hint::static_draw, "tex coords buffer");
	if (levelTexcoords.empty())
	{
		debug(LOG_ERROR, "_imd_load_level: file corrupt? - no texcoords?: %s (key: %s)", filename.toUtf8().c_str(), key.c_str());
	}
	s.buffers[VBO_TEXCOORD]->upload(levelTexcoords.size() * sizeof(gfx_api::gfxFloat), levelTexcoords.data());
}

// MOD (12.12., weg vom PIE-Format): was aus den eingelesenen Daten einer Ebene wird (Pruefungen, GPU-Puffer, Flags, Texturen) - gemeinsam
// fuer PIE und GLB
static void imdBuildLevel(iIMDShape &s, std::vector<Vector3f> &pie_level_normals, const LevelSettings &levelSettings, const LevelSettings &globalLevelSettings,
                          const WzString &filename, const std::string &key, bool skipGPUData)
{
	// Sanity checks
 	if (!pie_level_normals.empty())
 	{
 		if (s.polys.size() * 3 != pie_level_normals.size())
 		{
 			debug(LOG_ERROR, "imd[_load_level] = got %zu polys, but there are only %zu normals! Discarding normals...",
 			      s.polys.size(), pie_level_normals.size());
 			// This will force usage of calculated normals in addVertex
 			pie_level_normals.clear();
 		}
 	}
	if (!s.altShadowPoints.empty())
	{
		if (!s.altShadowPolys.empty())
		{
			s.pShadowPoints = &s.altShadowPoints;
			s.pShadowPolys = &s.altShadowPolys;
		}
		else
		{
			debug(LOG_ERROR, "imd[_load_level] = %zu SHADOWPOINTS specified, but there are no SHADOWPOLYGONS! Discarding shadow points...",
				  s.altShadowPoints.size());
			s.altShadowPoints.clear();
			s.altShadowPolys.clear();
		}
	}
	else
	{
		s.altShadowPoints.clear();
		s.altShadowPolys.clear();
	}

	// FINALLY, massage the data into what can stream directly to GPU buffers
	if (!skipGPUData)
	{
		// MOD (20.11., Glanz-/Normalenkarten fuer Gebaeude und Waffen): Modelle OHNE eigene Normalen in der Datei, aber MIT
		// Normalenkarte bekamen bisher keine Tangenten - der Shader liest die Karte dann als Objektraum-Karte (wzDecodeNormalMap),
		// eine Tangentenraum-Karte (fast ueberall 128/128/255) wird so zu "alle Flaechen zeigen nach oben": Waende so hell wie
		// Daecher, Glanz an falschen Stellen. Hier bekommen auch solche Modelle Tangenten: Flaechennormalen je Dreieck (wie bisher
		// beleuchtet), Ecken dafuer nicht zusammengelegt (MikkTSpace verlangt das, siehe generateTangents()). Das Grundspiel hat
		// keine Objektraum-Karten (alle Modelle mit NORMALMAP haben dort NORMALS).
		bool modTangentsWithoutNormals = false;
		if (pie_level_normals.empty() && s.polys.size() * 3 < static_cast<size_t>(UINT16_MAX))
		{
			for (size_t t = 0; t < levelSettings.tilesetTextureFiles.size() && !modTangentsWithoutNormals; ++t)
			{
				modTangentsWithoutNormals = !_imd_get_level_tileset_texture_file("NORMALMAP", levelSettings.tilesetTextureFiles[t], globalLevelSettings.tilesetTextureFiles[t]).empty();
			}
		}
		// (Runde 2) Zusammenlegen ueber die Hash-Tabelle kostet nichts mehr - auch grosse Modelle werden zusammengelegt (weniger Eckpunkte)
		const bool weldVertices = pie_level_normals.empty() && !modTangentsWithoutNormals;

		vertexCount = 0;
		s_weldIndex.clear();
		if (weldVertices) { s_weldIndex.reserve(s.polys.size() * 3); }
		// Go through all polygons for each frame
		for (size_t npol = 0; npol < s.polys.size(); ++npol)
		{
			const iIMDPoly& p = s.polys[npol];
			// Do we already have the vertex data for this polygon?
			indices.emplace_back(addVertex(s, 0, &p, npol, pie_level_normals, weldVertices));
			indices.emplace_back(addVertex(s, 1, &p, npol, pie_level_normals, weldVertices));
			indices.emplace_back(addVertex(s, 2, &p, npol, pie_level_normals, weldVertices));
		}

		s.vertexCount = vertexCount;
		bool levelTangentsOk = false;

		// Tangents are optional, only if normals were loaded and passed sanity check above (MOD: or the level has a normal map)
		if (!pie_level_normals.empty() || modTangentsWithoutNormals)
		{
			tangents.clear();
			tangents.resize(static_cast<size_t>(vertexCount) * 4, 0.f);

			// MOD (Runde 5): grosse Modelle aus dem Tangenten-Zwischenspeicher
			const bool modTanCacheable = vertexCount >= MOD_TANCACHE_MIN_VERTICES && indices.size() == static_cast<size_t>(vertexCount);
			uint64_t modTanKey = 1469598103934665603ull ^ (static_cast<uint64_t>(MOD_TANCACHE_VERSION) << 32);
			if (modTanCacheable)
			{
				modTanMix(modTanKey, vertices); modTanMix(modTanKey, normals); modTanMix(modTanKey, texcoords); modTanMix(modTanKey, indices);
			}
			bool haveTangents = modTanCacheable && modTanCacheRead(modTanKey, tangents);
			if (!haveTangents)
			{
				haveTangents = generateTangents();
				if (haveTangents && modTanCacheable) { modTanCacheWrite(modTanKey, tangents); }
			}

			levelTangentsOk = haveTangents && !tangents.empty();
		}

		if (t_modelPendingGpu != nullptr)
		{
			// (30.11.) read on a prefetch thread: the buffers are made on the main thread (modUploadLevelBuffers)
			ModLevelGpuData g;
			g.tangentsOk = levelTangentsOk;
			if (levelTangentsOk) { g.tangents = tangents; }
			g.vertices = vertices;
			g.normals = normals;
			g.indices = indices;
			g.texcoords = texcoords;
			t_modelPendingGpu->push_back(std::move(g));
		}
		else
		{
			modUploadLevelBuffers(s, filename, key, levelTangentsOk, tangents, vertices, normals, indices, texcoords);
		}
	}

	indices.resize(0);
	vertices.resize(0);
	texcoords.resize(0);
	normals.resize(0);
	tangents.resize(0);

	// decide which flags to use (local level override or global)
	unsigned int flags = (levelSettings.imd_flags.has_value() ? levelSettings.imd_flags.value() : globalLevelSettings.imd_flags.value_or(0));
	s.flags = flags;

	// default for interpolation is on
	s.interpolate = (levelSettings.interpolate.has_value() ? levelSettings.interpolate.value() : globalLevelSettings.interpolate.value_or(true));

	_imd_determine_tileset_texture_files(s, globalLevelSettings, levelSettings);
}

static_assert(PATH_MAX >= 255, "PATH_MAX is insufficient!");
static std::unique_ptr<iIMDShape> _imd_load_level(const WzString &filename, const char **ppFileData, const char *FileDataEnd, int pieVersion, uint32_t level, const LevelSettings &globalLevelSettings, bool skipGPUData, bool skipDuplicateLoadChecks)
{
	const char *pFileData = *ppFileData;
	char buffer[PATH_MAX] = {'\0'}; uint32_t value = 0;
	int cnt = 0, scanResult = 0;

	// insert model
	std::string key = filename.toStdString();
	if (level > 0)
	{
		key += "_" + std::to_string(level);
	}
	if (!skipDuplicateLoadChecks)
	{
		ASSERT(models.count(key) == 0, "Duplicate model load for %s!", key.c_str());
	}
	auto pAllocatedShape = std::make_unique<iIMDShape>();
	iIMDShape &s = *pAllocatedShape;
	s.modelName = WzString::fromUtf8(key);
	s.modelLevel = level;
	s.pShadowPoints = &s.points;
	s.pShadowPolys = &s.polys;

	LevelSettings levelSettings;
	// MOD (23.11. 03:40): Ebenen-Einstellungen (TYPE/TEXTURE/... direkt nach LEVEL) auch in PIE 2/3 lesen statt das Modell zu verwerfen
	// (Leucht-Ebenen in PIE-3-Modellen liessen sonst ganze Partien scheitern: "Unsuccessful loading level")
	bool modLevelSettingsInOldPie = false;
	if (pieVersion < PIE_VER_4)
	{
		const char *peek = pFileData;
		IMD_Line peekLine;
		char peekCmd[64] = {'\0'};
		if (_imd_get_next_line(peek, FileDataEnd, peekLine) && sscanf(peekLine.lineContents.c_str(), "%63s", peekCmd) == 1)
		{
			modLevelSettingsInOldPie = strcmp(peekCmd, "TYPE") == 0 || strcmp(peekCmd, "TEXTURE") == 0 || strcmp(peekCmd, "INTERPOLATE") == 0
			                        || strcmp(peekCmd, "NORMALMAP") == 0 || strcmp(peekCmd, "SPECULARMAP") == 0 || strcmp(peekCmd, "TCMASK") == 0;
		}
	}
	if (modLevelSettingsInOldPie)
	{
		if (!_imd_load_level_settings(filename, &pFileData, FileDataEnd, PIE_VER_4, false, levelSettings))
		{
			debug(LOG_ERROR, "%s: Failed to load level settings (level: %" PRIu32 ")", filename.toUtf8().c_str(), level);
			return nullptr;
		}
	}
	else if (pieVersion >= PIE_VER_4)
	{
		// While level settings are supported at the global level, each level can also specify its own settings overrides (as of WZ 4.4+) which take precedence
		if (!_imd_load_level_settings(filename, &pFileData, FileDataEnd, pieVersion, false, levelSettings))
		{
			debug(LOG_ERROR, "%s: Failed to load level settings (level: %" PRIu32 ")", filename.toUtf8().c_str(), level);
			return nullptr;
		}
	}

	IMD_Line lineToProcess;
	lineToProcess.pNextLineBegin = pFileData;

	auto getNextPossibleIgnoredCommand = [&]() -> bool {
		pFileData = lineToProcess.pNextLineBegin;
		if (!_imd_get_next_line(pFileData, FileDataEnd, lineToProcess))
		{
			// no more lines
			return false;
		}
		scanResult = sscanf(lineToProcess.lineContents.c_str(), "%255s %n", buffer, &cnt);
		if (scanResult != 1)
		{
			return false;
		}
		return true;
	};

	auto getNextPossibleCommandLine = [&]() -> bool {
		pFileData = lineToProcess.pNextLineBegin;
		if (!_imd_get_next_line(pFileData, FileDataEnd, lineToProcess))
		{
			// no more lines
			return false;
		}
		scanResult = sscanf(lineToProcess.lineContents.c_str(), "%255s %" PRIu32 "%n", buffer, &value, &cnt);
		if (scanResult != 2)
		{
			return false;
		}
		return true;
	};

	getNextPossibleIgnoredCommand();
	ASSERT_OR_RETURN(nullptr, scanResult == 1, "Bad directive following LEVEL");

	// Optionally load and ignore deprecated MATERIALS directive
	if (strcmp(buffer, "MATERIALS") == 0)
	{
		debug(LOG_WARNING, "MATERIALS directive no longer supported!");
		if (!getNextPossibleIgnoredCommand())
		{
			debug(LOG_ERROR, "_imd_load_level(1a): file corrupt: %s", filename.toUtf8().c_str());
			return nullptr;
		}
	}
	if (strcmp(buffer, "SHADERS") == 0)
	{
		debug(LOG_WARNING, "SHADERS directive no longer supported!");
		if (!getNextPossibleIgnoredCommand())
		{
			debug(LOG_ERROR, "_imd_load_level(1b): file corrupt: %s", filename.toUtf8().c_str());
			return nullptr;
		}
	}

	lineToProcess.pNextLineBegin = pFileData; // re-process the directive
	if (!getNextPossibleCommandLine())
	{
		debug(LOG_ERROR, "_imd_load_level(2): file corrupt: %s", filename.toUtf8().c_str());
		return nullptr;
	}

	// load points
	ASSERT_OR_RETURN(nullptr, strcmp(buffer, "POINTS") == 0, "Expecting 'POINTS' directive, got: %s", buffer);
	uint32_t npoints = value;
	if (!_imd_load_points(&lineToProcess.pNextLineBegin, FileDataEnd, s, npoints))
	{
		debug(LOG_ERROR, "_imd_load_level(2a): file corrupt: %s", filename.toUtf8().c_str());
		return nullptr;
	}

	if (!getNextPossibleCommandLine())
	{
		debug(LOG_ERROR, "_imd_load_level(3): file corrupt: %s", filename.toUtf8().c_str());
		return nullptr;
	}

	uint32_t npolys = value;
	std::vector<Vector3f> pie_level_normals;

	// It could be optional normals directive
 	if (strcmp(buffer, "NORMALS") == 0)
 	{
		if (!_imd_load_normals(&lineToProcess.pNextLineBegin, FileDataEnd, pie_level_normals, npolys))
		{
			debug(LOG_ERROR, "_imd_load_level(3n): file corrupt - invalid normals: %s", filename.toUtf8().c_str());
			return nullptr;
		}

 		// Attemps to read polys again
		if (!getNextPossibleCommandLine())
		{
			debug(LOG_ERROR, "_imd_load_level(3a): file corrupt: %s", filename.toUtf8().c_str());
			return nullptr;
		}
		npolys = value;
		debug(LOG_3D, "imd[_load_level] = normals %d", static_cast<int>(pie_level_normals.size()));
 	}

	ASSERT_OR_RETURN(nullptr, strcmp(buffer, "POLYGONS") == 0, "Expecting 'POLYGONS' directive, got: %s", buffer);
	ASSERT_OR_RETURN(nullptr, npolys <= MAX_PIE_POLYGONS, "'POLYGONS' directive count (%" PRIu32") exceeds maximum supported (%" PRIu32")", npolys, MAX_PIE_POLYGONS);
	ASSERT_OR_RETURN(nullptr, pie_level_normals.empty() || pie_level_normals.size() == static_cast<size_t>(npolys) * 3, "'NORMALS' count (%zu) does not match 'POLYGONS' count (%" PRIu32") in %s", pie_level_normals.size() / 3, npolys, filename.toUtf8().c_str());
	s.polys.resize(npolys);

	if (!_imd_load_polys(filename, &lineToProcess.pNextLineBegin, FileDataEnd, &s, pieVersion, npoints))
	{
		debug(LOG_ERROR, "_imd_load_level(3b): file corrupt - invalid polys: %s", filename.toUtf8().c_str());
		return nullptr;
	}

	// optional stuff : levels, object animations, connectors, shadow points + polys
	s.objanimframes = 0;
	while (getNextPossibleCommandLine())
	{
		if (strcmp(buffer, "LEVEL") == 0)	// check for next level
		{
			debug(LOG_3D, "imd[_load_level] = npoints %" PRIu32 ", npolys %" PRIu32 "", npoints, npolys);
			// Quit this loop - parent will call _imd_load_level again to process another LEVEL section
			break;
		}
		else if (strcmp(buffer, "CONNECTORS") == 0)
		{
			//load connector stuff
			if (!_imd_load_connectors(&lineToProcess.pNextLineBegin, FileDataEnd, value, s))
			{
				debug(LOG_ERROR, "_imd_load_level(5): file corrupt - invalid shadowpoints: %s", filename.toUtf8().c_str());
				return nullptr;
			}
		}
		else if (strcmp(buffer, "ANIMOBJECT") == 0)
		{
			const char* pRestOfLine = lineToProcess.lineContents.c_str() + cnt;
			if (sscanf(pRestOfLine, "%d %d%n", &s.objanimcycles, &s.objanimframes, &cnt) != 2)
			{
				debug(LOG_ERROR, "%s bad ANIMOBJ: %s", filename.toUtf8().c_str(), pFileData);
				return nullptr;
			}
			if (s.objanimframes <= 0 || s.objanimframes > MAX_PIE_ANIM_FRAMES || s.objanimcycles < 0
			    || value == 0 || value > static_cast<uint32_t>(std::numeric_limits<int>::max() / std::max(s.objanimframes, s.objanimcycles)))
			{
				debug(LOG_ERROR, "%s bad ANIMOBJ time / cycles / frames: %" PRIu32 " %d %d", filename.toUtf8().c_str(), value, s.objanimcycles, s.objanimframes);
				return nullptr;
			}
			s.objanimtime = static_cast<int>(value);
			pFileData = lineToProcess.pNextLineBegin;
			s.objanimdata.resize(s.objanimframes);
			for (int i = 0; i < s.objanimframes; i++)
			{
				if (!_imd_get_next_line(pFileData, FileDataEnd, lineToProcess))
				{
					// no more lines
					debug(LOG_ERROR, "%s: Missing ANIMOBJECT frame line (EOF)", filename.toUtf8().c_str());
					return nullptr;
				}

				int frame = -1;
				Vector3i pos(0, 0, 0), rot(0, 0, 0);

				if (sscanf(lineToProcess.lineContents.c_str(), "%d %d %d %d %d %d %d %f %f %f%n",
				           &frame, &pos.x, &pos.y, &pos.z, &rot.x, &rot.y, &rot.z,
				           &s.objanimdata[i].scale.x, &s.objanimdata[i].scale.y, &s.objanimdata[i].scale.z, &cnt) != 10)
				{
					debug(LOG_ERROR, "%s: Invalid object animation level %" PRIu32 ", line %d, frame %d", filename.toUtf8().c_str(), level, i, frame);
				}
				ASSERT(frame == i, "%s: Invalid frame enumeration object animation (level %" PRIu32 ") %d: %d", filename.toUtf8().c_str(), level, i, frame);
				s.objanimdata[i].pos.x = static_cast<float>(pos.x) / static_cast<float>(INT_SCALE);
				s.objanimdata[i].pos.y = static_cast<float>(pos.z) / static_cast<float>(INT_SCALE);
				s.objanimdata[i].pos.z = static_cast<float>(pos.y) / static_cast<float>(INT_SCALE);
				s.objanimdata[i].rot.pitch = static_cast<uint16_t>(static_cast<int32_t>(-(rot.x * DEG_1 / INT_SCALE)));
				s.objanimdata[i].rot.direction = static_cast<uint16_t>(static_cast<int32_t>(-(rot.z * DEG_1 / INT_SCALE)));
				s.objanimdata[i].rot.roll = static_cast<uint16_t>(static_cast<int32_t>(-(rot.y * DEG_1 / INT_SCALE)));
				pFileData = lineToProcess.pNextLineBegin;
			}
		}
		else if (strcmp(buffer, "SHADOWPOINTS") == 0)
		{
			ASSERT_OR_RETURN(nullptr, value > 0, "Invalid 'SHADOW_POINTS' count, got: %" PRIu32, value);
			uint32_t nShadowPoints = value;

			iIMDShape tmpShadowShape;
			if (!_imd_load_points(&lineToProcess.pNextLineBegin, FileDataEnd, tmpShadowShape, nShadowPoints))
			{
				debug(LOG_ERROR, "_imd_load_level(7): file corrupt - invalid shadowpoints: %s", filename.toUtf8().c_str());
				return nullptr;
			}

			s.altShadowPoints = std::move(tmpShadowShape.points);
		}
		else if (strcmp(buffer, "SHADOWPOLYGONS") == 0)
		{
			ASSERT_OR_RETURN(nullptr, s.altShadowPoints.size() > 0, "'SHADOW_POLYGONS' must follow a non-empty SHADOW_POINTS section");
			ASSERT_OR_RETURN(nullptr, value > 0, "Invalid 'SHADOW_POLYGONS' count, got: %" PRIu32, value);
			ASSERT_OR_RETURN(nullptr, value <= MAX_PIE_POLYGONS, "'SHADOW_POLYGONS' directive count (%" PRIu32") exceeds maximum supported (%d)", value, MAX_PIE_POLYGONS);
			uint32_t nShadowPolys = static_cast<uint32_t>(value);

			iIMDShape tmpShadowShape;
			tmpShadowShape.points = std::move(s.altShadowPoints);
			tmpShadowShape.polys.resize(nShadowPolys);
			if (!_imd_load_polys(filename, &lineToProcess.pNextLineBegin, FileDataEnd, &tmpShadowShape, PIE_FLOAT_VER, static_cast<uint32_t>(tmpShadowShape.points.size()), true))
			{
				debug(LOG_ERROR, "_imd_load_level(8): file corrupt - invalid shadowpolygons: %s", filename.toUtf8().c_str());
				return nullptr;
			}

			s.altShadowPoints = std::move(tmpShadowShape.points);
			s.altShadowPolys = std::move(tmpShadowShape.polys);
		}
		else
		{
			debug(LOG_ERROR, "(_load_level) unexpected directive %s %" PRIu32, buffer, value);
			break;
		}
	}

	*ppFileData = pFileData;
	imdBuildLevel(s, pie_level_normals, levelSettings, globalLevelSettings, filename, key, skipGPUData);

	return pAllocatedShape;
}

/*!
 * Load ppFileData into a shape
 * \param ppFileData Data from the IMD file
 * \param FileDataEnd Endpointer
 * \return The shape, constructed from the data read
 */
// ppFileData is incremented to the end of the file on exit!
static std::unique_ptr<iIMDShape> iV_ProcessIMD(const WzString &filename, const char **ppFileData, const char *FileDataEnd, bool skipGPUData, bool skipDuplicateLoadChecks)
{
	const char *pFileData = *ppFileData;
	char buffer[PATH_MAX] = {};
	int cnt = 0;
	unsigned value = 0;
	unsigned nlevels = 0;
	int32_t imd_version;
	iIMDBaseShape *objanimpie[ANIM_EVENT_COUNT];

	IMD_Line lineToProcess;
	if (!_imd_get_next_line(pFileData, FileDataEnd, lineToProcess) || sscanf(lineToProcess.lineContents.c_str(), "%255s %d", buffer, &imd_version) != 2)
	{
		debug(LOG_ERROR, "%s: bad PIE version: (%s)", filename.toUtf8().c_str(), buffer);
		modNoteModelLoadingError();
		assert(false);
		return nullptr;
	}
	pFileData = lineToProcess.pNextLineBegin;

	if (strcmp(PIE_NAME, buffer) != 0)
	{
		debug(LOG_ERROR, "%s: Not an IMD file (%s %d)", filename.toUtf8().c_str(), buffer, imd_version);
		modNoteModelLoadingError();
		return nullptr;
	}

	//Now supporting version PIE_VER and PIE_FLOAT_VER files
	if (imd_version < PIE_MIN_VER || imd_version > PIE_MAX_VER)
	{
		debug(LOG_ERROR, "%s: Version %d not supported", filename.toUtf8().c_str(), imd_version);
		modNoteModelLoadingError();
		return nullptr;
	}

	LevelSettings globalLevelSettings;
	if (!_imd_load_level_settings(filename, &pFileData, FileDataEnd, imd_version, true, globalLevelSettings))
	{
		debug(LOG_ERROR, "%s: Failed to load level settings", filename.toUtf8().c_str());
		modNoteModelLoadingError();
		return nullptr;
	}
	// TYPE is required in the global scope
	ASSERT_OR_RETURN(nullptr, globalLevelSettings.imd_flags.has_value(), "%s: Missing TYPE line", filename.toUtf8().c_str());

	auto getNextPossibleCommandLine = [&]() -> bool {
		pFileData = lineToProcess.pNextLineBegin;
		if (!_imd_get_next_line(pFileData, FileDataEnd, lineToProcess))
		{
			// no more lines
			return false;
		}
		auto scanResult = sscanf(lineToProcess.lineContents.c_str(), "%255s %u%n", buffer, &value, &cnt);
		if (scanResult != 2)
		{
			return false;
		}
		return true;
	};

	lineToProcess.pNextLineBegin = pFileData;

	/* Next: either EVENT or LEVELS */
	if (!getNextPossibleCommandLine())
	{
		debug(LOG_ERROR, "%s: Expecting EVENT or LEVELS: %s", filename.toUtf8().c_str(), buffer);
		modNoteModelLoadingError();
		return nullptr;
	}

	for (int i = 0; i < ANIM_EVENT_COUNT; i++)
	{
		objanimpie[i] = nullptr;
	}
	while (strncmp(buffer, "EVENT", 5) == 0)
	{
		char animpie[PATH_MAX];

		if (value >= ANIM_EVENT_COUNT)
		{
			debug(LOG_ERROR, "%s: Invalid event type %u", filename.toUtf8().c_str(), value);
			modNoteModelLoadingError();
			return nullptr;
		}
		const char* pRestOfLine = lineToProcess.lineContents.c_str() + cnt;
		if (sscanf(pRestOfLine, "%255s%n", animpie, &cnt) != 1)
		{
			debug(LOG_ERROR, "%s animation model corrupt: %s", filename.toUtf8().c_str(), buffer);
			modNoteModelLoadingError();
			return nullptr;
		}

		if (t_modelWorker)
		{
			t_modelNeedsMain = true;   // (30.11.) the animation model is loaded through modelGet - main thread only
			return nullptr;
		}
		objanimpie[value] = modelGet(animpie);

		/* Try -yet again- to read in LEVELS directive */
		if (!getNextPossibleCommandLine())
		{
			debug(LOG_ERROR, "%s: Bad levels info: %s", filename.toUtf8().c_str(), buffer);
			modNoteModelLoadingError();
			return nullptr;
		}
	}

	if (strncmp(buffer, "LEVELS", 6) != 0)
	{
		debug(LOG_ERROR, "%s: Expecting 'LEVELS' directive (%s)", filename.toUtf8().c_str(), buffer);
		modNoteModelLoadingError();
		return nullptr;
	}
	nlevels = value;

	std::unique_ptr<iIMDShape> firstLevel = nullptr;
	iIMDShape *lastLevel = nullptr;
	for (uint32_t level = 0; level < nlevels; ++level)
	{
		/* Read LEVEL directive */
		if (!getNextPossibleCommandLine())
		{
			debug(LOG_ERROR, "(_load_level) file corrupt -J");
			modNoteModelLoadingError();
			return nullptr;
		}
		if (strncmp(buffer, "LEVEL", 5) != 0)
		{
			debug(LOG_ERROR, "%s: Expecting 'LEVEL' directive (%s)", filename.toUtf8().c_str(), buffer);
			modNoteModelLoadingError();
			return nullptr;
		}
		if (value != (level + 1))
		{
			debug(LOG_ERROR, "%s: LEVEL %" PRIu32 " is invalid - expecting LEVEL %" PRIu32 " (LEVELS must be sequential, starting at 1)", filename.toUtf8().c_str(), value, level);
			modNoteModelLoadingError();
			return nullptr;
		}

		std::unique_ptr<iIMDShape> shape = _imd_load_level(filename, &lineToProcess.pNextLineBegin, FileDataEnd, imd_version, level, globalLevelSettings, skipGPUData, skipDuplicateLoadChecks);
		if (shape == nullptr)
		{
			debug(LOG_ERROR, "%s: Unsuccessful loading level %" PRIu32, filename.toUtf8().c_str(), (level + 1));
			modNoteModelLoadingError();
			return nullptr;
		}

		if (lastLevel)
		{
			lastLevel->next = std::move(shape);
			lastLevel = lastLevel->next.get();
		}
		else
		{
			ASSERT(level == 0, "Invalid level");
			firstLevel = std::move(shape);
			lastLevel = firstLevel.get();
		}

		pFileData = lineToProcess.pNextLineBegin;
	}

	ASSERT_OR_RETURN(nullptr, firstLevel != nullptr, "%s: Has no levels?", filename.toUtf8().c_str());

	// copy over model-wide animation information, stored only in the first level
	for (int i = 0; i < ANIM_EVENT_COUNT; i++)
	{
		firstLevel->objanimpie[i] = objanimpie[i];
	}

	// TODO: once all levels have been loaded, re-calculate the bounds of the first level using all the levels' points?
	// MOD (20.11.): Modelle aus Einzelteilen je Ebene (iV_IMD_MOD_GROUNDLEVELS, z. B. fuenf Panzerigel je Feld): jede Ebene merkt sich ihre
	// eigene Standflaeche (fuer die Anzeige auf dem Boden darunter), danach umfassen die Grenzen der ersten Ebene - und damit die
	// Spielwerte des Modells (Ausrichtung am Gelaende, Zielhoehe, Radius) - alle Teile
	if (firstLevel->flags & iV_IMD_MOD_GROUNDLEVELS)
	{
		for (iIMDShape *lvl = firstLevel.get(); lvl != nullptr; lvl = lvl->next.get())
		{
			lvl->modPartCenter = Vector3f(0.5f * static_cast<float>(lvl->min.x + lvl->max.x), static_cast<float>(lvl->min.y), 0.5f * static_cast<float>(lvl->min.z + lvl->max.z));
			lvl->modPartRadius = 0.5f * static_cast<float>(std::max(lvl->max.x - lvl->min.x, lvl->max.z - lvl->min.z));
		}
		_imd_calc_bounds(*firstLevel, true);
	}

	*ppFileData = pFileData;
	return firstLevel;
}

// =====================================================================================================================================
// MOD (Nutzer 12.12. 14:49 "dass wir von den Pie formaten wegkommen"): glTF 2.0 binaer (.glb) als Modellformat.
//
// Collapse-Protocol-GLB-Profil (was die Engine aus einer .glb liest):
//  - Koordinaten wie im Spiel-Modellraum (y oben, vorn = -z, Einheiten wie bisher) - die Datei wird unveraendert uebernommen.
//  - Jeder Wurzel-Knoten der Szene (in Reihenfolge) ist eine Ebene (frueher LEVEL 1..n); sein Netz mit allen Teilen (Dreiecke, mit oder
//    ohne Index) bildet die Ebene, die Lage des Knotens (Matrix oder Verschiebung/Drehung/Groesse) wird eingerechnet.
//  - Texturen je Ebene aus dem Material des ersten Teils: Grundfarbe -> Farbseite, normalTexture -> Normalenkarte; im Material
//    "extras": "wz_specularmap", "wz_tcmask", "wz_glowmap" (Dateinamen der Seiten wie bisher, die Bilder liegen als PNG in den
//    Texturordnern, nicht in der .glb).
//  - "extras" am Knoten: "wz_type" (Flags wie TYPE, Standard aus den "extras" der Szene, sonst 0x200), "wz_polyflags" (Standard 0x200),
//    "wz_interpolate" (true/false), "wz_connectors": [[x, y, z], ...] (Anschlusspunkte wie bisher, in Datei-Reihenfolge).
//  - Normalen aus NORMAL (sonst Flaechennormalen), Texturkoordinaten aus TEXCOORD_0; Tangenten rechnet die Engine selbst (MikkTSpace).
// =====================================================================================================================================
namespace
{
nlohmann::json glbExtras(const cgltf_extras &e)
{
	if (e.data == nullptr) { return nlohmann::json::object(); }
	nlohmann::json j = nlohmann::json::parse(e.data, nullptr, false);
	return j.is_object() ? j : nlohmann::json::object();
}

std::string glbImageName(const cgltf_texture_view &v)
{
	if (v.texture == nullptr || v.texture->image == nullptr) { return std::string(); }
	const cgltf_image *img = v.texture->image;
	std::string n = img->uri != nullptr ? img->uri : (img->name != nullptr ? img->name : "");
	const size_t slash = n.find_last_of("/\\");
	return slash == std::string::npos ? n : n.substr(slash + 1);
}

glm::mat4 glbNodeMatrix(const cgltf_node *n)
{
	float m[16];
	cgltf_node_transform_world(n, m);
	return glm::make_mat4(m);
}
} // namespace

static std::unique_ptr<iIMDShape> iV_ProcessGLB(const WzString &filename, const char *data, size_t size, bool skipGPUData, bool skipDuplicateLoadChecks)
{
	cgltf_options opt = {};
	cgltf_data *g = nullptr;
	if (cgltf_parse(&opt, data, size, &g) != cgltf_result_success || g == nullptr)
	{
		debug(LOG_ERROR, "%s: not a valid glTF/GLB model", filename.toUtf8().c_str());
		modNoteModelLoadingError();
		return nullptr;
	}
	struct Free { cgltf_data *d; ~Free() { cgltf_free(d); } } freeGuard{g};
	if (cgltf_load_buffers(&opt, g, nullptr) != cgltf_result_success)
	{
		debug(LOG_ERROR, "%s: GLB buffer missing (only .glb with embedded data is supported)", filename.toUtf8().c_str());
		modNoteModelLoadingError();
		return nullptr;
	}
	std::vector<const cgltf_node *> levels;
	const cgltf_scene *scene = g->scene != nullptr ? g->scene : (g->scenes_count > 0 ? &g->scenes[0] : nullptr);
	if (scene != nullptr)
	{
		for (cgltf_size i = 0; i < scene->nodes_count; ++i) { if (scene->nodes[i]->mesh != nullptr) { levels.push_back(scene->nodes[i]); } }
	}
	else
	{
		for (cgltf_size i = 0; i < g->nodes_count; ++i) { if (g->nodes[i].parent == nullptr && g->nodes[i].mesh != nullptr) { levels.push_back(&g->nodes[i]); } }
	}
	if (levels.empty())
	{
		debug(LOG_ERROR, "%s: GLB has no mesh nodes", filename.toUtf8().c_str());
		modNoteModelLoadingError();
		return nullptr;
	}
	const nlohmann::json sceneExtras = scene != nullptr ? glbExtras(scene->extras) : nlohmann::json::object();
	LevelSettings globalLevelSettings;
	globalLevelSettings.imd_flags = sceneExtras.value("wz_type", 0x200u);

	std::unique_ptr<iIMDShape> firstLevel;
	iIMDShape *lastLevel = nullptr;
	for (size_t level = 0; level < levels.size(); ++level)
	{
		const cgltf_node *node = levels[level];
		const nlohmann::json nx = glbExtras(node->extras);
		std::string key = filename.toStdString();
		if (level > 0) { key += "_" + std::to_string(level); }
		if (!skipDuplicateLoadChecks)
		{
			ASSERT(models.count(key) == 0, "Duplicate model load for %s!", key.c_str());
		}
		auto shape = std::make_unique<iIMDShape>();
		iIMDShape &s = *shape;
		s.modelName = WzString::fromUtf8(key);
		s.modelLevel = static_cast<uint32_t>(level);
		s.pShadowPoints = &s.points;
		s.pShadowPolys = &s.polys;
		s.objanimframes = 0;
		s.numFrames = 0;
		s.animInterval = 0;

		const glm::mat4 M = glbNodeMatrix(node);
		const glm::mat3 N = glm::transpose(glm::inverse(glm::mat3(M)));
		const uint32_t polyFlags = nx.value("wz_polyflags", 0x200u);
		std::vector<Vector3f> normalsPerCorner;
		bool allNormals = true;
		LevelSettings levelSettings;
		if (nx.contains("wz_type")) { levelSettings.imd_flags = nx.value("wz_type", 0x200u); }
		if (nx.contains("wz_interpolate")) { levelSettings.interpolate = nx.value("wz_interpolate", true); }

		const cgltf_mesh *mesh = node->mesh;
		for (cgltf_size pi = 0; pi < mesh->primitives_count; ++pi)
		{
			const cgltf_primitive &prim = mesh->primitives[pi];
			if (prim.type != cgltf_primitive_type_triangles) { continue; }
			const cgltf_accessor *aPos = nullptr, *aNrm = nullptr, *aUv = nullptr;
			for (cgltf_size a = 0; a < prim.attributes_count; ++a)
			{
				const cgltf_attribute &at = prim.attributes[a];
				if (at.type == cgltf_attribute_type_position) { aPos = at.data; }
				else if (at.type == cgltf_attribute_type_normal) { aNrm = at.data; }
				else if (at.type == cgltf_attribute_type_texcoord && at.index == 0) { aUv = at.data; }
			}
			if (aPos == nullptr) { continue; }
			if (pi == 0 && prim.material != nullptr)
			{
				const cgltf_material &mat = *prim.material;
				auto &tf = levelSettings.tilesetTextureFiles[0];
				const std::string col = mat.has_pbr_metallic_roughness ? glbImageName(mat.pbr_metallic_roughness.base_color_texture) : std::string();
				if (!col.empty()) { tf["TEXTURE"] = col; }
				const std::string nm = glbImageName(mat.normal_texture);
				if (!nm.empty()) { tf["NORMALMAP"] = nm; }
				const nlohmann::json mx = glbExtras(mat.extras);
				for (const auto &kv : { std::make_pair("wz_specularmap", "SPECULARMAP"), std::make_pair("wz_tcmask", "TCMASK") })
				{
					const std::string f = mx.value(kv.first, std::string());
					if (!f.empty()) { tf[kv.second] = f; }
				}
			}
			const size_t base = s.points.size();
			const size_t nv = aPos->count;
			if (base + nv > static_cast<size_t>(MAX_PIE_POINTS))
			{
				debug(LOG_ERROR, "%s: too many points in level %zu (max %d)", filename.toUtf8().c_str(), level + 1, MAX_PIE_POINTS);
				modNoteModelLoadingError();
				return nullptr;
			}
			std::vector<Vector3f> nrmV;
			std::vector<Vector2f> uvV(nv, Vector2f(0.f, 0.f));
			for (size_t v = 0; v < nv; ++v)
			{
				float p[3] = {0.f, 0.f, 0.f};
				cgltf_accessor_read_float(aPos, v, p, 3);
				const glm::vec4 w = M * glm::vec4(p[0], p[1], p[2], 1.f);
				s.points.emplace_back(w.x, w.y, w.z);
				if (aUv != nullptr)
				{
					float t[2] = {0.f, 0.f};
					cgltf_accessor_read_float(aUv, v, t, 2);
					uvV[v] = Vector2f(t[0], t[1]);
				}
			}
			if (aNrm != nullptr && aNrm->count == nv)
			{
				nrmV.resize(nv);
				for (size_t v = 0; v < nv; ++v)
				{
					float q[3] = {0.f, 1.f, 0.f};
					cgltf_accessor_read_float(aNrm, v, q, 3);
					const glm::vec3 n = glm::normalize(N * glm::vec3(q[0], q[1], q[2]));
					nrmV[v] = Vector3f(n.x, n.y, n.z);
				}
			}
			else
			{
				allNormals = false;
			}
			const size_t ni = prim.indices != nullptr ? prim.indices->count : nv;
			for (size_t t = 0; t + 2 < ni; t += 3)
			{
				iIMDPoly poly;
				poly.flags = polyFlags;
				for (int k = 0; k < 3; ++k)
				{
					const size_t vi = prim.indices != nullptr ? cgltf_accessor_read_index(prim.indices, t + static_cast<size_t>(k)) : t + static_cast<size_t>(k);
					if (vi >= nv)
					{
						debug(LOG_ERROR, "%s: bad index in level %zu", filename.toUtf8().c_str(), level + 1);
						modNoteModelLoadingError();
						return nullptr;
					}
					poly.pindex[k] = static_cast<uint32_t>(base + vi);
					poly.texCoord[k] = uvV[vi];
					if (!nrmV.empty()) { normalsPerCorner.push_back(nrmV[vi]); }
				}
				poly.normal = pie_SurfaceNormal3fv(s.points[poly.pindex[0]], s.points[poly.pindex[1]], s.points[poly.pindex[2]]);
				s.polys.push_back(poly);
			}
		}
		if (s.polys.empty() || s.polys.size() > static_cast<size_t>(MAX_PIE_POLYGONS))
		{
			debug(LOG_ERROR, "%s: level %zu has %zu triangles (1..%d allowed)", filename.toUtf8().c_str(), level + 1, s.polys.size(), MAX_PIE_POLYGONS);
			modNoteModelLoadingError();
			return nullptr;
		}
		if (!allNormals) { normalsPerCorner.clear(); }
		_imd_calc_bounds(s);
		if (nx.contains("wz_connectors") && nx["wz_connectors"].is_array())
		{
			for (const auto &c : nx["wz_connectors"])
			{
				if (!c.is_array() || c.size() != 3 || s.connectors.size() >= MAX_PIE_CONNECTORS) { continue; }
				s.connectors.push_back(Vector3i(static_cast<int>(c[0].get<double>()), static_cast<int>(c[1].get<double>()), static_cast<int>(c[2].get<double>())));
			}
		}
		imdBuildLevel(s, normalsPerCorner, levelSettings, globalLevelSettings, filename, key, skipGPUData);
		if (lastLevel != nullptr)
		{
			lastLevel->next = std::move(shape);
			lastLevel = lastLevel->next.get();
		}
		else
		{
			firstLevel = std::move(shape);
			lastLevel = firstLevel.get();
		}
	}
	for (int i = 0; i < ANIM_EVENT_COUNT; i++) { firstLevel->objanimpie[i] = nullptr; }
	if (firstLevel->flags & iV_IMD_MOD_GROUNDLEVELS)
	{
		for (iIMDShape *lvl = firstLevel.get(); lvl != nullptr; lvl = lvl->next.get())
		{
			lvl->modPartCenter = Vector3f(0.5f * static_cast<float>(lvl->min.x + lvl->max.x), static_cast<float>(lvl->min.y), 0.5f * static_cast<float>(lvl->min.z + lvl->max.z));
			lvl->modPartRadius = 0.5f * static_cast<float>(std::max(lvl->max.x - lvl->min.x, lvl->max.z - lvl->min.z));
		}
		_imd_calc_bounds(*firstLevel, true);
	}
	return firstLevel;
}

/// MOD (12.12.): .glb (Kennung "glTF" am Anfang) oder PIE-Text
static std::unique_ptr<iIMDShape> iV_ProcessModel(const WzString &filename, const char *data, const char *dataEnd, bool skipGPUData, bool skipDuplicateLoadChecks)
{
	if (dataEnd - data >= 4 && memcmp(data, "glTF", 4) == 0)
	{
		return iV_ProcessGLB(filename, data, static_cast<size_t>(dataEnd - data), skipGPUData, skipDuplicateLoadChecks);
	}
	const char *p = data;
	return iV_ProcessIMD(filename, &p, dataEnd, skipGPUData, skipDuplicateLoadChecks);
}
