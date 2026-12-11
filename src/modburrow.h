// SPDX-License-Identifier: GPL-2.0-or-later
// MOD (Nutzer 11.12. 03:54 "einen Grabepanzer (aehnlich wie in command and conquer) der sich in den Boden eingraben kann (an der Oberflaeche),
// aber AUCH mit einem speziellen Befehl (in den Untergrund graben kann! und dann dort an einem Platz (der freigemacht wird, oder bei Gebaeuden
// versetzt wird) dort unten ankommt. ... Einheiten die es koennen sollen ohne Probleme wechseln koennen. Es soll in der Umgebung gut aussehen
// mit guten Animationen"):
// Grabepanzer = Fahrzeug mit dem Antrieb "Burrowing Drill Tracks" (ModBurrowTracks; vorn ein grosser Bohrkopf, modburrowdrill.pie).
//  - Knopf "Eingraben" (Zweitbefehl DSO_ARTILLERY): das Fahrzeug graebt sich an Ort und Stelle ein (sinkt bis auf den Turm in den Boden,
//    Erdbrocken und Staub, der Bohrer dreht); eingegraben bewegt es sich nicht und nimmt nur noch 35 % Schaden. Ein Fahrbefehl oder
//    nochmal der Knopf: es graebt sich wieder aus und faehrt los.
//  - Knopf "Tunnel" (Zweitbefehl DSO_MINECLEAR, einmalig): es bohrt sich senkrecht in den Untergrund (bzw. aus dem Untergrund nach oben)
//    und kommt an derselben Stelle an - unten wird eine Kammer freigelegt und ans Gangnetz angebunden; steht dort ein Gebaeude, taucht es
//    am naechsten freien Feld auf.
// Spielzustand: Ablauf je Fahrzeug (deterministisch in der Spielschleife), Anzeige: Absinken, Bohrer, Brocken.
#pragma once

#include <cstdint>
#include <vector>

#include "lib/framework/vector.h"   // muss vor jedem glm-Header kommen (GLM_FORCE_SWIZZLE)
#include <glm/mat4x4.hpp>
#include "lib/ivis_opengl/piedef.h"

struct DROID;
struct GameWorld;
struct iIMDShape;

namespace modburrow
{
/// ist es ein Grabepanzer?
bool isBurrower(const DROID *psDroid);
/// jeden Spielschritt
void tick(GameWorld &world);
/// darf sich nicht bewegen (graebt sich ein/aus oder ist eingegraben/im Tunnel)
bool frozen(const DROID *psDroid);
/// Schaden (eingegraben: 35 %)
unsigned scaleDamage(const DROID *psDroid, unsigned damage);
/// Anzeige: Absinken in den Boden (true = out ist gesetzt)
bool sink(const DROID *psDroid, glm::mat4 &out);
/// Anzeige: Bohrkopf vorn am Rumpf (drehend beim Graben/Fahren)
bool drawDrill(const DROID *psDroid, bool bButton, const iIMDShape *body, const glm::mat4 &bodyMatrix, const glm::mat4 &viewMatrix, int colour,
               PIELIGHT brightness, int pieFlag, int pieFlagData, float stretchDepth);
/// MOD (Nutzer 11.12. 19:02 "mit WASD 3rd Person selbst durch den Boden graben koennen (schraeg), wie in Minecraft bis man im Untergrund
/// ankommt"): Eingaben des Pilot-Modus fuer einen Grabepanzer (je Bild): Schub -1..1 (W/S), Drehen -1..1 (A = +1), Neigen -1..1 (Q = hinab).
/// Q an der Oberflaeche beginnt das freie Graben: der Panzer bohrt sich in Fahrtrichtung schraeg ins Blockvolumen (modvoxel); unten
/// angekommen (Untergrund-Tiefe) wechselt er in den Untergrund, zurueck an der Oberflaeche faehrt er wieder normal.
void pilotInput(const DROID *psDroid, float throttle, float turn, float pitch);
/// graebt frei (Lage kommt vom Grabepanzer selbst, nicht aus der Bewegung)
bool digging3d(const DROID *psDroid);
/// Spielschritt-Bewegung: true = erledigt (moveUpdateDroid ueberspringen)
bool tunnelDrive(DROID *psDroid);
/// Kamera beim freien Graben: Drehpunkt (Welt x, Hoehe, -y wie playerPos), Gieren/Neigen (WZ-Winkel), Abstand
bool tunnelCamera(const DROID *psDroid, Vector3i &pivot, int &yaw, int &pitch, float &dist);
/// neues Spiel
void reset();
/// Spielstand
void saveFull(std::vector<int64_t> &out);
void loadFull(const std::vector<int64_t> &in);
}
