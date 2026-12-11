// SPDX-License-Identifier: GPL-2.0-or-later
// MOD: Die drei Ebenen von Metal Fatigue (Orbit / Oberflaeche / Untergrund): Knoepfe mit weichem Wechsel der Anzeige (current()),
// jede Ebene mit eigener Karte (modlayermap), Schaechte zwischen Oberflaeche und Untergrund, Flieger in den Orbit.
//
// Spielzustand (Ebene je Objekt, deterministisch aus der Spielschleife): Einheiten und Bauwerke liegen auf der Oberflaeche (Standard), im
// Untergrund oder im Orbit. Objekte auf verschiedenen Ebenen sehen, beschiessen und stoeren sich nicht. In jeder Ebene fahren Einheiten
// auf deren eigener Karte mit ihrem echten Antrieb (im Untergrund blockiert Fels; Gaenge bohrt das Bohrfahrzeug). Zwischen Oberflaeche und Untergrund wechselt eine
// Einheit, indem sie zu einem eigenen Schacht (A0LayerShaft) faehrt. Ohne Objekte ausserhalb der Oberflaeche aendert sich im Spiel nichts.
#pragma once

#include <cstdint>
#include <string>
#include "lib/framework/vector.h"   // muss vor jedem glm-Header kommen (GLM_FORCE_SWIZZLE)
#include "lib/framework/frame.h"
#include "statsdef.h"

struct SIMPLE_OBJECT;
struct BASE_OBJECT;
struct DROID;
struct STRUCTURE;
struct STRUCTURE_STATS;
struct PROJECTILE;

