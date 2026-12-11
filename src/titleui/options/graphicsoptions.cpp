// SPDX-License-Identifier: GPL-2.0-or-later

/*
	This file is part of Warzone 2100.
	Copyright (C) 2025  Warzone 2100 Project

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
/** \file
 *  Graphics Options form
 *
 *  MOD (Collapse Protocol, Nutzer 05.12. 22:04): Grafikoptionen wie in C&C3 - Voreinstellung + wenige Regler (modgfxquality).
 *  Die 26 einzelnen WZ-Schalter (Terrain-Erscheinung, Schattenaufloesung/-filter, Punktlichter, HDR, Bloom, SSAO, SSR, MSAA, SMAA,
 *  Hochskalierung, Grafik-Backend, ...) sind weg - jede Stufe setzt die inneren Werte zusammen, Konflikte gibt es nicht mehr.
 */

#include "optionsforms.h"

#include "../../modgfxquality.h"
#include "../../modsensorblips.h"   // MOD (11.12.)
#include "../../warzoneconfig.h"
#include "../../atmos.h"
#include "../../display.h"
#include "../../display3d.h"
#include "../../scene_effect_surfaces.h"
#include "lib/ivis_opengl/piestate.h"
#include "lib/ivis_opengl/piedef.h"   // MOD (06.12.): Leuchtkarten an/aus
#include "../../fog_pass.h"   // MOD (07.12.): Schaerfentiefe an/aus
#include "../../modclouds.h"   // MOD (07.12. 14:47): Wolken-Einstellungen
#include "lib/framework/wzapp.h"

// MARK: -

namespace
{

void addQualityOption(const std::shared_ptr<OptionsForm> &form, modgfxquality::Category c, const char *id, const char *help)
{
	auto optionInfo = OptionInfo(id, modgfxquality::categoryName(c), help);
	if (modgfxquality::onlyOutsideGame(c))
	{
		optionInfo.addAvailabilityCondition(IsNotInGame);
	}
	if (c == modgfxquality::Category::Textures)
	{
		optionInfo.setRequiresRestart(true);
	}
	auto valueChanger = OptionsDropdown<int>::make(
		[c]() {
			OptionChoices<int> result;
			for (int l = 0; l < modgfxquality::levelCount(c); ++l)
			{
				result.choices.push_back({ WzString::fromUtf8(modgfxquality::levelName(c, l)), "", l });
			}
			result.setCurrentIdxForValue(modgfxquality::level(c));
			return result;
		},
		[c](const auto &newValue) -> bool {
			return modgfxquality::applyLive(c, newValue);
		}, true
	);
	form->addOption(optionInfo, valueChanger, true);
}

} // namespace

