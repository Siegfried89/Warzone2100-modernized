// SPDX-License-Identifier: GPL-2.0-or-later
// MOD (Nutzer 11.12. 03:54 "Saemtliche Sensoren bekommen eine neue Faehigkeit (auch das Kommandozentrum dient als Sensor, weil es ja einen
// rotierenden Sensor hat): Alle Einheiten werden auf dem Schlachtfeld auch im Nebel des Krieges als kleine leuchtende Kreisicons dargestellt.
// Freundliche oder eigene gruen (eigene Einheiten separat ausschaltbar), feindliche rot, verbuendete blau, neutrale gelb. Dabei soll es ab
// und zu mal einen dumpfen Pip geben (nur wenn ein neues erscheint, nicht jede Sekunde)"):
// Sensor-Quellen des Spielers: Sensortuerme/-bunker (auch Artillerie-, VTOL- und Gegenbatterie-Sensoren), Kommandozentrum, Sensor-Fahrzeuge.
// Ihr Ortungsbereich = 1,6 x Sensorreichweite (Radar reicht weiter als die Sicht). Jede Einheit darin wird als leuchtender Kreis auf dem
// Schlachtfeld gezeigt, auch im Nebel und hinter Huegeln. Gruen eigene, blau Verbuendete, rot Feinde, gelb Neutrale (Scavenger).
// Neuer feindlicher Kontakt: dumpfer Pip (hoechstens alle 4 s). Nur Anzeige (keine Spiellogik). Einstellung in den Grafik-Optionen.
#pragma once

#include "lib/framework/vector.h"   // muss vor jedem glm-Header kommen (GLM_FORCE_SWIZZLE)
#include <glm/fwd.hpp>

namespace modsensorblips
{
/// 0 aus, 1 nur fremde Einheiten, 2 auch eigene
int mode();
void setMode(int m);
const char *modeName(int m);
constexpr int MODE_COUNT = 3;
/// 2D-Ueberlagerung (nach der 3D-Szene)
void drawOverlay(const glm::mat4 &perspectiveViewMatrix);
void reset();
void shutdown();
}
