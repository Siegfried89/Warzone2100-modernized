// SPDX-License-Identifier: GPL-2.0-or-later
// MOD: Wetter (siehe modweather.h)

#include "modweather.h"
#include "modbiome.h"
#include "modspacemap.h"

#include "lib/framework/frame.h"
#include "lib/framework/physfs_ext.h"
#include "lib/gamelib/gtime.h"
#include "lib/ivis_opengl/pieblitfunc.h"
#include "lib/ivis_opengl/piedef.h"
#include "lib/ivis_opengl/piepalette.h"
#include "lib/ivis_opengl/piestate.h"
#include "lib/ivis_opengl/screen.h"
#include "lib/sound/audio.h"

#include "atmos.h"
#include "display3d.h"
#include "map.h"
#include "modlayer.h"
#include "modgfxquality.h"
#include "lighting.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <string>
#include <vector>

namespace modweather
{
namespace
{
enum Mode { M_CLEAR = 0, M_RAIN, M_THUNDER, M_SAND, M_SNOW, M_BLIZZARD, M_COUNT };

struct Def
{
	WT_CLASS part;
	AtmosStyle style;
	float intensity;
	float windX, windZ;
	float tintR, tintG, tintB, tintA;        // Vollbildfaerbung (0..1)
	float ambR, ambG, ambB;                  // Umgebungslicht-Faktor bei voller Staerke
	float difR, difG, difB;                  // Sonnenlicht-Faktor
	const char *sky;                         // Himmelstextur (nullptr = Grundhimmel)
	float skyWind;                           // Wolkenzug (Grad/s)
	bool thunder;
	int bed;                                 // 0 keine, 1 Regen, 2 Wind, 3 Sand
};

const Def kDefs[M_COUNT] = {
	// CLEAR
	{WT_NONE,    AS_NORMAL,     0.f, 0.f,    0.f,   0.f,  0.f,  0.f,  0.00f, 1.f,  1.f,  1.f,  1.f,  1.f,  1.f,  nullptr,                           0.f,  false, 0},
	// RAIN
	{WT_RAINING, AS_NORMAL,     1.0f, 60.f,  25.f,  0.30f, 0.34f, 0.40f, 0.14f, 0.86f, 0.90f, 0.98f, 0.70f, 0.74f, 0.82f, "texpages/page-436-sky-storm.png", 1.2f, false, 1},
	// THUNDER
	{WT_RAINING, AS_STORM_RAIN, 1.2f, 300.f, 130.f, 0.10f, 0.13f, 0.20f, 0.30f, 0.62f, 0.68f, 0.86f, 0.34f, 0.38f, 0.52f, "texpages/page-436-sky-storm.png", 2.6f, true,  1},
	// SAND
	{WT_SNOWING, AS_SAND,       1.0f, 1500.f, 520.f, 0.80f, 0.62f, 0.34f, 0.34f, 0.96f, 0.80f, 0.56f, 0.78f, 0.62f, 0.42f, "texpages/page-437-sky-sand.png",  3.4f, false, 3},
	// SNOW
	{WT_SNOWING, AS_NORMAL,     1.0f, 0.f,    0.f,   0.86f, 0.91f, 1.00f, 0.10f, 0.92f, 0.96f, 1.06f, 0.80f, 0.86f, 0.98f, "texpages/page-439-sky-snow.png",  1.0f, false, 0},
	// BLIZZARD
	{WT_SNOWING, AS_BLIZZARD,   1.0f, 950.f,  420.f, 0.92f, 0.95f, 1.00f, 0.40f, 0.88f, 0.92f, 1.02f, 0.56f, 0.62f, 0.80f, "texpages/page-439-sky-snow.png",  3.0f, false, 2},
};

constexpr float NIGHT_AMB[3] = {0.40f, 0.48f, 0.80f};
constexpr float NIGHT_DIF[3] = {0.20f, 0.26f, 0.52f};
// (Wunsch 27.11. "waehrend der Daemmerung ... der Boden leuchtet sehr schoen, aber nur kurz ... ich moechte dass es tagsueber immer so
// aussieht"): in der Daemmerung gehen die Nachtlichter an (modnightlights: bis zu 36 Lichter an den Gebaeuden), die Sonne ist noch fast
// voll da - die Lichter beleuchten den Boden gleichmaessig von oben, die Bilder zeigen ihn in der Basis rund 1,5-mal so hell (auf der
// Linear-Skala gut 2-mal so viel Licht), die Haenge abseits der Sonne werden nicht mehr dunkel. Sobald die Lichter aus sind (Morgen),
// war es wieder das matte Tageslicht: wenig Umgebungslicht (Karte 0,5) und alles Uebrige nur aus der Sonnenrichtung. Tagsueber jetzt
// mehr Umgebungslicht und etwas mehr Sonne, ganz leicht warm; zur Nacht hin geht es wie bisher in NIGHT_* ueber (Nacht unveraendert).
// Nur an der Oberflaeche (Untergrund und Orbit wie bisher).
constexpr float DAY_AMB[3] = {2.60f, 2.50f, 2.30f};
constexpr float DAY_DIF[3] = {1.25f, 1.20f, 1.12f};
// (Wunsch 05.12. 16:02/16:25 "warum sind die Scav- und anderen Gebaeude so dunkel ... betrifft so ziemlich alles. Bitte eingehende Untersuchung
// der Ursache"): seit 27.11. bekam nur der Boden das helle Tageslicht (Umgebung x2,6, Sonne x1,25) - alle Modelle (Gebaeude, Einheiten,
// Felsen, Baeume ...) standen bei Tag nur halb so hell daneben und wirkten dunkel und matt. (16:45 "warum nicht alles und nur einen
// Teil?"): die Modelle bekommen das volle Tageslicht wie der Boden (Exponent 1).
constexpr float MODEL_DAY_EXP = 1.5f;   // (17:21) mehr Spielraum nach oben - piedraw nimmt helle Modelle auf "wie vorher" zurueck
const char *const NIGHT_SKY_KEY = "sky-night";
// (Wunsch 17.11. 20:21) "Den Nighttime-Mod auch reinnehmen": Sternenhimmel von Berg aus "wz2100 nighttime 3.2.3" (Mod-Paket nighttime.py);
// statt abgedunkelter Texturen dunkelt die Engine das Licht ab (gilt so auch fuer alle Mod-Modelle). Einstellung "Tageszeit".
const char *const NIGHT_PAGE = "texpages/page-305-sky-night.png";
const char *const NIGHT_PAGE_OLD = "texpages/page-438-sky-night.png";
constexpr unsigned DAY_CYCLE_MS = 20 * 60 * 1000;   // ein Tag (Spielzeit): 20 Minuten
constexpr unsigned NIGHT_MS = DAY_CYCLE_MS / 2;      // (Wunsch 29.11. 01:20 "Die Naechte auf 50% 50% lang machen") davon 50 % Nacht (10 Minuten)
constexpr unsigned TWILIGHT_MS = 60 * 1000;          // Daemmerung (Licht blendet ueber)
float s_nightK = 0.f;          // (20:36) Tag/Nacht-Wechsel: 0 Tag .. 1 Nacht (Daemmerung dazwischen) - Licht an der Oberflaeche
bool s_skyNight = false;       // Sternenhimmel aufgelegt (Oberflaeche und Orbit)
const char *const THUNDER_CLIPS[] = {"wx_thunder_0.ogg", "wx_thunder_1.ogg", "wx_thunder_2.ogg", "wx_thunder_3.ogg", "wx_thunder_4.ogg", "wx_thunder_5.ogg"};
const char *const BED_RAIN[] = {"wx_rain_0.ogg", "wx_rain_1.ogg", "wx_rain_2.ogg"};
const char *const BED_WIND[] = {"wx_wind_0.ogg", "wx_wind_1.ogg", "wx_wind_2.ogg", "wx_wind_3.ogg"};
const char *const BED_SAND[] = {"wx_sand_0.ogg", "wx_sand_1.ogg", "wx_sand_2.ogg"};
constexpr unsigned RAMP_MS = 20000;

enum Phase { P_IDLE, P_UP, P_HOLD, P_DOWN };

Mode s_mode = M_CLEAR;
Phase s_phase = P_IDLE;
unsigned s_phaseStart = 0, s_phaseLen = 0;
float s_level = 0.f;
bool s_init = false;
int s_lastBase = -1;
unsigned s_rng = 0xC0FFEE11u;
std::string s_basePage;              // Himmel, den Karte/Skript gesetzt hat
std::string s_curPage;               // aktuell aufgelegter Himmel
bool s_night = false;
unsigned s_debugShift = 0;   // (05.12.) Test-Leiste: Verschiebung des Tag/Nacht-Zyklus (nur Einzelspieler-Test)
bool s_wasActive = false;
bool s_layerOk = true;

// Blitz
unsigned s_nextFlash = 0;
unsigned s_flashT0[3] = {0, 0, 0};
int s_flashN = 0;
float s_flash = 0.f;
struct Thunder { unsigned at; int clip; };
std::vector<Thunder> s_thunder;
unsigned s_nextBed = 0;
std::vector<int> s_trackCache;       // [Donner 6][Regen 3][Wind 4][Sand 3]
[[maybe_unused]] unsigned s_lastWindDeg = 0;

unsigned rnd()
{
	s_rng ^= s_rng << 13; s_rng ^= s_rng >> 17; s_rng ^= s_rng << 5;
	return s_rng;
}
[[maybe_unused]] float rnd01() { return (rnd() & 0xFFFFu) / 65535.f; }
unsigned rndRange(unsigned a, unsigned b) { return a + rnd() % (b - a + 1); }

float smooth(float t) { t = std::min(1.f, std::max(0.f, t)); return t * t * (3.f - 2.f * t); }
float lerp(float a, float b, float t) { return a + (b - a) * t; }

int trackOf(int slot, const char *name)
{
	if (s_trackCache.empty()) { s_trackCache.assign(16, -2); }
	int &t = s_trackCache[static_cast<size_t>(slot)];
	if (t == -2) { t = audio_GetTrackID(name); }
	return t;
}

void playClip(const char *const *list, int n, int slotBase)
{
	const int i = static_cast<int>(rnd() % static_cast<unsigned>(n));
	const int t = trackOf(slotBase + i, list[i]);
	if (t >= 0) { audio_PlayTrack(t); }
}

bool skyExists(const char *page)
{
	return page != nullptr && PHYSFS_exists(page) != 0;
}

/// Himmel fuer die Nacht (Sternenhimmel aus dem Nighttime-Mod, sonst der eigene)
const char *nightPage()
{
	static int which = -1;
	if (which < 0) { which = skyExists(NIGHT_PAGE) ? 1 : (skyExists(NIGHT_PAGE_OLD) ? 2 : 0); }
	return which == 1 ? NIGHT_PAGE : (which == 2 ? NIGHT_PAGE_OLD : nullptr);
}

/// Mode fuer die naechste Unwetterphase waehlen
Mode pickEvent()
{
	const WT_CLASS base = atmosGetBaseWeatherType();
	if (base == WT_RAINING) { return (rnd() % 100 < 55) ? M_THUNDER : M_RAIN; }
	if (base == WT_SNOWING) { return (rnd() % 100 < 50) ? M_BLIZZARD : M_SNOW; }
	const unsigned r = rnd() % 100;
	switch (currentMapTileset)
	{
	case MAP_TILESET::ARIZONA:
		if (modbiome::greenTiles()) { return r < 65 ? M_RAIN : M_THUNDER; }   // MOD (01.12.): gruenes Gelaende - Regen statt Sandsturm
		// MOD (12.12.): Wetter der Biome aus dem Biom-Paket
		switch (modbiome::family(static_cast<modbiome::Biome>(modbiome::tileVariant())))
		{
		case modbiome::Biome::Duenen: return r < 80 ? M_SAND : M_THUNDER;
		case modbiome::Biome::Strand: return r < 60 ? M_RAIN : M_THUNDER;
		case modbiome::Biome::Wald: return r < 70 ? M_RAIN : M_THUNDER;
		case modbiome::Biome::Gebirge: return r < 45 ? M_SNOW : (r < 75 ? M_RAIN : M_THUNDER);
		case modbiome::Biome::Eis: return r < 60 ? M_SNOW : M_BLIZZARD;
		case modbiome::Biome::SupComGruen: return r < 70 ? M_RAIN : M_THUNDER;
		case modbiome::Biome::SupComRot: return r < 70 ? M_SAND : M_THUNDER;
		default: break;
		}
		return r < 60 ? M_SAND : (r < 85 ? M_THUNDER : M_RAIN);
	case MAP_TILESET::URBAN:    return r < 42 ? M_RAIN : (r < 78 ? M_THUNDER : M_SAND);
	case MAP_TILESET::ROCKIES:  return r < 55 ? M_SNOW : M_BLIZZARD;
	}
	return M_RAIN;
}

void startIdle(unsigned now)
{
	s_phase = P_IDLE;
	s_phaseStart = now;
	const bool scripted = atmosGetBaseWeatherType() != WT_NONE;
	s_phaseLen = scripted ? rndRange(180000, 420000) : rndRange(200000, 560000);
}

void startEvent(unsigned now)
{
	s_mode = pickEvent();
	s_phase = P_UP;
	s_phaseStart = now;
	s_phaseLen = RAMP_MS;
}

void applySky(const Def &d, bool wantStorm)
{
	const char *target = (wantStorm && d.sky != nullptr && skyExists(d.sky)) ? d.sky : (s_basePage.empty() ? nullptr : s_basePage.c_str());
	if (s_skyNight && !s_night && !s_basePage.empty() && nightPage() != nullptr) { target = nightPage(); }   // Nacht: Sternenhimmel
	if (target == nullptr) { return; }
	if (s_curPage == target) { return; }
	s_curPage = target;
	modSwapSkyBox(target, wantStorm ? d.skyWind : 0.f);
}

// (11.12.) Sonnenstand der Lichtstimmung: beim Wechsel die Sonne der Karte merken und tiefer/gedreht setzen; zurueck auf "Karte" stellt
// sie wieder her. setTheSun rechnet die Kachel-Beleuchtung neu - nur beim Wechsel.
int s_sunMood = 0;
Vector3f s_mapSun(0.f, 0.f, 0.f);
void applySunMood(int mood)
{
	if (mood == s_sunMood) { return; }
	if (s_sunMood == 0) { s_mapSun = getTheSun(); }
	s_sunMood = mood;
	if (mood == 0) { setTheSun(s_mapSun); return; }
	const glm::vec2 hor(s_mapSun.x, s_mapSun.z);
	const float hl = glm::length(hor);
	glm::vec2 dir = hl > 1.f ? hor / hl : glm::vec2(-0.707f, -0.707f);
	const float elev = mood == 1 ? 58.f : (mood == 2 ? 15.f : 19.f);       // Grad ueber dem Horizont
	const float turn = mood == 1 ? 0.f : (mood == 2 ? 75.f : -105.f);       // Abend und Morgen von verschiedenen Seiten
	const float tr = glm::radians(turn), er = glm::radians(elev);
	dir = glm::vec2(dir.x * std::cos(tr) - dir.y * std::sin(tr), dir.x * std::sin(tr) + dir.y * std::cos(tr));
	const float ySign = s_mapSun.y < 0.f ? -1.f : 1.f;
	setTheSun(Vector3f(dir.x * std::cos(er), ySign * std::sin(er), dir.y * std::cos(er)));
}

void applyLighting(float level, float flash)
{
	// (10.12.) Untergrund: kein Tag/Nacht und kein Wetter - feste, leicht warme Hoehlenbeleuchtung fuer Modelle und Boden (vorher hingen
	// die Modelle unten an der Tageszeit der Oberflaeche: dasselbe Fahrzeug war je nach Uhrzeit hell oder fast schwarz)
	if (modlayer::current() == modlayer::UNDERGROUND)
	{
		// keine Sonne unter Fels: das gerichtete Licht (und damit die Schatten der Felswaende, die je nach Sonnenstand Fahrzeuge und Boden
		// schwarz faerbten) fast ganz weg, dafuer mehr gleichmaessiges Grundlicht
		pie_SetTerrainLightingScale(glm::vec3(1.25f, 1.22f, 1.18f), glm::vec3(0.30f));
		pie_SetLightingScale(glm::vec3(1.0f, 0.95f, 0.86f), glm::vec3(0.28f, 0.26f, 0.24f));
		pie_SetModelDayBoost(1.f);
		return;
	}
	const Def &d = kDefs[s_mode];
	const float l = smooth(level);
	float amb[3] = {lerp(1.f, d.ambR, l), lerp(1.f, d.ambG, l), lerp(1.f, d.ambB, l)};
	float dif[3] = {lerp(1.f, d.difR, l), lerp(1.f, d.difG, l), lerp(1.f, d.difB, l)};
	const float nk = s_night ? 1.f : smooth(s_nightK);
	const bool dayBoost = modlayer::current() == modlayer::SURFACE && !s_night;   // (27.11.) Tageslicht wie in der Daemmerung
	// (27.11. 16:40 "NUR das TERRAIN soll so schoen leuchten, nicht alles andere auch"): Modelle bekommen nur noch den Nacht-Uebergang,
	// das helle Tageslicht geht als Zusatz nur auf den Boden (Gelaende + Wasser) - der Boden sieht genau so aus wie bisher.
	float tAmb[3] = {1.f, 1.f, 1.f};
	float tDif[3] = {1.f, 1.f, 1.f};
	if (nk > 0.f || dayBoost)
	{
		for (int i = 0; i < 3; i++)
		{
			const float na = lerp(1.f, NIGHT_AMB[i], nk);
			const float nd = lerp(1.f, NIGHT_DIF[i], nk);
			amb[i] *= na;
			dif[i] *= nd;
			if (dayBoost)
			{
				const float ma = lerp(std::pow(DAY_AMB[i], MODEL_DAY_EXP), 1.f, nk);   // (05.12.) Anteil der Modelle am Tageslicht
				const float md = lerp(std::pow(DAY_DIF[i], MODEL_DAY_EXP), 1.f, nk);
				amb[i] *= ma;
				dif[i] *= md;
				tAmb[i] = lerp(DAY_AMB[i], NIGHT_AMB[i], nk) / (na * ma);   // Boden unveraendert
				tDif[i] = lerp(DAY_DIF[i], NIGHT_DIF[i], nk) / (nd * md);
			}
		}
	}
	// (Nutzer 11.12. 03:54 "weisses Licht / Abend / Morgenlicht"): Lichtstimmung - Farbe von Grund- und Sonnenlicht (nachts schwaecher)
	{
		const int mood = modgfxquality::lightMood();
		static const float MOOD_AMB[modgfxquality::LIGHT_MOOD_COUNT][3] = {{1.f, 1.f, 1.f}, {1.00f, 1.01f, 1.04f}, {0.80f, 0.70f, 0.92f}, {0.84f, 0.88f, 1.02f}};
		static const float MOOD_DIF[modgfxquality::LIGHT_MOOD_COUNT][3] = {{1.f, 1.f, 1.f}, {1.08f, 1.08f, 1.08f}, {1.30f, 0.84f, 0.52f}, {1.16f, 1.00f, 0.78f}};
		const float mk = 1.f - 0.7f * nk;
		for (int i = 0; i < 3; i++)
		{
			amb[i] *= lerp(1.f, MOOD_AMB[mood][i], mk);
			dif[i] *= lerp(1.f, MOOD_DIF[mood][i], mk);
		}
		applySunMood(mood);
	}
	pie_SetTerrainLightingScale(glm::vec3(tAmb[0], tAmb[1], tAmb[2]), glm::vec3(tDif[0], tDif[1], tDif[2]));
	if (flash > 0.f)
	{
		for (int i = 0; i < 3; i++) { amb[i] *= 1.f + 2.2f * flash; dif[i] *= 1.f + 3.0f * flash; }
	}
	pie_SetLightingScale(glm::vec3(amb[0], amb[1], amb[2]), glm::vec3(dif[0], dif[1], dif[2]));
	// (05.12. 17:21) Anteil des Tageslichts an den Modellen - piedraw hebt damit dunkle Modelle auf das Niveau der Mauer, helle wie vorher
	pie_SetModelDayBoost(dayBoost ? (lerp(std::pow(DAY_AMB[0], MODEL_DAY_EXP), 1.f, nk) + lerp(std::pow(DAY_AMB[1], MODEL_DAY_EXP), 1.f, nk)
	                                 + lerp(std::pow(DAY_AMB[2], MODEL_DAY_EXP), 1.f, nk)) / 3.f : 1.f);
	// (Wunsch 18.11. 12:39 "Nebel an: bei Nacht koennte es trotzdem etwas dunkler sein") - die Nebelfarbe (Arizona sandbraun) blieb nachts
	// gleich hell und faerbte Himmel und Ferne hellbraun. Nachts wird sie zu einem dunklen, leicht blaeulichen Dunst; die Grundfarbe
	// (Kartenstil oder vom Skript gesetzt) wird erkannt, sobald jemand anderes sie aendert.
	static PIELIGHT s_fogBase = pie_GetFogColour();
	static PIELIGHT s_fogSet = s_fogBase;
	const PIELIGHT cur = pie_GetFogColour();
	if (cur.rgba() != s_fogSet.rgba()) { s_fogBase = cur; }
	const float fk = 0.88f * nk;
	PIELIGHT fog = s_fogBase;
	fog.byte.r = static_cast<UBYTE>(lerp(static_cast<float>(s_fogBase.byte.r), 36.f, fk));
	fog.byte.g = static_cast<UBYTE>(lerp(static_cast<float>(s_fogBase.byte.g), 34.f, fk));
	fog.byte.b = static_cast<UBYTE>(lerp(static_cast<float>(s_fogBase.byte.b), 50.f, fk));
	if (fog.rgba() != cur.rgba()) { pie_SetFogColour(fog); }
	s_fogSet = fog;
}

void lightningTick(unsigned now, float level)
{
	// Donner nach Verzoegerung abspielen
	for (size_t i = 0; i < s_thunder.size();)
	{
		if (now >= s_thunder[i].at)
		{
			const int t = trackOf(s_thunder[i].clip, THUNDER_CLIPS[s_thunder[i].clip]);
			if (t >= 0) { audio_PlayTrack(t); }
			s_thunder.erase(s_thunder.begin() + static_cast<long>(i));
		}
		else { ++i; }
	}
	// Blitzwert
	s_flash = 0.f;
	for (int i = 0; i < s_flashN; i++)
	{
		if (now >= s_flashT0[i])
		{
			const float t = static_cast<float>(now - s_flashT0[i]);
			s_flash = std::max(s_flash, std::exp(-t / 95.f) * (i == 0 ? 1.0f : 0.75f));
		}
	}
	if (s_flashN > 0 && now > s_flashT0[s_flashN - 1] + 900) { s_flashN = 0; }
	if (kDefs[s_mode].thunder && level > 0.55f && s_flashN == 0 && now >= s_nextFlash)
	{
		const int strokes = 1 + static_cast<int>(rnd() % 3);
		unsigned t0 = now;
		for (int i = 0; i < strokes; i++) { s_flashT0[i] = t0; t0 += rndRange(70, 170); }
		s_flashN = strokes;
		const unsigned delay = rndRange(250, 3600);
		if (s_thunder.size() < 4) { s_thunder.push_back({now + delay, static_cast<int>(rnd() % 6)}); }
		s_nextFlash = now + rndRange(3500, 12000);
	}
}

void bedTick(unsigned now, float level)
{
	const int bed = kDefs[s_mode].bed;
	if (bed == 0 || level < 0.35f || now < s_nextBed) { return; }
	s_nextBed = now + rndRange(4600, 6400);
	if (bed == 1) { playClip(BED_RAIN, 3, 6); }
	else if (bed == 2) { playClip(BED_WIND, 4, 9); }
	else { playClip(BED_SAND, 3, 13); }
}

void deactivate()
{
	if (s_wasActive)
	{
		// Grundwetter wiederherstellen (setzt auch den aktiven Zustand zurueck)
		atmosSetWeatherType(atmosGetBaseWeatherType());
		s_wasActive = false;
	}
}
} // namespace

void reset()
{
	s_sunMood = 0;   // (11.12.) neue Karte setzt ihre eigene Sonne; die Stimmung wird beim naechsten Bild wieder angewandt
	s_debugShift = 0;
	s_init = false;
	s_mode = M_CLEAR;
	s_phase = P_IDLE;
	s_level = 0.f;
	s_lastBase = -1;
	s_night = false;
	s_nightK = 0.f;
	s_flashN = 0;
	s_flash = 0.f;
	s_thunder.clear();
	s_basePage.clear();
	s_curPage.clear();
	s_wasActive = false;
	s_nextBed = 0;
	pie_SetLightingScale(glm::vec3(1.f), glm::vec3(1.f));
	pie_SetTerrainLightingScale(glm::vec3(1.f), glm::vec3(1.f));
	pie_SetModelDayBoost(1.f);
}

void onSkybox(const char *page)
{
	if (page == nullptr) { return; }
	s_basePage = page;
	s_curPage = page;
	s_night = std::strstr(page, NIGHT_SKY_KEY) != nullptr;
	if (!s_night) { applyLighting(s_level, 0.f); }
}

void debugSetTimeOfDay(int which)
{
	const unsigned dusk = DAY_CYCLE_MS - NIGHT_MS;
	const unsigned target = which <= 0 ? dusk / 2 : (which == 1 ? dusk : dusk + NIGHT_MS / 2);   // Tagesmitte, Daemmerung, Mitternacht
	const unsigned now = (gameTime + TWILIGHT_MS) % DAY_CYCLE_MS;
	s_debugShift = (target + DAY_CYCLE_MS - now) % DAY_CYCLE_MS;
}

float nightFactor(unsigned t)
{
	t += s_debugShift;
	// Ablauf je Zyklus: Tag (50 %), Abenddaemmerung, Nacht (50 %), Morgendaemmerung; das Spiel beginnt am Morgen
	const unsigned ph = (t + TWILIGHT_MS) % DAY_CYCLE_MS;   // Spielbeginn: heller Morgen (Daemmerung gerade vorbei)
	const unsigned dusk = DAY_CYCLE_MS - NIGHT_MS;
	auto ramp = [](int x) { return std::min(1.f, std::max(0.f, static_cast<float>(x) / static_cast<float>(TWILIGHT_MS) + 0.5f)); };
	if (ph < dusk / 2) { return 1.f - ramp(static_cast<int>(ph)); }                    // Morgendaemmerung am Zyklusanfang
	return ramp(static_cast<int>(ph) - static_cast<int>(dusk)) * (1.f - ramp(static_cast<int>(ph) - static_cast<int>(DAY_CYCLE_MS)));
}

float visualNight()
{
	if (modlayer::current() != modlayer::SURFACE) { return 0.f; }
	return s_night ? 1.f : smooth(s_nightK);
}

bool isNight(unsigned t)
{
	t += s_debugShift;
	return (t + TWILIGHT_MS) % DAY_CYCLE_MS >= DAY_CYCLE_MS - NIGHT_MS;
}

const char *baseSkyPage(const char *current)
{
	return s_basePage.empty() ? current : s_basePage.c_str();
}

void tick()
{
	const unsigned now = realTime;
	if (!s_init)
	{
		s_init = true;
		s_rng ^= now * 2654435761u;
		startIdle(now);
		s_phaseLen = rndRange(60000, 240000);          // erste Unwetterphase nicht erst nach Ewigkeiten
	}
	// (01.12. 18:53) im tiefen Weltraum gibt es weder Wetter noch Tag/Nacht
	const bool layerOk = (modlayer::current() == modlayer::SURFACE) && !modspacemap::active();
	// (20:36) Tag/Nacht-Wechsel nach der Spielzeit (auf allen Rechnern gleich; Solarpaneele richten sich danach). Licht nur an der
	// Oberflaeche; (20:44) im Orbit klarer Sternenhimmel (die Inseln bleiben in der Sonne, der Planet darunter wird dunkel - modlayermap)
	const float nk = nightFactor(graphicsTime);
	s_nightK = layerOk ? nk : 0.f;
	s_skyNight = nk > 0.5f && (layerOk || modlayer::current() == modlayer::ORBIT);
	if (!atmosGetWeatherEnabled() || !layerOk)
	{
		// Wetter aus oder Untergrund/Orbit: nichts anzeigen, Nacht-Licht bleibt (Himmel gilt nur an der Oberflaeche)
		if (s_level > 0.f || s_wasActive)
		{
			s_level = 0.f;
			deactivate();
		}
		applySky(kDefs[M_CLEAR], false);   // Tag/Nacht-Himmel auch ohne Wetter
		s_flash = 0.f;
		applyLighting(0.f, 0.f);
		s_layerOk = layerOk;
		return;
	}
	s_layerOk = true;
	if (gameTimeIsStopped()) { applyLighting(s_level, s_flash); return; }

	// Grundwetter wurde von Skript/Taste/Spielstand veraendert: neu planen
	const int base = static_cast<int>(atmosGetBaseWeatherType());
	if (base != s_lastBase)
	{
		s_lastBase = base;
		if (s_phase != P_IDLE) { s_phase = P_DOWN; s_phaseStart = now; s_phaseLen = RAMP_MS / 2; }
	}

	// Phasenablauf
	const unsigned el = now - s_phaseStart;
	switch (s_phase)
	{
	case P_IDLE:
		s_level = 0.f;
		if (el >= s_phaseLen) { startEvent(now); }
		break;
	case P_UP:
		s_level = std::min(1.f, static_cast<float>(el) / RAMP_MS);
		if (el >= RAMP_MS) { s_phase = P_HOLD; s_phaseStart = now; s_phaseLen = rndRange(100000, 260000); }
		break;
	case P_HOLD:
		s_level = 1.f;
		if (el >= s_phaseLen) { s_phase = P_DOWN; s_phaseStart = now; s_phaseLen = RAMP_MS; }
		break;
	case P_DOWN:
		s_level = 1.f - std::min(1.f, static_cast<float>(el) / std::max(1u, s_phaseLen));
		if (el >= s_phaseLen) { s_level = 0.f; startIdle(now); }
		break;
	}

	const Def &d = kDefs[s_mode];
	if (s_level > 0.02f)
	{
		atmosModSet(d.part, d.style, d.intensity * std::min(1.f, s_level * 1.3f), d.windX, d.windZ);
		s_wasActive = true;
		applySky(d, s_level > 0.4f);
	}
	else
	{
		deactivate();
		applySky(kDefs[M_CLEAR], false);
	}
	lightningTick(now, s_level);
	bedTick(now, s_level);
	applyLighting(s_level, s_flash);
}

void drawOverlay()
{
	if (!s_layerOk) { return; }
	const Def &d = kDefs[s_mode];
	const float l = smooth(s_level);
	const float w = static_cast<float>(screenWidth) * 1.5f, h = static_cast<float>(screenHeight) * 1.5f;
	float night = 0.20f * (s_night ? 1.f : smooth(s_nightK));
	if (l > 0.01f && d.tintA > 0.f)
	{
		const float a = d.tintA * l;
		pie_UniTransBoxFill(0.f, 0.f, w, h, pal_RGBA(static_cast<UBYTE>(d.tintR * 255.f), static_cast<UBYTE>(d.tintG * 255.f), static_cast<UBYTE>(d.tintB * 255.f), static_cast<UBYTE>(std::min(1.f, a) * 255.f)));
	}
	if (night > 0.f)
	{
		pie_UniTransBoxFill(0.f, 0.f, w, h, pal_RGBA(10, 16, 48, static_cast<UBYTE>(night * 255.f)));
	}
	if (s_flash > 0.02f)
	{
		pie_UniTransBoxFill(0.f, 0.f, w, h, pal_RGBA(214, 226, 255, static_cast<UBYTE>(std::min(1.f, 0.62f * s_flash) * 255.f)));
	}
}
}
