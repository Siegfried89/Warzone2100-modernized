// SPDX-License-Identifier: GPL-2.0-or-later
// MOD (Nutzer 10.12. 22:26 "Und ausserdem beliebig viele Anhaenger upgradebar, indem man auf die Einheit klickt und sich ein kleines
// Upgrade-/Erweiterungsmenue oeffnet. Das werden wir fuer spaetere Superstrukturen und riesige Raumschiffe auch brauchen (nicht durch
// Baufahrzeuge bauen oder durch Unit-Editor). Jedes einzelne Anhaengerteil koennte theoretisch abgeschossen werden."):
// Erweiterung eines Fahrzeugs um Anhaenger. Ein Zug ist ein Verbundrumpf "CompBody_RRTransportTrain[N]" (1..6 Anhaenger, je eine Vorlage
// in composites/). Anhaengen/Abkoppeln tauscht den Rumpf gegen die Vorlage mit einem Anhaenger mehr/weniger (Lebenspunkte, Gewicht und
// Tempo werden neu gerechnet); Anhaengen kostet Energie, Abkoppeln gibt einen Teil zurueck. Unter Beschuss: faellt der Zug unter die
// Haelfte seiner Lebenspunkte, wird der letzte Anhaenger zerstoert (Explosion an seiner Stelle) - der Zug faehrt mit einem weniger weiter.
// Die Knoepfe stehen im Befehlsfenster der Einheit (modrosette). Allgemein gehalten (Erweiterungsstufen je Vorlagen-Reihe), damit
// spaetere Superstrukturen/Raumschiffe dieselbe Mechanik nutzen koennen.
#pragma once

struct DROID;
struct GameWorld;

namespace modtrailer
{
constexpr int MAX_TRAILERS = 6;
constexpr int ADD_COST = 60;       // Energie je Anhaenger
constexpr int REMOVE_REFUND = 30;

/// Fahrzeug mit Anhaenger-Erweiterung?
bool isTrain(const DROID *psDroid);
/// Anzahl Anhaenger (0, wenn kein Zug)
int count(const DROID *psDroid);
/// +1 / -1 Anhaenger (false = nicht moeglich: Grenze, Energie, keine Vorlage)
bool add(DROID *psDroid);
bool remove(DROID *psDroid);
/// jeden Spielschritt: Anhaenger unter Beschuss verlieren
void tick(GameWorld &world);
void reset();
}
