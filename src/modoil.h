// SPDX-License-Identifier: GPL-2.0-or-later
// MOD: Oelkreislauf. Oeltuerme erzeugen Faesser (bis 5 am Turm) statt direkt Energie, Scav-Lkw mit Ladeflaeche (Autopilot) bringen sie zum
// Kraftwerk (oder zuerst ins Lager = Wasserturm, +10 %), jedes Fass haelt das Kraftwerk (und damit das Stromnetz) 3 Minuten am Laufen.
// Oelpipelines verbinden Oelturm und Kraftwerk/Lager ohne Lkw. Zerstoerte Pipeline-Stuecke werden zum Bruchstueck (Feuer, Rauch) und
// durch Reparatur wieder heil. Fass-Haufen (OilDrum5 / OilDrum10) und beladene Lkw explodieren mit Kettenreaktion.
// Gilt nur im Mehrspieler/Gefecht fuer menschliche Spieler und nur, wenn die Mod-Daten (A0BaBaPipeline) geladen sind.
#pragma once

#include <cstdint>
#include <vector>

#include <cstdint>
#include "lib/framework/vector.h"   // muss vor jedem glm-Header kommen (GLM_FORCE_SWIZZLE)
#include <glm/fwd.hpp>

struct BASE_OBJECT;
struct STRUCTURE;
struct STRUCTURE_STATS;
struct FEATURE;
struct DROID;
struct WorldMapState;
struct iIMDShape;
#include "lib/ivis_opengl/pietypes.h"   // PIELIGHT

