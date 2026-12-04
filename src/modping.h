// SPDX-License-Identifier: GPL-2.0-or-later
// MOD (Nutzer 04.12. 23:11 "SupCom-Symbole und 'Ping' auf der strategischen Karte - COOL. unbedingt auch fuer die conquest karte!!!
// verschiedene Pings gibt es glaube ich. verschiedene Farben. Die koennen fuer vieles genutzt werden. Landezonen.. Raketenziele....
// Nuklearziele...Transporte... Lasersatellitenziele... oder auch einfach nur klick repsonse. Lass dir viele coole Nutzungen einfallen um
// alle irgendwie unterzubringen. Mit sound auch"):
// Pings wie in Supreme Commander - Ringe in Gelb (Achtung/Markierung), Blau (Bewegen/Transport/Landezone) und Rot (Angriff/Rakete/Atom/
// Lasersatellit), im 3D-Bild flach auf dem Boden mit stehender Tafel und Beschriftung, Pfeile am Bildrand fuer Pings ausserhalb des
// Bildes, Blinken auf der Minikarte, der strategischen Karte und der Feldzug-Karte, dazu die SupCom-Klaenge.
// Setzen: die vier Ping-Knoepfe in der unteren Leiste (dann Klick auf Boden, Minikarte oder strategische Karte; Rechtsklick bricht ab).
// Von selbst: Klick-Rueckmeldung bei Befehlen, Atom-/Raketenziele, Lasersatellit, Faehre/Transport, Landezonen, Angriffe auf die Basis.
// Reine Anzeige (Grafikzeit), kein Spielzustand. Bilder/Klaenge nur im lokalen Mod-Paket (w/scping.py, w/scsound.py) - ohne Paket
// zeichnet das Modul schlichte Kreise.
#pragma once

#include "lib/framework/vector.h"   // muss vor jedem glm-Header kommen (GLM_FORCE_SWIZZLE)
#include <functional>
#include <glm/fwd.hpp>
#include <string>

struct BASE_OBJECT;

namespace modping
{
enum Type
{
	ALERT, MOVE, ATTACK, MARKER,              // die vier SupCom-Pings (Knoepfe)
	NUKE, ROCKET, LASSAT, TRANSPORT, LANDING, UNDERATTACK, CAPTURE, BATTLE,
	CLICK_MOVE, CLICK_ATTACK,                 // Klick-Rueckmeldung (klein, ohne Klang)
	TYPE_COUNT
};

/// Ping im Spiel (Weltpunkte x/y), optional mit eigener Beschriftung
void add(Type t, int worldX, int worldY, const std::string &label = std::string());
/// Ping auf der Feldzug-Karte (u, v = 0..1 der Karte)
void addMap(Type t, float u, float v, const std::string &label = std::string());

/// Ping-Modus (Knopf gedrueckt): der naechste Klick setzt ihn
void arm(Type t);
void disarm();
bool armed();
Type armedType();
/// Klick im Ping-Modus auf Weltpunkt (Boden, Minikarte, strategische Karte)
void placeArmed(const Vector2i &worldPos);

/// Zeichnen: 3D-Bild (nach den Effekten), 2D-Ueberlagerung (Beschriftung, Randpfeile), Minikarte, strategische Karte, Feldzug-Karte
void draw3D(const glm::mat4 &viewMatrix);
void drawOverlay(const glm::mat4 &perspectiveViewMatrix);
void drawRadar(int radarX, int radarY, float pixSizeH, float pixSizeV, const glm::mat4 &modelViewProjection);
void drawOnMap(const std::function<bool(const Vector2i &world, Vector2i &screen)> &project, float scale);
void drawMapPings(const std::function<bool(float u, float v, Vector2i &screen)> &project, float scale);
/// Knopf der unteren Leiste (k = 0..3: Achtung, Bewegen, Angriff, Markierung; state 0 normal, 1 Maus darueber, 2 gedrueckt)
void drawButton(int k, int x, int y, int w, int h, int state);

/// eigenes Objekt getroffen (droid.cpp / structure.cpp): gelber Ping "Wir werden angegriffen!", wenn die Stelle nicht im Blick ist
/// (hoechstens einer je Gegend alle 12 s)
void onUnderAttack(const BASE_OBJECT *obj);

/// neues Spiel / Laden / Beenden
void reset();
}
