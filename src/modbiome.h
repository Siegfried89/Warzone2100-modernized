// SPDX-License-Identifier: GPL-2.0-or-later
//
// MOD (01.12.): Gelaende-Variante ("Biom") fuer Wuestenkarten im Gefecht.
// "Gruen" tauscht die Bodenkacheln des Wuesten-Kartensatzes gegen die Kacheln aus
// texpages/gruen-<Groesse>/ (gleiche Nummern, gleiche Bodentypen) und die Radarfarben
// gegen texpages/gruen.radar. Gewaehlt im Gefechtsmenue, gespeichert im Spielstand (modstate.json).
// Kampagne und Herausforderungen bleiben immer beim Standard.

#ifndef __INCLUDED_SRC_MODBIOME_H__
#define __INCLUDED_SRC_MODBIOME_H__

#include <cstdint>

struct iIMDShape;
class WzString;

namespace modbiome
{
enum class Biome : uint8_t
{
	Standard = 0,
	Gruen = 1,
	MaydayWueste = 2,   // (Wunsch 05.12. M2) Mayday-Wuestentexturen auf dem Wuesten-Kartensatz
	// (Wunsch 12.12. 14:08 "mehrere neue Planeten und biome ... sand, strände, wüsten, Dünen, Wälder wie Endor von Star wars, Berge und
	// Eisberge wie in sanctuary"; CC0-Fotoscans erlaubt 14:12): Kachel- und Untergrund-Saetze aus dem Biom-Paket (tools: w/biome_cc0.py)
	Duenen = 3,         // Wuestenwelt mit Duenen, Tafelbergen, Rissboden
	Strand = 4,         // Straende, nasser Sand, Kiesel, Kuestengras
	Wald = 5,           // Endor-Wald: Nadelboden, Moos, Laub, bemooster Fels
	Gebirge = 6,        // Gebirge: Geroell, Schichtgestein, Felsrasen
	Eis = 7,            // Schnee und Eis, dunkler Fels mit Schneebaendern
	// (Wunsch 12.12. 16:28 "Angenehmes grüne Maps mit schönem Wasser im Stil wie in Supreme Commander ... Auch das spezielle rot von Maps
	// in Supcom"): weich, hell, wenig Kontrast
	SupComGruen = 8,    // sattes Gruen mit Erdflecken, Sandstraende, tuerkises Wasser (SupCom-Inselkarten)
	SupComRot = 9,      // rote Welt: roter Sand, rote Huegel, orange-roter Rissboden
	// (Nutzer 12.12. 17:09 "A und B - beide behalten Finde beide sehr gut."): 8/9 = gedaempfte Fassung (B), 10/11 = kraeftige (A)
	SupComGruenKraeftig = 10,   // sattes Hellgruen
	SupComRotKraeftig = 11,     // leuchtendes Orange-Rot
	Count
};

/// Biom-Familie fuer Dunst, Wetter, Farbstimmung und Wasser (die kraeftigen SupCom-Fassungen verhalten sich wie ihre gedaempften)
Biome family(Biome b);

/// Anzeigename (Gefechtsmenue)
const char *biomeName(Biome b);

/// Bodenkachel-Satz, der jetzt gilt: 0 Standard, sonst die Nummer des Bioms (1 gruen, 2 Mayday-Wueste, 3.. Biom-Paket)
int tileVariant();
/// Verzeichnis-Stamm der Ersatzkacheln zur Variante ("gruen", "mdwueste", "duenen", ...)
const char *tileVariantDir(int variant);

/// (05.12. M2) Mayday-Wueste aktiv (Gefecht + Wuesten-Kartensatz): eigene Kacheln, Radarfarben und Untergruende (Normal/Hoch)
bool maydayDesert();
/// Untergrund-Liste fuer den Wuesten-Kartensatz (Mayday-Wueste: tileset/tertilesc1hwGtype_mdwueste.txt, falls vorhanden)
const char *arizonaGroundTypes();

/// Biom aus einer Zahl (Spielstand, Gefechtsmenue)
Biome fromInt(int v);

/// Auswahl im Gefechtsmenue (gilt fuer das naechste Gefecht)
Biome chosen();
void choose(Biome b);

/// Beim Spielstart: Gefecht aus dem Mod-Menue nimmt die Auswahl, alles andere den Standard
void startGame(bool fromSkirmishMenu);

/// Biom der laufenden Partie (Spielstand)
Biome active();
void setActive(Biome b);

/// Sollen jetzt die gruenen Kacheln geladen werden? (Gefecht + Wuesten-Kartensatz + Gruen)
bool greenTiles();

/// Gruene Ersatz-Baeume: Wuesten-Baeume/-Buesche werden zu Kamera-Aufstellern (Mayday-Baeume) mit eigenem
/// Bodenschatten. variant (z. B. aus der Lage) waehlt unter den gruenen Baeumen. false = kein Ersatz
struct GreenTree
{
	const iIMDShape *sprite = nullptr;   // senkrechte Flaeche, Ursprung am Stammfuss, zeigt nach +z
	const iIMDShape *shadow = nullptr;   // flach am Boden, Schatten zeigt nach +x
};
bool greenTree(const WzString &featureId, uint32_t variant, GreenTree &out);

/// (Wunsch 12.12. 16:28 "EInfache Baummodelle nicht vergesse. (eher wie im supreme commander Stil ...)"): in den Biomen aus dem
/// Biom-Paket werden die Wuesten-Baeume und -Buesche zu Baeumen im SupCom-Stil (features/cp_*.glb: gekreuzte Karten mit Alpha-Textur,
/// 17:56 "Versuch an Supcom heranzukommen im Stil"); fehlt das Modell (kein Baum-Paket), bleibt das Originalmodell (nullptr)
const iIMDShape *biomeTree(const WzString &featureId, uint32_t variant);

/// texLoad meldet, womit geladen wurde; nach dem Laden eines Spielstands wird bei Abweichung neu geladen
void noteLoaded(int variant);
void syncAfterLoad();
}

#endif // __INCLUDED_SRC_MODBIOME_H__