std::shared_ptr<OptionsForm> makeGraphicsOptionsForm()
{
	auto result = OptionsForm::make();
	using modgfxquality::Category;

	// Qualitaet (wie C&C3):
	result->addSection(OptionsSection("Qualität", ""), true);
	{
		auto optionInfo = OptionInfo("gfx.preset", "Voreinstellung", "Setzt alle Qualitätsregler darunter auf einmal. Weicht ein Regler ab, steht hier \"Eigene\".");
		optionInfo.addAvailabilityCondition(IsNotInGame);
		auto valueChanger = OptionsDropdown<int>::make(
			[]() {
				OptionChoices<int> result;
				for (int p = 0; p < modgfxquality::PRESET_COUNT; ++p)
				{
					result.choices.push_back({ WzString::fromUtf8(modgfxquality::presetName(p)), "", p });
				}
				const int preset = modgfxquality::currentPreset();
				if (preset == modgfxquality::PRESET_CUSTOM)
				{
					result.choices.push_back({ WzString::fromUtf8(modgfxquality::presetName(preset)), "", preset, true });
				}
				result.setCurrentIdxForValue(preset);
				return result;
			},
			[](const auto &newValue) -> bool {
				if (newValue == modgfxquality::PRESET_CUSTOM)
				{
					return false;
				}
				return modgfxquality::applyPresetLive(newValue);
			}, true
		);
		result->addOption(optionInfo, valueChanger, true);
	}
	addQualityOption(result, Category::Textures, "gfx.qTextures", "Auflösung und Schärfe der Texturen. Wirkt nach einem Neustart.");
	addQualityOption(result, Category::Shadows, "gfx.qShadows", "Schatten von Einheiten, Gebäuden und Gelände: Auflösung und weiche Kanten.");
	addQualityOption(result, Category::Terrain, "gfx.qTerrain", "Gelände mit Normal- und Glanzkarten: Texturschärfe und wie fein und rund das Geländegitter ist.");
	{
		// MOD (Nutzer 10.12. 22:26): das klassische WZ-Kachelset (aktuelle Fassung mit weichen Uebergaengen) wieder waehlbar
		auto optionInfo = OptionInfo("gfx.terrainStyle", "Geländestil", "Remastered: Gelände mit Normal- und Glanzkarten (Untergrund mit Gestein). Klassisch: die WZ-Bodenkacheln mit weichen Übergängen.");
		optionInfo.addAvailabilityCondition(IsNotInGame);
		auto valueChanger = OptionsDropdown<int>::make(
			[]() {
				OptionChoices<int> result;
				for (int st = 0; st < modgfxquality::TERRAIN_STYLE_COUNT; ++st)
				{
					result.choices.push_back({ WzString::fromUtf8(modgfxquality::terrainStyleName(st)), "", st });
				}
				result.setCurrentIdxForValue(modgfxquality::terrainStyle());
				return result;
			},
			[](const auto &newValue) -> bool {
				return modgfxquality::setTerrainStyleLive(newValue);
			}, true
		);
		result->addOption(optionInfo, valueChanger, true);
	}
	{
		// MOD (Nutzer 10.12. 22:26): Jahreszeiten-Texturset des Gelaendes
		auto optionInfo = OptionInfo("gfx.season", "Jahreszeit", "Standard: Gelände wie gewohnt. Frühling/Sommer: helleres, frisches Grün. Herbst: braunes und gelbes Laub, grauer, nasser Laubteppich, der mit der Zeit dichter wird.");
		auto valueChanger = OptionsDropdown<int>::make(
			[]() {
				OptionChoices<int> result;
				for (int st = 0; st < modgfxquality::SEASON_COUNT; ++st)
				{
					result.choices.push_back({ WzString::fromUtf8(modgfxquality::seasonName(st)), "", st });
				}
				result.setCurrentIdxForValue(modgfxquality::season());
				return result;
			},
			[](const auto &newValue) -> bool {
				modgfxquality::setSeason(newValue);
				return true;
			}, true
		);
		result->addOption(optionInfo, valueChanger, true);
	}
	{
		// MOD (Nutzer 11.12. 03:54 "sachen wie 'weisses Licht' 'Abend' 'Morgenlicht' ... auch im 3D gameplay"): Lichtstimmung
		auto optionInfo = OptionInfo("gfx.lightMood", "Lichtstimmung", "Karte: Licht wie von der Karte vorgegeben. Weißes Licht: neutrales, klares Licht, Sonne hoch. Abend: tiefe Sonne, warmes Orange, lange violette Schatten. Morgen: tiefe Sonne von der anderen Seite, blasses Gold, kühle Schatten.");
		auto valueChanger = OptionsDropdown<int>::make(
			[]() {
				OptionChoices<int> result;
				for (int m = 0; m < modgfxquality::LIGHT_MOOD_COUNT; ++m)
				{
					result.choices.push_back({ WzString::fromUtf8(modgfxquality::lightMoodName(m)), "", m });
				}
				result.setCurrentIdxForValue(modgfxquality::lightMood());
				return result;
			},
			[](const auto &newValue) -> bool {
				modgfxquality::setLightMood(newValue);
				return true;
			}, true
		);
		result->addOption(optionInfo, valueChanger, true);
	}
	{
		// MOD (Nutzer 11.12. 03:54): Sensor-Kontakte als leuchtende Kreise (eigene Einheiten separat ausschaltbar)
		auto optionInfo = OptionInfo("gfx.sensorBlips", "Sensor-Kontakte", "Alle Einheiten im Ortungsbereich deiner Sensoren (Sensortürme, Kommandozentrum, Sensorfahrzeuge) erscheinen als leuchtende Kreise, auch im Nebel des Krieges: grün eigene, blau verbündete, rot feindliche, gelb neutrale. Neuer Feindkontakt: dumpfer Pip.");
		auto valueChanger = OptionsDropdown<int>::make(
			[]() {
				OptionChoices<int> result;
				for (int m = 0; m < modsensorblips::MODE_COUNT; ++m)
				{
					result.choices.push_back({ WzString::fromUtf8(modsensorblips::modeName(m)), "", m });
				}
				result.setCurrentIdxForValue(modsensorblips::mode());
				return result;
			},
			[](const auto &newValue) -> bool {
				modsensorblips::setMode(newValue);
				return true;
			}, true
		);
		result->addOption(optionInfo, valueChanger, true);
	}
	{
		// MOD (Nutzer 11.12. 03:54 "Gras optional abschaltbar machen")
		auto optionInfo = OptionInfo("gfx.grass", "Gras", "Kurzes, sich im Wind wiegendes Gras rund um die Kamera.");
		auto valueChanger = OptionsDropdown<bool>::make(
			[]() {
				OptionChoices<bool> result;
				result.choices = {
					{ WzString::fromUtf8("Aus"), "", false },
					{ WzString::fromUtf8("An"), "", true },
				};
				result.setCurrentIdxForValue(modgfxquality::grass());
				return result;
			},
			[](const auto &newValue) -> bool {
				modgfxquality::setGrass(newValue);
				return true;
			}, true
		);
		result->addOption(optionInfo, valueChanger, true);
	}
	addQualityOption(result, Category::Effects, "gfx.qEffects", "Leuchten (Bloom), Lichter von Mündungsfeuer und Geschossen, Umgebungsverdeckung.");
	addQualityOption(result, Category::Water, "gfx.qWater", "Spiegelkarte für Wasser und Pfützen (Gelände, Einheiten und Gebäude spiegeln sich).");
	addQualityOption(result, Category::Antialiasing, "gfx.qAntialiasing", "Glättet Treppenkanten der 3D-Welt.");

	// Bild:
	result->addSection(OptionsSection("Bild", ""), true);
	{
		auto optionInfo = OptionInfo("gfx.renderResolution", "Render-Auflösung", "Anteil der Bildschirmauflösung, mit dem die 3D-Welt gezeichnet und dann (FSR 1.0) hochgerechnet wird. Die Oberfläche bleibt immer scharf.");
		auto valueChanger = OptionsDropdown<uint32_t>::make(
			[]() {
				OptionChoices<uint32_t> result;
				result.choices = {
					{ WzString::fromUtf8("Voll"), "", 100 },
					{ WzString::fromUtf8("75%"), "", 75 },
					{ WzString::fromUtf8("67%"), "", 67 },
					{ WzString::fromUtf8("50%"), "", 50 },
					{ WzString::fromUtf8("Dynamisch"), WzString::fromUtf8("Passt die Auflösung automatisch an, damit das Spiel flüssig bleibt."), 0 },
				};
				if (!result.setCurrentIdxForValue(war_getRenderResolutionPercent()))
				{
					result.currentIdx = 0;
				}
				return result;
			},
			[](const auto &newValue) -> bool {
				// dynamic resolution keeps the scene targets at native size, the controller drives the per frame fraction from there
				const uint32_t scalePercent = (newValue == 0) ? 100 : newValue;
				if (!gfx_api::context::get().setSceneRenderScale(scalePercent))
				{
					debug(LOG_ERROR, "Failed to set render resolution: %" PRIu32 "%%", scalePercent);
					return false;
				}
				war_setRenderResolutionPercent(newValue);
				return true;
			}, false
		);
		result->addOption(optionInfo, valueChanger, true);
	}
	{
		auto optionInfo = OptionInfo("gfx.vsync", "Vertikale Synchronisation", "");
		auto valueChanger = OptionsDropdown<gfx_api::context::swap_interval_mode>::make(
			[]() {
				OptionChoices<gfx_api::context::swap_interval_mode> result;
				result.choices = {
					{ WzString::fromUtf8("Aus"), "", gfx_api::context::swap_interval_mode::immediate },
					{ WzString::fromUtf8("An"), "", gfx_api::context::swap_interval_mode::vsync },
					{ WzString::fromUtf8("Adaptiv"), "", gfx_api::context::swap_interval_mode::adaptive_vsync }
				};
				result.setCurrentIdxForValue(to_swap_mode(war_GetVsync()));
				return result;
			},
			[](const auto &newValue) -> bool {
				auto canChange = gfx_api::context::get().setSwapInterval(newValue, []() {
					wzPostChangedSwapInterval();
				});
				if (!canChange)
				{
					debug(LOG_INFO, "Vsync mode not supported by system: %d", to_int(newValue));
					return false;
				}
				war_SetVsync(to_int(newValue));
				return true;
			}, false
		);
		result->addOption(optionInfo, valueChanger, true);
	}

	// Atmosphaere (Nutzer 05.12.: Nebel und Wetter bleiben abschaltbar):
	result->addSection(OptionsSection("Atmosphäre", ""), true);
	{
		auto optionInfo = OptionInfo("gfx.fog", "Nebel", "");
		auto valueChanger = OptionsDropdown<bool>::make(
			[]() {
				OptionChoices<bool> result;
				result.choices = {
					{ WzString::fromUtf8("Aus"), "", false },
					{ WzString::fromUtf8("An"), "", true },
				};
				result.setCurrentIdxForValue(pie_GetFogEnabled());
				return result;
			},
			[](const auto &newValue) -> bool {
				if (!newValue)
				{
					pie_SetFogStatus(false);
					pie_EnableFog(false);
				}
				else
				{
					pie_EnableFog(true);
				}
				applySceneEffectSurfaces();
				return true;
			}, false
		);
		result->addOption(optionInfo, valueChanger, true);
	}
	{
		auto optionInfo = OptionInfo("gfx.weather", "Wetter", "Regen und Schnee auf Karten, die Wetter haben.");
		auto valueChanger = OptionsDropdown<bool>::make(
			[]() {
				OptionChoices<bool> result;
				result.choices = {
					{ WzString::fromUtf8("Aus"), "", false },
					{ WzString::fromUtf8("An"), "", true },
				};
				result.setCurrentIdxForValue(atmosGetWeatherEnabled());
				return result;
			},
			[](const auto &newValue) -> bool {
				atmosSetWeatherEnabled(newValue);
				return true;
			}, false
		);
		result->addOption(optionInfo, valueChanger, true);
	}
	{
		// MOD (Nutzer 06.12. 18:00 "die Glowmaps sollen an- und abgeschaltet werden koennen")
		auto optionInfo = OptionInfo("gfx.glowMaps", "Leuchtkarten", "Selbstleuchtende Stellen an Einheiten, Gebäuden und Objekten (Glowmaps), auch nachts sichtbar.");
		auto valueChanger = OptionsDropdown<bool>::make(
			[]() {
				OptionChoices<bool> result;
				result.choices = {
					{ WzString::fromUtf8("Aus"), "", false },
					{ WzString::fromUtf8("An"), "", true },
				};
				result.setCurrentIdxForValue(pie_GetGlowMapsEnabled());
				return result;
			},
			[](const auto &newValue) -> bool {
				pie_SetGlowMapsEnabled(newValue);
				return true;
			}, false
		);
		result->addOption(optionInfo, valueChanger, true);
	}
	{
		// MOD (Nutzer 07.12. 12:34 "kein Fan von steifer Schaerfentiefe ... einzeln abschaltbar, Standard aus")
		auto optionInfo = OptionInfo("gfx.depthOfField", "Schärfentiefe", "Unschärfe vor und hinter dem Blickpunkt der Kamera.");
		auto valueChanger = OptionsDropdown<bool>::make(
			[]() {
				OptionChoices<bool> result;
				result.choices = {
					{ WzString::fromUtf8("Aus"), "", false },
					{ WzString::fromUtf8("An"), "", true },
				};
				result.setCurrentIdxForValue(fog_pass::depthOfFieldEnabled());
				return result;
			},
			[](const auto &newValue) -> bool {
				fog_pass::setDepthOfField(newValue);
				return true;
			}, false
		);
		result->addOption(optionInfo, valueChanger, true);
	}
	// MOD (Nutzer 07.12. 14:47 "Man konnte die schnelligkeit der bewegung, die dichte, die hoehe, entstehungsgeschwindigkeit einstellen")
	{
		struct CloudOpt { const char *key; const char *name; const char *tip; std::vector<const char *> labels; int (*get)(); void (*set)(int); };
		const CloudOpt opts[] = {
			{ "gfx.cloudSpeed", "Wolken: Tempo", "Wie schnell die Wolken mit dem Wind ziehen.", { "Aus", "Langsam", "Normal", "Schnell", "Sturm" }, modclouds::speed, modclouds::setSpeed },
			{ "gfx.cloudDensity", "Wolken: Dichte", "Wie viel vom Himmel bedeckt ist (Regen macht die Wolken zusätzlich dichter).", { "Wenig", "Normal", "Dicht", "Bedeckt" }, modclouds::density, modclouds::setDensity },
			{ "gfx.cloudHeight", "Wolken: Höhe", "Höhe der Wolkenschicht - je tiefer, desto früher sieht man sie beim Herauszoomen.", { "Tief", "Normal", "Hoch" }, modclouds::height, modclouds::setHeight },
			{ "gfx.cloudEvolve", "Wolken: Entstehung", "Wie schnell Wolken entstehen, sich verformen und wieder vergehen.", { "Langsam", "Normal", "Schnell", "Sehr schnell" }, modclouds::evolve, modclouds::setEvolve },
		};
		for (const CloudOpt &o : opts)
		{
			auto optionInfo = OptionInfo(o.key, o.name, o.tip);
			const std::vector<const char *> labels = o.labels;
			int (*get)() = o.get;
			void (*set)(int) = o.set;
			auto valueChanger = OptionsDropdown<int>::make(
				[labels, get]() {
					OptionChoices<int> result;
					for (size_t i = 0; i < labels.size(); ++i) { result.choices.push_back({ WzString::fromUtf8(labels[i]), "", static_cast<int>(i) }); }
					result.setCurrentIdxForValue(get());
					return result;
				},
				[set](const auto &newValue) -> bool {
					set(newValue);
					return true;
				}, false
			);
			result->addOption(optionInfo, valueChanger, true);
		}
	}
	{
		auto optionInfo = OptionInfo("gfx.screenShake", "Bildschirmwackeln", "");
		auto valueChanger = OptionsDropdown<bool>::make(
			[]() {
				OptionChoices<bool> result;
				result.choices = {
					{ WzString::fromUtf8("Aus"), "", false },
					{ WzString::fromUtf8("An"), "", true },
				};
				result.setCurrentIdxForValue(getShakeStatus());
				return result;
			},
			[](const auto &newValue) -> bool {
				setShakeStatus(newValue);
				return true;
			}, false
		);
		result->addOption(optionInfo, valueChanger, true);
	}

	return result;
}
