// SPDX-License-Identifier: GPL-2.0-or-later
// MOD (Nutzer 11.12. 03:54 "Neuer Shadereffekt: ein Schimmern fliegt quer und schraeg ueber das ganze Modell. Wie ein gruener Strahl/Linie,
// wie wenn das Schiff/Fahrzeug gescannt wuerde. Wie in Star Trek. Auch hier ist die Schnelligkeit einstellbar"): Scan-Linie. Solange gesetzt,
// bekommt jedes gezeichnete Modell einen zusaetzlichen additiven Durchgang, in dem eine schraege Linie in der Scanfarbe von unten nach oben
// ueber das Modell laeuft (modcamo.glsl modScanShade); phase 0..1 = Lage der Linie zwischen Unter- und Oberkante des Modells.
// Eigener Header, damit piedef.h (in fast jeder Datei) unveraendert bleibt.
#pragma once

#include "lib/ivis_opengl/pietypes.h"

/// Scan-Linie fuer die folgenden Modelle (bis pie_ClearModelScan); strength 0..1
void pie_SetModelScan(PIELIGHT colour, float phase, float strength);
void pie_ClearModelScan();

/// MOD (Nutzer 11.12. 03:54 "fuege eine Lichtquelle im Editor hinzu (Sonne), die man in der Position und Helligkeit einstellen kann. Ausserdem
/// Sachen wie 'weisses Licht', 'Abend', 'Morgenlicht'"): Licht fuer Knoepfe/Vorschauen (Hull Forge) ersetzen - Richtung relativ zum
/// WZ-Knopflicht (Drehung um die Hochachse und Hoehe in Grad), Farbe/Staerke von Sonnen- und Grundlicht. on = false: wieder WZ-Licht.
void pie_SetButtonLight(bool on, float turnDeg = 0.f, float heightDeg = 0.f, float diffR = 1.f, float diffG = 1.f, float diffB = 1.f,
                        float ambR = 1.f, float ambG = 1.f, float ambB = 1.f);
