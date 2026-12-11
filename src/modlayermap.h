// SPDX-License-Identifier: GPL-2.0-or-later
// MOD: Eigene Karte je Ebene (Untergrund / Orbit) fuer die drei Ebenen von Metal Fatigue.
//
// Aufbau: Jede Ebene ist eine vollstaendige Karte (Kacheln, Blockier- und Hilfskarten). Es liegt immer genau eine davon in
// gameWorld.map ("aktive Karte"); die beiden anderen liegen hier im Zwischenspeicher. Das Umschalten tauscht nur die Zeiger
// (kostet nichts). Regeln:
//   - Die Spielschleife (Nachrichten + Spielschritt) laeuft immer mit der Oberflaechen-Karte; Einheiten einer anderen Ebene werden
//     nur waehrend ihres eigenen Schrittes (Bewegung, Sicht, Wegfindung) in ihre Karte "hineingeschaltet" (Scope).
//   - Zeichnen und Mauseingaben laufen mit der angezeigten Ebene (setView), damit Gelaende, Hoehen, Mausauswahl und Minikarte stimmen.
//   - Solange niemand eine andere Ebene benutzt (kein Objekt ausserhalb der Oberflaeche, Anzeige = Oberflaeche), ist alles ein No-Op.
//
// Die Zusatzkarten werden deterministisch aus der Oberflaechenkarte erzeugt (gleiche Karte -> gleiche Hoehlen auf jedem Rechner).
#pragma once

#include <cstdint>
#include <string>
#include <vector>
#include "modlayer.h"

struct WorldMapState;

