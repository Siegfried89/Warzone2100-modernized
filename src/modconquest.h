#pragma once
// MOD (Wunsch 01.12. B3/B6, 04.12.): Eroberungskarte - Schlacht um einen Sektor: Spielstart aus der Karte, Ergebnis zurueck auf die Karte.
// Der Bildschirm selbst liegt in titleui/modconquest.cpp.
namespace modconquest
{
bool consumeAutostart();     // multiint: die Schlacht startet ohne Halt in den Spieleinstellungen
bool battleGreen();
bool battleDesert();         // (05.12. M2) multiint: Wuesten-Sektor -> Mayday-Wueste          // multiint: Wald-Sektor -> gruenes Biom auf dem Wuesten-Kartensatz
void tick();                 // hci: in der Schlacht Startkasse setzen (zugeteilte Energie) und Kassenstand merken
void onGameOver(bool won);
bool battleActive();         // (06.12.) laufende Feldzug-Schlacht (Spielmenue: Waffenstillstand anbieten)
void declareDraw();          // (06.12.) Waffenstillstand: Unentschieden, Front nach dem Kraefteverhaeltnis   // wrappers displayGameOver: Sieg/Niederlage der laufenden Schlacht merken
bool titleReturn();          // frontend runTitleMenu: nach der Schlacht zurueck auf die Eroberungskarte (Ergebnis eingetragen)
}
