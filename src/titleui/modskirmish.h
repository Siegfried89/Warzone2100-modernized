// SPDX-License-Identifier: GPL-2.0-or-later
// MOD (Wunsch 30.11. 22:44 / 01.12. 02:47): Gefechts-Menue im Stil des Flotten-Designers - alles auf einen Blick, ein Klick pro Einstellung.
// Drei Spalten (Karte mit Vorschau / Spieler mit Team, Staerke, Startplatz / Regeln), Schnellwahl oben, START unten. Ersetzt im Gefecht den
// alten Spielerkasten, die Optionsliste und den Chat des Mehrspieler-Lobbybildschirms; Zustand und Spielstart laufen ueber dieselben Wege
// wie bisher (NetPlay.players, game, startMultiplayerGame).
#pragma once

#include <memory>

class WzMultiplayerOptionsTitleUI;

namespace modskirmishui
{
/// neues Menue benutzen (immer, ausser bei Herausforderungen - die behalten ihren eigenen Bildschirm)
bool enabled();
/// aufbauen (statt Spielerkasten, Optionsliste und Chat)
void build(const std::shared_ptr<WzMultiplayerOptionsTitleUI> &ui);
/// nach jeder Aenderung (Spieler, Karte, Optionen): Werte neu zeigen
void refresh();
/// beim Verlassen: Kartenvorschau wieder bildschirmfuellend
void shutdown();
}
