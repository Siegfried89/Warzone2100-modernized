// SPDX-License-Identifier: GPL-2.0-or-later
// MOD (Nutzer 07.12. 14:47 "Man konnte die schnelligkeit der bewegung, die dichte, die hoehe, entstehungsgeschwindigkeit einstellen ...
// niemals gleich"): Zustand der Wolken - Windzeit und Entstehungszeit laufen je nach Einstellung, gemeinsam fuer die Wolkenschicht
// (fog_pass / mod_clouds.glsl) und die Wolkenschatten auf Gelaende und Modellen. Einstellungen im Grafik-Menue (Standard eingebaut).
#pragma once

#include "lib/framework/vector.h"   // muss vor jedem glm-Header kommen (GLM_FORCE_SWIZZLE)
#include <glm/vec4.hpp>

namespace modclouds
{
/// Stufen der Einstellungen (Index der Auswahl im Menue)
constexpr int SPEED_LEVELS = 5;    ///< Aus, Langsam, Normal, Schnell, Sturm
constexpr int DENSITY_LEVELS = 4;  ///< Wenig, Normal, Dicht, Bedeckt
constexpr int HEIGHT_LEVELS = 3;   ///< Tief, Normal, Hoch
constexpr int EVOLVE_LEVELS = 4;   ///< Langsam, Normal, Schnell, Sehr schnell

int speed();
int density();
int height();
int evolve();
void setSpeed(int level);
void setDensity(int level);
void setHeight(int level);
void setEvolve(int level);

/// je Bild: Zeiten weiterzaehlen (rain = aktuelle Regenstaerke 0..1.5, surface = Oberflaeche - sonst keine Wolken)
void update(float rain, bool surface);

float windTime();       ///< s (mit Tempo gewichtet)
float evolveTime();     ///< s (mit Entstehung gewichtet)
float coverThreshold(); ///< Bedeckungsschwelle (kleiner = mehr Wolken), Regen eingerechnet
float baseHeight();     ///< Unterkante der Schicht (Welthoehe)
float thickness();
/// Gelaende: x Windzeit, y Entstehungszeit, z Schwelle, w >= 0 Schatten an (Regen), < 0 aus
glm::vec4 terrainUniform();
}
