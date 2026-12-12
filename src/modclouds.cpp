// SPDX-License-Identifier: GPL-2.0-or-later
// MOD (Nutzer 07.12. 14:47): Wolken-Zustand und -Einstellungen - siehe modclouds.h
#include "lib/framework/frame.h"
#include "modclouds.h"

#include "lib/gamelib/gtime.h"

#include <algorithm>
#include <cmath>

namespace modclouds
{
namespace
{
int s_speed = 2, s_density = 1, s_height = 1, s_evolve = 1;   // Standard: Normal
const float SPEED_MUL[SPEED_LEVELS] = { 0.f, 0.7f, 1.6f, 3.2f, 6.f };   // (12.12.) Normal etwas schneller: das Ziehen soll sichtbar sein
const float DENSITY_COVER[DENSITY_LEVELS] = { 0.66f, 0.57f, 0.50f, 0.42f };   // (12.12.) etwas mehr Wolken (Morrowind-Bilder)   // (Test 07.12.) Normal: Haufenwolken mit Luecken
const float HEIGHT_BASE[HEIGHT_LEVELS] = { 900.f, 1100.f, 1280.f };
const float EVOLVE_MUL[EVOLVE_LEVELS] = { 0.4f, 1.f, 2.5f, 5.f };
constexpr float THICKNESS = 550.f;
constexpr double WRAP = 200000.0;   // s - Genauigkeit der Gleitkommazahlen im Shader (einmal in gut zwei Tagen ein Sprung)

double s_wind = 0.0, s_evolveT = 0.0;
unsigned s_last = 0;
bool s_haveLast = false;
float s_rain = 0.f;
bool s_surface = true;
}

int speed() { return s_speed; }
int density() { return s_density; }
int height() { return s_height; }
int evolve() { return s_evolve; }
void setSpeed(int level) { s_speed = std::clamp(level, 0, SPEED_LEVELS - 1); }
void setDensity(int level) { s_density = std::clamp(level, 0, DENSITY_LEVELS - 1); }
void setHeight(int level) { s_height = std::clamp(level, 0, HEIGHT_LEVELS - 1); }
void setEvolve(int level) { s_evolve = std::clamp(level, 0, EVOLVE_LEVELS - 1); }

void update(float rain, bool surface)
{
	// Echtzeit (laeuft stetig): graphicsTime ist je Welt/Ebene eine andere und springt beim Zeichnen mehrerer Welten hin und her
	const unsigned now = realTime;
	if (!s_haveLast)
	{
		s_haveLast = true;
		s_last = now;
		// anderer Anfang je Sitzung: nie zweimal derselbe Himmel
		s_wind = static_cast<double>(realTime % 100000u) / 1000.0 + 37.0;
		s_evolveT = static_cast<double>(realTime % 1000000u) / 997.0;
	}
	// (Test 07.12.) die Spielzeit springt (neue Partie, Laden) - dann nur weiterzaehlen, nie neu anfangen: ein Neuanfang je Sprung liess
	// die Wolken (und ihre Schatten auf den Einheiten) von Bild zu Bild springen
	if (now < s_last) { s_last = now; }
	const double dt = std::min(0.5, static_cast<double>(now - s_last) / 1000.0);
	s_last = now;
	s_wind = std::fmod(s_wind + dt * SPEED_MUL[s_speed], WRAP);
	s_evolveT = std::fmod(s_evolveT + dt * EVOLVE_MUL[s_evolve], WRAP);
	s_rain = std::max(0.f, rain);
	s_surface = surface;
}

float windTime() { return static_cast<float>(s_wind); }
float evolveTime() { return static_cast<float>(s_evolveT); }
float coverThreshold() { return DENSITY_COVER[s_density] - 0.18f * std::min(s_rain, 1.f); }
float baseHeight() { return HEIGHT_BASE[s_height]; }
float thickness() { return THICKNESS; }

glm::vec4 terrainUniform()
{
	return glm::vec4(windTime(), evolveTime(), coverThreshold(), s_surface ? std::min(s_rain, 1.f) : -1.f);
}
}
