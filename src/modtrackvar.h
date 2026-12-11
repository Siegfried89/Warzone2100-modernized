// SPDX-License-Identifier: GPL-2.0-or-later
// MOD (Nutzer 11.12. 03:54 "Noch mehrere Versionen des Kettenantriebes machen. AAA Qualitaet. Als Trapez dass unten laenger ist, Als Trapez
// das oben laenger ist, (Rhomboid Tank tracks), und eine Variante die ein konisches Langloch beschreibt (hinten dicker als vorne)"):
// Die vier neuen Kettenformen (tools/collapse/track_variants_gen.py, modtrk_<form>_m.pie, gebaut wie prmtrk2) werden je Rumpf genau auf
// dessen Kettenlaufwerk (tracked01) eingepasst: Lage und Breite der Ketten, Laenge, Hoehe - auch fuer die Modelle der Art-Revolution-Grafik
// und Rumpfe aus Mod-Paketen. Die eingepasste Fassung entsteht beim Laden als eigenes Modell (gleiche Textur). Nur Anzeige.
#pragma once

#include <string>

struct iIMDBaseShape;

namespace modtrackvar
{
/// Kettenform basePie (z. B. "modtrk_tzl_m.pie") eingepasst auf das Kettenlaufwerk ref; ref == nullptr: die Grundform
iIMDBaseShape *fitted(const std::string &basePie, const iIMDBaseShape *ref);
/// (11.12. "Quadratische Duesenantriebe ... UEF gunship"): die Duesen-Gondeln basePie (tools/collapse/squarejet_gen.py, Gondeln bei
/// x = +-24, Ausleger bis x = +-9) an die Seiten des Rumpfes body gesetzt und mit ihm skaliert
iIMDBaseShape *fittedPods(const std::string &basePie, const iIMDBaseShape *body);
}
