// SPDX-License-Identifier: GPL-2.0-or-later
// MOD (Nutzer 04.12. 21:25): Feldzug (Eroberungskarte) - Forschung und fertige Entwuerfe statt Technikstufen.
//  "Es soll im Conquestmodus nur noch fertig gebaute Einheiten verfuegbar sein. ... Fertige konstruierte Einheiten werden verfuegbar, wenn
//   die notwendigen Forschungen abgeschlossen sind. ... die extrem komplexen Forschungszweige sehr viel einfacher ingame dargestellt ...
//   inklusive 'was fehlt noch zu dieser und dieser Einheit'. Genau gleich wie die Forschung in der Kampagne ... das gleiche Menue (aber nicht
//   doppelt oder eine Ingame-Kopie davon). Am besten verlegen wir das komplett in den Conquest-Modus."
// - Die Forschung des Feldzugs laeuft auf der Karte (Tage, Forschungsplaetze, Energie aus der Feldzugskasse). Das Forschungsmenue ist das
//   normale Menue (WzModResearchView): in den Schlachten des Feldzugs arbeitet es mit diesem Stand statt mit Laboren. Auf der Karte selbst
//   (Nutzer 06.12. 21:36 "die 3D-Karten sind nur noch zum Kaempfen da") das Forschungsfenster titleui/modcqresearch.
// - Entwuerfe: Vorschlaege (Unterboden-Antriebe, Wunsch "Cobra und Python UBP sehen mit MGs und Kanonen aus wie echte SPz/APC/Panzer") und
//   die eigenen gespeicherten Entwuerfe (Stern im Einheiten-Designer). Frei, sobald alle Bauteile erforscht sind; nur diese bauen die Fabriken
//   in der Schlacht, und aus ihnen setzen sich die Verbaende zusammen.
// Liest stats/research.json, stats/templates.json, stats/weapons.json, stats/body.json selbst - funktioniert auch im Hauptmenue (ohne Spiel).
#pragma once

#include <string>
#include <vector>

struct DROID_TEMPLATE;

