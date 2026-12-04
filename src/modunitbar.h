// SPDX-License-Identifier: GPL-2.0-or-later
// MOD (Nutzer 04.12. 21:25 "Die Modelle werden in einer unteren Leiste (wie bei StarCraft 1) in einem leuchtend gruenen Gitternetz angezeigt.
// Und klein, sodass 3 uebereinander und viele nebeneinander Platz haben. Im Prinzip genau wie in StarCraft 1."): Auswahl-Leiste unten.
// Jede ausgewaehlte Einheit als Drahtgitter-Bild ihres echten Modells (Rumpf, Antrieb, Tuerme) - Farbe nach Lebenspunkten wie in StarCraft
// (gruen -> gelb -> rot). Eine einzelne Einheit gross mit Namen und Lebensbalken. Klick = nur diese Einheit, Umschalt+Klick = abwaehlen,
// Strg+Klick = alle gleichen Einheiten der Auswahl. Rahmen und Befehlsfeld: Supreme Commander (Nutzer: "Der Rest des Balkens unten soll erstmal zu 100 % aus Supreme commander
// genommen werden") - schwarzer Balken ueber die ganze Breite, Multifunktionsfeld hinter den Sechseck-Knoepfen, Einheitenfeld, Befehlsfeld
// mit 12 Knoepfen (Stopp, Patrouille, Bewachen, Reparatur, Basis, Recyceln, Feuerart, Verfolgen/Nachsetzen/Halten). Die SupCom-Bilder
// liegen nur im lokalen Mod-Paket (images/scui.img, w/scui.py); ohne Paket ein schlichter dunkler Balken.
#pragma once

namespace modunitbar
{
/// jedes Bild im Spiel (hci): Leiste anlegen/zeigen
void tick();
/// Spielende / Menue
void shutdown();
/// die Leiste zeigt Kartenname und Spielzeit selbst (display3d laesst sie dann weg - sie laegen unter dem Balken)
bool ownsClock();
/// Hoehe des Balkens unten (0 wenn nicht sichtbar) - Randpfeile u. a. bleiben darueber
int reservedBottom();
}