namespace modoil
{
/// gilt die Fass-Wirtschaft fuer diesen Spieler?
bool manages(int player);
/// (Wunsch 21.11. 15:49 "den Abholbefehl zusaetzlich selber geben koennen, falls sich dennoch mal nichts tut"): Pickup/Oeltanker
/// waehlen und auf ein eigenes Oel-Gebaeude klicken = dort abholen bzw. abliefern, danach weiter in der Dauerschleife.
constexpr uint16_t CODE_OIL = 97;   // in DORDER_FORTIFY.direction
bool isOilTarget(const DROID *psDroid, const STRUCTURE *psStruct);
/// order.cpp DORDER_FORTIFY: true = Oel-Befehl (uebernommen oder verworfen)
bool startOrder(DROID *psDroid, int x, int y, uint16_t code);
/// (17.11. 20:35) Einnahmen-Buch: jede Spielminute steht im Log, woher die Energie kam ("MOD-Wirtschaft ...")
enum IncomeKind { INC_BARRELS = 0, INC_SOLAR, INC_LAVA, INC_SALVAGE, INC_NUCLEAR, INC_PIPE, INC_COUNT };
/// (Wunsch 24.11. 15:19 "Da man in diesem Mod so viel baut, muessen wir alle Energieeinnahmen verdreifachen. Es geht VIEL zu langsam"):
/// alle Einnahmen x3 - Oeltuerme (WZ-Verknuepfung und Pipeline), Faesser, Solar, Atom, Bergung
constexpr int INCOME_MULT = 3;
/// (Wunsch 29.11. 01:18 "ein einzelner Oelbohrturm liefert immer noch VIEL zu langsam. Noch einmal verdreifachen"): jeder Oelturm foerdert
/// dreimal so viel - Faesser alle 60 s statt alle 3 Minuten, per Pipeline dreimal so viel Fluss (zusaetzlich zu INCOME_MULT)
constexpr int DERRICK_MULT = 3;
void noteIncome(int player, int kind, int amount);
/// (17.11. 20:35) Gebaeude fertig gebaut: Kraftwerk -> ein Oeltanker und ein Fracht-Lkw stehen sofort daneben, Raffinerie -> ein Fracht-Lkw
void onBuilt(STRUCTURE *psStruct);
/// jeden Spielschritt aus der Spielschleife (Explosionen sofort, Logistik einmal je Spielsekunde)
void tick();
/// laeuft das Kraftwerk (hat es Brennstoff oder einen Oelturm per Pipeline)? Immer wahr fuer Spieler ohne Fass-Wirtschaft.
bool generatorRunning(const STRUCTURE *psGen);
/// (Wunsch 23.11. 19:57 "Ein Oilrig muss per Pipeline angeschlossen sein, damit er staendig fliesst. Ansonsten gilt der Fass-Abholprozess"):
/// Oeltuerme, die ueber ein Rohrnetz an einem Kraftwerk haengen, liefern wie in WZ stetig (4 je Kraftwerk, power.cpp) und stellen keine
/// Faesser mehr ab. Im Netz werden sie jedes Mal den naechsten Kraftwerken mit freiem Platz zugeteilt (kurze Wege).
constexpr int PIPE_PER_GEN = 4;
/// per Pipeline angeschlossene Oeltuerme eines Kraftwerks (0..PIPE_PER_GEN)
int pipedDerricks(const STRUCTURE *psGen);
/// haengt dieser Oelturm per Pipeline an einem Kraftwerk?
bool derrickPiped(const STRUCTURE *psDerrick);
/// stetige Pipeline-Einnahmen (Festkomma 32.32) fuer das Einnahmen-Buch melden - power.cpp
void noteOilIncomeFP(int player, int64_t amountFP);
/// Rohr-Raster (fuer die Planung "mit naechstem Kraftwerk verbinden"): Schluesselfeld eines Rohrstuecks, Schrittweite zwischen
/// Nachbar-Rohren in Feldern, Weltmitte eines Rohrstuecks zu einem Schluesselfeld (je Achse), beruehrt ein Rohr dort das Gebaeude?
bool isPipeStructure(const STRUCTURE *psStruct);
Vector2i pipeKey(const STRUCTURE *psPipe);
int pipeStep();
int pipeKeyToWorld(int key);
bool pipeTouches(const STRUCTURE *psStruct, Vector2i keyTile);
/// (Wunsch 23.11. 20:22 "beim Pipeline-Bauauftrag soll der Auftrag fuer ein paar blockierte Segmente nicht erloeschen, selbst wenn
/// zwischenzeitlich eine feindliche Einheit darauf steht"): aus cancelBuild - ein abgebrochenes Rohrstueck wird gemerkt und spaeter
/// wieder beauftragt (sobald der Platz frei und ein Bautrupp frei ist; bis zu 10 Minuten)
void notePipeBuildCancelled(const DROID *psDroid, const STRUCTURE_STATS *psStats, Vector2i pos, uint16_t direction);
/// Echte Infanterie (Beine UND Personen-/Cyborg-Typ). Kampfroboter (Combots) haben auch Beine, zaehlen aber nicht.
bool isInfantry(const DROID *psDroid);
/// nur echte Infanterie (Personen) darf besetzbare Haeuser betreten; Cyborgs nicht (Graeben/Gruben duerfen beide)
bool isHouseOccupant(const DROID *psDroid);
/// steht auf diesem Feld ein besetzbares Haus (Feature mit infantryPassable)?
bool tileHasHouse(const WorldMapState &mapState, int tileX, int tileY);
/// steht auf diesem Feld ein fertiges Bauwerk mit "infantryPassable" (Graben, Grube) oder ein besetzbares Haus?
bool tilePassableForInfantry(const WorldMapState &mapState, int tileX, int tileY);
/// ist das ein eigener, fertiger Graben/eine Grube, in die die gewaehlte Infanterie (Beine) einruecken kann? (Mauszeiger "bemannen")
bool trenchForInfantry(const BASE_OBJECT *obj, const DROID *dominantSelected);
/// steht die Infanterie (Beine) im Graben / in der Grube? (Schadensminderung)
bool droidInTrench(const DROID *psDroid);
/// (Wunsch "Container-Mauern bemannbar", 17.11.) Infanterie auf einer Container-Mauer steht auf dem Dach: Hoehe ueber dem Boden, sonst 0
int roofHeight(const DROID *psDroid);
/// ist das ein Lkw im Fass-Autopilot? (Ebenen-Schaechte duerfen ihn nicht umschalten)
bool isCargo(uint32_t droidId);
/// faehrt der Lkw gerade Oel (Auftrag laeuft oder Faesser geladen)?
bool isBusy(uint32_t droidId);
/// (Wunsch 18.11. 02:44) geladene Faesser/Kisten sichtbar auf der Ladeflaeche (Scav-Lkw ScavBed*, nicht beim Oeltanker mit geschlossenem Tank).
/// bed = Modell der Ladeflaeche, m = ihre Matrix (wie beim Zeichnen des Bauteils), Rest wie pie_Draw3DShape. Nur Anzeige.
void drawCargo(const DROID *d, const iIMDShape *bed, const glm::mat4 &m, const glm::mat4 &viewMatrix, int team, PIELIGHT brightness, int pieFlag,
               int pieFlagData, float stretchDepth);
/// Hooks beim Zerstoeren (vor dem Entfernen aufrufen)
void onStructureDestroyed(const STRUCTURE *psDel);
void onFeatureDestroyed(const FEATURE *psDel);
void onDroidDestroyed(const DROID *psDel);
/// (16.11.) Tankstelle (Reparatureinrichtung): Vorrat in Promille-Faessern (1000 = 1 Fass, hoechstens stationCapMilli()).
/// Lkw bringen Oelfaesser aus der Oelproduktion hin. Spieler ohne Oel-Wirtschaft (KI): immer voll.
int stationCapMilli();
int stationMilli(const STRUCTURE *psStation);
/// Treibstoff entnehmen; gibt die entnommene Menge (milli) zurueck
int stationTake(const STRUCTURE *psStation, int milli);
/// (Wunsch 18.11. 12:45 "es gibt keinen Ladebalken am Oellagerturm") Faesser im Oellager (roh + veredelt); -1 = kein Oellager. cap = Plaetze
int storeBarrels(const STRUCTURE *psStructure, int &cap);
/// (Wunsch 24.11. 17:46 "Lager-Ladebalken beim Kraftwerk") Faesser im Kraftwerk (Reserve, bis zu cap = einige hundert); -1 = kein Kraftwerk der Oel-Wirtschaft
int generatorStock(const STRUCTURE *psGen, int &cap);
/// ganze/angebrochene Faesser an der Tankstelle (Anzeige)
int stationBarrels(const STRUCTURE *psStation);
/// Faesser-Anzeige (Anzeigemodus 4) und Fass-Fenster der gewaehlten Tankstelle, nach dem 3D-Bild aufrufen
void drawOverlay(const glm::mat4 &perspectiveViewMatrix);
/// (20.11.) Fracht-Lkw oder Oeltanker (Fahrzeug mit Ladeflaeche/Tank fuer Faesser)?
bool isCargoVehicle(const DROID *psDroid);
/// (Wunsch 29.11. 01:18 "jeder Oelbohrturm stellt sichtbar seine Oelfaesser davor ab") Faesser, die am Oelturm stehen (Anzeige)
int derrickBarrels(const STRUCTURE *psDerrick);
/// (Wunsch 29.11. 01:18 "LKWs ... Faesser aufnehmen ... per Klick wieder abstellbar") abgestellter Fass-Haufen "A0BarrelPile":
/// Faesser darin, -1 = kein Haufen
int pileBarrels(const STRUCTURE *psStruct);
/// Strg + Klick auf den Boden: beladener Lkw/Tanker stellt dort alle Faesser ab (DORDER_FORTIFY.direction)
constexpr uint16_t CODE_OIL_DROP = 96;
bool wantsUnload(const DROID *psDroid);
/// (20.11. 19:06) Fortschritt des laufenden Fasses in der Raffinerie 1..1000; 0 = arbeitet gerade nicht; -1 = keine Raffinerie
int refineryProgress(const STRUCTURE *psStruct);
/// (20.11.) geladene Faesser eines Fracht-Lkw / Oeltankers; cap = Plaetze (0 = kein Frachtfahrzeug)
int cargoBarrels(const DROID *psDroid, int &cap);
/// (20.11.) Vorrat des Kraftwerks in Sekunden
int generatorFuel(const STRUCTURE *psGen);
/// (20.11. Wunsch "UI-Grafik fuer den Oelwirtschaftskreislauf") Zahlen fuer das Oel-Fenster
struct EconomyView
{
	bool active = false;                       // Spieler hat die Fass-Wirtschaft
	int derricks = 0, derrickBarrels = 0, derrickCap = 0, derricksFull = 0;
	int pickups = 0, pickupBarrels = 0, pickupCap = 0, pipeDerricks = 0;
	int refineries = 0, refIn = 0, refOut = 0, refCap = 0, refNoPower = 0;
	int tankers = 0, tankerBarrels = 0, tankerCap = 0;
	int stores = 0, storeBarrels = 0, storeCap = 0;
	int gens = 0, gensRunning = 0, gensStandby = 0, gensHungry = 0, minFuel = -1;
	int pipedDerricks = 0, pipeSlots = 0, pipeRatePerMin = 0;   // (23.11. 19:57) Oeltuerme per Pipeline am Kraftwerk, stetiger Ertrag
	int stations = 0, stationBarrels = 0, stationCap = 0;
	int power = 0, powerMax = 0, incomeLastMinute = 0, wastedLastMinute = 0;
	int buildingsDown = 0;
};
EconomyView economyView(int player);
/// (20.11.) Kraftwerk mit wenig Oel (hoechstens 3 Minuten) - fuer die Warnanzeige
bool generatorHungry(const STRUCTURE *psGen);
/// beim Spielende / Ladevorgang
void reset();
/// Spielstand: Faesser an Oeltuermen, Lagern, Raffinerien, Kraftwerken und Tankstellen (Tripel Art, id, Wert)
void saveState(std::vector<int64_t> &out);
void loadState(const std::vector<int64_t> &in);
}
