// SPDX-License-Identifier: GPL-2.0-or-later
// MOD (Nutzer 11.12. 03:54 "Fuer den Bomber noch einen Button mit Teppichbombardierungs-Modus (genau wie beim Steilfeuer). Nicht nur neue
// Waffen, auch alte bisherige Waffen sollen das koennen, mit einem Button den Feuermodus umaendern. Die eine Ladung teilt sich dann in viele
// auf. Aber wirklich viele, und es soll nur 1 Run sein. Eine lange breite Strecke"):
//  - Flieger (VTOL) mit Anflug-Waffen bekommen den Modus-Knopf des Steilfeuers (gleicher Zweitbefehl DSO_ARTILLERY, eigener Hinweistext).
//  - Im Modus loest der erste Schuss eine "Bombenkette" aus: ALLE verbleibenden Ladungen ALLER Anflug-Waffen des Fliegers fallen in diesem
//    einen Anflug, aufgeteilt in viele kleine (8 je Ladung, 16 bis 48 je Waffe), nacheinander ueber 0,9-2,5 s (Streckenlaenge / Tempo).
//    Zielpunkte: eine gerade Strecke von knapp vor dem Flieger ueber das Ziel hinweg (12 Kacheln lang, 4 breit, seitlich gestreut) - der
//    Streifen bleibt lang und gerade, auch wenn der Flieger waehrend des Abwurfs schon abdreht. Erst danach gilt der Flieger als leer und
//    fliegt nachladen.
//    Gesamtschaden 350 % der Ladungen (verteilt), einzelne Einschlaege entsprechend schwach - gegen Gruppen, nicht gegen Einzelziele.
//    Jede Teilladung trifft im ganzen Splash-Radius mit ihrem Anteil des vollen Bombenschadens; der Anteil wirkt nach der Panzerung.
//  - Spiellogik: ganzzahlig + gameRand, Fortschritt in proj_UpdateAll (gleich auf allen Rechnern); Schaden je Geschoss ueber
//    PROJECTILE::modDamagePct. Laufende Ketten (wenige Sekunden) werden nicht gespeichert.
#pragma once

#include <cstdint>
#include "lib/framework/vector.h"

struct DROID;
struct WEAPON;

namespace modcarpet
{
/// Flieger mit mindestens einer Anflug-Waffe (vtolAttackRuns > 0)?
bool supported(const DROID *psDroid);
/// Teppich-Modus an (Zweitbefehl gesetzt)?
bool active(const DROID *psDroid);
/// Kette dieses Fliegers laeuft gerade (combFire feuert dann nicht selbst)?
bool busy(const DROID *psDroid);
/// aus combFire: Kette starten statt eines Schusses. true = erledigt (combFire gibt dann true zurueck)
bool fire(WEAPON *psWeap, DROID *psDroid, const Vector3i &target, int weaponSlot, uint32_t fireTime);
/// je Spieltakt (proj_UpdateAll): faellige Teilladungen abwerfen
void update();
/// Schadens-Prozentsatz fuer das naechste erzeugte Geschoss (proj_SendProjectileAngled liest ihn; 100 = normal)
int pendingDamagePct();
/// Spielbeginn/Laden: laufende Ketten verwerfen
void reset();
}
