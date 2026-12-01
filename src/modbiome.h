// SPDX-License-Identifier: GPL-2.0-or-later
//
// MOD (01.12.): Gelaende-Variante ("Biom") fuer Wuestenkarten im Gefecht.
// "Gruen" tauscht die Bodenkacheln des Wuesten-Kartensatzes gegen die Kacheln aus
// texpages/gruen-<Groesse>/ (gleiche Nummern, gleiche Bodentypen) und die Radarfarben
// gegen texpages/gruen.radar. Gewaehlt im Gefechtsmenue, gespeichert im Spielstand (modstate.json).
// Kampagne und Herausforderungen bleiben immer beim Standard.

#ifndef __INCLUDED_SRC_MODBIOME_H__
#define __INCLUDED_SRC_MODBIOME_H__

#include <cstdint>

struct iIMDShape;
class WzString;

namespace modbiome
{
enum class Biome : uint8_t
{
	Standard = 0,
	Gruen = 1,
	Weltraum = 2,   ///< (Wunsch 01.12. 18:53 "Nur Weltraum"): Gefecht im tiefen Raum - Himmelskugel, verwaschener Weltraum als Boden
};

/// (Wunsch 01.12. 18:46 "Ebene: Normal / Nur Orbit / Nur Untergrund / Nur Weltraum"): Auswahl "Ebene" im Gefechtsmenue (0 Normal, 3 Weltraum)
int chosenLevel();
void chooseLevel(int level);
/// laufende Partie im tiefen Weltraum? (Gefecht mit Ebene "Weltraum")
bool spaceActive();
/// Bodenkachel-Satz, der jetzt gilt: 0 Standard, 1 gruen, 2 Weltraum
int tileVariant();

/// Auswahl im Gefechtsmenue (gilt fuer das naechste Gefecht)
Biome chosen();
void choose(Biome b);

/// Beim Spielstart: Gefecht aus dem Mod-Menue nimmt die Auswahl, alles andere den Standard
void startGame(bool fromSkirmishMenu);

/// Biom der laufenden Partie (Spielstand)
Biome active();
void setActive(Biome b);

/// Sollen jetzt die gruenen Kacheln geladen werden? (Gefecht + Wuesten-Kartensatz + Gruen)
bool greenTiles();

/// Gruene Ersatz-Baeume: Wuesten-Baeume/-Buesche werden zu Kamera-Aufstellern (Mayday-Baeume) mit eigenem
/// Bodenschatten. variant (z. B. aus der Lage) waehlt unter den gruenen Baeumen. false = kein Ersatz
struct GreenTree
{
	const iIMDShape *sprite = nullptr;   // senkrechte Flaeche, Ursprung am Stammfuss, zeigt nach +z
	const iIMDShape *shadow = nullptr;   // flach am Boden, Schatten zeigt nach +x
};
bool greenTree(const WzString &featureId, uint32_t variant, GreenTree &out);

/// texLoad meldet, womit geladen wurde; nach dem Laden eines Spielstands wird bei Abweichung neu geladen
void noteLoaded(int variant);
void syncAfterLoad();
}

#endif // __INCLUDED_SRC_MODBIOME_H__
