// SPDX-License-Identifier: GPL-2.0-or-later
// MOD (Wunsch 17.11. 18:02): "Der normale Vanilla-Beton-MG-Bunker (der weisse Standardbunker) ist das Upgrade (wird wie ein Modul
// verwendet) fuer den Scavenger-Bunker. Muss aber erforscht werden."
//
// stats/structupgrades.json (Mod-Paket, bunkermine.py): { "Ausbau": "Grundbauwerk", ... }. Ein Ausbau kann genau auf ein eigenes,
// fertiges Grundbauwerk gesetzt werden (Bauvorschau, Bauauftrag, KI) und ersetzt es beim Baubeginn - wie ein Modul auf der Fabrik.
// (29.11.) Auf freiem Boden wird er wie jedes andere Bauwerk gebaut (Ausbau UND eigenes Bauwerk).
// Alles laeuft ueber gewoehnliche Bauauftraege und Spielzeit (Mehrspieler-synchron).
#pragma once

struct STRUCTURE;
struct STRUCTURE_STATS;

#include <vector>

namespace modupgrade
{
/// ist das ein Ausbau (kann auf sein Grundbauwerk gesetzt werden)?
bool isUpgrade(const STRUCTURE_STATS *psStats);
/// darf psNew (Ausbau) an die Stelle von psOld gebaut werden? (eigenes, fertiges Grundbauwerk)
bool canReplace(const STRUCTURE_STATS *psNew, const STRUCTURE *psOld, unsigned player);

/// MOD (Wunsch 24.11. 16:27 "Bunker in Stellungen ... Man muss sie selbst hineinbauen koennen. Evtl. Modulfunktion verwenden"):
/// stats/structcombine.json { "Grundbauwerk": { "gesetztes Bauwerk": "Ergebnis" } } - das gewoehnliche Bauwerk aus dem Baumenue
/// (z. B. Betonbunker) wird in ein eigenes, fertiges Grundbauwerk (Sechseck-Stellung) hineingebaut und ergibt das Ergebnis-Bauwerk
/// (Betonbunker in der Stellung), wie ein Modul. Das Ergebnis selbst steht nicht im Baumenue.
/// Ergebnis, wenn psPlaced auf psOld gesetzt wird (eigenes, fertiges Grundbauwerk), sonst nullptr
STRUCTURE_STATS *combineResult(const STRUCTURE_STATS *psPlaced, const STRUCTURE *psOld, unsigned player);
/// dasselbe fuer die Stelle (Welt), an der gebaut werden soll (das Bauwerk auf diesem Feld)
STRUCTURE_STATS *combineAt(const STRUCTURE_STATS *psPlaced, int worldX, int worldY, unsigned player);
/// ergibt psPlaced irgendwo hineingebaut psResult? (weitere Bauer helfen dann an der Baustelle mit)
bool combinesInto(const STRUCTURE_STATS *psPlaced, const STRUCTURE_STATS *psResult);

// MOD (Nutzer 11.12. 19:02): neues Upgrade-System - Bauwerk per Klick umbauen (auf/ab), Module per Klick (stats/modstructfamilies.json)
/// erforschte Umbau-Ziele des eigenen, fertigen Bauwerks (nach Preis sortiert)
std::vector<STRUCTURE_STATS *> switchOptions(const STRUCTURE *psOld, unsigned player);
/// das Modul, das dieses Bauwerk noch bekommen kann (nullptr = keines)
STRUCTURE_STATS *moduleFor(const STRUCTURE *ps, unsigned player);
/// Kosten des Umbaus psOld -> psNew (Aufwerten: neuer Preis minus 80 % des alten; Abwerten: voller neuer Preis)
int switchCost(const STRUCTURE_STATS *psOld, const STRUCTURE_STATS *psNew, unsigned player);
/// steht nicht mehr im Baumenue (Module; Familienmitglieder ausser dem Kopf)
bool hiddenInBuildMenu(const STRUCTURE_STATS *st, unsigned player);
/// buildStructureDir: darf das Bauwerk auf diesem Feld fuer einen laufenden Umbau ersetzt werden?
bool forcedReplace(const STRUCTURE *psOld);
/// baut sich das Bauwerk gerade selbst um?
bool isSelfBuilding(const STRUCTURE *ps);
/// Spielzustand (auf allen Rechnern gleich, ueber STRUCTUREINFO_MOD_SWITCH)
void startSwitch(STRUCTURE *psOld, STRUCTURE_STATS *psNew);
void startModule(STRUCTURE *ps);
/// je Spieltakt: Umbauten bauen sich selbst fertig
void tick();
void reset();
}
