// SPDX-License-Identifier: GPL-2.0-or-later
// MOD (Wunsch 04.12. 14:15 "C2 Variante 2": nichts fliegt raus, jedes Gebaeude bekommt ueber eine Fraktion eine Aufgabe):
// Aufgaben der bisher funktionslosen Gebaeude (Gebaeude-Inventar, Spalte "Vorschlag"), Teil 1:
//   Solarpaneele X24/Y22/Z13 +1 Energie/s, Solarfeld (Mayday) +2/s, Materiewandler X3/Y3/Z3 +3/s, Kuehlturm neben einem Kraftwerk +1 je 2 s,
//   bewohnte Siedlungshaeuser (einem Spieler gehoerend) +1 je 5 s, Huette +2 Einheiten-Limit (bei Zerstoerung fliehen 2 Scav-Infanteristen),
//   Schrottlager: zerstoerte Einheiten im Umkreis von 8 Feldern bringen dem Besitzer 10 % ihrer Kosten, Ruinen der Siedlungen = Deckung
//   (Infanterie daneben +25 % Panzerung), Absturzstelle: ein Lkw daneben birgt einmalig 300 Energie.
// Teil 2: Munitionsdepot (Lager 3) - Verteidigung im Umkreis feuert 15 % schneller; Rechenzentren und Speziallabore +10 % Forschung je Stueck.
#pragma once

struct DROID;
struct STRUCTURE;
struct BASE_OBJECT;

namespace modbldfx
{
/// einmal je Spieltick (wirkt hoechstens einmal je Spielsekunde)
void tick();
/// zusaetzliches Einheiten-Limit (Huetten)
int extraDroids(unsigned player);
/// Panzerung eines Objekts nach Deckung (Infanterie neben einer Ruine: +25 %)
int coverArmour(const BASE_OBJECT *psObj, int armour);
/// Feuerpause eines Angreifers: Verteidigungsanlagen bis 6 Felder um ein Munitionsdepot (Lager 3) des Besitzers feuern 15 % schneller
unsigned firePause(const BASE_OBJECT *psAttacker, unsigned pause);
/// Forschungspunkte einer Forschungseinrichtung: je Rechenzentrum (MF X7/Y7/Z7) und je Speziallabor (Artillerie/Waffen/Optik) +10 %,
/// zusammen hoechstens +50 %
unsigned researchPoints(unsigned player, unsigned points);
void onDroidDestroyed(const DROID *psDroid);
void onStructureDestroyed(const STRUCTURE *psStruct);
}
