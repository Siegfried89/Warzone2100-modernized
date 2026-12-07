// SPDX-License-Identifier: GPL-2.0-or-later
// MOD (Wunsch 07.12. 13:56): Waffen-Werkstatt der Hull Forge - Waffen-Varianten bauen (Wirkung einer Waffe, Modell einer anderen,
// Zahl der Strahlen). Daten: modweapvar. Geoeffnet ueber den Knopf "Weapons" in der Hull Forge (Hauptmenue und Spiel).
#pragma once

#include <memory>

struct W_SCREEN;

namespace modweapforge
{
bool isOpen();
/// ueber dem Bildschirm below oeffnen (die Hull Forge bleibt darunter offen)
bool open(const std::shared_ptr<W_SCREEN> &below, bool inMenu);
void close();
/// je Bild (von der Hull Forge gerufen, solange offen)
void tick();
void shutdown();
}
