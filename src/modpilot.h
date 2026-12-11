// SPDX-License-Identifier: GPL-2.0-or-later
// MOD (Nutzer 11.12. 03:54 "Weltraumschlacht ... im WASD Modus wie in einem space Action game selber das Raumschiff oder kleine Jaeger
// fliegen lassen ... falls nur eine simple Addition notwendig ist - entscheide bitte Du den fuer die Engine und den Spielfluss effizientesten
// Weg"): Pilot-Modus. Eine eigene Einheit waehlen und die Verfolger-Kamera einschalten (Leertaste, wie bisher) - dann steuert man sie
// direkt: W Schub (fliegt/faehrt in Blickrichtung), S bremsen/zuruecksetzen, A/D drehen, Strg feuern (auf das Ziel vor dem Bug).
// Ohne Eingabe haelt sie an (Raumschiffe schweben). Die Kamera folgt hinter der Einheit (Verfolger-Kamera der Engine).
// Umsetzung: die Tasten werden in gewoehnliche Befehle (Fahren zu einem Punkt voraus, Angriff) uebersetzt - damit laeuft alles ueber das
// Netz wie jeder andere Befehl, die Spiellogik bleibt unveraendert (2D-Bewegung, die Hoehe der Flieger macht die Engine).
// (Nutzer 11.12. 19:02 "Raumschiffe koennen sich auch nach unten und oben bewegen. Komplett frei im 3 Dimensionalen Raum" / "Was spricht
// eigentlich dagegen einen 3 xy Z Punkt anzulegen?"): Q/E = hinab/hinauf. Flieger und Raumschiffe halten eine eigene Flughoehe (frei
// zwischen knapp ueber dem Boden und weit oben); der Grabepanzer neigt den Bohrer und graebt sich frei durch den Fels (modburrow/modvoxel).
#pragma once

#include <cstdint>

struct DROID;

namespace modpilot
{
/// jedes Bild (Oberflaeche): Tasten lesen, Befehle geben
void frame();
/// ist der Pilot-Modus gerade aktiv? (dann scrollen W/A/S/D nicht die Kamera, Q/E drehen sie nicht)
bool active();
/// eigene Flughoehe (Zusatz ueber der ueblichen Flughoehe, Welt-Einheiten; 0 = wie immer). Spielzustand der Bewegung.
int flightOffset(const DROID *psDroid);
/// neues Spiel
void reset();
}