namespace modcqunits
{
constexpr int RP_PER_SLOT_DAY = 1500;   // Forschungspunkte je Forschungsplatz und Tag
constexpr int SLOTS = 3;                // Grund-Forschungsplaetze des Feldzugs
constexpr int MAX_SLOTS = 8;            // (05.12. B5) mit Forschungsbasen hoechstens so viele
constexpr int BOOST_COST = 200;         // (05.12. B5) Energie je Platz und Tag fuer schnellere Forschung ...
constexpr int BOOST_RP = 1000;          // ... und so viele Punkte mehr
constexpr int BOOST_RESERVE = 1500;     // Beschleunigung nur, solange so viel Energie uebrig bleibt

// ---------------------------------------------------------------- Forschung
struct Topic
{
	std::string id, name;
	std::vector<std::string> req;
	int points = 0, power = 0;
	std::vector<std::string> comps;
};
const Topic *topic(const std::string &id);
size_t topicCount();
std::vector<std::string> topicIds();          // (06.12.) alle Kennungen (Forschungsfenster der Eroberungskarte)
/// Tage fuer ein Thema auf einem Forschungsplatz (mindestens 1)
int daysFor(const Topic &t);

void reset();                                // neuer Feldzug
void loadState(const std::string &json);     // aus userdata/conquest.json ("research"); legacyTech: alter Stand mit Technikstufe
void loadLegacyTech(int tech);
std::string saveState();
bool researched(const std::string &id);
size_t researchedCount();
bool inSlot(const std::string &id);
bool canStart(const std::string &id);        // Voraussetzungen fertig, selbst noch offen, nicht schon auf einem Platz
bool startTopic(const std::string &id);      // auf einen freien Platz (bezahlt wird am naechsten Tag auf der Karte); false = kein Platz frei
std::string goal();
void setGoal(const std::string &id);         // "" = kein Ziel
std::vector<std::string> missingSteps(const std::string &id);   // offene Schritte bis einschliesslich id, Voraussetzungen zuerst
struct SlotInfo
{
	std::string id, name;
	int percent = 0, daysLeft = 0;
	bool paid = false;
};
std::vector<SlotInfo> slots();
/// ein Tag vergeht: freie Plaetze aus dem Ziel belegen, neue Themen bezahlen, forschen; Rueckgabe: Namen der fertigen Themen
std::vector<std::string> advanceDay(int &power);
/// (Konzept B5 "Forschungsplaetze je Forschungs-Basis, Energie beschleunigt Forschung"): zusaetzliche Plaetze (Forschungsbasen des
/// Spielers in allen Regionen), Beschleunigung an/aus (kostet BOOST_COST je belegtem Platz und Tag, solange BOOST_RESERVE uebrig bleibt)
void setExtraSlots(int n);
/// (Konzept B5 "mit Energie beschleunigen bis sofort"): ein laufendes Thema sofort fertig kaufen - INSTANT_PER_100RP Energie je 100
/// offene Punkte (plus die Startkosten, wenn noch nicht bezahlt); die Kasse des Feldzugs bindet die Eroberungskarte
constexpr int INSTANT_PER_100RP = 40;
void bindPower(int *power);
int power();                                   // Kasse des Feldzugs, -1 = nicht gebunden
int finishNowCost(const std::string &id);      // -1 = nicht auf einem Platz
bool finishNow(const std::string &id);         // false = nicht genug Energie / nicht auf einem Platz
int slotCount();
bool boost();
void setBoost(bool on);
/// Technikstufe 1..4 aus dem Forschungsstand (fuer Stuetzpunkt-Vorlagen, Siedlungen, Basenarten)
int techLevel();

// ---------------------------------------------------------------- Entwuerfe
enum Cat { CAT_INF = 0, CAT_ARMOUR, CAT_ARTY, CAT_AA, CAT_AIR, CAT_OTHER };
struct Design
{
	std::string key, name, type, body, prop, sensor, construct, repair, ecm, brain;
	std::vector<std::string> weapons;
	int cat = CAT_ARMOUR;
	bool proposal = true;     // Vorschlag (sonst eigener gespeicherter Entwurf)
	int depth = 0;            // Summe der Forschungspunkte aller Bauteile (je hoeher, desto spaeter/besser)
};
const std::vector<Design> &designs();
void reloadDesigns();                       // nach dem Einheiten-Designer
bool unlocked(const Design &d);
/// Themen, die noch fehlen (je fehlendem Bauteil das guenstigste Thema, das es freischaltet); steps = alle offenen Schritte zusammen
std::vector<std::string> missingFor(const Design &d, int *steps = nullptr);
/// Entwuerfe eines Verbands (Art wie titleui/modconquest ArmyType: 0 Infanterie, 1 Panzer, 2 Artillerie, 3 Flak, 4 gemischt,
/// 5 Luftstaffel): 10 Eintraege, ~80 % namensgebend, mindestens eine Flak (Luftstaffel: nur Flugzeuge); leer, wenn noch nichts frei ist
std::vector<const Design *> armyDesigns(int armyType);
/// noch gesperrte Entwuerfe der Art eines Verbands (die mit den wenigsten offenen Schritten zuerst) - "was fehlt noch zu dieser Einheit"
std::vector<const Design *> lockedFor(int armyType);
/// Vorlage zum Bauen (im Spiel, Bauteile muessen geladen sein)
bool buildTemplate(const Design &d, DROID_TEMPLATE &out);

// ---------------------------------------------------------------- Schlacht
void setBattle(bool active);                // die Eroberungskarte startet/beendet eine Schlacht
bool battleActive();
/// das Forschungsmenue arbeitet mit dem Feldzug-Stand (statt mit Laboren)
bool researchMode();
/// in der Schlacht einmal am Anfang: erforschte Themen eintragen, Fabriken bauen nur die freien Entwuerfe (und Lastwagen)
void applyToGame(unsigned player);
/// Gegner in der Schlacht: Forschung wie die fruehere Technikstufe (1-4) - ohne den Feldzug-Stand zu beruehren
void applyTier(unsigned player, int tier);
}
