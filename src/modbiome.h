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

namespace modbiome
{
enum class Biome : uint8_t
{
	Standard = 0,
	Gruen = 1,
};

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

/// texLoad meldet, womit geladen wurde; nach dem Laden eines Spielstands wird bei Abweichung neu geladen
void noteLoaded(bool green);
void syncAfterLoad();
}

#endif // __INCLUDED_SRC_MODBIOME_H__
