// SPDX-License-Identifier: GPL-2.0-or-later
// MOD (Nutzer 06.12. 21:36 "Beim Klick auf den Research-Button im Conquest-Modus wechselt es in die 3D-Map!? Das soll ganz normal ohne
// weiteres auf der Conquest-Map sein. Die 3D-Karten sind eigentlich nur noch zum Kaempfen da (wie in Rome Total War), nicht zum Bauen
// oder Forschen."): Forschungsfenster direkt auf der Eroberungskarte - Forschungsplaetze mit Fortschritt, sofort fertig kaufen,
// Beschleunigung, verfuegbare Themen und gesperrte Einheiten ("was fehlt noch"). Arbeitet nur mit dem Feldzug-Stand (modcqunits).
#pragma once

namespace modcqresearch
{
bool isOpen();
void open();
void close();
/// Eingaben in diesem Bild (Maus, Rad, Esc); true = das Fenster ist offen und hat sie bekommen
bool input(float W, float H);
/// zeichnet das Fenster ueber die Karte (nur wenn offen)
void draw(float W, float H);
/// Meldung fuer die Statuszeile der Karte (leer = keine); wird beim Lesen geleert
const char *takeMessage();
void shutdown();
}