namespace modlayer
{
// MOD (Nutzer 03.12. 15:23 "modular ... so viele Ebenen wie man will ... Mehrere Planeten eines Sonnensystems ... je Planet 4 Ebenen
// Untergrund, Oberflaeche, und lower Orbit, und Hochorbit. Die Planeten haben die Verbindung ueber die Hochorbit-Ebene"):
// Eine Ebene ist (Planet, Art). Planet 0 Oberflaeche ist die geladene Karte (HOME); alle anderen Ebenen erzeugt modlayermap.
// Vergleich Ebene == Art (z. B. layerOf(d) == ORBIT) prueft nur die Art (jeder Planet), Ebene == Ebene die genaue Ebene.
enum Kind : uint8_t
{
	UNDERGROUND = 0,
	SURFACE = 1,
	ORBIT = 2,
	HIGHORBIT = 3,
	DEEP = 4,          // (Nutzer 11.12. 03:54 "Es soll noch eine zweite Untergrund-Ebene geben, die noch tiefer ist")
};
constexpr int KINDS = 5;
constexpr int OLD_KINDS = 4;   // Spielstaende vor dem 11.12. (ohne Tief-Untergrund): Ebenen-Nummer = Planet * 4 + Art
constexpr int MAX_PLANETS = 8;
constexpr int MAX_LAYERS = KINDS * MAX_PLANETS;

struct Layer
{
	uint8_t id = SURFACE;
	constexpr Layer() = default;
	constexpr Layer(Kind k) : id(static_cast<uint8_t>(k)) {}   // Art auf Planet 0
	static constexpr Layer of(int planet, Kind k) { Layer l; l.id = static_cast<uint8_t>(planet * KINDS + static_cast<int>(k)); return l; }
	static constexpr Layer fromIndex(int i) { Layer l; l.id = static_cast<uint8_t>((i >= 0 && i < MAX_LAYERS) ? i : static_cast<int>(SURFACE)); return l; }
	constexpr Kind kind() const { return static_cast<Kind>(id % KINDS); }
	constexpr int planet() const { return id / KINDS; }
	constexpr int index() const { return id; }
	constexpr Layer with(Kind k) const { return of(planet(), k); }   // andere Art auf demselben Planeten
	/// (11.12.) die Untergrund-Ebene "dieses Ortes": Tief-Untergrund bleibt Tief-Untergrund, sonst der Untergrund des Planeten
	constexpr Layer under() const { return kind() == DEEP ? *this : with(UNDERGROUND); }
	constexpr bool deep() const { return kind() == DEEP; }
	constexpr bool operator==(const Layer &o) const { return id == o.id; }
	/// Vergleich mit einer Art: (11.12.) der Tief-Untergrund IST ein Untergrund (Fels, Gaenge, Licht, Bohren ...) - "== UNDERGROUND" gilt
	/// auch dort; genau unterscheiden mit kind()
	constexpr bool operator==(Kind k) const { return kind() == k || (k == UNDERGROUND && kind() == DEEP); }
};
constexpr Layer HOME = Layer(SURFACE);   // Oberflaeche von Planet 0 = die geladene Karte (Spielschleife)

/// Welt-Aufbau einer Partie (Gefechtsmenue: Ebenen zu-/abschalten, Zahl der Planeten). Gespeichert im Spielstand.
struct WorldConfig
{
	int planets = 1;          // 1 .. MAX_PLANETS
	bool underground = true;
	bool orbit = true;
	bool highOrbit = true;
	bool deep = true;         // (11.12.) Tief-Untergrund unter dem Untergrund (nur mit Untergrund)
	/// (Nutzer 11.12. 03:54 "Space battles koennen im komplett leeren Raum stattfinden"): Hochorbit als leerer Raum - nur zwei, drei
	/// kleine Andock-Plattformen ohne Stege, dazwischen Leere fuer Flieger/Raumschiffe; darunter dreht sich der Planet
	bool emptySpace = false;
	bool operator==(const WorldConfig &o) const { return planets == o.planets && underground == o.underground && orbit == o.orbit && highOrbit == o.highOrbit && deep == o.deep && emptySpace == o.emptySpace; }
};
/// Auswahl im Gefechtsmenue (gilt fuer das naechste Gefecht)
WorldConfig chosenConfig();
void chooseConfig(const WorldConfig &c);
/// beim Spielstart: Gefecht aus dem Menue nimmt die Auswahl, Kampagne/Herausforderung den Standard (Untergrund + Orbit, ein Planet)
void startGame(bool fromSkirmishMenu);
/// Aufbau der laufenden Partie
const WorldConfig &config();
void setConfig(const WorldConfig &c);
/// gibt es diese Ebene in der laufenden Partie?
bool exists(Layer l);
/// gibt es diese Art auf den Planeten der laufenden Partie?
bool kindEnabled(Kind k);
/// Name fuer Meldungen ("Mars Orbit", "Planet 4 Oberflaeche")
std::string displayName(Layer l);
/// (Nutzer 03.12. 18:51 "Mars und Mond hinzufuegen als Planeten (UND als Hintergrund im Weltraum)"): Art des Planeten -
/// Planet 1 = Heimat (geladene Karte), 2 = Mars, 3 = Mond, 4 = Felswelt aus der Heimatkarte
enum PlanetKind { PK_HOME = 0, PK_MARS, PK_MOON, PK_ROCK, PK_COUNT };
int planetKind(int planet);
/// Name des Planeten fuer Knoepfe/Meldungen ("Heimat", "Mars", "Mond", "Planet 4")
std::string planetName(int planet);
/// (03.12.) Rohstoffe auf den weiteren Planeten / im Hochorbit schon gesetzt? (neue Partie: nein; Spielstand: ja)
bool extrasPlaced();
void setExtrasPlaced(bool placed);

/// aktuell angezeigte Ebene (waehrend der Ueberblendung erst nach der halben Zeit umgeschaltet)
Layer current();
/// Wechsel anfordern (weiche Ueberblendung ca. 0,7 s); tut nichts, wenn schon aktiv oder gerade ein Wechsel laeuft
void request(Layer target);
/// MOD (Nutzer 11.12. 21:41 "Ich hoffe doch dass man einfach buchstaeblich durch die Decke bricht. (und nicht ueber layerbutton ploetzlich
/// da unten landet!)"): Ansicht ohne Blende sofort in die Ebene schalten (der Grabepanzer bricht durch - die Kamera bleibt hinter ihm)
void requestInstant(Layer target);
/// einmal pro Bild aus intRunWidgets() aufrufen
void tick();
/// waehrend der Designer offen ist, bleiben die Knoepfe unsichtbar
void setSuppressed(bool suppressed);
/// MOD (21.11.): Breite, die die Ebenen-Knoepfe am rechten Rand oben belegen (0 = verborgen) - andere Anzeigen weichen nach links aus
int reservedRight();
/// (26.11.) Rechteck der Ebenen-Knoepfe oben rechts; false = verborgen
bool screenRect(int &x0, int &y0, int &x1, int &y1);
/// beim Beenden der Oberflaeche aufrufen; setzt die Ebene auf Oberflaeche zurueck
void shutdown();

// ---- Spielzustand ----
/// Ebene eines Objekts (Standard Oberflaeche)
Layer layerOf(const SIMPLE_OBJECT *obj);
/// legt die Ebene eines Objekts fest (z. B. Lavafelder im Untergrund); das Objekt muss in der Karte dieser Ebene angelegt worden sein
void assignLayer(const SIMPLE_OBJECT *obj, Layer l);
/// Ebene eines Fahrzeugs sofort wechseln (Bohrfahrzeug, das sich durch eine Klippe in den Untergrund bohrt); setzt die Hoehe neu
void moveToLayer(DROID *d, Layer next);
/// dasselbe auf dem Planeten der Einheit (z. B. Tunnel: Untergrund -> Oberflaeche desselben Planeten)
void moveToLayer(DROID *d, Kind next);
/// gibt es ueberhaupt Objekte ausserhalb der Oberflaeche?
bool active();
/// koennen die beiden Objekte einander sehen / beschiessen / behindern? (gleiche Ebene)
bool canInteract(const SIMPLE_OBJECT *a, const SIMPLE_OBJECT *b);
/// kann dieses Geschoss das Ziel treffen? (Ebene der Quelle, sonst des Ziels)
bool projectileCanHit(const PROJECTILE *proj, const SIMPLE_OBJECT *target);
/// Ebene, in der ein Geschoss fliegt (Ebene der Quelle, sonst des Ziels, sonst Oberflaeche)
Layer projectileLayer(const PROJECTILE *proj);
/// Anzeige: soll dieses Objekt in der gerade angezeigten Ebene verborgen sein? (Schaechte sieht man in jeder Ebene)
bool hiddenInView(const BASE_OBJECT *obj);
/// Wegfindung / Blockierung: echter Antrieb, ausser Combots (wie Radfahrzeuge), Sprung-Combots und Schwebedrohnen (wie Flieger)
PROPULSION_TYPE effectivePropulsion(const DROID *psDroid, PROPULSION_TYPE realType);
/// steht auf diesem Feld ein fertiger, fuer diesen Spieler nutzbarer Schacht?
bool isPortalTile(int player, int tileX, int tileY);
/// (26.11.) ist dieses Objekt ein fertiger Schacht, den der Spieler benutzen darf? (prueft das Objekt selbst, nicht die Kachel der
/// gerade aktiven Karte - im Untergrund liegt der Schacht nicht in der Untergrund-Karte, ist dort aber zu sehen und anklickbar)
bool isUsableShaft(const BASE_OBJECT *obj, int player);
/// (10.12. 22:26 "Im Schachtgebaeude im Untergrund fehlt noch der Einsteigecursor und Funktion"): die Schaechte stehen nur in der
/// Oberflaechenkarte in den Feldern - in der Untergrund-Ansicht findet die Maus sie hierueber (fertiger Schacht auf dem Feld, sonst nullptr)
STRUCTURE *shaftAtTile(int tileX, int tileY);
/// Schacht-Bauwerk (A0LayerShaft...)
bool isShaftStats(const STRUCTURE_STATS *st);
/// (26.11.) kann diese Einheit ueberhaupt durch einen Schacht? (kein VTOL/Transporter/Fracht-Lkw, nicht im Orbit)
bool canUseShaft(const DROID *psDroid);
/// (26.11.) aus orderDroidBase (Spiellogik, auf jedem Rechner gleich): ein Fahrbefehl zu einem Schacht wird gemerkt - die Einheit wechselt
/// die Ebene auch dann, wenn sie wegen anderer Einheiten am Schacht ein Stueck davor stehen bleibt; jeder andere Befehl verwirft ihn
void noteOrder(const DROID *psDroid, int orderType, const Vector2i &pos);   // orderType: DROID_ORDER
/// jeden Spielschritt aus der Spielschleife: Einheiten, die einen Schacht erreichen, wechseln die Ebene
void gameTick();
/// Ebenen-Knopf gedrueckt: die ausgewaehlten Flieger (Hoverjets, VTOLs, Sprung-Combots) steigen in den Orbit bzw. kehren zur Oberflaeche zurueck
/// (der Wechsel selbst geschieht im naechsten Spielschritt; in den Untergrund koennen Flieger nicht)
void sendSelectedFliers(Layer target);
/// Flieger? (Hoverjets, VTOLs, Transporter mit Luftantrieb und Combots mit Sprungduesen/Jetpack)
bool isFlier(const DROID *psDroid);
/// (18.11.) Transporter entlaedt: die Fracht liegt in der Ebene des Transporters
void onUnloaded(const DROID *psTransporter, const DROID *psCargo);
/// Anzeige: Hoehenversatz beim fliessenden Ebenenwechsel (steigt aus dem Bild / taucht aus der verschwommenen Tiefe auf), 0 sonst
float transitionOffset(const DROID *psDroid, UDWORD time);
/// Anzeige (Antwort 18.11. 17:52 "das fast senkrechte Aufsteigen von Flugeinheiten in den Orbit"): Lage beim Ebenenwechsel - Hoehe,
/// Versatz in Flugrichtung und Nickwinkel (WZ-Winkel, + = Nase hoch). Steigflug mit ca. 75 Grad, Nase hoch; Sinkflug mit der Nase nach unten.
struct FlightPose
{
	float up = 0.f;
	float forward = 0.f;
	int pitch = 0;
};
FlightPose transitionPose(const DROID *psDroid, UDWORD time);
/// wechselt die Einheit gerade die Ebene?
bool inTransition(const DROID *psDroid);
/// Spielschritt (z. B. KI): Flieger fliessend in eine andere Ebene schicken (Orbit <-> Oberflaeche)
void requestLayer(DROID *psDroid, Layer target);
/// dasselbe auf dem Planeten der Einheit
void requestLayer(DROID *psDroid, Kind target);
/// darf diese Einheit von einer Ebene in die andere fliegen? (Flieger: Oberflaeche <-> Orbit; Raumschiffe: Orbit <-> Hochorbit und
/// Hochorbit <-> Hochorbit anderer Planeten; Transporter mit Luftantrieb: ueberall hin ausser in den Untergrund)
bool canTransit(const DROID *psDroid, Layer from, Layer to);
/// beim Baubeginn: das Bauwerk entsteht auf der Ebene des Baumeisters
void inheritFromBuilder(const STRUCTURE *psStruct, const DROID *psBuilder);
/// eigenes Objekt in einer nicht angezeigten Ebene wurde getroffen: Meldung "Under attack: Orbit/Underground/Surface" (nur Anzeige, nicht synchronisiert)
void onUnderAttack(const BASE_OBJECT *victim);
/// beim Zerstoeren eines Objekts
void forget(uint32_t id);
/// Spielzustand loeschen (Spielende / Laden)
void resetState();
/// (Wunsch 17.11.: Untergrund/Orbit im Spielstand) Ebene je Objekt (id, Ebene ...) und die gebohrten Untergrund-Felder
void saveState(std::vector<int64_t> &objs, std::vector<int> &drills);
/// nach dem Laden: Zustand merken; eingesetzt wird er im ersten Spielschritt, sobald die Zusatzkarten stehen (applyLoadedState)
void loadState(const std::vector<int64_t> &objs, const std::vector<int> &drills);
/// aus der Spielschleife nach modlayermap::ensureWorlds(): Felder nachbohren, Objekte in die Karte ihrer Ebene umtragen
void applyLoadedState();
/// (03.12.) schon VOR dem Laden der Objekte (modsave::setPending): Ebene je Objekt aus dem Spielstand. Objekte anderer Ebenen werden beim
/// Laden nicht in die Heimatkarte eingetragen (keine Kacheln, keine Sperren, kein Einebnen) - erst applyLoadedState setzt sie in ihre Karte.
void preloadObjectLayers(const std::vector<int64_t> &objs);
/// liegt dieses Objekt laut Spielstand in einer anderen Ebene als der Heimat? (nur waehrend des Ladens)
bool loadElsewhere(uint32_t id);
}
