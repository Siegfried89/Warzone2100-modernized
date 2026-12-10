// SPDX-License-Identifier: GPL-2.0-or-later
/*
	This file is part of Warzone 2100 (Collapse Protocol mod).

	MOD (Nutzer 05.12. 22:04 "Schmeiss alles was von der WZ-Grafikeinstellungen und Code ist raus, sobald du die bessere Alternative
	hast ... keine tausenden verschiedenen Einstellungen, die miteinander in Konflikt geraten"): Grafikqualitaet wie in C&C3 - eine
	Voreinstellung (Niedrig/Mittel/Hoch/Ultra) und wenige Regler (Texturen, Schatten, Terrain, Effekte, Wasser, Kantenglaettung).
	Jede Stufe setzt die inneren Werte (Schattenaufloesung, Bloom, SSAO, ...) zusammen - widerspruechliche Kombinationen gibt es nicht.
	Fest: HDR-Licht an, Terrain "Remastered" (Normal-/Glanzkarten), keine MSAA-Kantenglaettung (nur SMAA), Hochskalierung FSR 1.0.
*/
#pragma once

#include <string>

namespace modgfxquality
{

enum class Category
{
	Textures = 0,
	Shadows,
	Terrain,
	Effects,
	Water,
	Antialiasing,
	Count
};

constexpr int CATEGORY_COUNT = static_cast<int>(Category::Count);
constexpr int PRESET_COUNT = 4;   // Niedrig, Mittel, Hoch, Ultra
constexpr int PRESET_CUSTOM = -1; // "Eigene" (Regler weichen von jeder Voreinstellung ab)
constexpr int PRESET_DEFAULT = 1; // Mittel (Nutzer 16.11.: "mein PC wird heiss" - nicht zu hoch starten)

struct Levels
{
	int lv[CATEGORY_COUNT] = {};
	int &operator[](Category c) { return lv[static_cast<int>(c)]; }
	int operator[](Category c) const { return lv[static_cast<int>(c)]; }
};

int levelCount(Category c);
const char *levelName(Category c, int level);   // deutsche Anzeige
const char *categoryName(Category c);
const char *configKey(Category c);
const char *presetName(int preset);

Levels presetLevels(int preset);
/// aktuelle Stufen (aus der Einstellungsdatei oder dem Menue)
const Levels &current();
int level(Category c);
/// Voreinstellung, die zu den aktuellen Stufen passt, sonst PRESET_CUSTOM
int currentPreset();

/// beim Laden der Einstellungen (vor dem Grafikstart): innere Werte aus den Stufen setzen
void applyConfig(const Levels &levels);
/// im Menue: eine Stufe sofort anwenden (false = nicht moeglich, z. B. Schattenkarten nicht unterstuetzt)
bool applyLive(Category c, int level);
/// im Menue: alle Regler auf eine Voreinstellung
bool applyPresetLive(int preset);
/// Stufen, die nur ausserhalb einer Partie geaendert werden koennen (Texturen, Terrain, Effekte)
bool onlyOutsideGame(Category c);

/// MOD (Nutzer 10.12. 22:26 "Das WZ classic Texturenset fuers Gelaende (unsere aktuellste Version davon!) wieder in die Optionen
/// reinnehmen"): Gelaendestil neben den Stufen - 0 = Remastered (Normal-/Glanzkarten), 1 = Klassisch (die WZ-Kacheln mit weichen
/// Uebergaengen). Gehoert zu keiner Voreinstellung (die Voreinstellungen aendern ihn nicht).
constexpr int TERRAIN_STYLE_COUNT = 2;
int terrainStyle();
const char *terrainStyleName(int style);
void setTerrainStyleConfig(int style);   // beim Laden der Einstellungen (vor applyConfig)
bool setTerrainStyleLive(int style);     // im Menue (ausserhalb einer Partie)

} // namespace modgfxquality