namespace modlayermap
{
using modlayer::Layer;
// (03.12.) Ebenen je Planet (Untergrund, Oberflaeche, Orbit, Hochorbit) nach modlayer::config(); erzeugt werden alle beim Start.
// Grafikspeicher (Gelaende-Zustand) nur fuer die zuletzt gezeigten Ebenen.

/// Zusatzkarten erzeugen (idempotent). Muss mit der Oberflaechenkarte in gameWorld.map aufgerufen werden, nach dem Kartenladen.
/// Gibt true zurueck, wenn die Karten bereitstehen.
bool ensureWorlds();
/// gibt es die Zusatzkarten?
bool worldsExist();
/// Ebene, deren Karte gerade in gameWorld.map liegt
Layer resident();
/// angezeigte Ebene (die Karte, die ausserhalb der Spielschleife aktiv ist)
Layer viewLayer();

/// Die Karte der Ebene in gameWorld.map legen (wenn noetig die bisherige in den Zwischenspeicher). Nur ueber Scope/setView benutzen.
void bring(Layer l);

/// Waehrend der Lebensdauer liegt die Karte der Ebene in gameWorld.map; danach wieder die vorherige.
/// Ohne Zusatzkarten ist das ein No-Op.
class Scope
{
public:
	explicit Scope(Layer l);
	~Scope();
	Scope(const Scope &) = delete;
	Scope &operator=(const Scope &) = delete;
private:
	Layer prev_;
	bool active_;
};

/// Schaltet die Ebene um, die ausserhalb der Spielschleife angezeigt wird (Gelaende, Beleuchtung, Minikarte werden neu aufgebaut).
/// Wird beim Ueberblenden in der Mitte aufgerufen.
void setView(Layer l);
/// MOD (03.12.): aus markTileDirty/dirtyAllSectors - aendert sich die Karte einer gerade nicht angezeigten Ebene (Spielschleife in deren
/// Karte), wird das fuer deren aufgehobenen Gelaende-Zustand gemerkt statt den angezeigten zu markieren. true = erledigt
bool interceptTileDirty(int tileX, int tileY);
bool interceptAllDirty();
/// einmal pro Bild (Zeichnen): erledigt aufgeschobene Aufgaben (Gelaende neu aufbauen nach Grabungen)
void tick();
/// (11.12.) Gelaende einer Ebene neu aufbauen lassen (angezeigt: zu Beginn des naechsten Bildes, sonst beim naechsten Zeigen) -
/// fuer das Blockvolumen (durchbrochene Kacheln)
void rebuildLayerTerrain(Layer l);

/// Hoehe des Bodens der Ebene an einem Weltpunkt (unabhaengig davon, welche Karte gerade aktiv ist)
int32_t heightAt(Layer l, int worldX, int worldY);
/// Feld ist massiver Fels / Leere (nicht begehbar) in dieser Ebene
bool isSolid(Layer l, int tileX, int tileY);
/// (04.12.) Untergrund: liegt zwischen zwei Weltpunkten eine Felswand? (die Gaenge haben eine Decke: kein Sehen, kein Schuss - auch kein
/// Moerser - durch oder ueber die Wand; nur im selben Gang ohne Wand dazwischen)
bool caveWallBetween(Layer l, const Vector2i &a, const Vector2i &b);

/// Im Untergrund eine Kammer (Radius rad, Felder) um (tx,ty) freilegen, an das Gangnetz anbinden und fuer den Spieler (und Verbuendete)
/// im Umkreis revealRad als erkundet markieren. Fuer Schaechte und die Kammer unter jeder Basis. Deterministisch.
void openSite(Layer under, int tileX, int tileY, int player, int rad, int revealRad);

/// MF-Bohren: ein Felsfeld im Untergrund aufbohren (wird begehbar). Berechnet Hoehen, Sperrkarte, Kontinente und Licht neu und
/// deckt das Umfeld (Radius revealRad) fuer den Spieler auf. false, wenn das Feld schon offen oder ungueltig ist. Deterministisch.
bool drillTile(Layer under, int tileX, int tileY, int player, int revealRad);
/// (Wunsch 07.12. 15:38 Kristallhoehlen) im massiven Fels des Untergrunds verborgene Kristallhoehlen: Wert 0..1 je Feld (fest nach Planet
/// und Lage); ab CRYSTAL_POCKET ist das Feld Teil einer Hoehle. Bohrt man an eine heran, oeffnet sich die ganze Hoehle (drillTile).
constexpr float CRYSTAL_POCKET = 0.70f;   // (11.12. "Weniger und kleinere Kristallfelder"): vorher 0,66
float crystalZone(int planet, int tileX, int tileY);
/// MOD (11.12., Nutzer 10.12. 22:26 "Selten Seen im Untergrund ... und Fluesse im Untergrund (seltener als auf der Oberflaeche), wenn es
/// Fluesse gibt dann sollen die auch ab und zu zu einem See fuehren" / "neue Bodenart: Lavafelder/Fluesse. Im Prinzip wie Wasser, aber nicht
/// mit Hover, sondern nur mit Untergrundflugzeugen passierbar"): im massiven Fels verborgene Seen, Fluesse (nur in Seenaehe, muenden in
/// einen See) und Lavafelder/-fluesse - fest nach Planet und Lage; bohrt man heran, oeffnet sich die ganze Grotte samt Ufer (drillTile).
/// Lava ist eine Mod-Zusatzkachel (gesperrt wie Fels, auch fuer Hover; Flieger fliegen darueber), Seen sind Wasserkacheln.
constexpr uint16_t MOD_TILE_LAVA = 2046;
enum Liquid : uint8_t { LIQ_NONE = 0, LIQ_LAKE = 1, LIQ_LAVA = 2 };
Liquid liquidAt(int planet, int tileX, int tileY);
/// Lava-Feld der angezeigten Karte?
bool isLavaTile(int tileX, int tileY);

/// (17.11.) gebohrte Felder in Reihenfolge, je vier Werte (x, y, Spieler + 1000 x Planet, Aufdeckradius) - fuer den Spielstand; drillTile() spielt sie wieder ein
const std::vector<int> &drillLog();
/// (01.12.) Kachel gehoert zu einem Untergrund-Raster (Boden oder Wand, ein durchgehendes MF-Bild): keine Kachel-Uebergaenge untereinander
bool isRasterTile(unsigned tile);
/// alles freigeben (Spielende, neue Karte)
void reset();
/// MOD (16.11. 22:58): echte MF-Asteroiden unter den Orbit-Inseln (Weltposition des Modell-Ursprungs = Oberkante der Plattform)
struct IslandModel
{
	std::string model;
	int worldX = 0;
	int worldY = 0;
	int rot = 0;          // x 90 Grad
	float scale = 1.f;
};
const std::vector<IslandModel> &orbitIslandModels();
/// MOD (01.12. 23:46, Weltraum-Gefecht modspacemap): passendes MF-Asteroiden-Modell fuer eine Plattform (Rechteck x0,y0 w x h Felder);
/// false = keine MF-Asteroiden-Daten
bool asteroidFor(int x0, int y0, int w, int h, IslandModel &out);
/// MOD (02.12., Weltraumkarten): Plattform genau in der Form einer MF-Insel (je Formfeld k x k Felder) -> deren eigener Asteroid in
/// k-facher Groesse (wie im Orbit). cells: w*h Felder des Rechtecks x0,y0 (1 = Plattform). Sonst asteroidFor
bool asteroidForCells(int x0, int y0, int w, int h, const std::vector<uint8_t> &cells, IslandModel &out);
/// Plattform-Kachel (Nummer relativ zu MOD_TILE_ISLAND0) fuer Feld x,y: Muster der groessten MF-Plattform, nie Fels; -1 = keine Daten
int platformTile(int x, int y);
/// MOD (17.11.): Farbe des Planetenbodens unter dem Orbit (Oberflaechenkarte, je Feld, mit Relief). true, wenn gerade die
/// Orbit-Karte in gameWorld.map liegt; rgb dann gesetzt.
bool orbitFloorColour(int x, int y, uint8_t rgb[3]);
}
