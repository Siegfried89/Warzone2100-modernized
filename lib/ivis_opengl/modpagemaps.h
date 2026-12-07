// SPDX-License-Identifier: GPL-2.0-or-later
// MOD (Nutzer 07.12. 00:47 "Normalenkarten ... sollten sie alle schon laengst haben. Alle Gebaeude und Einheiten"; "die Glanzkarten muessen
// genauso STARK sein, dass man es beim Spielen sofort sieht - die Sonne soll oefters mal in Metall blitzen, an kleinen Stellen, nicht immer";
// "Eingebackene Verschattung ... ein starker Punkt"): fuer jede WZ-Texturseite ohne eigene Karten erzeugt das Spiel beim ersten Laden
//   <seite>_cpao.png     Farbe mit eingebackener Verschattung (Fugen und Ecken dunkler)
//   <seite>_cpnm.png     Normalenkarte (Tangentenraum, aus der Helligkeit: hell = erhaben, zwei Massstaebe)
//   <seite>_cpglint.png  Glanzkarte: Materialien aus der Farbe (Metall glaenzt, Lack mittel, Gummi matt), erhabene Metallkanten blitzen
//                        in Flecken ueber 0,75 (scharfer Sonnenreflex); "_glint" = das Modell bleibt klassisch hell
// und legt sie im Benutzerordner unter cache/pagemaps/ ab (danach nur noch geladen). Kein Platz im Spielpaket, gilt automatisch auch fuer
// neue Seiten. Abgestimmt mit tools/collapse/pagemaps_gen.py.
#pragma once

#include <string>

namespace modpagemaps
{
/// Ordner der erzeugten Karten (im Suchpfad, vor texpages/ zu pruefen)
const char *cacheDir();
/// Karten fuer diese Seite bereit? Erzeugt sie beim ersten Mal (nur fuer unveraenderte WZ-Seiten aus texpages/, nicht fuer Effekte).
/// Liefert die Namen der drei Karten.
bool ensure(const std::string &page, std::string &colour, std::string &normal, std::string &glint);
}
