// SPDX-License-Identifier: GPL-2.0-or-later
// MOD (Nutzer 04.12. 21:25 "viele Grafiken und Sounds erstmal 1 zu 1 aus Supreme Commander herausnehmen und benutzen ... Den
// Nuklearpilz, der selber gemacht wurde, wieder loeschen - SupCom hat bessere"): Nachbau des Partikelsystems von Supreme Commander.
// Liest die Original-Emitter (scfx/emitters.json, aus effects.scd von w/scfx.py) und spielt sie wie SupCom ab: Kurven ueber die
// Emitter-Lebenszeit (Ausstossrate, Lebensdauer, Richtung, Geschwindigkeit, Beschleunigung, Widerstand, Start-/Endgroesse, Drehung,
// Rampenwahl), Farbe = Partikeltextur x Rampentextur ueber das Partikelalter, Ueberblendung Alpha oder additiv. Effekt-Traeger bewegen
// angehaengte Emitter (wie die Projektile der SupCom-Effektskripte). Reine Anzeige (Grafikzeit), kein Einfluss auf das Spiel.
// Das SupCom-Material liegt NUR im lokalen Mod-Paket - ohne Paket zeigt das Modul nichts.
#pragma once

#include "lib/framework/vector.h"   // muss vor jedem glm-Header kommen (GLM_FORCE_SWIZZLE)
#include <glm/fwd.hpp>
#include <string>

namespace modscfx
{
/// sind die SupCom-Effekte im Paket vorhanden?
bool available();
/// Atomexplosion wie die UEF-Atombombe in SupCom (Ablauf aus UEFNukeEffectController01); worldPos = (x, Hoehe, y) der Karte
void nukeAt(const Vector3i &mapPos);
/// alle Emitter einer Effekt-Liste (EffectTemplates.lua, z. B. "TNukeRings01") an einer festen Stelle
void templateAt(const std::string &tmpl, const Vector3i &mapPos, float scale = 1.f);
/// (05.12.) Effekt-Liste an fester Stelle fuer eine Dauer (endlose Emitter wie Muendungsfeuer laufen so lange, z. B. waehrend ein Laser
/// strahlt)
void templateFor(const std::string &tmpl, const Vector3i &mapPos, float seconds, float scale = 1.f);
/// jedes Bild: Partikel erzeugen, bewegen und zeichnen (nach den Objekten im 3D-Bild)
void draw3D(const glm::mat4 &viewMatrix);
/// neues Spiel / Laden / Beenden
void reset();
}
