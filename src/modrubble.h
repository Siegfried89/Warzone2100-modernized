// SPDX-License-Identifier: GPL-2.0-or-later
// MOD (Nutzer 10.12. 22:26 "Beim Abbau sollen auch solche Brocken herunterfallen auf den Boden, die dann 'weggeraeumt' werden muessen von
// den Radladern (automatischer Befehl)" / "Beim Beschiessen der Waende brechen Brocken von der Wand weg und bleiben als Felsbrocken auf dem
// Boden"): Abbau-Brocken im Untergrund. Beim Durchbohren eines Felsfeldes fallen ein bis drei Brocken aus der Wand auf den neuen Boden. Die
// Radlader (Rock-Raiders-Lader) fahren ohne Auftrag selbst hin und raeumen sie weg; jeder weggeraeumte Haufen bringt etwas Energie (wie das
// Erz bei den Rock Raiders). Die Brocken behindern niemanden (nur Anzeige + Spielwert Energie).
#pragma once

#include "lib/framework/vector.h"
#include <glm/glm.hpp>
#include <cstdint>
#include <vector>

struct DROID;
struct GameWorld;

namespace modrubble
{
/// Felsfeld (tileX, tileY) im Untergrund wurde durchbohrt; from = Lage des Bohrenden (die Brocken fallen zu ihm hin)
void spawnFromWall(int planet, int tileX, int tileY, const Vector2i &from);
/// ist das ein Radlader, der Brocken wegraeumt?
bool isLoader(const DROID *psDroid);
/// jeden Spielschritt (Spielschleife)
void tick(GameWorld &world);
/// zeichnen (display3d)
void draw(const glm::mat4 &viewMatrix);
void reset();
/// Spielstand
void saveFull(std::vector<int64_t> &out);
void loadFull(const std::vector<int64_t> &in);
}
