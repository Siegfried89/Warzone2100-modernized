/*
	This file is part of Warzone 2100.
	Copyright (C) 2026  Warzone 2100 Project

	Warzone 2100 is free software; you can redistribute it and/or modify
	it under the terms of the GNU General Public License as published by
	the Free Software Foundation; either version 2 of the License, or
	(at your option) any later version.
*/
// MOD (Wunsch 01.12. Punkte 21/27, 04.12. 03:34 "Erst soll es der Ausschnitt von Westamerika sein. Spaeter soll es noch eine Worldmap
// geben"): Eroberungskarte (Feldzug) im Stil der Karte aus den WZ-Intro-Videos (Sichtung 04.12.: Alpha-Intro ~174-188 s).
// - Aufbau als Mosaik: grobe Quadrate, die in Stufen feiner werden (wie das Videobild bei 176 s), anfangs gruenlich getoent
// - gedeckte Erdtoene, Meer dunkles Petrol, waagerechte Bildzeilen wie ein Monitor, petrolfarbene Balken oben und unten
// - quadratische Sektoren; unter der Maus Fadenkreuz-Linien ueber den ganzen Bildschirm an den Kanten des Sektors
// - Klick = grau aufblitzendes Sektor-Quadrat und Info-Fenster oben rechts (wie das Einblendfenster im Video)
// - gruene Markierung mit Ring am eigenen Hauptquartier, Besitz der Sektoren eingefaerbt (umschaltbar)
// - "Topographie" schaltet auf die Reliefkarte (wie auf der Taktikkarte umschaltbar)
// - rechte Maustaste ziehen = selbst auf die Karte zeichnen (Angriffsvektoren/Verteidigungslinien), gespeichert in userdata/conquest.json
// Daten: stats/modconquest.json + images/modconquest-*.png aus dem Mod-Paket (w/conquestmap.py).
#include <nlohmann/json.hpp> // Must come before WZ includes

#include "titleui.h"
#include "modcqbrief.h"
#include "modcqresearch.h"
#include "lib/framework/frame.h"
#include "lib/framework/input.h"
#include "lib/framework/physfs_ext.h"
#include "lib/ivis_opengl/png_util.h"
#include "lib/framework/wzapp.h"
#include "lib/ivis_opengl/pieblitfunc.h"
#include "lib/ivis_opengl/piepalette.h"
#include "lib/ivis_opengl/piestate.h"
#include "lib/ivis_opengl/screen.h"
#include "lib/ivis_opengl/textdraw.h"
#include "lib/widget/widget.h"
#include "lib/gamelib/gtime.h"
#include "../hci.h"
#include "lib/ivis_opengl/piepalette.h"
#include "lib/netplay/netplay.h"
#include "../challenge.h"
#include "../frontend.h"
#include "../frend.h"
#include "../game.h"
#include "../init.h"
#include "../levels.h"
#include "../loadsave.h"
#include "../modconquest.h"
#include "../multiplay.h"
#include "../power.h"
#include "../design.h"
#include "../droid.h"
#include "../cmddroid.h"   // MOD (06.12.): Commander der Strike Force
#include "../fpath.h"
#include "../game_world.h"
#include "../map.h"
#include "../objmem.h"
#include "../structure.h"
#include "../template.h"
#include "../ai.h"
#include "../wzjsonhelpers.h"
#include "../modsettle.h"
#include "../modbuild.h"
#include "../modpaint.h"
#include "../modcqunits.h"
#include "../mission.h"
#include "../feature.h"
#include "../display3d.h"
#include "multiplayer.h"

#include <algorithm>
#include <functional>
#include <array>
#include <cstring>
#include <cctype>
#include <ctime>
#include <map>
#include <cmath>
#include <deque>
#include <random>
#include <set>
#include <memory>
#include <string>
#include <vector>

namespace
{
const char *const FILE_DATA = "stats/modconquest.json";
const char *const FILE_STATE = "userdata/conquest.json";
const char *const FILE_UI = "userdata/conquest_ui.json";   // MOD (07.12.): Fensterlagen, Sperren, Bildschirm-Aufteilung
const int LEVELS = 4;                              // Mosaik-Stufen: 3 grobe + die fertige Karte
const UDWORD BUILD_MS[LEVELS] = {0, 650, 1250, 1850};
const UDWORD BUILD_END_MS = 2500;
const UDWORD ZOOM_MS = 1700;                       // Zoom in den Sektor vor der Schlacht

struct Sector
{
	int c = 0, r = 0;
	float lon = 0, lat = 0, land = 0;
	std::string name, terrain;
	int owner = 0;
	int oil = 0;                                   // Oelfelder im Sektor (Einkommen je Tag, solange gehalten)
	bool base = false;                             // (Konzept "In verschiedenen Zonen Basen bauen") eigene Basis: Verbaende aufstellen, Verteidigung
	double baseReady = 0.0;                        // Basis im Bau, fertig an diesem Tag
	int kind = 0;                                  // (04.12.) Basenart (BaseKind)
	int baseOwner = 1;                             // wer die Basis gebaut hat (1 Spieler, 2 New Paradigm) - Besitzerwechsel zerstoert sie
	int shelled = 0;                               // (04.12.) Beschuss: geschwaechte Verteidigung in Prozent (0..60), klingt ab
	int townLv = 0;                                // (05.12. Nutzer 10:34 "erst Huettensiedlung, dann Hochhaussiedlung (bringt mehr)") 0 Huetten, 1 Hochhaeuser
	double townReady = 0.0;                        // Hochhaeuser im Bau, fertig an diesem Tag
	// (Wunsch 06.12. "Unentschieden-Schlachten - Sektor im Verhaeltnis geteilt, schraeg gezackte Frontlinie, rein optisch, abschaltbar"):
	// Anteil des Spielers in Prozent nach einem Unentschieden (-1 = keine Front); gilt nur, solange der Besitzer frontOwner ist
	int front = -1;
	int frontOwner = -1;
	int frontFoe = -1;                             // Gegner des Spielers an dieser Front (fuer die Farbe der anderen Seite)
};
// (Wunsch 04.12. 14:28/14:31/14:37 "Feuerbasen ... vorgelagerte Sensorbase ... Flugbasen influencen das Gebiet drumherum ... Beschuss soll
// Sektoren nur schwaechen, nie allein erobern ... New Paradigm baut ebenfalls Sensor- und Feuerbasen" und 16:02 "Neue Basenart:
// Siedlung/Stadt - Huetten, mit hoeherer Techstufe Hochhaeuser, erhoeht Manpower"): Basenarten
// (Wunsch 04.12. 18:09 "Nukleare Missile Base als Variante und NASDA-Satellitenzentrale fuer Lasersatelliten, die alle Feindregionen
// schwaechen"): Atomraketenbasis (ab T3) - alle 8 Tage ein Atomschlag auf den staerksten Feindsektor, egal wie weit; Satellitenzentrale
// (ab T4) - der Lasersatellit schwaecht jeden Tag alle Feindsektoren ein wenig. Beides erobert nie.
// (Konzept-Liste "Eroberung: Forschungsplaetze je Basis, Energie beschleunigt Forschung"): Forschungsbasis - jede fertige eigene
// Forschungsbasis (in allen Regionen) gibt einen weiteren Forschungsplatz (hoechstens modcqunits::MAX_SLOTS)
// (Nutzer 05.12. 11:07 "Neue Basenart: Marinebasis fuer Schiffe") BK_NAVAL: nur an der Kueste, stellt Flotten auf (siehe Fleet)
enum BaseKind { BK_BASE = 0, BK_SENSOR, BK_FIRE, BK_AIR, BK_TOWN, BK_NUKE, BK_SAT, BK_LAB, BK_NAVAL, BK_COUNT };
const char *const BASE_NAME[BK_COUNT] = {N_("Base"), N_("Sensor base"), N_("Fire base"), N_("Air base"), N_("Settlement"), N_("Nuclear missile base"), N_("Satellite centre (NASDA)"), N_("Research base"), N_("Naval base")};
const char *const BASE_SHORT[BK_COUNT] = {N_("Base"), N_("Sensor"), N_("Fire"), N_("Air"), N_("Town"), N_("Nuke"), N_("Sat"), N_("Lab"), N_("Naval")};
const int BASE_KIND_COST[BK_COUNT] = {1500, 800, 1200, 1800, 600, 6000, 8000, 1600, 1400};
const int BASE_KIND_DAYS[BK_COUNT] = {3, 2, 3, 4, 2, 6, 8, 3, 3};
const int BASE_KIND_TECH[BK_COUNT] = {1, 1, 1, 1, 1, 3, 4, 1, 1};   // ab dieser Technikstufe baubar
const int NUKE_EVERY_DAYS = 8;
// (05.12. Nutzer 10:34 "Anzahl der Basen pro Karte etwas begrenzen ... um ein Drittel?"): hoechstens zwei Drittel der eigenen Sektoren
// einer Karte tragen eine Basis (im Bau mitgezaehlt, das Hauptquartier nicht) - rueckwaertige Unterstuetzungsbasen bleiben moeglich
const int BASE_LIMIT_NUM = 2, BASE_LIMIT_DEN = 3;
// Siedlung ausbauen: Huetten -> Hochhaeuser
const int TOWN_UP_COST = 1500, TOWN_UP_DAYS = 3, TOWN_UP_TECH = 2;
bool coastal(int idx);
/// Basenarten, die bei dieser Technikstufe in diesem Sektor baubar sind (Reihenfolge der Knoepfe); Marinebasis nur an der Kueste
std::vector<int> buildableKinds(int tech, int idx)
{
	std::vector<int> v;
	for (int k = 0; k < BK_COUNT; ++k) { if (tech >= BASE_KIND_TECH[k] && (k != BK_NAVAL || coastal(idx))) { v.push_back(k); } }
	return v;
}
const int AIR_RANGE = 2;

struct Owner
{
	std::string name;
	PIELIGHT colour = WZCOL_WHITE;
};

struct Stroke
{
	std::vector<Vector2f> pts;                     // 0..1 im Kartenbild
};

struct Data
{
	bool loaded = false, failed = false;
	std::string title;
	int cols = 0, rows = 0;
	float lon0 = 0, lon1 = 0, lat0 = 0, lat1 = 0;
	std::vector<Sector> sectors;
	std::vector<Owner> owners;
	std::string imgMap, imgRelief, imgHeight;    // imgHeight: (05.12. M1) Hoehenbild fuer das Lagebild (modcqbrief)
	std::string imgHeightCol, imgUnder;          // (05.12. M5) Hoehenkarte (Stufen) und Untergrund-Lageplan
	gfx_api::texture *heightCol = nullptr, *under = nullptr;
	std::array<gfx_api::texture *, LEVELS> tex = {};
	gfx_api::texture *relief = nullptr;
	gfx_api::texture *art[7] = {nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr};   // (04.12.) die alten Menue-Hintergruende als Bilder
	bool artTried[7] = {false, false, false, false, false, false, false};
	int hq[6] = {-1, -1, -1, -1, -1, -1};          // Hauptquartier je Besitzer (Sektor-Index; 4 Kollektiv, 5 Nexus)
	std::vector<Stroke> strokes;
};
Data s_d;

// (Wunsch 05.12. 01:11 M4 "Mittelamerika, Kanada und der Osten ... in die benachbarte Region herueberspringen", 01:15 "in der linken
// Leiste eine kleine Minikarte (Gebietskarte)"): mehrere Regionen im selben Massstab. Die angezeigte Region steht oben im Spielstand,
// die anderen unter "regionStates" (Besitz, Basen, Verbaende ...); Kasse, Mannstaerke, Tag und Forschung sind gemeinsam. Verbaende ziehen
// an der Grenze in die Nachbarregion ("transit", 2 Tage). Nur die angezeigte Region laeuft (die anderen ruhen).
struct RegionInfo { std::string id, title, file; float lon0 = 0, lon1 = 0, lat0 = 0, lat1 = 0; };
struct RegionLite { bool loaded = false; int cols = 0, rows = 0; struct Sec { float lon = 0, lat = 0, land = 0; int oil = 0, c = 0, r = 0; std::string name; }; std::vector<Sec> sec; };
// (Nutzer 05.12. 10:26 N4 "mehrere Conquest-Karten gleichzeitig spielen ... mit dem Transporter eine Expedition dorthin schicken, um dort neue
// vorgelagerte Basen zu errichten"): die ruhenden Regionen laufen mit (Bauten werden fertig, Verbaende kommen an, Gegner greifen an und
// werden ausgerechnet); ein Verband an einer Basis/Flug-/Marinebasis kann per Transporter in JEDE Region (Expedition, 3 Tage)
std::map<std::string, double> s_regionAlert;   // Region -> Tag des letzten Ereignisses dort (rot blinkend auf der Gebietskarte)
const int EXPEDITION_COST = 800;
const double EXPEDITION_DAYS = 3.0;
const int BG_ATTACK_EVERY = 6;                 // Angriffe in ruhenden Regionen (je Region versetzt)
std::vector<RegionInfo> s_regions;
int s_region = 0;
std::map<std::string, nlohmann::json> s_regionStates;
std::map<std::string, RegionLite> s_regionLite;
struct Transit { std::string region; int sector = -1; double arrive = 0.0; nlohmann::json army; bool exp = false; };   // exp: (N4) Expedition per Transporter
std::vector<Transit> s_transit;
struct MiniMap { std::string image; float lon0 = -180, lon1 = 180, lat0 = -72, lat1 = 84; gfx_api::texture *tex = nullptr; bool tried = false; };
MiniMap s_mini;
struct MapView { float zoom = 1.f, px = 0.f, py = 0.f; };   // (05.12. M4) Karte zoomen (Mausrad) und schieben (mittlere Maustaste, Pfeiltasten)
MapView s_view;
bool s_freshRegion = false;    // die angezeigte Region wird zum ersten Mal besucht
const char *const REGION_KEYS[] = {"strokes", "owners", "bases", "shelled", "armies", "fleets", "enemy", "alertSize", "alertOwner", "special", "hq", "fronts", "tunnels",
                                     "roads"};
const std::string &regionId() { static const std::string none = "westus"; return s_regions.empty() ? none : s_regions[static_cast<size_t>(s_region)].id; }

// (Konzept Feldzug-Modus, Bauabschnitt 3, 04.12.): durchgehende Zeit in Tagen (L1) mit Zeitknopf, gemeinsame Kasse aus gehaltenen
// Oelfeldern (L4), Mannstaerke, Gegenangriffe von New Paradigm. Die Zeit laeuft nur auf der Karte (in der Schlacht steht sie).
const UDWORD DAY_MS[4] = {0, 60000, 20000, 4000};   // angehalten / langsam / normal / sehr schnell
const int INCOME_PER_OIL = 40;                      // Energie je Oelfeld und Tag
const int ATTACK_ALLOT = 1500;                      // so viel Energie bekommt eine Schlacht aus der Kasse (Startkasse der Mission)
const int ATTACK_MIN = 400;
const int ATTACK_CREW = 50;                         // Mannstaerke, die eine Schlacht bindet
const int ENEMY_EVERY_DAYS = 5;                     // New Paradigm greift alle 5 Tage an
struct Camp
{
	double day = 1.0;
	int speed = 2;
	int power = 2000;
	int manpower = 300;
	int lastEnemyDay = 1;
	int alert = -1;           // dieser eigene Sektor wird von New Paradigm angegriffen (Entscheidung: verteidigen / raeumen)
	int allot = 0;            // Energie der laufenden Schlacht
	int crew = 0;             // Mannstaerke der laufenden Schlacht
	bool defend = false;      // laufende Schlacht ist eine Verteidigung
	int tech = 1;             // Technikstufe aus dem Forschungsstand (modcqunits::techLevel) - fuer Stuetzpunkte, Siedlungen, Basenarten
	// (Wunsch 04.12. 14:15 "Feldzug-Modus: Gegner zuschaltbar"): Bits je Besitzer (1 << 2 New Paradigm, 1 << 3 Scavenger,
	// 1 << 4 Kollektiv, 1 << 5 Nexus)
	int enemies = (1 << 2) | (1 << 3);
	int lastNukeDay = 0;      // (04.12.) letzter Atomschlag
};
Camp s_c;

// (Gesamtliste 27 "Strike-Force-System", Konzept "Armeen ziehen Zone fuer Zone"): Verbaende auf der Karte - Art und Staerke per Knopf
// (Kompanie / Regiment / Brigade / Division), ~80 % namensgebende Einheiten; sie marschieren in Nachbarsektoren (2 Tage, Gebirge 3) und
// bringen ihre Einheiten mit in die Schlacht.
// (Nutzer 04.12. 22:57 "neue Strikeforce-Variante: Luftstaffel") AT_AIR: nur Flugzeuge; braucht einen freien Flugzeug-Entwurf
enum ArmyType { AT_INF = 0, AT_ARMOUR, AT_ARTY, AT_AA, AT_MIXED, AT_AIR, AT_COUNT };
const char *const ARMY_NAME[AT_COUNT] = {N_("Cyborg Infantry"), N_("Armoured"), N_("Artillery"), N_("Air Defence"), N_("Battle Group"), N_("Air Squadron")};
const char *const ARMY_SHORT[AT_COUNT] = {N_("Infantry"), N_("Armour"), N_("Artillery"), N_("Air Def."), N_("Mixed"), N_("Air")};
const char *const SIZE_NAME[5] = {"", N_("Company"), N_("Regiment"), N_("Brigade"), N_("Division")};
const int SIZE_UNITS[5] = {0, 6, 12, 20, 32};
const int TYPE_COST[AT_COUNT] = {55, 90, 85, 70, 75, 120};      // Energie je Einheit
const int TYPE_CREW[AT_COUNT] = {1, 3, 3, 2, 2, 1};             // Mannstaerke je Einheit (L5: Infanterie/Cyborg 1, Panzer 2-4, Pilot 1)
const int MAX_ARMIES = 8;
// (Nutzer 04.12. 21:25) Einheiten der Verbaende = freie Entwuerfe des Feldzugs (modcqunits::armyDesigns): ~80 % namensgebend, mindestens
// eine Flak, Unterstuetzung

bool s_cardsOpen = true;
// (Nutzer 04.12. 21:25 "inklusive 'was fehlt noch zu dieser und dieser Einheit'"): gesperrte Entwuerfe in der Einheiten-Leiste; Klick setzt
// das Forschungsziel (die Plaetze forschen dann Tag fuer Tag darauf hin). Rechtecke aus dem letzten Bild fuer die Klicks.
struct LockedRow { float x0, y0, x1, y1; std::string topic; std::string name; };
std::vector<LockedRow> s_lockedRows;

struct Army
{
	int sector = -1, type = AT_ARMOUR, size = 1, strength = 100;   // Staerke in Prozent
	int target = -1;
	double arrive = 0.0;
	bool air = false;          // per Luftbruecke unterwegs
};
std::vector<Army> s_armies;
// MOD (Nutzer 07.12. 01:18/01:42 "In der Untergrundkartenansicht eine zweite Basis im Untergrund bauen - Tiefenbasis; Strikeforce (eher
// Infanterie und Cyborgs) wie ein Nydus-Kanal ... dauert ... alte Minen- und Metrotunnel, manche Abschnitte stehen noch, andere sind
// eingestuerzt (durchgestrichener Marker) und lassen sich freigraben; das bestehende Tunnelnetz nicht entfernen; kleine Scavenger-Basen
// blockieren den Weg - Tunnel warfare"): Tunnelnetz je Region (Sektoren mit Zugang, Abschnitte offen / verschuettet / gesperrt)
enum TunnelState { TUN_OPEN = 0, TUN_COLLAPSED, TUN_SCAV, TUN_DIGGING };
struct Tunnel { int a = -1, b = -1, state = TUN_OPEN; double until = 0.0; };
std::vector<Tunnel> s_tunnels;
std::set<int> s_tunnelNodes;                 // Sektoren mit Tunnelzugang
struct DeepBase { int sector = -1; double ready = 0.0; };   // ready > Tag: im Bau
// (Nutzer 11.12. 03:54 "Idee fuer Conquest-Modus: Strassennetz ausbauen (das erscheint dann auch auf der Karte). Es ermoeglicht schnellere
// Verlegung von Truppen. Gibt einen Wirtschaftsbonus."): Strassen zwischen benachbarten Sektoren - gebaut vom gewaehlten eigenen Sektor aus
// (Knopf "Build road", dann den Nachbarsektor anklicken); fertige Strasse: Marsch dorthin 1 Tag statt 2 (Gebirge 1,5 statt 3), jede fertige
// Strasse zwischen zwei eigenen Sektoren bringt Energie je Tag. Auf der Karte als Strasse mit Mittelstreifen (im Bau gestrichelt).
struct Road { int a = -1, b = -1; double ready = 0.0; };
std::vector<Road> s_roads;
bool s_roadMode = false;          // Knopf gedrueckt: der naechste Klick auf einen Nachbarsektor baut die Strasse
const int ROAD_COST = 120, ROAD_INCOME = 3;
const double ROAD_DAYS = 1.5;
const Road *roadBetween(int a, int b)
{
	for (const Road &r : s_roads) { if ((r.a == a && r.b == b) || (r.a == b && r.b == a)) { return &r; } }
	return nullptr;
}
std::vector<DeepBase> s_deep;                // Tiefenbasen des Spielers
std::set<int> s_tunnelArmies;                // Verbaende, die gerade durch die Tunnel ziehen (nur Anzeige)
const int DEEP_COST = 650, DIG_COST = 300, CLEAR_LOSS = 25;
const double DEEP_DAYS = 4.0, DIG_DAYS = 3.0, CLEAR_DAYS = 1.0, TUNNEL_DAYS_PER_LEG = 0.75;
void ensureTunnels();
void showMsg(const std::string &m);
// (05.12.) Flotten: an einer Marinebasis aufgestellt, fahren nur auf See (Sektoren mit wenig Land) und in eigene Marinebasen.
// Schlachtschiffe beschiessen Feindsektoren an der Kueste, Traeger geben Luftdeckung, U-Boote feuern alle paar Tage eine Rakete.
enum FleetKind { FK_BATTLESHIP = 0, FK_CARRIER, FK_SUB, FK_COUNT };
const char *const FLEET_NAME[FK_COUNT] = {N_("Battleship group"), N_("Carrier group"), N_("Submarine")};
const char *const FLEET_SHORT[FK_COUNT] = {N_("Battleship"), N_("Carrier"), N_("Submarine")};
const int FLEET_COST[FK_COUNT] = {1400, 1800, 1000};
const int FLEET_CREW[FK_COUNT] = {40, 60, 20};
const int FLEET_TECH[FK_COUNT] = {1, 2, 2};
const int MAX_FLEETS = 6, FLEET_MOVE = 4, BS_RANGE = 2, CARRIER_RANGE = 3, SUB_RANGE = 5, SUB_EVERY_DAYS = 5;
struct Fleet { int sector = -1, kind = FK_BATTLESHIP, strength = 100, target = -1, lastShot = -100; double arrive = 0.0; };
std::vector<Fleet> s_fleets;
int s_selFleet = -1;
// (04.12.) Verbaende von New Paradigm: marschieren sichtbar 2 Tage auf ihr Ziel zu, bevor sie angreifen - Zeit, eigene Verbaende
// zur Verteidigung heranzufuehren
struct EnemyArmy { int from = -1, target = -1, size = 1, strength = 100, owner = 2; double arrive = 0.0; };   // strength: (04.12.) Beschuss/Luftangriffe
std::vector<EnemyArmy> s_enemy;
int s_alertSize = 1;           // Groesse des angreifenden Verbands (Chance, Schwierigkeit)
int s_alertOwner = 2;          // (04.12.) wer angreift (2 New Paradigm, 4 Kollektiv, 5 Nexus)
// (B8 "Wiederkehrende Sondermissionen wie MechWarrior 4", Konzept-Tabelle): alle 7 Tage in einem Scavenger-Sektor fuer 5 Tage; kein
// Mindestziel - ein Verband daneben (oder darin) spielt sie oder laesst sie ausrechnen; der Sektor bleibt bei den Scavengern
enum SpecialType { SP_RESCUE = 0, SP_CONVOY, SP_PILOT, SP_COUNT };
const char *const SPECIAL_NAME[SP_COUNT] = {N_("Rescue civilians"), N_("Raid oil convoy"), N_("Recover pilot")};
struct Special { int sector = -1, type = SP_RESCUE; double until = 0.0; };
Special s_special;
bool s_battleSpecial = false;  // laufende Schlacht ist eine Sondermission
int s_selArmy = -1;
bool s_textsDirty = false;     // Info-Fenster neu beschriften (Verband angekommen usw.)
// (B11 "Ueber nicht kontrollierte Zonen springen mit Transportern; Abschussgefahr bei Luftabwehr in der Ueberflugzone"): Luftbruecke von
// einer Basis aus, bis 4 Sektoren weit, 1 Tag; jede ueberflogene Zone von New Paradigm schiesst mit 20 % Wahrscheinlichkeit Transporter ab
// (je Treffer 25 % Verluste - nie der ganze Verband auf einmal)
bool s_airliftMode = false;
const int AIRLIFT_COST = 300;
const int AIRLIFT_RANGE = 4;
int s_fight = -1;              // dieser Verband steht vor einem feindlichen Sektor (Entscheidung: angreifen / rechnen / zurueck)
int s_battleArmy = -1;         // Verband in der laufenden Schlacht
bool s_armySpawned = false;
bool s_kindPlaced = false;     // (04.12.) Basenart in der Schlacht/Besichtigung aufgebaut
bool s_basePlaced = false;     // (04.12. 18:48) Stuetzpunkt-Vorlage (Festung / Bunkerring) aufgestellt
// (Wunsch 06.12. "Sudden-Strike-Missionen: meist ohne Basisbau, nur mit der gesendeten Strike Force, keine Verstaerkung - ausser ein anderer
// Verband ist auf der Kampagnenkarte unterwegs (Tage Verspaetung -> Spielminuten, erscheint am Kartenrand)"): Angriff mit einem Verband =
// Sudden Strike. Der Spieler hat keine Basis und keine Lastwagen, nur den Verband; Verbaende, die auf der Karte zu diesem Sektor marschieren,
// kommen nach (je Tag Restweg eine Spielminute) und erscheinen am Kartenrand auf der Seite des Spielers.
bool s_sudden = false;
bool s_suddenCleared = false;
Vector2i s_suddenAt(-1, -1);   // Kachel: Sammelpunkt des Verbands (Startplatz des Spielers)
struct Reinforcement { int army = -1; UDWORD due = 0; bool spawned = false; };
std::vector<Reinforcement> s_reinf;

int armyUnits(const Army &a)
{
	const int n = std::max(1, SIZE_UNITS[std::clamp(a.size, 1, 4)] * a.strength / 100);
	return a.type == AT_AIR ? std::max(1, n / 2) : n;   // Luftstaffel: halb so viele Maschinen (Staffel 3 / 6 / 10 / 16)
}
std::string armyName(const Army &a) { return astringf("%s %s", gettext(ARMY_NAME[a.type]), gettext(SIZE_NAME[std::clamp(a.size, 1, 4)])); }
int armyAt(int sector)
{
	for (int i = 0; i < static_cast<int>(s_armies.size()); ++i) { if (s_armies[static_cast<size_t>(i)].sector == sector) { return i; } }
	return -1;
}
UDWORD s_lastClock = 0;
int s_lastPower = -1;          // Energie des Spielers in der laufenden Schlacht (fuer die Rueckbuchung)
bool s_powerSet = false;
bool s_zoomDefend = false;     // der Zoom fuehrt in eine Verteidigung
int s_resumeSpeed = 2;         // Leertaste: Pause / weiter mit dieser Stufe
int s_zoomArmy = -1;           // Verband der Schlacht, in die gezoomt wird
UDWORD s_newClick = 0;         // "Neuer Feldzug" muss zweimal geklickt werden

// Schlacht um einen Sektor (B3/B6): -1 = keine
const char *const FILE_BATTLE = "userdata/conquest-battle.json";
int s_battle = -1;
// (Wunsch 04.12. 16:43 "Die Moeglichkeit, die Basen (auch wenn nichts passiert) in der 3D-Map anzugucken - Knopf 'inspect base'"):
// Besichtigung - dieselbe Schlachtkarte mit der eigenen Basis und den Verbaenden im Sektor, ohne Gegner; kostet nichts, aendert nichts
bool s_inspect = false;
bool s_zoomInspect = false;
bool s_gameApplied = false;    // Forschung/Entwuerfe in der laufenden Schlacht eingetragen
UDWORD s_stripAt = 0;          // (05.12. M6) naechstes Nachziehen der Fraktions-Ausruestung des Gegners
int s_result = -1;            // -1 nichts, 0 verloren, 1 gewonnen, 2 unentschieden (Waffenstillstand, 06.12.)
int s_drawShare = 50;         // (06.12.) Unentschieden: Anteil des Spielers (Kraefteverhaeltnis beim Waffenstillstand)
bool s_showFronts = true;     // (06.12.) Frontlinien auf der Karte zeigen (Knopf)
bool s_autostart = false;
bool s_green = false;         // Wald-Sektor: Gefecht mit dem gruenen Biom
bool s_desert = false;        // (05.12. M2) Wuesten-Sektor: Gefecht mit den Mayday-Wuestentexturen
std::string s_msg;            // Meldung nach der Rueckkehr auf die Karte
UDWORD s_msgTime = 0;

PIELIGHT rgba(int r, int g, int b, int a) { PIELIGHT p; p.byte.r = static_cast<uint8_t>(r); p.byte.g = static_cast<uint8_t>(g); p.byte.b = static_cast<uint8_t>(b); p.byte.a = static_cast<uint8_t>(std::clamp(a, 0, 255)); return p; }

PIELIGHT hexColour(const std::string &h, int a)
{
	unsigned v = 0xffffff;
	try { v = static_cast<unsigned>(std::stoul(h, nullptr, 16)); } catch (...) {}
	return rgba((v >> 16) & 255, (v >> 8) & 255, v & 255, a);
}

void freeTextures()
{
	for (auto &t : s_d.tex) { delete t; t = nullptr; }
	delete s_d.relief; s_d.relief = nullptr;
	delete s_d.heightCol; s_d.heightCol = nullptr; delete s_d.under; s_d.under = nullptr;
	for (int k = 0; k < 7; ++k) { delete s_d.art[k]; s_d.art[k] = nullptr; s_d.artTried[k] = false; }
	delete s_mini.tex; s_mini.tex = nullptr; s_mini.tried = false;
}

/// (Wunsch 04.12. 18:19 "die bisherigen Wallpaper lassen sich gut als Grafiken im Feldzug einbauen") Bild k (0..6) aus images/modconquest-art-k.png
gfx_api::texture *artTexture(int k)
{
	if (k < 0 || k > 6) { return nullptr; }
	if (!s_d.artTried[k])
	{
		s_d.artTried[k] = true;
		const std::string f = astringf("images/modconquest-art-%d.png", k);
		if (PHYSFS_exists(f.c_str())) { s_d.art[k] = gfx_api::context::get().loadTextureFromFile(f.c_str(), gfx_api::texture_type::user_interface, -1, -1, true); }
	}
	return s_d.art[k];
}
/// Bild zur Basenart (Basis/HQ = Festung am Huegel, Sensor = Tuerme, Feuer = die drei Artilleriestellungen, Atom = Raketenwerfer,
/// Satellit = NASDA) bzw. zur Verbandsart; -1 = keines
int artForKind(int kind) { switch (kind) { case BK_BASE: return 4; case BK_SENSOR: return 0; case BK_FIRE: return 1; case BK_AIR: return 5; case BK_NUKE: return 6; case BK_SAT: return 3; default: return -1; } }
int artForArmy(int type) { switch (type) { case AT_ARMOUR: return 2; case AT_ARTY: return 6; case AT_AA: return 5; case AT_MIXED: return 2; default: return -1; } }

void saveState()
{
	nlohmann::json j = nlohmann::json::object();
	nlohmann::json st = nlohmann::json::array();
	for (const auto &s : s_d.strokes)
	{
		nlohmann::json pts = nlohmann::json::array();
		for (const auto &p : s.pts) { pts.push_back(p.x); pts.push_back(p.y); }
		st.push_back(pts);
	}
	j["strokes"] = st;
	nlohmann::json own = nlohmann::json::array();
	for (const auto &s : s_d.sectors) { own.push_back(s.owner); }
	j["owners"] = own;
	nlohmann::json bs = nlohmann::json::array();
	for (size_t i = 0; i < s_d.sectors.size(); ++i)
	{
		const Sector &q = s_d.sectors[i];
		if (q.base || q.baseReady > 0.0)
		{
			nlohmann::json e = {{"s", static_cast<int>(i)}, {"ready", q.base ? 0.0 : q.baseReady}, {"k", q.kind}, {"o", q.baseOwner}};
			if (q.townLv > 0) { e["lv"] = q.townLv; }
			if (q.townReady > 0.0) { e["up"] = q.townReady; }
			bs.push_back(e);
		}
	}
	j["bases"] = bs;
	nlohmann::json sh = nlohmann::json::array();
	for (size_t i = 0; i < s_d.sectors.size(); ++i) { if (s_d.sectors[i].shelled > 0) { sh.push_back({static_cast<int>(i), s_d.sectors[i].shelled}); } }
	j["shelled"] = sh;
	nlohmann::json fr = nlohmann::json::array();   // (06.12.) Frontlinien nach Unentschieden
	for (size_t i = 0; i < s_d.sectors.size(); ++i) { if (s_d.sectors[i].front >= 0) { fr.push_back({static_cast<int>(i), s_d.sectors[i].front, s_d.sectors[i].frontOwner, s_d.sectors[i].frontFoe}); } }
	j["fronts"] = fr;
	j["camp"] = {{"day", s_c.day}, {"speed", s_c.speed}, {"power", s_c.power}, {"manpower", s_c.manpower}, {"lastEnemyDay", s_c.lastEnemyDay},
	             {"alert", s_c.alert}, {"fight", s_fight}, {"enemies", s_c.enemies}, {"lastNukeDay", s_c.lastNukeDay}};
	nlohmann::json ar = nlohmann::json::array();
	for (const Army &a : s_armies) { ar.push_back({{"sector", a.sector}, {"type", a.type}, {"size", a.size}, {"strength", a.strength}, {"target", a.target}, {"arrive", a.arrive}, {"air", a.air}}); }
	nlohmann::json fl = nlohmann::json::array();
	for (const Fleet &f : s_fleets) { fl.push_back({{"s", f.sector}, {"k", f.kind}, {"st", f.strength}, {"t", f.target}, {"a", f.arrive}, {"ls", f.lastShot}}); }
	j["armies"] = ar;
	j["fleets"] = fl;
	{
		// (07.12.) Tunnelnetz und Tiefenbasen
		nlohmann::json tn = nlohmann::json::object();
		nlohmann::json nodes = nlohmann::json::array(), edges = nlohmann::json::array(), deep = nlohmann::json::array(), via = nlohmann::json::array();
		for (int n : s_tunnelNodes) { nodes.push_back(n); }
		for (const Tunnel &t : s_tunnels) { edges.push_back({t.a, t.b, t.state, t.until}); }
		for (const DeepBase &d : s_deep) { deep.push_back({d.sector, d.ready}); }
		for (int a : s_tunnelArmies) { via.push_back(a); }
		tn["nodes"] = nodes; tn["edges"] = edges; tn["deep"] = deep; tn["via"] = via;
		j["tunnels"] = tn;
	}
	{
		nlohmann::json rd = nlohmann::json::array();   // (11.12.) Strassennetz
		for (const Road &r : s_roads) { rd.push_back({r.a, r.b, r.ready}); }
		j["roads"] = rd;
	}
	nlohmann::json en = nlohmann::json::array();
	for (const EnemyArmy &e : s_enemy) { en.push_back({{"from", e.from}, {"target", e.target}, {"size", e.size}, {"arrive", e.arrive}, {"strength", e.strength}, {"owner", e.owner}}); }
	j["enemy"] = en;
	j["alertSize"] = s_alertSize;
	{
		nlohmann::json ra = nlohmann::json::object();
		for (const auto &e : s_regionAlert) { ra[e.first] = e.second; }
		j["regionAlert"] = ra;
	}
	j["alertOwner"] = s_alertOwner;
	j["special"] = {{"sector", s_special.sector}, {"type", s_special.type}, {"until", s_special.until}};
	j["hq"] = {s_d.hq[1], s_d.hq[2], s_d.hq[3], s_d.hq[4], s_d.hq[5]};
	try { j["research"] = nlohmann::json::parse(modcqunits::saveState()); } catch (...) {}
	// (05.12. M4) Regionen
	j["region"] = regionId();
	nlohmann::json rs = nlohmann::json::object();
	for (const auto &e : s_regionStates) { if (e.first != regionId()) { rs[e.first] = e.second; } }
	j["regionStates"] = rs;
	nlohmann::json tr = nlohmann::json::array();
	for (const Transit &t : s_transit) { tr.push_back({{"region", t.region}, {"sector", t.sector}, {"arrive", t.arrive}, {"army", t.army}, {"exp", t.exp}}); }
	j["transit"] = tr;
	PHYSFS_mkdir("userdata");
	saveJSONToFile(j, FILE_STATE);
}

bool s_fresh = false;          // kein Spielstand: neuer Feldzug (Startverbaende am Hauptquartier)

void loadState()
{
	modcqunits::bindPower(&s_c.power);   // (05.12. B5) Forschung sofort fertig kaufen zahlt aus der Kasse des Feldzugs
	s_d.strokes.clear();
	s_fresh = !PHYSFS_exists(FILE_STATE);
	if (s_fresh) { s_armies.clear(); s_fleets.clear(); s_selFleet = -1; s_enemy.clear(); s_special = Special(); modcqunits::reset(); s_c.tech = modcqunits::techLevel(); return; }
	auto j = parseJsonFile(FILE_STATE);
	if (!j.has_value() || !j->is_object()) { return; }
	for (const auto &a : j->value("strokes", nlohmann::json::array()))
	{
		Stroke s;
		for (size_t i = 0; i + 1 < a.size(); i += 2) { s.pts.push_back(Vector2f(a[i].get<float>(), a[i + 1].get<float>())); }
		if (s.pts.size() >= 2) { s_d.strokes.push_back(std::move(s)); }
	}
	const auto own = j->value("owners", nlohmann::json::array());
	if (own.size() == s_d.sectors.size())
	{
		for (size_t i = 0; i < own.size(); ++i) { s_d.sectors[i].owner = own[i].get<int>(); }
	}
	if (j->contains("camp") && (*j)["camp"].is_object())
	{
		const auto &c = (*j)["camp"];
		s_c.day = c.value("day", 1.0); s_c.speed = std::clamp(c.value("speed", 2), 0, 3); s_c.power = c.value("power", 2000);
		s_c.manpower = c.value("manpower", 300); s_c.lastEnemyDay = c.value("lastEnemyDay", 1); s_c.alert = c.value("alert", -1);
		s_fight = c.value("fight", -1);
		// Forschung: neuer Stand (research) oder alter Spielstand mit Technikstufe
		if (j->contains("research") && (*j)["research"].is_object()) { modcqunits::loadState((*j)["research"].dump()); }
		else { modcqunits::loadLegacyTech(std::clamp(c.value("tech", 1), 1, 4)); }
		s_c.tech = modcqunits::techLevel();
		s_c.enemies = c.value("enemies", (1 << 2) | (1 << 3)); s_c.lastNukeDay = c.value("lastNukeDay", 0);
	}
	s_armies.clear();
	if (j->contains("armies") && (*j)["armies"].is_array())
	{
		for (const auto &e : (*j)["armies"])
		{
			Army a;
			a.sector = e.value("sector", -1); a.type = std::clamp(e.value("type", 1), 0, AT_COUNT - 1); a.size = std::clamp(e.value("size", 1), 1, 4);
			a.strength = std::clamp(e.value("strength", 100), 1, 100); a.target = e.value("target", -1); a.arrive = e.value("arrive", 0.0); a.air = e.value("air", false);
			if (a.sector >= 0 && a.sector < static_cast<int>(s_d.sectors.size())) { s_armies.push_back(a); }
		}
	}
	s_fleets.clear(); s_selFleet = -1;
	for (const auto &e : j->value("fleets", nlohmann::json::array()))
	{
		Fleet f;
		f.sector = e.value("s", -1); f.kind = std::clamp(e.value("k", 0), 0, FK_COUNT - 1); f.strength = std::clamp(e.value("st", 100), 1, 100);
		f.target = e.value("t", -1); f.arrive = e.value("a", 0.0); f.lastShot = e.value("ls", -100);
		if (f.sector >= 0 && f.sector < static_cast<int>(s_d.sectors.size())) { s_fleets.push_back(f); }
	}
	s_enemy.clear();
	for (const auto &e : j->value("enemy", nlohmann::json::array()))
	{
		EnemyArmy ea; ea.from = e.value("from", -1); ea.target = e.value("target", -1); ea.size = std::clamp(e.value("size", 1), 1, 4); ea.arrive = e.value("arrive", 0.0);
		ea.strength = std::clamp(e.value("strength", 100), 1, 100);
		ea.owner = e.value("owner", 2);
		if (ea.target >= 0 && ea.target < static_cast<int>(s_d.sectors.size()) && ea.from >= 0 && ea.from < static_cast<int>(s_d.sectors.size())) { s_enemy.push_back(ea); }
	}
	s_alertSize = j->value("alertSize", 1);
	s_regionAlert.clear();
	const nlohmann::json ralert = j->value("regionAlert", nlohmann::json::object());
	if (ralert.is_object()) { for (auto it = ralert.begin(); it != ralert.end(); ++it) { if (it->is_number()) { s_regionAlert[it.key()] = it->get<double>(); } } }
	s_alertOwner = j->value("alertOwner", 2);
	s_special = Special();
	if (j->contains("special") && (*j)["special"].is_object())
	{
		const auto &sp = (*j)["special"];
		s_special.sector = sp.value("sector", -1); s_special.type = std::clamp(sp.value("type", 0), 0, SP_COUNT - 1); s_special.until = sp.value("until", 0.0);
		if (s_special.sector >= static_cast<int>(s_d.sectors.size())) { s_special.sector = -1; }
	}
	if (j->contains("hq") && (*j)["hq"].is_array() && (*j)["hq"].size() >= 2)
	{
		for (size_t k = 0; k < (*j)["hq"].size() && k < 5; ++k) { s_d.hq[k + 1] = (*j)["hq"][k].get<int>(); }
	}
	for (const auto &b : j->value("bases", nlohmann::json::array()))
	{
		const int i = b.value("s", -1);
		if (i < 0 || i >= static_cast<int>(s_d.sectors.size())) { continue; }
		const double r = b.value("ready", 0.0);
		Sector &q = s_d.sectors[static_cast<size_t>(i)];
		if (r > 0.0) { q.baseReady = r; } else { q.base = true; }
		q.kind = std::clamp(b.value("k", 0), 0, BK_COUNT - 1);
		q.baseOwner = std::clamp(b.value("o", 1), 1, 5);
		q.townLv = std::clamp(b.value("lv", 0), 0, 1);
		q.townReady = b.value("up", 0.0);
	}
	for (const auto &e : j->value("shelled", nlohmann::json::array()))
	{
		if (!e.is_array() || e.size() != 2) { continue; }
		const int i = e[0].get<int>();
		if (i >= 0 && i < static_cast<int>(s_d.sectors.size())) { s_d.sectors[static_cast<size_t>(i)].shelled = std::clamp(e[1].get<int>(), 0, 60); }
	}
	for (Sector &q : s_d.sectors) { q.front = -1; q.frontOwner = -1; q.frontFoe = -1; }
	s_roads.clear(); s_roadMode = false;
	for (const auto &e : j->value("roads", nlohmann::json::array()))   // (11.12.) Strassennetz
	{
		if (!e.is_array() || e.size() < 3 || !e[0].is_number_integer() || !e[1].is_number_integer() || !e[2].is_number()) { continue; }
		Road r; r.a = e[0].get<int>(); r.b = e[1].get<int>(); r.ready = e[2].get<double>();
		const int n = static_cast<int>(s_d.sectors.size());
		if (r.a >= 0 && r.a < n && r.b >= 0 && r.b < n && r.a != r.b && roadBetween(r.a, r.b) == nullptr) { s_roads.push_back(r); }
	}
	s_tunnels.clear(); s_tunnelNodes.clear(); s_deep.clear(); s_tunnelArmies.clear();
	if (j->contains("tunnels") && (*j)["tunnels"].is_object())   // (07.12.) Tunnelnetz und Tiefenbasen
	{
		const auto &tn = (*j)["tunnels"];
		const int n = static_cast<int>(s_d.sectors.size());
		for (const auto &e : tn.value("nodes", nlohmann::json::array())) { const int k = e.get<int>(); if (k >= 0 && k < n) { s_tunnelNodes.insert(k); } }
		for (const auto &e : tn.value("edges", nlohmann::json::array()))
		{
			if (!e.is_array() || e.size() < 4) { continue; }
			Tunnel t; t.a = e[0].get<int>(); t.b = e[1].get<int>(); t.state = e[2].get<int>(); t.until = e[3].get<double>();
			if (t.a >= 0 && t.a < n && t.b >= 0 && t.b < n) { s_tunnels.push_back(t); }
		}
		for (const auto &e : tn.value("deep", nlohmann::json::array()))
		{
			if (!e.is_array() || e.size() < 2) { continue; }
			DeepBase d; d.sector = e[0].get<int>(); d.ready = e[1].get<double>();
			if (d.sector >= 0 && d.sector < n) { s_deep.push_back(d); }
		}
		for (const auto &e : tn.value("via", nlohmann::json::array())) { s_tunnelArmies.insert(e.get<int>()); }
	}
	for (const auto &e : j->value("fronts", nlohmann::json::array()))   // (06.12.) Frontlinien
	{
		if (!e.is_array() || e.size() < 3 || !e[0].is_number_integer()) { continue; }
		const int i = e[0].get<int>();
		if (i < 0 || i >= static_cast<int>(s_d.sectors.size())) { continue; }
		Sector &q = s_d.sectors[static_cast<size_t>(i)];
		q.front = std::clamp(e[1].get<int>(), 5, 95);
		q.frontOwner = e[2].get<int>();
		q.frontFoe = e.size() > 3 ? e[3].get<int>() : q.frontOwner;
	}
	// (05.12. M4) andere Regionen, Verbaende im Durchzug, zum ersten Mal besuchte Region
	s_regionStates.clear();
	if (j->contains("regionStates") && (*j)["regionStates"].is_object())
	{
		for (auto it = (*j)["regionStates"].begin(); it != (*j)["regionStates"].end(); ++it) { s_regionStates[it.key()] = it.value(); }
	}
	s_transit.clear();
	for (const auto &t : j->value("transit", nlohmann::json::array()))
	{
		Transit tr; tr.region = t.value("region", std::string()); tr.sector = t.value("sector", -1); tr.arrive = t.value("arrive", 0.0); tr.exp = t.value("exp", false);
		tr.army = t.value("army", nlohmann::json::object());
		if (!tr.region.empty() && tr.sector >= 0) { s_transit.push_back(tr); }
	}
	s_freshRegion = j->value("freshRegion", false);
}

bool loadData()
{
	if (s_d.loaded) { return true; }
	if (s_d.failed) { return false; }
	auto j0 = PHYSFS_exists(FILE_DATA) ? parseJsonFile(FILE_DATA) : nonstd::nullopt;
	if (!j0.has_value() || !j0->is_object())
	{
		debug(LOG_ERROR, "Eroberungskarte: %s fehlt", FILE_DATA);
		s_d.failed = true;
		return false;
	}
	// (05.12. M4) Regionenliste (fehlt sie, ist die Datei selbst die einzige Region) und Gebietskarte
	s_regions.clear();
	for (const auto &r : j0->value("regions", nlohmann::json::array()))
	{
		RegionInfo ri; ri.id = r.value("id", std::string()); ri.title = r.value("title", ri.id); ri.file = r.value("file", std::string());
		const auto lo = r.value("lon", nlohmann::json::array({0, 0})), la = r.value("lat", nlohmann::json::array({0, 0}));
		ri.lon0 = lo[0].get<float>(); ri.lon1 = lo[1].get<float>(); ri.lat0 = la[0].get<float>(); ri.lat1 = la[1].get<float>();
		if (!ri.id.empty() && !ri.file.empty() && PHYSFS_exists(ri.file.c_str())) { s_regions.push_back(ri); }
	}
	if (s_regions.empty())
	{
		RegionInfo ri; ri.id = j0->value("region", std::string("westus")); ri.title = j0->value("title", std::string("Conquest")); ri.file = FILE_DATA;
		s_regions.push_back(ri);
	}
	if (j0->contains("mini") && (*j0)["mini"].is_object())
	{
		const auto &m = (*j0)["mini"];
		s_mini.image = m.value("image", std::string());
		const auto lo = m.value("lon", nlohmann::json::array({-180, 180})), la = m.value("lat", nlohmann::json::array({-72, 84}));
		s_mini.lon0 = lo[0].get<float>(); s_mini.lon1 = lo[1].get<float>(); s_mini.lat0 = la[0].get<float>(); s_mini.lat1 = la[1].get<float>();
	}
	s_region = 0;
	if (PHYSFS_exists(FILE_STATE))
	{
		auto st = parseJsonFile(FILE_STATE);
		const std::string rid = (st.has_value() && st->is_object()) ? st->value("region", std::string()) : std::string();
		for (size_t k = 0; k < s_regions.size(); ++k) { if (s_regions[k].id == rid) { s_region = static_cast<int>(k); } }
	}
	const RegionInfo &R = s_regions[static_cast<size_t>(s_region)];
	auto jr = R.file == FILE_DATA ? j0 : parseJsonFile(R.file.c_str());
	if (!jr.has_value() || !jr->is_object()) { debug(LOG_ERROR, "Eroberungskarte: %s fehlt", R.file.c_str()); s_d.failed = true; return false; }
	const nlohmann::json *j = &*jr;
	s_d.title = j->value("title", std::string("Conquest"));
	s_d.cols = j->value("cols", 0); s_d.rows = j->value("rows", 0);
	const auto lon = j->value("lon", nlohmann::json::array({0, 1})), lat = j->value("lat", nlohmann::json::array({0, 1}));
	s_d.lon0 = lon[0].get<float>(); s_d.lon1 = lon[1].get<float>(); s_d.lat0 = lat[0].get<float>(); s_d.lat1 = lat[1].get<float>();
	s_d.imgMap = j->value("image", std::string());
	s_d.imgRelief = j->value("relief", std::string());
	s_d.imgHeight = j->value("height", std::string());
	s_d.imgHeightCol = j->value("heightcol", std::string()); s_d.imgUnder = j->value("under", std::string());
	s_d.owners.clear(); s_d.sectors.clear();
	for (const auto &o : j->value("owners", nlohmann::json::array()))
	{
		Owner ow; ow.name = o.value("name", std::string()); ow.colour = hexColour(o.value("colour", std::string("808080")), 255);
		// (Wunsch 04.12. 14:15 "im Prinzip alle Kanon-Farben") fest eingebaut, unabhaengig vom Mod-Paket
		if (ow.name.find("Paradigm") != std::string::npos) { ow.colour = hexColour("ffb035", 255); }        // sanftes Kampagnen-Gelb
		else if (ow.name.find("Scav") != std::string::npos) { ow.colour = hexColour("f0e810", 255); }       // grelles Scavenger-Gelb
		else if (ow.name.find("Collective") != std::string::npos) { ow.colour = hexColour("20d0d0", 255); } // Tuerkis
		else if (ow.name.find("Nexus") != std::string::npos) { ow.colour = hexColour("202020", 255); }      // Schwarz
		else if (ow.name.find("Project") != std::string::npos) { ow.colour = hexColour("40e070", 255); }    // Gruen
		s_d.owners.push_back(ow);
	}
	// (04.12.) zuschaltbare Gegner: Kollektiv (4) und Nexus (5), falls der Datensatz sie nicht kennt
	while (s_d.owners.size() < 4) { Owner ow; ow.name = "?"; s_d.owners.push_back(ow); }
	if (s_d.owners.size() < 5) { Owner ow; ow.name = "The Collective"; ow.colour = hexColour("20d0d0", 255); s_d.owners.push_back(ow); }
	if (s_d.owners.size() < 6) { Owner ow; ow.name = "Nexus"; ow.colour = hexColour("9040c0", 255); s_d.owners.push_back(ow); }   // Schwarz waere auf der Karte unsichtbar: dunkles Violett
	for (const auto &e : j->value("sectors", nlohmann::json::array()))
	{
		Sector s;
		s.c = e.value("c", 0); s.r = e.value("r", 0); s.lon = e.value("lon", 0.f); s.lat = e.value("lat", 0.f); s.land = e.value("land", 0.f);
		s.name = e.value("name", std::string()); s.terrain = e.value("terrain", std::string()); s.owner = e.value("owner", 0); s.oil = e.value("oil", 0);
		s_d.sectors.push_back(s);
	}
	if (s_d.cols <= 0 || s_d.rows <= 0 || static_cast<int>(s_d.sectors.size()) != s_d.cols * s_d.rows || s_d.imgMap.empty())
	{
		debug(LOG_ERROR, "Eroberungskarte: %s ist unvollstaendig", R.file.c_str());
		s_d.failed = true;
		return false;
	}
	modcqbrief::setHeightImage(s_d.imgHeight, s_d.cols, s_d.rows);
	loadState();
	ensureTunnels();   // (07.12.) Tunnelnetz der Region (beim ersten Besuch anlegen)
	s_d.loaded = true;
	return true;
}

void ensureTextures()
{
	if (!s_d.loaded || s_d.tex[LEVELS - 1] != nullptr) { return; }
	const std::string stem = s_d.imgMap.substr(0, s_d.imgMap.size() - 4);   // ".png"
	for (int i = 0; i < LEVELS; ++i)
	{
		const std::string f = i == LEVELS - 1 ? s_d.imgMap : astringf("%s-p%d.png", stem.c_str(), i + 1);
		s_d.tex[i] = gfx_api::context::get().loadTextureFromFile(f.c_str(), gfx_api::texture_type::user_interface, -1, -1, true);
	}
	if (!s_d.imgRelief.empty()) { s_d.relief = gfx_api::context::get().loadTextureFromFile(s_d.imgRelief.c_str(), gfx_api::texture_type::user_interface, -1, -1, true); }
	if (!s_d.imgHeightCol.empty() && PHYSFS_exists(s_d.imgHeightCol.c_str())) { s_d.heightCol = gfx_api::context::get().loadTextureFromFile(s_d.imgHeightCol.c_str(), gfx_api::texture_type::user_interface, -1, -1, true); }
	if (!s_d.imgUnder.empty() && PHYSFS_exists(s_d.imgUnder.c_str())) { s_d.under = gfx_api::context::get().loadTextureFromFile(s_d.imgUnder.c_str(), gfx_api::texture_type::user_interface, -1, -1, true); }
}

// Hauptquartiere: der Sektor jedes Besitzers, der am weitesten innen liegt (die meisten gleichen Nachbarn), bei Gleichstand der erste
void findHQs()
{
	// ein Hauptquartier bleibt, wo es ist, solange der Sektor dem Besitzer gehoert; sonst zieht es in den innersten Sektor um
	std::array<bool, 6> keep = {false, false, false, false, false, false};
	for (int o = 1; o <= 5; ++o)
	{
		const int h = s_d.hq[o];
		keep[static_cast<size_t>(o)] = h >= 0 && h < static_cast<int>(s_d.sectors.size()) && s_d.sectors[static_cast<size_t>(h)].owner == o;
		if (!keep[static_cast<size_t>(o)]) { s_d.hq[o] = -1; }
	}
	std::array<int, 6> best = {-1, -1, -1, -1, -1, -1};
	for (size_t i = 0; i < s_d.sectors.size(); ++i)
	{
		const Sector &s = s_d.sectors[i];
		if (s.owner < 1 || s.owner > 5 || s.owner == 3 || keep[static_cast<size_t>(s.owner)]) { continue; }
		int n = 0;
		for (int dr = -1; dr <= 1; ++dr)
		{
			for (int dc = -1; dc <= 1; ++dc)
			{
				const int c = s.c + dc, r = s.r + dr;
				if (c < 0 || r < 0 || c >= s_d.cols || r >= s_d.rows) { continue; }
				n += s_d.sectors[static_cast<size_t>(r * s_d.cols + c)].owner == s.owner ? 1 : 0;
			}
		}
		if (n > best[s.owner]) { best[s.owner] = n; s_d.hq[s.owner] = static_cast<int>(i); }
	}
}

int enemyNeighbours(int idx)
{
	const Sector &s = s_d.sectors[static_cast<size_t>(idx)];
	int n = 0;
	for (int dr = -1; dr <= 1; ++dr)
	{
		for (int dc = -1; dc <= 1; ++dc)
		{
			const int c = s.c + dc, r = s.r + dr;
			if ((dc == 0 && dr == 0) || c < 0 || r < 0 || c >= s_d.cols || r >= s_d.rows) { continue; }
			n += s_d.sectors[static_cast<size_t>(r * s_d.cols + c)].owner == s.owner ? 1 : 0;
		}
	}
	return n;
}

const std::string &ownerName(int o)
{
	static const std::string none = "?";
	return o >= 0 && o < static_cast<int>(s_d.owners.size()) ? s_d.owners[static_cast<size_t>(o)].name : none;
}

/// angreifende Gegner-Fraktion (New Paradigm, Kollektiv, Nexus) - Scavenger greifen nicht an
bool isFaction(int o) { return o == 2 || o == 4 || o == 5; }
bool factionOn(int o) { return (s_c.enemies & (1 << o)) != 0; }

bool isBase(int idx)
{
	if (idx < 0 || idx >= static_cast<int>(s_d.sectors.size())) { return false; }
	const Sector &s = s_d.sectors[static_cast<size_t>(idx)];
	return s.owner == 1 && ((s.base && s.baseOwner == 1) || idx == s_d.hq[1]);
}

/// Verbaende aufstellen: Hauptquartier und normale Basen (nicht Sensor-, Feuer-, Flugbasen oder Siedlungen)
bool canRaise(int idx)
{
	return isBase(idx) && (idx == s_d.hq[1] || s_d.sectors[static_cast<size_t>(idx)].kind == BK_BASE);
}

/// Luftbruecke: vom Hauptquartier, einer Basis oder einer Flugbasis
bool airliftFrom(int idx)
{
	return isBase(idx) && (idx == s_d.hq[1] || s_d.sectors[static_cast<size_t>(idx)].kind == BK_BASE || s_d.sectors[static_cast<size_t>(idx)].kind == BK_AIR);
}

/// See: Sektor mit wenig Land (dort fahren Flotten)
bool seaSector(int idx) { return idx >= 0 && idx < static_cast<int>(s_d.sectors.size()) && s_d.sectors[static_cast<size_t>(idx)].land < 0.15f; }

/// Kuestensektor: Land mit mindestens einem Nachbarn auf See
bool coastal(int idx)
{
	if (idx < 0 || idx >= static_cast<int>(s_d.sectors.size()) || seaSector(idx)) { return false; }
	const Sector &q = s_d.sectors[static_cast<size_t>(idx)];
	for (int dr = -1; dr <= 1; ++dr)
	{
		for (int dc = -1; dc <= 1; ++dc)
		{
			const int c = q.c + dc, r = q.r + dr;
			if ((dc != 0 || dr != 0) && c >= 0 && r >= 0 && c < s_d.cols && r < s_d.rows && seaSector(r * s_d.cols + c)) { return true; }
		}
	}
	return false;
}

/// fertige eigene Marinebasis
bool navalBase(int idx)
{
	return isBase(idx) && idx != s_d.hq[1] && s_d.sectors[static_cast<size_t>(idx)].kind == BK_NAVAL && s_d.sectors[static_cast<size_t>(idx)].base;
}

/// Seeweg (Breitensuche ueber See und eigene Marinebasen, 8 Nachbarn): Anzahl Schritte, -1 wenn nicht erreichbar oder weiter als maxSteps
int seaDistance(int from, int to, int maxSteps)
{
	if (from == to) { return 0; }
	auto passable = [](int i) { return seaSector(i) || navalBase(i); };
	if (!passable(to)) { return -1; }
	std::vector<int> dist(s_d.sectors.size(), -1);
	std::vector<int> q{from};
	dist[static_cast<size_t>(from)] = 0;
	for (size_t h = 0; h < q.size(); ++h)
	{
		const int cur = q[h], d = dist[static_cast<size_t>(cur)];
		if (d >= maxSteps) { continue; }
		const Sector &cs = s_d.sectors[static_cast<size_t>(cur)];
		for (int dr = -1; dr <= 1; ++dr)
		{
			for (int dc = -1; dc <= 1; ++dc)
			{
				const int c = cs.c + dc, r = cs.r + dr;
				if ((dc == 0 && dr == 0) || c < 0 || r < 0 || c >= s_d.cols || r >= s_d.rows) { continue; }
				const int n = r * s_d.cols + c;
				if (dist[static_cast<size_t>(n)] >= 0 || !passable(n)) { continue; }
				dist[static_cast<size_t>(n)] = d + 1;
				if (n == to) { return d + 1; }
				q.push_back(n);
			}
		}
	}
	return -1;
}

int chebDist(int a, int b)
{
	const Sector &x = s_d.sectors[static_cast<size_t>(a)], &y = s_d.sectors[static_cast<size_t>(b)];
	return std::max(std::abs(x.c - y.c), std::abs(x.r - y.r));
}

// --- (07.12.) Tunnelnetz und Tiefenbasen
uint32_t tunHash(uint32_t a, uint32_t b)
{
	uint32_t h = a * 2654435761u ^ (b + 0x9e3779b9u + (a << 6) + (a >> 2));
	h ^= h >> 15; h *= 0x2c1b3c6du; h ^= h >> 12; h *= 0x297a2d39u; h ^= h >> 15;
	return h;
}
bool isTunnelNode(int s) { return s_tunnelNodes.count(s) > 0; }
DeepBase *deepAt(int s)
{
	for (DeepBase &d : s_deep) { if (d.sector == s) { return &d; } }
	return nullptr;
}
bool deepReady(int s) { const DeepBase *d = deepAt(s); return d != nullptr && d->ready <= s_c.day && s_d.sectors[static_cast<size_t>(s)].owner == 1; }
/// Abschnitte zwischen zwei Zugaengen ueber offene Tunnel (Breitensuche), -1 = kein Weg
int tunnelLegs(int from, int to)
{
	if (from == to) { return 0; }
	std::map<int, int> dist;
	std::vector<int> queue{from};
	dist[from] = 0;
	for (size_t qi = 0; qi < queue.size(); ++qi)
	{
		const int cur = queue[qi];
		for (const Tunnel &t : s_tunnels)
		{
			if (t.state != TUN_OPEN || (t.a != cur && t.b != cur)) { continue; }
			const int nx = (t.a == cur) ? t.b : t.a;
			if (dist.count(nx)) { continue; }
			dist[nx] = dist[cur] + 1;
			if (nx == to) { return dist[nx]; }
			queue.push_back(nx);
		}
	}
	return -1;
}
/// Tunnelnetz einer Region beim ersten Besuch anlegen (fest je Region): Zugaenge an Basen und verstreut im Land, jeder mit den zwei
/// naechsten verbunden; etwa ein Viertel der Abschnitte ist eingestuerzt, jeder achte von Scavengern gesperrt
void ensureTunnels()
{
	if (!s_tunnels.empty() || s_d.sectors.empty()) { return; }
	uint32_t seed = 2166136261u;
	for (char ch : regionId()) { seed = (seed ^ static_cast<uint8_t>(ch)) * 16777619u; }
	s_tunnelNodes.clear();
	for (size_t i = 0; i < s_d.sectors.size(); ++i)
	{
		const Sector &q = s_d.sectors[i];
		if (q.land < 0.35f) { continue; }
		const bool hq = static_cast<int>(i) == s_d.hq[1] || static_cast<int>(i) == s_d.hq[2];
		if (q.base || hq || tunHash(seed, static_cast<uint32_t>(i)) % 6u == 0u) { s_tunnelNodes.insert(static_cast<int>(i)); }
	}
	const std::vector<int> nodes(s_tunnelNodes.begin(), s_tunnelNodes.end());
	std::set<std::pair<int, int>> made;
	for (int a : nodes)
	{
		int best[2] = {-1, -1}, bd[2] = {1 << 20, 1 << 20};
		for (int b : nodes)
		{
			if (b == a) { continue; }
			const int d = chebDist(a, b);
			if (d > 6) { continue; }
			if (d < bd[0]) { bd[1] = bd[0]; best[1] = best[0]; bd[0] = d; best[0] = b; }
			else if (d < bd[1]) { bd[1] = d; best[1] = b; }
		}
		for (int k = 0; k < 2; ++k)
		{
			if (best[k] < 0) { continue; }
			const std::pair<int, int> key(std::min(a, best[k]), std::max(a, best[k]));
			if (!made.insert(key).second) { continue; }
			Tunnel t; t.a = key.first; t.b = key.second;
			const uint32_t r = tunHash(seed ^ static_cast<uint32_t>(key.first * 7919), static_cast<uint32_t>(key.second)) % 100u;
			t.state = r < 25u ? TUN_COLLAPSED : (r < 37u ? TUN_SCAV : TUN_OPEN);
			s_tunnels.push_back(t);
		}
	}
}
/// taeglich: Freigraben/Raeumen fertig, Tiefenbasen fertig
void tunnelDaily()
{
	for (Tunnel &t : s_tunnels)
	{
		if (t.state == TUN_DIGGING && s_c.day >= t.until)
		{
			t.state = TUN_OPEN;
			showMsg(astringf(_("Tunnel %s - %s is open again."), s_d.sectors[static_cast<size_t>(t.a)].name.c_str(), s_d.sectors[static_cast<size_t>(t.b)].name.c_str()));
		}
	}
	for (DeepBase &d : s_deep)
	{
		if (d.ready > 0.0 && s_c.day >= d.ready)
		{
			d.ready = 0.0;
			showMsg(astringf(_("Deep base in %s is ready - infantry and cyborgs can travel through the tunnels."), s_d.sectors[static_cast<size_t>(d.sector)].name.c_str()));
		}
	}
	// eigene Tiefenbasen in verlorenen Sektoren sind verloren
	s_deep.erase(std::remove_if(s_deep.begin(), s_deep.end(), [](const DeepBase &d) { return s_d.sectors[static_cast<size_t>(d.sector)].owner != 1; }), s_deep.end());
}

/// Technikstufe: Spieler = erforschte Stufe, New Paradigm waechst mit der Zeit
int techOf(int owner) { return owner == 1 ? s_c.tech : std::clamp(1 + static_cast<int>(s_c.day) / 40, 1, 4); }
int sensorRange(int owner) { return techOf(owner) >= 3 ? 3 : 2; }
/// Feuerbasis nach Technik: T1 Moerser (1 Sektor), T2 Ripple-Raketen (3), ab T3 Archangel (5)
int fireRange(int owner) { const int t = techOf(owner); return t <= 1 ? 1 : (t == 2 ? 3 : 5); }

bool hasKind(int idx, int kind, int owner)
{
	const Sector &q = s_d.sectors[static_cast<size_t>(idx)];
	return q.base && q.kind == kind && q.baseOwner == owner && q.owner == owner;
}

/// sieht der Besitzer diesen Sektor? Sensorbasen in Reichweite; eine Feuerbasis sieht ihre Nachbarsektoren selbst
bool seenBy(int owner, int target, int fireBase = -1)
{
	if (fireBase >= 0 && chebDist(fireBase, target) <= 1) { return true; }
	for (int i = 0; i < static_cast<int>(s_d.sectors.size()); ++i)
	{
		if (hasKind(i, BK_SENSOR, owner) && chebDist(i, target) <= sensorRange(owner)) { return true; }
	}
	return false;
}

bool hostileTo(int owner, int sectorOwner) { return owner == 1 ? (isFaction(sectorOwner) || sectorOwner == 3) : sectorOwner == 1; }

/// Ziele einer Feuerbasis: gesehene feindliche Sektoren in Reichweite
std::vector<int> fireTargets(int fb)
{
	std::vector<int> t;
	const Sector &f = s_d.sectors[static_cast<size_t>(fb)];
	if (!hasKind(fb, BK_FIRE, f.baseOwner)) { return t; }
	const int r = fireRange(f.baseOwner);
	for (int i = 0; i < static_cast<int>(s_d.sectors.size()); ++i)
	{
		const Sector &q = s_d.sectors[static_cast<size_t>(i)];
		if (q.land < 0.15f || !hostileTo(f.baseOwner, q.owner)) { continue; }
		const int d = chebDist(fb, i);
		if (d >= 1 && d <= r && seenBy(f.baseOwner, i, fb)) { t.push_back(i); }
	}
	return t;
}

bool airCover(int owner, int target)
{
	for (int i = 0; i < static_cast<int>(s_d.sectors.size()); ++i)
	{
		if (hasKind(i, BK_AIR, owner) && chebDist(i, target) <= AIR_RANGE) { return true; }
	}
	if (owner == 1)
	{
		for (const Fleet &f : s_fleets) { if (f.kind == FK_CARRIER && f.target < 0 && chebDist(f.sector, target) <= CARRIER_RANGE) { return true; } }
	}
	return false;
}

/// Siedlung: Huetten +5 Mannstaerke je Tag, ausgebaut (Hochhaeuser) +14
int townManpower(int level) { return level > 0 ? 14 : 5; }   // Huetten / Hochhaeuser

/// (05.12.) eigene Basen der Karte (fertig oder im Bau, ohne Hauptquartier) und die Obergrenze (2/3 der eigenen Sektoren)
int ownBaseCount()
{
	int n = 0;
	for (size_t i = 0; i < s_d.sectors.size(); ++i)
	{
		const Sector &q = s_d.sectors[i];
		if (q.owner == 1 && q.baseOwner == 1 && (q.base || q.baseReady > 0.0) && static_cast<int>(i) != s_d.hq[1]) { ++n; }
	}
	return n;
}
int ownBaseLimit()
{
	int own = 0;
	for (const Sector &q : s_d.sectors) { if (q.owner == 1) { ++own; } }
	return std::max(1, own * BASE_LIMIT_NUM / BASE_LIMIT_DEN);
}

/// eigene Huettensiedlung, die zu Hochhaeusern ausgebaut werden kann (oder gerade wird)
bool townUpgradable(int idx)
{
	if (idx < 0 || idx >= static_cast<int>(s_d.sectors.size())) { return false; }
	const Sector &q = s_d.sectors[static_cast<size_t>(idx)];
	return q.owner == 1 && q.base && q.baseOwner == 1 && q.kind == BK_TOWN && q.townLv == 0;
}

/// zeigt der Spieler eine Basis von New Paradigm? (von einer Sensorbasis gesehen oder direkt an der eigenen Front)
bool enemyBaseVisible(int idx)
{
	const Sector &q = s_d.sectors[static_cast<size_t>(idx)];
	if (!q.base || !isFaction(q.baseOwner) || q.owner != q.baseOwner) { return false; }
	if (seenBy(1, idx)) { return true; }
	for (int i = 0; i < static_cast<int>(s_d.sectors.size()); ++i) { if (s_d.sectors[static_cast<size_t>(i)].owner == 1 && chebDist(i, idx) <= 1) { return true; } }
	return false;
}

/// (05.12. M4) Sektordaten einer anderen Region (Lage, Land, Oel) - einmal gelesen
const RegionLite &regionLite(int k)
{
	RegionLite &rl = s_regionLite[s_regions[static_cast<size_t>(k)].id];
	if (rl.loaded) { return rl; }
	rl.loaded = true;
	auto j = parseJsonFile(s_regions[static_cast<size_t>(k)].file.c_str());
	if (!j.has_value() || !j->is_object()) { return rl; }
	rl.cols = j->value("cols", 0); rl.rows = j->value("rows", 0);
	for (const auto &e : j->value("sectors", nlohmann::json::array()))
	{
		RegionLite::Sec q; q.lon = e.value("lon", 0.f); q.lat = e.value("lat", 0.f); q.land = e.value("land", 0.f); q.oil = e.value("oil", 0);
		q.c = e.value("c", 0); q.r = e.value("r", 0); q.name = e.value("name", std::string());
		rl.sec.push_back(q);
	}
	return rl;
}

/// Einkommen bzw. eigene Sektoren der ruhenden Regionen (aus deren gespeichertem Besitz)
void otherRegionsOwned(int &oil, int &owned)
{
	oil = 0; owned = 0;
	for (int k = 0; k < static_cast<int>(s_regions.size()); ++k)
	{
		if (k == s_region) { continue; }
		auto it = s_regionStates.find(s_regions[static_cast<size_t>(k)].id);
		if (it == s_regionStates.end() || !it->second.contains("owners") || !it->second["owners"].is_array()) { continue; }
		const auto &own = it->second["owners"];
		const RegionLite &rl = regionLite(k);
		for (size_t i = 0; i < own.size() && i < rl.sec.size(); ++i)
		{
			if (own[i].is_number_integer() && own[i].get<int>() == 1 && rl.sec[i].land >= 0.15f) { oil += rl.sec[i].oil; ++owned; }
		}
	}
}

/// (Konzept B5) fertige eigene Forschungsbasen in allen Regionen -> zusaetzliche Forschungsplaetze
int researchBases()
{
	int n = 0;
	for (const Sector &s : s_d.sectors) { if (s.base && s.baseOwner == 1 && s.owner == 1 && s.kind == BK_LAB) { ++n; } }
	for (int k = 0; k < static_cast<int>(s_regions.size()); ++k)
	{
		if (k == s_region) { continue; }
		auto it = s_regionStates.find(s_regions[static_cast<size_t>(k)].id);
		if (it == s_regionStates.end() || !it->second.is_object()) { continue; }
		const auto own = it->second.value("owners", nlohmann::json::array());
		for (const auto &b : it->second.value("bases", nlohmann::json::array()))
		{
			if (!b.is_object() || b.value("k", 0) != BK_LAB || b.value("o", 1) != 1 || b.value("ready", 0.0) > 0.0) { continue; }
			const int i = b.value("s", -1);
			if (i >= 0 && i < static_cast<int>(own.size()) && own[static_cast<size_t>(i)].is_number_integer() && own[static_cast<size_t>(i)].get<int>() == 1) { ++n; }
		}
	}
	return n;
}
void syncResearchSlots() { modcqunits::setExtraSlots(researchBases()); }

int incomePerDay()
{
	int n = 0;
	for (const Sector &s : s_d.sectors) { if (s.owner == 1) { n += s.oil * INCOME_PER_OIL; } }
	// (11.12.) Strassennetz: jede fertige Strasse zwischen zwei eigenen Sektoren
	for (const Road &r : s_roads)
	{
		if (r.ready <= s_c.day && s_d.sectors[static_cast<size_t>(r.a)].owner == 1 && s_d.sectors[static_cast<size_t>(r.b)].owner == 1) { n += ROAD_INCOME; }
	}
	int oil = 0, owned = 0;
	otherRegionsOwned(oil, owned);
	return n + oil * INCOME_PER_OIL;
}

int ownedBy(int o)
{
	int n = 0;
	for (const Sector &s : s_d.sectors) { n += (s.owner == o && s.land >= 0.15f) ? 1 : 0; }
	return n;
}

bool nextTo(int idx, int owner)
{
	const Sector &s = s_d.sectors[static_cast<size_t>(idx)];
	for (int dr = -1; dr <= 1; ++dr)
	{
		for (int dc = -1; dc <= 1; ++dc)
		{
			const int c = s.c + dc, r = s.r + dr;
			if ((dc == 0 && dr == 0) || c < 0 || r < 0 || c >= s_d.cols || r >= s_d.rows) { continue; }
			if (s_d.sectors[static_cast<size_t>(r * s_d.cols + c)].owner == owner) { return true; }
		}
	}
	return false;
}

void showMsg(const std::string &m) { s_msg = m; s_msgTime = realTime; }

// New Paradigm zieht: ein Nachbarsektor seines Gebiets wird angegriffen - eigene Sektoren 3x so oft wie Scavenger-Gebiet. Gegen den
// Spieler: Meldung mit Wahl (verteidigen = Schlacht, raeumen = Sektor verloren); gegen Scavenger: abstrakt, 65 % Erfolg.
// eigener Verband im Sektor oder daneben (fuer Sondermissionen), der staerkste zuerst
int armyNear(int idx)
{
	const Sector &t = s_d.sectors[static_cast<size_t>(idx)];
	int best = -1, bestUnits = -1;
	for (int i = 0; i < static_cast<int>(s_armies.size()); ++i)
	{
		const Army &a = s_armies[static_cast<size_t>(i)];
		if (a.target >= 0) { continue; }
		const Sector &h = s_d.sectors[static_cast<size_t>(a.sector)];
		if (std::abs(h.c - t.c) <= 1 && std::abs(h.r - t.r) <= 1 && armyUnits(a) > bestUnits) { best = i; bestUnits = armyUnits(a); }
	}
	return best;
}

std::string specialReward(int type)
{
	switch (type)
	{
	case SP_RESCUE: s_c.manpower += 60; return _("+60 manpower (rescued civilians)");
	case SP_CONVOY: s_c.power += 2000; return _("+2000 energy (captured oil)");
	default: s_c.manpower += 25; s_c.power += 500; return _("+25 manpower, +500 energy (pilot and intelligence)");
	}
}

void specialTick(int day)
{
	if (s_special.sector >= 0 && static_cast<double>(day) >= s_special.until)
	{
		showMsg(astringf(_("The special mission in %s has expired."), s_d.sectors[static_cast<size_t>(s_special.sector)].name.c_str()));
		s_special = Special();
	}
	if (s_special.sector >= 0 || day % 7 != 0) { return; }
	std::vector<int> cand;
	for (int i = 0; i < static_cast<int>(s_d.sectors.size()); ++i)
	{
		const Sector &s = s_d.sectors[static_cast<size_t>(i)];
		if (s.owner == 3 && s.land >= 0.15f && (nextTo(i, 1) || armyNear(i) >= 0)) { cand.push_back(i); }   // erreichbar: neben eigenem Gebiet
	}
	if (cand.empty()) { return; }
	uint32_t h = static_cast<uint32_t>(day) * 0x9E3779B1u ^ 0xb8u;
	h ^= h >> 13; h *= 0x5bd1e995u; h ^= h >> 15;
	s_special.sector = cand[h % cand.size()];
	s_special.type = static_cast<int>((h >> 7) % SP_COUNT);
	s_special.until = static_cast<double>(day) + 5.0;
	showMsg(astringf(_("Special mission in %s: %s (until day %d)."), s_d.sectors[static_cast<size_t>(s_special.sector)].name.c_str(), gettext(SPECIAL_NAME[s_special.type]), static_cast<int>(s_special.until)));
}

// (DEFCON) Einschlaege fuer die Karte vormerken (Anzeige, siehe drawStrikeFx)
enum StrikeKind { SK_SHELL = 0, SK_NUKE, SK_LASER, SK_MISSILE, SK_BOMBER, SK_TORPEDO };
void addStrikeFx(int from, int to, int kind, int owner);

// (04.12.) Wirkung der Basen je Tag: Feuerbasen beschiessen gesehene Feindsektoren in Reichweite (Verteidigung geschwaecht, Verbaende
// verlieren Staerke - nie unter 40 %, erobert wird nur mit Truppen); Flugbasen schwaechen anrueckende Verbaende von New Paradigm;
// Siedlungen bringen Mannstaerke
void basesDayTick()
{
	std::vector<int> hit(s_d.sectors.size(), 0);
	for (int i = 0; i < static_cast<int>(s_d.sectors.size()); ++i)
	{
		for (int t : fireTargets(i)) { hit[static_cast<size_t>(t)]++; addStrikeFx(i, t, SK_SHELL, s_d.sectors[static_cast<size_t>(i)].baseOwner); }
	}
	// (05.12.) Schlachtschiffe beschiessen Feindsektoren an Land in Reichweite (wie eine Feuerbasis)
	for (const Fleet &f : s_fleets)
	{
		if (f.kind != FK_BATTLESHIP || f.target >= 0) { continue; }
		for (int t = 0; t < static_cast<int>(s_d.sectors.size()); ++t)
		{
			const Sector &q = s_d.sectors[static_cast<size_t>(t)];
			if (isFaction(q.owner) && q.land >= 0.15f && chebDist(f.sector, t) <= BS_RANGE && (seenBy(1, t) || nextTo(t, 1) || chebDist(f.sector, t) <= 1))
			{
				hit[static_cast<size_t>(t)]++;
				addStrikeFx(f.sector, t, SK_SHELL, 1);
			}
		}
	}
	// (05.12. "Torpedos") U-Boote und Schlachtschiffe torpedieren Feindsektoren an der Kueste direkt neben ihrem Seesektor
	for (const Fleet &f : s_fleets)
	{
		if ((f.kind != FK_SUB && f.kind != FK_BATTLESHIP) || f.target >= 0 || !seaSector(f.sector)) { continue; }
		for (int t = 0; t < static_cast<int>(s_d.sectors.size()); ++t)
		{
			const Sector &q = s_d.sectors[static_cast<size_t>(t)];
			if (isFaction(q.owner) && q.land >= 0.15f && chebDist(f.sector, t) == 1 && coastal(t))
			{
				hit[static_cast<size_t>(t)]++;
				addStrikeFx(f.sector, t, SK_TORPEDO, 1);
				break;
			}
		}
	}
	// U-Boote: alle paar Tage eine Rakete auf den staerksten Feindsektor in Reichweite
	for (Fleet &f : s_fleets)
	{
		if (f.kind != FK_SUB || f.target >= 0 || static_cast<int>(s_c.day) - f.lastShot < SUB_EVERY_DAYS) { continue; }
		int best = -1, bestScore = -1;
		for (int t = 0; t < static_cast<int>(s_d.sectors.size()); ++t)
		{
			const Sector &q = s_d.sectors[static_cast<size_t>(t)];
			if (!isFaction(q.owner) || q.land < 0.15f || chebDist(f.sector, t) > SUB_RANGE) { continue; }
			const int score = (t == s_d.hq[q.owner] ? 100 : 0) + (q.base ? 20 : 0) + enemyNeighbours(t);
			if (score > bestScore) { bestScore = score; best = t; }
		}
		if (best < 0) { continue; }
		f.lastShot = static_cast<int>(s_c.day);
		Sector &q = s_d.sectors[static_cast<size_t>(best)];
		q.shelled = std::min(60, q.shelled + 30);
		for (EnemyArmy &e : s_enemy) { if (e.from == best && e.strength > 40) { e.strength = std::max(40, e.strength * 3 / 4); } }
		addStrikeFx(f.sector, best, SK_MISSILE, 1);
		showMsg(astringf(_("Submarine missile strike on %s."), q.name.c_str()));
	}
	for (size_t i = 0; i < s_d.sectors.size(); ++i)
	{
		Sector &q = s_d.sectors[i];
		q.shelled = hit[i] > 0 ? std::min(60, q.shelled + 12 * hit[i]) : std::max(0, q.shelled - 10);
	}
	for (Army &a : s_armies)
	{
		if (a.target >= 0 || a.sector < 0) { continue; }
		const int h = hit[static_cast<size_t>(a.sector)];
		if (h > 0 && a.strength > 40) { a.strength = std::max(40, a.strength - 5 * h); }
	}
	for (EnemyArmy &e : s_enemy)
	{
		const bool air = airCover(1, e.from) || airCover(1, e.target);
		const int loss = 8 * hit[static_cast<size_t>(e.from)] + (air ? 5 : 0);
		if (loss > 0 && e.strength > 40) { e.strength = std::max(40, e.strength - loss); }
		if (air)
		{
			// (05.12. "Bomber, Flugzeuge wie in den Screenshots") Bomber fliegen von der naechsten Flugbasis bzw. dem naechsten Traeger hin und zurueck
			int from = -1, bd = 999;
			for (int i = 0; i < static_cast<int>(s_d.sectors.size()); ++i) { if (hasKind(i, BK_AIR, 1) && chebDist(i, e.from) < bd) { bd = chebDist(i, e.from); from = i; } }
			for (const Fleet &f : s_fleets) { if (f.kind == FK_CARRIER && f.target < 0 && chebDist(f.sector, e.from) < bd) { bd = chebDist(f.sector, e.from); from = f.sector; } }
			if (from >= 0) { addStrikeFx(from, e.from, SK_BOMBER, 1); }
		}
	}
	for (int i = 0; i < static_cast<int>(s_d.sectors.size()); ++i)
	{
		Sector &tq = s_d.sectors[static_cast<size_t>(i)];
		if (tq.townReady > 0.0 && s_c.day >= tq.townReady)
		{
			tq.townReady = 0.0;
			if (hasKind(i, BK_TOWN, 1)) { tq.townLv = 1; showMsg(astringf(_("High-rises in %s are finished."), tq.name.c_str())); }
		}
		if (hasKind(i, BK_TOWN, 1)) { s_c.manpower += townManpower(tq.townLv); }
	}
	// Lasersatellit: jeden Tag jeder Feindsektor ein wenig (bis 24 = Verteidigung -7 %), egal wie weit
	bool sat = false;
	for (int i = 0; i < static_cast<int>(s_d.sectors.size()); ++i) { sat = sat || hasKind(i, BK_SAT, 1); }
	if (sat)
	{
		int pinged = 0;
		for (int i = 0; i < static_cast<int>(s_d.sectors.size()); ++i)
		{
			Sector &q = s_d.sectors[static_cast<size_t>(i)];
			if (isFaction(q.owner) && q.land >= 0.15f && q.shelled < 24)
			{
				q.shelled = std::min(24, q.shelled + 6);
				if (pinged < 3 && (i == s_d.hq[q.owner] || q.base)) { addStrikeFx(-1, i, SK_LASER, 1); ++pinged; }   // (05.12.) Lasereinschlaege (hoechstens 3 je Tag sichtbar)
			}
		}
		for (EnemyArmy &e : s_enemy) { if (e.strength > 40) { e.strength = std::max(40, e.strength - 3); } }
	}
	// Atomraketenbasis: alle 8 Tage ein Schlag auf den staerksten Feindsektor (Hauptquartier, sonst der mit den meisten eigenen
	// Nachbarn) - Verteidigung am Boden (-18 %), eine Basis dort zerstoert, Verbaende von dort halbiert. Erobert nie.
	bool nuke = false;
	for (int i = 0; i < static_cast<int>(s_d.sectors.size()); ++i) { nuke = nuke || hasKind(i, BK_NUKE, 1); }
	const int today = static_cast<int>(s_c.day);
	if (nuke && today - s_c.lastNukeDay >= NUKE_EVERY_DAYS)
	{
		int target = -1, best = -1;
		for (int i = 0; i < static_cast<int>(s_d.sectors.size()); ++i)
		{
			const Sector &q = s_d.sectors[static_cast<size_t>(i)];
			if (!isFaction(q.owner) || q.land < 0.15f) { continue; }
			const int score = (i == s_d.hq[q.owner] ? 100 : 0) + (q.base ? 20 : 0) + enemyNeighbours(i);
			if (score > best) { best = score; target = i; }
		}
		if (target >= 0)
		{
			s_c.lastNukeDay = today;
			Sector &q = s_d.sectors[static_cast<size_t>(target)];
			q.shelled = 60;
			const bool hadBase = q.base;
			q.base = false; q.baseReady = 0.0; q.townLv = 0; q.townReady = 0.0;
			for (EnemyArmy &e : s_enemy) { if (e.from == target) { e.strength = std::max(40, e.strength / 2); } }
			showMsg(hadBase ? astringf(_("Nuclear strike on %s - the enemy base there is destroyed."), q.name.c_str()) : astringf(_("Nuclear strike on %s - its defence is broken."), q.name.c_str()));
			int silo = -1;
			for (int i = 0; i < static_cast<int>(s_d.sectors.size()) && silo < 0; ++i) { if (hasKind(i, BK_NUKE, 1)) { silo = i; } }
			addStrikeFx(silo, target, SK_NUKE, 1);
		}
	}
	s_textsDirty = true;
}

/// (Wunsch 14:37 "New Paradigm baut ebenfalls Sensor- und Feuerbasen. Dann lohnen sich Kommandoaktionen gegen deren Sensoren"):
/// ab Tag 12 baut jede Gegner-Fraktion an der Front Sensorbasen und dahinter Feuerbasen (mit der Zeit mehr)
void enemyBuild(int day, int F)
{
	if (day < 12) { return; }
	int sensors = 0, fires = 0;
	for (int i = 0; i < static_cast<int>(s_d.sectors.size()); ++i)
	{
		sensors += hasKind(i, BK_SENSOR, F) ? 1 : 0;
		fires += hasKind(i, BK_FIRE, F) ? 1 : 0;
	}
	const int maxS = std::clamp(1 + day / 30, 1, 4), maxF = std::clamp(day / 25, 0, 4);
	int kind = -1;
	if (sensors < maxS) { kind = BK_SENSOR; }
	else if (fires < maxF) { kind = BK_FIRE; }
	if (kind < 0) { return; }
	std::vector<int> cand;
	for (int i = 0; i < static_cast<int>(s_d.sectors.size()); ++i)
	{
		const Sector &q = s_d.sectors[static_cast<size_t>(i)];
		if (q.owner != F || q.base || q.land < 0.15f || i == s_d.hq[F]) { continue; }
		int front = 99;
		for (int k = 0; k < static_cast<int>(s_d.sectors.size()); ++k) { if (s_d.sectors[static_cast<size_t>(k)].owner == 1) { front = std::min(front, chebDist(i, k)); } }
		if (kind == BK_SENSOR && front == 1) { cand.push_back(i); }
		if (kind == BK_FIRE && front >= std::min(2, fireRange(F)) && front <= fireRange(F)) { cand.push_back(i); }
	}
	if (cand.empty()) { return; }
	uint32_t h = static_cast<uint32_t>(day) * 2246822519u ^ 0xba5e5u ^ static_cast<uint32_t>(F) * 668265263u;
	h ^= h >> 13; h *= 0x5bd1e995u; h ^= h >> 15;
	const int t = cand[h % cand.size()];
	Sector &q = s_d.sectors[static_cast<size_t>(t)];
	q.base = true; q.baseReady = 0.0; q.kind = kind; q.baseOwner = F;
	if (enemyBaseVisible(t))
	{
		showMsg(astringf(_("%s has built a %s in %s."), ownerName(F).c_str(), gettext(kind == BK_SENSOR ? N_("sensor base") : N_("fire base")), q.name.c_str()));
	}
}

// Eine Gegner-Fraktion zieht: ein Nachbarsektor ihres Gebiets wird angegriffen - eigene Sektoren 3x so oft wie Scavenger-Gebiet.
// Gegen den Spieler: Meldung mit Wahl (verteidigen = Schlacht, raeumen = Sektor verloren); gegen Scavenger: abstrakt.
void enemyTurn(int day, int F)
{
	std::vector<int> cand;
	for (int i = 0; i < static_cast<int>(s_d.sectors.size()); ++i)
	{
		const Sector &s = s_d.sectors[static_cast<size_t>(i)];
		if ((s.owner != 1 && s.owner != 3) || s.land < 0.15f || !nextTo(i, F)) { continue; }   // nur gegen den Spieler und die Scavenger
		bool busy = false;
		for (const EnemyArmy &e : s_enemy) { busy = busy || e.target == i; }
		if (busy) { continue; }
		for (int k = 0; k < (s.owner == 1 ? 3 : 1); ++k) { cand.push_back(i); }
	}
	if (cand.empty()) { return; }
	uint32_t h = static_cast<uint32_t>(day) * 2654435761u ^ 0x5eed2100u ^ static_cast<uint32_t>(F) * 374761393u;
	h ^= h >> 13; h *= 0x5bd1e995u; h ^= h >> 15;
	const int t = cand[h % cand.size()];
	const Sector &ts = s_d.sectors[static_cast<size_t>(t)];
	// Aufmarschsektor: ein Nachbarsektor der Fraktion
	int from = -1;
	for (int dr = -1; dr <= 1 && from < 0; ++dr)
	{
		for (int dc = -1; dc <= 1 && from < 0; ++dc)
		{
			const int c = ts.c + dc, r = ts.r + dr;
			if ((dc == 0 && dr == 0) || c < 0 || r < 0 || c >= s_d.cols || r >= s_d.rows) { continue; }
			if (s_d.sectors[static_cast<size_t>(r * s_d.cols + c)].owner == F) { from = r * s_d.cols + c; }
		}
	}
	if (from < 0) { return; }
	EnemyArmy e;
	e.from = from; e.target = t; e.arrive = static_cast<double>(day) + 2.0; e.owner = F;
	e.size = std::clamp(1 + day / 15 + static_cast<int>((h >> 4) % 2u), 1, 4);   // die Gegner werden mit der Zeit staerker
	s_enemy.push_back(e);
	if (ts.owner == 1)
	{
		showMsg(astringf(_("%s is marching on %s - it arrives on day %d!"), ownerName(F).c_str(), ts.name.c_str(), static_cast<int>(e.arrive)));
	}
}

// Ankunft eines feindlichen Verbands: gegen den Spieler Entscheidung (die Zeit steht), gegen Scavenger abstrakt (Chance nach Groesse)
bool enemyArrivals()
{
	for (size_t i = 0; i < s_enemy.size(); ++i)
	{
		const EnemyArmy e = s_enemy[i];
		if (s_c.day < e.arrive) { continue; }
		s_enemy.erase(s_enemy.begin() + static_cast<long>(i));
		Sector &s = s_d.sectors[static_cast<size_t>(e.target)];
		if (s.owner == 1)
		{
			s_c.alert = e.target;
			s_alertOwner = e.owner;
			s_alertSize = std::clamp((e.size * e.strength + 50) / 100, 1, 4);   // (04.12.) Beschuss/Luftangriffe unterwegs machen ihn kleiner
			showMsg(astringf(_("%s attacks %s!"), ownerName(e.owner).c_str(), s.name.c_str()));
			return true;
		}
		if (s.owner == 3)
		{
			uint32_t h = static_cast<uint32_t>(e.arrive * 977.0) ^ static_cast<uint32_t>(e.target) * 2654435761u;
			h ^= h >> 13; h *= 0x5bd1e995u; h ^= h >> 15;
			if (static_cast<int>(h % 100u) < 50 + 10 * e.size)
			{
				s.owner = e.owner;
				findHQs();
				showMsg(astringf(_("%s has taken %s from the scavengers."), ownerName(e.owner).c_str(), s.name.c_str()));
			}
			else { showMsg(astringf(_("The scavengers in %s fought off %s."), s.name.c_str(), ownerName(e.owner).c_str())); }
		}
		return false;
	}
	return false;
}
void pullTransit();
void backgroundRegionsDay(int d);

// Zeit weiterlaufen lassen: je angebrochenem Tag Einkommen aus gehaltenen Oelfeldern und Mannstaerke (1 je eigenem Sektor)
void advanceClock()
{
	const UDWORD now = realTime;
	const UDWORD dt = s_lastClock == 0 ? 0 : std::min<UDWORD>(now - s_lastClock, 500);
	s_lastClock = now;
	int oOil = 0, oOwned = 0;
	otherRegionsOwned(oOil, oOwned);
	if (s_c.speed <= 0 || s_c.alert >= 0 || s_fight >= 0 || modcqresearch::isOpen() || (ownedBy(1) + oOwned == 0 && s_transit.empty()) || dt == 0) { return; }
	const int before = static_cast<int>(s_c.day);
	s_c.day += static_cast<double>(dt) / static_cast<double>(DAY_MS[s_c.speed]);
	const int after = static_cast<int>(s_c.day);
	tunnelDaily();   // (07.12.) Tunnel freigegraben, Tiefenbasen fertig
	// Maersche: angekommen in eigenem Gebiet -> weiterziehen; vor feindlichem Sektor -> Entscheidung (die Zeit steht)
	for (int i = 0; i < static_cast<int>(s_armies.size()); ++i)
	{
		Army &a = s_armies[static_cast<size_t>(i)];
		if (a.target < 0 || s_c.day < a.arrive) { continue; }
		const Sector &t = s_d.sectors[static_cast<size_t>(a.target)];
		if (t.owner == 1) { a.sector = a.target; a.target = -1; a.air = false; s_tunnelArmies.erase(i); s_textsDirty = true; saveState(); }
		else
		{
			s_fight = i;
			s_c.day = a.arrive;
			showMsg(astringf(_("%s has reached %s."), armyName(a).c_str(), t.name.c_str()));
			saveState();
			return;
		}
	}
	for (Fleet &f : s_fleets)
	{
		if (f.target >= 0 && s_c.day >= f.arrive) { f.sector = f.target; f.target = -1; s_textsDirty = true; }
	}
	if (enemyArrivals()) { saveState(); return; }
	for (int d = before + 1; d <= after; ++d)
	{
		s_c.power += incomePerDay();
		s_c.manpower += ownedBy(1) + oOwned;
		for (Sector &bs : s_d.sectors)
		{
			if ((bs.base || bs.baseReady > 0.0) && bs.owner != bs.baseOwner) { bs.base = false; bs.baseReady = 0.0; bs.townLv = 0; bs.townReady = 0.0; continue; }   // erobert/verloren: Basis weg
			if (bs.baseReady > 0.0 && static_cast<double>(d) >= bs.baseReady)
			{
				bs.base = true; bs.baseReady = 0.0;
				showMsg(astringf(_("The %s in %s is ready."), gettext(BASE_NAME[std::clamp(bs.kind, 0, BK_COUNT - 1)]), bs.name.c_str()));
			}
		}
		basesDayTick();
		backgroundRegionsDay(d);   // (N4) die anderen Regionen laufen mit
		pullTransit();   // (05.12. M4) Verbaende aus der Nachbarregion
		// Forschung des Feldzugs: ein Tag auf allen Forschungsplaetzen (Forschungsbasen geben weitere Plaetze)
		syncResearchSlots();
		for (const std::string &n : modcqunits::advanceDay(s_c.power))
		{
			showMsg(astringf(_("Research complete: %s"), n.c_str()));
		}
		s_c.tech = modcqunits::techLevel();
		specialTick(d);
		if (d - s_c.lastEnemyDay >= ENEMY_EVERY_DAYS)
		{
			s_c.lastEnemyDay = d;
			for (int F : {2, 4, 5})
			{
				if (!factionOn(F) || ownedBy(F) == 0) { continue; }
				enemyBuild(d, F);
				enemyTurn(d, F);
			}
			if (s_c.alert >= 0) { s_c.day = static_cast<double>(d); break; }
		}
	}
	if (after != before) { saveState(); }
}

// neuer Feldzug: Panzer- und Infanterie-Kompanie am Hauptquartier
void startArmies()
{
	if (!s_fresh || !s_armies.empty() || s_d.hq[1] < 0) { return; }
	Army a1; a1.sector = s_d.hq[1]; a1.type = AT_ARMOUR; s_armies.push_back(a1);
	Army a2; a2.sector = s_d.hq[1]; a2.type = AT_INF; s_armies.push_back(a2);
	s_fresh = false;
	saveState();
}

void applySetupTerritory();

/// (N4) hat man in Region k etwas (Gebiet, Verbaende, Flotten, Verbaende auf dem Weg dorthin)?
bool regionHasPresence(int k)
{
	if (k < 0 || k >= static_cast<int>(s_regions.size())) { return false; }
	const std::string &id = s_regions[static_cast<size_t>(k)].id;
	for (const Transit &t : s_transit) { if (t.region == id) { return true; } }
	if (k == s_region) { return ownedBy(1) > 0 || !s_armies.empty() || !s_fleets.empty(); }
	const auto it = s_regionStates.find(id);
	if (it == s_regionStates.end() || !it->second.is_object()) { return false; }
	if (!it->second.value("armies", nlohmann::json::array()).empty() || !it->second.value("fleets", nlohmann::json::array()).empty()) { return true; }
	for (const auto &o : it->second.value("owners", nlohmann::json::array())) { if (o.is_number_integer() && o.get<int>() == 1) { return true; } }
	return false;
}

/// (N4) ruhende Regionen laufen mit: je Tag Bauten fertig, Verbaende angekommen, alle paar Tage ein ausgerechneter Angriff
void backgroundRegionsDay(int d)
{
	std::string lastMsg;
	for (int k = 0; k < static_cast<int>(s_regions.size()); ++k)
	{
		if (k == s_region) { continue; }
		const RegionInfo &R = s_regions[static_cast<size_t>(k)];
		auto it = s_regionStates.find(R.id);
		if (it == s_regionStates.end() || !it->second.is_object()) { continue; }
		nlohmann::json &st = it->second;
		const RegionLite &rl = regionLite(k);
		if (!st.contains("owners") || !st["owners"].is_array()) { continue; }
		nlohmann::json &own = st["owners"];
		auto ownerAt = [&](int i) { return (i >= 0 && i < static_cast<int>(own.size()) && own[static_cast<size_t>(i)].is_number_integer()) ? own[static_cast<size_t>(i)].get<int>() : 0; };
		auto secName = [&](int i) { return (i >= 0 && i < static_cast<int>(rl.sec.size())) ? rl.sec[static_cast<size_t>(i)].name : std::string("?"); };
		// Bauten
		if (st.contains("bases") && st["bases"].is_array())
		{
			for (auto &b : st["bases"])
			{
				if (!b.is_object()) { continue; }
				const int bi = b.value("s", -1);
				if (b.value("o", 1) == 1 && ownerAt(bi) != 1) { b["ready"] = -1.0; continue; }   // verloren: unten entfernt
				if (b.value("ready", 0.0) > 0.0 && static_cast<double>(d) >= b.value("ready", 0.0))
				{
					b["ready"] = 0.0;
					if (b.value("o", 1) == 1) { lastMsg = astringf(_("%s: the %s in %s is ready."), R.title.c_str(), gettext(BASE_NAME[std::clamp(b.value("k", 0), 0, BK_COUNT - 1)]), secName(bi).c_str()); }
				}
				if (b.value("up", 0.0) > 0.0 && static_cast<double>(d) >= b.value("up", 0.0)) { b.erase("up"); b["lv"] = 1; }
			}
			nlohmann::json keep = nlohmann::json::array();
			for (auto &b : st["bases"]) { if (b.is_object() && b.value("ready", 0.0) >= 0.0) { keep.push_back(b); } }
			st["bases"] = keep;
		}
		// Verbaende auf dem Marsch in eigene Sektoren
		if (st.contains("armies") && st["armies"].is_array())
		{
			for (auto &a : st["armies"])
			{
				const int tg = a.value("target", -1);
				if (tg >= 0 && static_cast<double>(d) >= a.value("arrive", 0.0) && ownerAt(tg) == 1) { a["sector"] = tg; a["target"] = -1; a["air"] = false; }
			}
		}
		if (st.contains("fleets") && st["fleets"].is_array())
		{
			for (auto &f : st["fleets"])
			{
				if (f.value("t", -1) >= 0 && static_cast<double>(d) >= f.value("a", 0.0)) { f["s"] = f.value("t", -1); f["t"] = -1; }
			}
		}
		// Durchzug / Expedition in einen eigenen Sektor: Verband kommt in der ruhenden Region an
		for (size_t i = 0; i < s_transit.size();)
		{
			const Transit &t = s_transit[i];
			if (t.region != R.id || static_cast<double>(d) < t.arrive || ownerAt(t.sector) != 1) { ++i; continue; }
			if (!st.contains("armies") || !st["armies"].is_array()) { st["armies"] = nlohmann::json::array(); }
			st["armies"].push_back({{"sector", t.sector}, {"type", t.army.value("type", 1)}, {"size", t.army.value("size", 1)}, {"strength", t.army.value("strength", 100)}, {"target", -1}, {"arrive", 0.0}, {"air", false}});
			lastMsg = astringf(_("%s: a strike force has arrived in %s."), R.title.c_str(), secName(t.sector).c_str());
			s_regionAlert[R.id] = static_cast<double>(d);
			s_transit.erase(s_transit.begin() + static_cast<std::ptrdiff_t>(i));
		}
		// Gegenangriff (ausgerechnet): ein eigener Sektor an der Front wird angegriffen
		uint32_t rh = 2166136261u;
		for (char ch : R.id) { rh = (rh ^ static_cast<uint8_t>(ch)) * 16777619u; }
		if ((d + static_cast<int>(rh % BG_ATTACK_EVERY)) % BG_ATTACK_EVERY != 0) { continue; }
		std::vector<std::pair<int, int>> front;   // (eigener Sektor, Angreifer)
		for (size_t i = 0; i < rl.sec.size(); ++i)
		{
			if (ownerAt(static_cast<int>(i)) != 1 || rl.sec[i].land < 0.15f) { continue; }
			for (size_t j = 0; j < rl.sec.size(); ++j)
			{
				const int o = ownerAt(static_cast<int>(j));
				if ((o == 2 || o == 4 || o == 5) && rl.sec[j].land >= 0.15f && std::max(std::abs(rl.sec[j].c - rl.sec[i].c), std::abs(rl.sec[j].r - rl.sec[i].r)) == 1)
				{
					front.emplace_back(static_cast<int>(i), o);
					break;
				}
			}
		}
		if (front.empty()) { continue; }
		uint32_t h = static_cast<uint32_t>(d) * 2654435761u ^ rh;
		h ^= h >> 13; h *= 0x5bd1e995u; h ^= h >> 15;
		const auto pick = front[h % front.size()];
		const int tgt = pick.first, att = pick.second;
		int chance = 45;
		bool hasBase = false;
		for (const auto &b : st.value("bases", nlohmann::json::array())) { if (b.is_object() && b.value("s", -1) == tgt && b.value("o", 1) == 1 && b.value("ready", 0.0) <= 0.0) { hasBase = true; } }
		if (hasBase) { chance += 25; }
		const nlohmann::json hqs = st.value("hq", nlohmann::json::array());
		if (hqs.is_array() && !hqs.empty() && hqs[0].is_number_integer() && hqs[0].get<int>() == tgt) { chance += 20; }
		for (const auto &a : st.value("armies", nlohmann::json::array()))
		{
			if (a.value("sector", -1) == tgt && a.value("target", -1) < 0) { chance += 8 * a.value("size", 1) * a.value("strength", 100) / 100; }
		}
		chance = std::clamp(chance, 15, 92);
		s_regionAlert[R.id] = static_cast<double>(d);
		if (static_cast<int>((h >> 8) % 100u) < chance)
		{
			lastMsg = astringf(_("%s: %s attacked %s - the attack was repelled."), R.title.c_str(), ownerName(att).c_str(), secName(tgt).c_str());
			continue;
		}
		own[static_cast<size_t>(tgt)] = att;
		// eigene Basis dort weg, Verbaende dort halb so stark und in einen eigenen Nachbarsektor (sonst aufgerieben)
		if (st.contains("bases") && st["bases"].is_array())
		{
			nlohmann::json keep = nlohmann::json::array();
			for (auto &b : st["bases"]) { if (!(b.is_object() && b.value("s", -1) == tgt)) { keep.push_back(b); } }
			st["bases"] = keep;
		}
		if (st.contains("armies") && st["armies"].is_array())
		{
			nlohmann::json keep = nlohmann::json::array();
			for (auto &a : st["armies"])
			{
				if (a.value("sector", -1) != tgt) { keep.push_back(a); continue; }
				int to = -1;
				for (size_t j = 0; j < rl.sec.size() && to < 0; ++j)
				{
					if (ownerAt(static_cast<int>(j)) == 1 && std::max(std::abs(rl.sec[j].c - rl.sec[static_cast<size_t>(tgt)].c), std::abs(rl.sec[j].r - rl.sec[static_cast<size_t>(tgt)].r)) == 1) { to = static_cast<int>(j); }
				}
				if (to < 0) { continue; }
				a["sector"] = to; a["target"] = -1; a["strength"] = std::max(20, a.value("strength", 100) / 2);
				keep.push_back(a);
			}
			st["armies"] = keep;
		}
		lastMsg = astringf(_("%s: %s has taken %s!"), R.title.c_str(), ownerName(att).c_str(), secName(tgt).c_str());
	}
	if (!lastMsg.empty()) { showMsg(lastMsg); }
}

/// (05.12. M4) angekommene Verbaende aus dem Durchzug in die angezeigte Region holen (vor einem feindlichen Sektor: Entscheidung)
void pullTransit()
{
	bool any = false;
	for (size_t i = 0; i < s_transit.size();)
	{
		const Transit &t = s_transit[i];
		if (t.region != regionId() || s_c.day < t.arrive || t.sector < 0 || t.sector >= static_cast<int>(s_d.sectors.size())) { ++i; continue; }
		Army a;
		a.type = std::clamp(t.army.value("type", 1), 0, AT_COUNT - 1); a.size = std::clamp(t.army.value("size", 1), 1, 4);
		a.strength = std::clamp(t.army.value("strength", 100), 1, 100);
		a.sector = t.sector;
		if (s_d.sectors[static_cast<size_t>(t.sector)].owner == 1) { a.target = -1; }
		else { a.target = t.sector; a.arrive = s_c.day; }   // vor einem feindlichen Grenzsektor: die Entscheidung kommt im naechsten Schritt
		s_armies.push_back(a);
		showMsg(astringf(_("%s has arrived in %s."), armyName(a).c_str(), s_d.sectors[static_cast<size_t>(t.sector)].name.c_str()));
		s_transit.erase(s_transit.begin() + static_cast<std::ptrdiff_t>(i));
		any = true;
	}
	if (any) { s_textsDirty = true; saveState(); }
}

/// Region k anzeigen: der Zustand der bisherigen wandert nach "regionStates", der der neuen nach oben (erster Besuch: Gebiete nach den
/// zugeschalteten Gegnern verteilt)
bool switchRegion(int k)
{
	if (k == s_region || k < 0 || k >= static_cast<int>(s_regions.size())) { return false; }
	if (s_c.alert >= 0 || s_fight >= 0) { showMsg(_("Decide the pending battle first.")); return false; }
	saveState();
	auto j = parseJsonFile(FILE_STATE);
	if (!j.has_value() || !j->is_object()) { return false; }
	const std::string from = regionId(), to = s_regions[static_cast<size_t>(k)].id;
	nlohmann::json cur = nlohmann::json::object();
	for (const char *key : REGION_KEYS) { if (j->contains(key)) { cur[key] = (*j)[key]; j->erase(key); } }
	if (!(*j)["regionStates"].is_object()) { (*j)["regionStates"] = nlohmann::json::object(); }
	(*j)["regionStates"][from] = cur;
	bool fresh = true;
	if ((*j)["regionStates"].contains(to))
	{
		const nlohmann::json next = (*j)["regionStates"][to];
		for (auto it = next.begin(); it != next.end(); ++it) { (*j)[it.key()] = it.value(); }
		(*j)["regionStates"].erase(to);
		fresh = false;
	}
	(*j)["region"] = to;
	if (fresh) { (*j)["freshRegion"] = true; } else { j->erase("freshRegion"); }
	if (!saveJSONToFile(*j, FILE_STATE)) { return false; }
	freeTextures();
	s_d = Data();
	s_armies.clear(); s_fleets.clear(); s_selFleet = -1; s_enemy.clear(); s_special = Special();
	s_selArmy = -1; s_airliftMode = false;
	s_view = MapView();
	if (!loadData()) { return false; }
	if (s_freshRegion) { applySetupTerritory(); s_freshRegion = false; }
	ensureTextures();
	findHQs();
	pullTransit();
	saveState();
	s_textsDirty = true;
	showMsg(astringf(_("Region: %s"), s_d.title.c_str()));
	return true;
}

/// Verband ueber die Grenze in Region k schicken: er muss in einem Sektor direkt an der Grenze stehen; Ziel ist der naechste Landsektor
/// drueben (hoechstens etwa ein Sektor weit), 2 Tage unterwegs
bool sendToRegion(int army, int k)
{
	if (army < 0 || army >= static_cast<int>(s_armies.size()) || k == s_region || k < 0 || k >= static_cast<int>(s_regions.size())) { return false; }
	const Army &a = s_armies[static_cast<size_t>(army)];
	if (a.target >= 0) { showMsg(_("The strike force is already on the march.")); return false; }
	const Sector &from = s_d.sectors[static_cast<size_t>(a.sector)];
	const RegionLite &rl = regionLite(k);
	int best = -1; float bd = 1e9f;
	for (size_t i = 0; i < rl.sec.size(); ++i)
	{
		if (rl.sec[i].land < 0.15f) { continue; }
		const float d = std::max(std::abs(rl.sec[i].lon - from.lon), std::abs(rl.sec[i].lat - from.lat));
		if (d < bd) { bd = d; best = static_cast<int>(i); }
	}
	const RegionInfo &R = s_regions[static_cast<size_t>(k)];
	Transit t; t.region = R.id; t.sector = best; t.arrive = s_c.day + 2.0;
	t.army = {{"type", a.type}, {"size", a.size}, {"strength", a.strength}};
	if (best < 0 || bd > 2.6f)
	{
		// (N4) Expedition per Transporter: von einer Basis, dem Hauptquartier, einer Flug- oder Marinebasis in jede Region. Landeplatz: der
		// eigene Sektor dort, der dem Abflugort am naechsten liegt - sonst der naechste Landsektor (Brueckenkopf, dort wird gekaempft)
		if (!(airliftFrom(a.sector) || navalBase(a.sector)))
		{
			showMsg(astringf(_("%s must stand at the border to %s - or at a base, air base or naval base for a transport expedition."), armyName(a).c_str(), R.title.c_str()));
			return false;
		}
		if (s_c.power < EXPEDITION_COST) { showMsg(astringf(_("A transport expedition needs %d energy."), EXPEDITION_COST)); return false; }
		const auto st = s_regionStates.find(R.id);
		const nlohmann::json own = st != s_regionStates.end() ? st->second.value("owners", nlohmann::json::array()) : nlohmann::json::array();
		int land = -1; float ld = 1e9f;
		for (int pass = 0; pass < 2 && land < 0; ++pass)
		{
			for (size_t i = 0; i < rl.sec.size(); ++i)
			{
				if (rl.sec[i].land < 0.15f) { continue; }
				const bool mine = i < own.size() && own[i].is_number_integer() && own[i].get<int>() == 1;
				if (pass == 0 && !mine) { continue; }
				const float d = std::hypot(rl.sec[i].lon - from.lon, rl.sec[i].lat - from.lat);
				if (d < ld) { ld = d; land = static_cast<int>(i); }
			}
		}
		if (land < 0) { showMsg(_("No landing place found.")); return false; }
		s_c.power -= EXPEDITION_COST;
		t.sector = land; t.arrive = s_c.day + EXPEDITION_DAYS; t.exp = true;
		s_transit.push_back(t);
		s_regionAlert[R.id] = s_c.day;
		showMsg(astringf(_("Transport expedition: %s flies to %s in %s - lands on day %d."), armyName(a).c_str(), rl.sec[static_cast<size_t>(land)].name.c_str(), R.title.c_str(), static_cast<int>(t.arrive)));
	}
	else
	{
		s_transit.push_back(t);
		showMsg(astringf(_("%s marches to %s (2 days)."), armyName(a).c_str(), R.title.c_str()));
	}
	s_armies.erase(s_armies.begin() + army);
	if (s_selArmy == army) { s_selArmy = -1; } else if (s_selArmy > army) { --s_selArmy; }
	s_textsDirty = true;
	saveState();
	return true;
}

void resetCampaign()
{
	if (PHYSFS_exists(FILE_STATE)) { PHYSFS_delete(FILE_STATE); }
	s_c = Camp();
	modcqunits::reset();
	modcqunits::reloadDesigns();
	s_c.tech = modcqunits::techLevel();
	freeTextures();
	s_d = Data();
	loadData();
}

// ------------------------------------------------------------------------------------------------- Spielstaende
// (Nutzer 04.12. 22:56 "unbedingt fuer Conquest-Modus: aktuelle Kampagne abspeichern koennen. Und die Option mehrere Spielstaende
// verschiedener Kampagnen zu haben"): 8 Plaetze + "Automatisch gesichert" (vor jedem Laden und vor jedem neuen Feldzug).
// Ein Platz = Kopie von userdata/conquest.json mit Kopfzeile (meta: Tag, Sektoren, Forschung, Uhrzeit).
const char *const SAVE_DIR = "userdata/conquest-saves";
const int SAVE_SLOTS = 8;
std::string slotPath(int k) { return k == 0 ? std::string(SAVE_DIR) + "/auto.json" : astringf("%s/slot%d.json", SAVE_DIR, k); }
struct SlotMeta { bool used = false; std::string label; };
std::array<SlotMeta, SAVE_SLOTS + 1> s_slotMeta;

void refreshSlots()
{
	for (int k = 0; k <= SAVE_SLOTS; ++k)
	{
		SlotMeta m;
		const std::string path = slotPath(k);
		if (PHYSFS_exists(path.c_str()))
		{
			auto j = parseJsonFile(path.c_str());
			if (j.has_value() && j->is_object())
			{
				const auto meta = j->value("meta", nlohmann::json::object());
				m.used = true;
				m.label = astringf(_("Day %d - %d sectors - %d researched - saved %s"), meta.value("day", 0), meta.value("sectors", 0), meta.value("researched", 0),
				                   meta.value("saved", std::string("?")).c_str());
			}
		}
		s_slotMeta[static_cast<size_t>(k)] = m;
	}
}

bool saveSlot(int k)
{
	saveState();
	auto j = parseJsonFile(FILE_STATE);
	if (!j.has_value() || !j->is_object()) { return false; }
	int own = 0;
	for (const Sector &q : s_d.sectors) { own += q.owner == 1 ? 1 : 0; }
	char when[32] = "?";
	const std::time_t now = std::time(nullptr);
	if (const std::tm *lt = std::localtime(&now)) { std::strftime(when, sizeof(when), "%d.%m.%Y %H:%M", lt); }
	(*j)["meta"] = {{"day", static_cast<int>(s_c.day)}, {"sectors", own}, {"researched", static_cast<int>(modcqunits::researchedCount())}, {"saved", when}};
	PHYSFS_mkdir("userdata");
	PHYSFS_mkdir(SAVE_DIR);
	const bool ok = saveJSONToFile(*j, slotPath(k).c_str());
	refreshSlots();
	return ok;
}

/// Feldzug aus einem Platz laden; der laufende Feldzug kommt vorher nach "Automatisch gesichert"
bool loadSlot(int k)
{
	auto j = parseJsonFile(slotPath(k).c_str());
	if (!j.has_value() || !j->is_object()) { return false; }
	saveSlot(0);
	j->erase("meta");
	if (!saveJSONToFile(*j, FILE_STATE)) { return false; }
	s_c = Camp();
	freeTextures();
	s_d = Data();
	s_selArmy = -1;
	loadData();
	ensureTextures();
	findHQs();
	modcqunits::reloadDesigns();
	refreshSlots();
	return s_d.loaded;
}

// (Konzept: "bei jedem Kampf selbst spielen ODER abstrakt rechnen", wie Kane's Wrath) Schlacht abstrakt ausrechnen: Chance aus der
// eingesetzten Energie, der Gegnerstaerke (Besitzer, Nachbarsektoren) und dem Gelaende; Kosten wie eine gespielte Schlacht.
int autoChance(int idx, bool defend, int army = -1)
{
	const Sector &s = s_d.sectors[static_cast<size_t>(idx)];
	float armyBonus = 0.f;   // ein Verband: je Einheit ueber/unter 10 Einheiten +-2 %, Artillerie gegen Stellungen, Flak schwach am Boden
	if (army >= 0 && army < static_cast<int>(s_armies.size()))
	{
		const Army &a = s_armies[static_cast<size_t>(army)];
		armyBonus = 0.02f * static_cast<float>(armyUnits(a) - 10);
		if (a.type == AT_AA) { armyBonus -= 0.08f; }
		if (a.type == AT_AIR) { armyBonus += 0.04f; }
		if (a.type == AT_ARTY && (defend || isFaction(s.owner))) { armyBonus += 0.05f; }
	}
	const int allot = defend ? ATTACK_ALLOT : std::min(s_c.power, ATTACK_ALLOT);
	float c = 0.55f + 0.15f * (static_cast<float>(allot) / static_cast<float>(ATTACK_ALLOT) - 0.5f);
	if (defend) { c += 0.05f - 0.06f * static_cast<float>(s_alertSize - 1) + (isBase(idx) ? 0.10f : 0.f); }   // Verteidiger im Vorteil, groessere Angreifer schwerer
	else if (isFaction(s.owner)) { c -= 0.15f + 0.03f * static_cast<float>(enemyNeighbours(idx)); }
	else { c += 0.10f; }                                      // Scavenger sind schwaecher
	if (s.terrain == "Mountains") { c += defend ? 0.05f : -0.05f; }
	// (04.12.) Beschuss schwaecht die Verteidigung (bis 18 %), eigene Flugbasis in der Naehe +8 %
	c += (defend ? -0.003f : 0.003f) * static_cast<float>(s.shelled);
	if (airCover(1, idx)) { c += 0.08f; }
	c += armyBonus;
	return static_cast<int>(std::clamp(c, 0.05f, 0.95f) * 100.f + 0.5f);
}

// Verband nach einem Kampf: Verluste in Prozent; unter 15 % ist er aufgerieben. Gibt true zurueck, wenn er noch besteht.
bool armyLosses(int army, int lossPct)
{
	if (army < 0 || army >= static_cast<int>(s_armies.size())) { return false; }
	Army &a = s_armies[static_cast<size_t>(army)];
	const int before = armyUnits(a);
	a.strength = a.strength * (100 - lossPct) / 100;
	if (a.strength < 15)
	{
		s_armies.erase(s_armies.begin() + army);
		if (s_selArmy == army) { s_selArmy = -1; } else if (s_selArmy > army) { --s_selArmy; }
		return false;
	}
	(void)before;
	return true;
}

// (Wunsch 04.12. 14:15 "Auto-Resolve wie in Rome Total War"): Gefechtsbericht nach dem Ausrechnen - Ausgang (entscheidend/knapp),
// eigene und feindliche Verluste, Kosten, was aus dem Sektor wird; "Weiter" schliesst ihn
struct Report
{
	bool open = false, won = false;
	int chance = 0;
	std::string head, sector;
	std::vector<std::string> lines;
};
Report s_report;

void autoResolve(int idx, bool defend, int army = -1)
{
	Sector &s = s_d.sectors[static_cast<size_t>(idx)];
	const int chance = autoChance(idx, defend, army);
	uint32_t h = static_cast<uint32_t>(s_c.day * 1000.0) * 2246822519u ^ static_cast<uint32_t>(idx) * 3266489917u ^ 0xa11ce5u;
	h ^= h >> 15; h *= 0x2c1b3c6du; h ^= h >> 12;
	const int roll = static_cast<int>(h % 100u);
	// (Wunsch 06.12.) Unentschieden: der Wurf liegt dicht an der Chance - keiner setzt sich durch; der Sektor bleibt beim Besitzer, die
	// Front teilt ihn nach dem Kraefteverhaeltnis (= Chance)
	if (std::abs(roll - chance) <= 4 && chance >= 15 && chance <= 85)
	{
		Report rep;
		rep.open = true; rep.won = false; rep.chance = chance; rep.sector = s.name;
		rep.head = _("Draw");
		const int enemyOwner = defend ? s_alertOwner : s.owner;
		const int allot = defend ? std::max(ATTACK_ALLOT, std::min(s_c.power, ATTACK_ALLOT)) : std::min(s_c.power, ATTACK_ALLOT);
		const int spent = std::min(s_c.power, allot * 6 / 10);
		s_c.power -= spent;
		const int armyBefore = army >= 0 ? s_armies[static_cast<size_t>(army)].strength : 0;
		const std::string an = army >= 0 ? armyName(s_armies[static_cast<size_t>(army)]) : std::string();
		if (army < 0)
		{
			const int crew = std::min(s_c.manpower, ATTACK_CREW);
			s_c.manpower -= crew / 2;
			rep.lines.push_back(astringf(_("Your losses: %d militia (manpower)"), crew / 2));
		}
		const bool alive = army >= 0 && armyLosses(army, 45);
		if (army >= 0)
		{
			rep.lines.push_back(alive ? astringf(_("Your losses: %s - strength %d %% -> %d %%"), an.c_str(), armyBefore, s_armies[static_cast<size_t>(army)].strength)
			                          : astringf(_("Your losses: %s was wiped out"), an.c_str()));
			if (alive) { s_armies[static_cast<size_t>(army)].target = -1; }
		}
		rep.lines.push_back(astringf(_("Energy spent: %d   -   chance was %d %%"), spent, chance));
		s.front = std::clamp(chance, 10, 90);
		s.frontOwner = s.owner;
		s.frontFoe = enemyOwner;
		rep.lines.push_back(astringf(_("Neither side broke through - the front line splits %s (%d %% yours, %d %% %s)."), s.name.c_str(), s.front, 100 - s.front, ownerName(enemyOwner).c_str()));
		showMsg(astringf(_("Calculated: draw at %s - the front line splits the sector (%d %% to %d %%)."), s.name.c_str(), s.front, 100 - s.front));
		s_report = rep;
		s_c.alert = -1;
		s_fight = -1;
		s_textsDirty = true;
		findHQs();
		saveState();
		return;
	}
	const bool won = roll < chance;
	// Bericht vorbereiten (Werte vor den Verlusten)
	Report rep;
	rep.open = true; rep.won = won; rep.chance = chance; rep.sector = s.name;
	rep.head = won ? (roll < chance / 2 ? _("Decisive victory") : _("Close victory")) : (roll >= (chance + 100) / 2 ? _("Crushing defeat") : _("Narrow defeat"));
	const int enemyOwner = defend ? s_alertOwner : s.owner;
	const int enemyUnits = defend ? SIZE_UNITS[std::clamp(s_alertSize, 1, 4)] : (isFaction(s.owner) ? 10 + 2 * enemyNeighbours(idx) : 8);
	const int armyBefore = army >= 0 ? s_armies[static_cast<size_t>(army)].strength : 0;
	const int allot = defend ? std::max(ATTACK_ALLOT, std::min(s_c.power, ATTACK_ALLOT)) : std::min(s_c.power, ATTACK_ALLOT);
	const int spent = std::min(s_c.power, won ? allot * 4 / 10 : allot * 8 / 10);
	s_c.power -= spent;
	const std::string an = army >= 0 ? armyName(s_armies[static_cast<size_t>(army)]) : std::string();
	int militiaLost = 0;
	if (army < 0)   // ohne Verband: Miliz aus der Mannstaerke
	{
		const int crew = std::min(s_c.manpower, ATTACK_CREW);
		militiaLost = won ? crew * 3 / 10 : crew * 7 / 10;
		s_c.manpower -= militiaLost;
	}
	const bool alive = army >= 0 && armyLosses(army, won ? 30 : 70);
	if (army >= 0)
	{
		rep.lines.push_back(alive ? astringf(_("Your losses: %s - strength %d %% -> %d %%"), an.c_str(), armyBefore, s_armies[static_cast<size_t>(army)].strength)
		                          : astringf(_("Your losses: %s was wiped out"), an.c_str()));
	}
	else { rep.lines.push_back(astringf(_("Your losses: %d militia (manpower)"), militiaLost)); }
	rep.lines.push_back(astringf(_("Enemy losses (%s): about %d of %d units"), ownerName(enemyOwner).c_str(), enemyUnits * (won ? 7 : 3) / 10, enemyUnits));
	rep.lines.push_back(astringf(_("Energy spent: %d   -   chance was %d %%"), spent, chance));
	if (defend)
	{
		if (!won) { s.owner = s_alertOwner; }
		showMsg(won ? astringf(_("Calculated: %s held (chance %d %%). Cost: %d energy."), s.name.c_str(), chance, spent)
		            : astringf(_("Calculated: %s fell to %s (chance was %d %%)."), s.name.c_str(), ownerName(s_alertOwner).c_str(), chance));
	}
	else
	{
		if (won)
		{
			s.owner = 1;
			if (alive) { s_armies[static_cast<size_t>(army)].sector = idx; }
		}
		showMsg(won ? astringf(_("Calculated: victory at %s (chance %d %%). Cost: %d energy."), s.name.c_str(), chance, spent)
		            : astringf(_("Calculated: the attack on %s failed (chance was %d %%)%s."), s.name.c_str(), chance, alive || an.empty() ? "" : _(" - the strike force was wiped out")));
	}
	if (army >= 0 && alive) { s_armies[static_cast<size_t>(army)].target = -1; }
	rep.lines.push_back(defend ? (won ? astringf(_("%s is held."), s.name.c_str()) : astringf(_("%s is lost to %s."), s.name.c_str(), ownerName(s_alertOwner).c_str()))
	                           : (won ? astringf(_("%s now belongs to you."), s.name.c_str()) : astringf(_("%s stays with %s."), s.name.c_str(), ownerName(s.owner).c_str())));
	s_report = rep;
	s_c.alert = -1;
	s_fight = -1;
	s_textsDirty = true;
	findHQs();
	saveState();
}

// (B3) Schlacht um den Sektor starten: Gefechtskarte nach dem Gelaende (Wueste/Hochebene -> Arizona, Gebirge/Wald -> Rockies), Gegner
// nach dem Besitzer (Scavenger: leichte KI + Scavenger an, New Paradigm: mittlere/schwere KI mit Basis - schwerer, je mehr Nachbar-
// sektoren ihm gehoeren). Startet wie das Testgelaende ohne Halt in den Spieleinstellungen.
bool launchBattle(int idx, bool defend, int army, std::string &err)
{
	const Sector &s = s_d.sectors[static_cast<size_t>(idx)];
	if (!s_inspect && !defend && s_c.power < ATTACK_MIN) { err = astringf(_("Not enough energy for an attack (needs %d)"), ATTACK_MIN); return false; }
	if (!s_inspect && !defend && army < 0 && s_c.manpower < ATTACK_CREW) { err = astringf(_("Not enough manpower for an attack (needs %d)"), ATTACK_CREW); return false; }
	ingame.side = InGameSide::HOST_OR_SINGLEPLAYER;
	rebuildSearchPath(mod_multiplay, true);
	levShutDown();
	levInitialise();
	pal_Init();
	if (!buildMapList(false)) { debug(LOG_ERROR, "Eroberungskarte: Kartenliste konnte nicht neu aufgebaut werden"); }
	SPinit(LEVEL_TYPE::SKIRMISH);
	// Kartensatz steht im Basis-Datensatz der Karte (MULTI_CAM_1 Arizona, _2 Stadt, _3 Rockies), nicht im Kartentyp
	auto tilesetOf = [](const LEVEL_DATASET *lev) {
		const std::string b = lev->psBaseData != nullptr ? lev->psBaseData->pName : std::string();
		return b.find("CAM_3") != std::string::npos ? 3 : (b.find("CAM_2") != std::string::npos ? 2 : 1);
	};
	const int pref = (s.terrain == "Mountains" || s.terrain == "Tundra") ? 3 : 1;   // Wald/Dschungel: Wuesten-Kartensatz mit dem gruenen Biom; (05.12.) Tundra: Gebirgs-Kartensatz
	std::vector<std::string> maps;
	for (int want : {pref, pref == 1 ? 3 : 1, 2})
	{
		for (int cam = 1; cam <= 3; ++cam)
		{
			for (LEVEL_DATASET *lev : enumerateMultiMaps(cam, 2))
			{
				if (lev != nullptr && tilesetOf(lev) == want && lev->pName.find("Testgelaende") == std::string::npos) { maps.push_back(lev->pName); }
			}
		}
		if (!maps.empty()) { break; }
	}
	if (maps.empty()) { err = _("No 2-player skirmish map found"); return false; }
	// (Wunsch 04.12. 15:57 "die Kampagnenmaps groesser und flaechenmaessig genug Platz, damit solche Templates ohne Probleme baubar sind"):
	// eigene Feldzug-Schlachtkarten (genmaps.py: 144x144, flacher, ebener freier Bauplatz um jede Basis, bei jedem Start neu erzeugt)
	// haben Vorrang vor den kleinen Gefechtskarten
	{
		std::vector<std::string> big;
		for (const std::string &m : maps) { if (m.find("Feldzug") != std::string::npos) { big.push_back(m); } }
		if (!big.empty()) { maps.swap(big); }
	}
	std::sort(maps.begin(), maps.end());
	maps.erase(std::unique(maps.begin(), maps.end()), maps.end());
	const std::string map = maps[static_cast<size_t>(s.c * 7 + s.r * 13) % maps.size()];
	const bool np = defend || isFaction(s.owner);
	const int opp = defend ? s_alertOwner : s.owner;   // (04.12.) Gegner der Schlacht: angreifende/besitzende Fraktion oder Scavenger
	const int nb = defend ? (s_alertSize >= 3 ? 4 : 2) : enemyNeighbours(idx);
	const char *diff = np ? (nb >= 4 ? "Hard" : "Medium") : "Easy";
	if (!defend && s.shelled >= 30) { diff = std::strcmp(diff, "Hard") == 0 ? "Medium" : "Easy"; }   // (04.12.) sturmreif geschossen
	nlohmann::json j = nlohmann::json::object();
	j["challenge"] = {{"name", astringf("Conquest: %s", s.name.c_str())}, {"description", astringf("Battle for sector %c%d", 'A' + s.c, s.r + 1)},
	                  {"difficulty", diff}, {"map", map}, {"maxPlayers", 2}, {"bases", (np || (defend && isBase(idx))) ? 2 : 1}, {"powerLevel", 2},
	                  {"scavengers", np ? 0 : 2}, {"techLevel", 1}, {"version", 2}};
	j["locked"] = {{"position", true}};
	// (Wunsch 04.12. 14:15) Kanon-Farben: Project gruen (0), New Paradigm sanftes Kampagnen-Gelb (1), Scavenger grelles Gelb (8)
	j["player_0"] = {{"team", 0}, {"position", 0}, {"colour", 0}};
	if (s_inspect)
	{
		// Besichtigung: Platz 2 bleibt geschlossen (kein Gegner, keine Scavenger) - die Partie endet erst, wenn der Spieler sie verlaesst
		j["challenge"]["name"] = astringf("Conquest: %s (inspection)", s.name.c_str());
		j["challenge"]["description"] = astringf("Base at sector %c%d", 'A' + s.c, s.r + 1);
		j["challenge"]["scavengers"] = 0;
		j["challenge"]["bases"] = 2;
	}
	else
	{
		// Kanon-Farben und -Fraktion: New Paradigm 1, Kollektiv grau 2, Nexus schwarz 3, Scavenger grelles Gelb 8
		const int col = opp == 2 ? 1 : (opp == 4 ? 2 : (opp == 5 ? 3 : 8));
		const char *fac = opp == 2 ? "NewParadigm" : (opp == 4 ? "Collective" : (opp == 5 ? "NEXUS" : "Normal"));
		j["player_1"] = {{"ai", "semperfi.js"}, {"difficulty", diff}, {"team", 1}, {"position", 1},
		                 {"name", ownerName(opp)}, {"colour", col}, {"faction", fac}};
	}
	PHYSFS_mkdir("userdata");
	if (!saveJSONToFile(j, FILE_BATTLE)) { err = _("Could not write the battle setup"); return false; }
	debug(LOG_INFO, "Eroberungskarte: Schlacht um %s (Sektor %c%d) auf %s, Gegner %s %s", s.name.c_str(), 'A' + s.c, s.r + 1, map.c_str(), ownerName(opp).c_str(), diff);
	sstrcpy(game.map, map.c_str());
	game.hash = levGetMapNameHash(game.map);
	game.maxPlayers = 2;
	sstrcpy(sRequestResult, FILE_BATTLE);
	challengeFileName = sRequestResult;
	challengeActive = true;
	s_battle = idx;
	s_result = -1;
	s_autostart = true;
	s_c.defend = defend;
	if (s_inspect) { s_c.allot = 0; s_c.crew = 0; }   // Besichtigung: keine Kasse, keine Mannschaft
	else
	{
		s_c.allot = defend ? std::max(ATTACK_ALLOT, std::min(s_c.power, ATTACK_ALLOT)) : std::min(s_c.power, ATTACK_ALLOT);   // Verteidigung: Mindestkasse
		s_c.power = std::max(0, s_c.power - std::min(s_c.power, s_c.allot));
		s_c.crew = army >= 0 ? 0 : std::min(s_c.manpower, ATTACK_CREW);   // mit Verband kommt die Mannschaft aus dem Verband
		s_c.manpower -= s_c.crew;
	}
	s_battleArmy = army;
	// (06.12.) Sudden Strike: Angriff mit einem Verband - nur der Verband, keine Basis; Nachschub von marschierenden Verbaenden
	s_sudden = !defend && army >= 0 && !s_inspect && !s_battleSpecial;
	s_suddenCleared = !s_sudden;
	s_suddenAt = Vector2i(-1, -1);
	s_reinf.clear();
	if (s_sudden)
	{
		for (size_t k = 0; k < s_armies.size(); ++k)
		{
			const Army &o = s_armies[k];
			if (static_cast<int>(k) == army || o.target != idx || o.arrive <= s_c.day) { continue; }
			Reinforcement r;
			r.army = static_cast<int>(k);
			r.due = 3000 + static_cast<UDWORD>(std::max(1, static_cast<int>(std::ceil(o.arrive - s_c.day)))) * 60000u;   // je Tag Restweg eine Spielminute
			s_reinf.push_back(r);
		}
	}
	s_armySpawned = false;
	s_kindPlaced = false;
	s_basePlaced = false;
	s_gameApplied = false;
	s_stripAt = 0;
	modcqunits::setBattle(true);
	s_lastPower = -1;
	s_powerSet = false;
	saveState();
	s_green = s.terrain == "Forest" || s.terrain == "Jungle";
	s_desert = s.terrain == "Desert";
	ingame.side = InGameSide::HOST_OR_SINGLEPLAYER;
	changeTitleUI(std::make_shared<WzMultiplayerOptionsTitleUI>(wzTitleUICurrent));
	return true;
}

struct Layout
{
	int W = 0, H = 0, barH = 0;
	float mx = 0, my = 0, mw = 0, mh = 0;   // Kartenbild auf dem Bildschirm (gezoomt/verschoben)
	float fx = 0, fw = 0;                    // ungezoomtes Kartenbild bei "passt in die Hoehe" (linke Kante, Breite) - Platz der linken Leiste
	float vx0 = 0, vy0 = 0, vx1 = 0, vy1 = 0;   // (05.12. M4) Sichtfenster der Karte (ohne linke Leiste und Balken)
	float cx = 0, cy = 0;                    // (07.12.) Mitte des Kartenbereichs
	int screens = 1;                         // (07.12.) Bildschirm-Aufteilung 1 / 2 (nebeneinander) / 4 (2 x 2)
};

// MOD (Nutzer 07.12. 01:18 "2 oder 4 Screen UI im Conquest-Modus, voll bewegbares UI mit der Maus ziehbar, nicht vergroesser- oder
// verkleinerbar, kleine Knoepfe am dicken Rand: Reset und Save/Lock; jede UI eine Kategorie, die sich automatisch in 'ihren' Platz setzt";
// Vorbild Supreme Commander 1, maui/window.lua: am Rahmen ziehen, beim Loslassen die Lage speichern, beim Laden und bei geaenderter
// Fenstergroesse in den Bildschirm klemmen; multihead.lua: zweiter Bildschirm bekommt eine eigene Flaeche)
enum UiPanel { UIP_INFO, UIP_CARDS, UIP_MINI, UIP_COUNT };
struct UiPanelState { float dx = 0.f, dy = 0.f; bool locked = false; };
std::array<UiPanelState, UIP_COUNT> s_uiPanels;
int s_uiScreenMode = 0;                      // 0 = automatisch (nach Seitenverhaeltnis), sonst 1 / 2 / 4
struct UiFrame { bool valid = false; float x0 = 0, y0 = 0, x1 = 0, y1 = 0, rx0 = 0, ry0 = 0, rx1 = 0, ry1 = 0, lx0 = 0, ly0 = 0, lx1 = 0, ly1 = 0; };
std::array<UiFrame, UIP_COUNT> s_uiFrames;   // zuletzt gezeichnete Rahmen (Ziehen, Knoepfe)
int s_uiDragPanel = -1, s_uiDragX = 0, s_uiDragY = 0;
bool s_uiLoaded = false;
constexpr float UI_BORDER = 7.f;             // dicker Rand

int uiScreens(int W, int H)
{
	if (s_uiScreenMode == 1 || s_uiScreenMode == 2 || s_uiScreenMode == 4) { return s_uiScreenMode; }
	return (H > 0 && static_cast<float>(W) / static_cast<float>(H) >= 3.f) ? 2 : 1;   // 3840 x 1080 usw.: zwei Bildschirme nebeneinander
}

Layout layout()
{
	Layout l;
	l.W = static_cast<int>(pie_GetVideoBufferWidth()); l.H = static_cast<int>(pie_GetVideoBufferHeight());
	l.barH = std::max(28, l.H * 7 / 100);
	l.screens = uiScreens(l.W, l.H);
	// (07.12.) Kartenbereich: ganzer Bildschirm, bei 2 Bildschirmen der linke, bei 4 der obere linke - die Fenster haben dann ihre Plaetze
	// auf den anderen Bildschirmen
	const float regW = (l.screens >= 2) ? static_cast<float>(l.W) / 2.f : static_cast<float>(l.W);
	const float regBottom = (l.screens == 4) ? static_cast<float>(l.H) / 2.f + static_cast<float>(l.barH) : static_cast<float>(l.H);
	const float aw = regW - 40.f, ah = regBottom - static_cast<float>(2 * l.barH) - 24.f;
	// (05.12. M4) Seitenverhaeltnis der Region (Sektoren sind quadratisch); breite Regionen (Kanada) passen in die Hoehe und werden
	// seitlich geschoben; Zoom mit dem Mausrad
	const float aspect = (s_d.cols > 0 && s_d.rows > 0) ? static_cast<float>(s_d.cols) / static_cast<float>(s_d.rows) : 1664.f / 1280.f;
	const float westAspect = 1664.f / 1280.f;
	l.fw = std::min(aw, ah * westAspect);
	l.fx = (regW - l.fw) / 2.f;
	l.vx0 = std::max(20.f, std::min(l.fx, 10.f + 340.f + 10.f)); l.vx1 = regW - 20.f;
	l.vy0 = static_cast<float>(l.barH) + 12.f; l.vy1 = regBottom - static_cast<float>(l.barH) - 12.f;
	float mh = ah, mw = ah * aspect;
	if (mw < aw && aspect >= westAspect - 0.01f) { mw = std::min(aw, ah * aspect); mh = mw / aspect; }
	const float z = std::clamp(s_view.zoom, 1.f, 4.f);
	l.mw = mw * z; l.mh = mh * z;
	const float cx = regW / 2.f, cy = static_cast<float>(l.barH) + (regBottom - static_cast<float>(2 * l.barH)) / 2.f;
	l.cx = cx; l.cy = cy;
	l.mx = cx - l.mw / 2.f + s_view.px; l.my = cy - l.mh / 2.f + s_view.py;
	// nicht aus dem Sichtfenster schieben: groesser als das Fenster -> Raender buendig, sonst mittig
	const float vw = l.vx1 - l.vx0, vh = l.vy1 - l.vy0;
	if (l.mw > vw) { l.mx = std::clamp(l.mx, l.vx1 - l.mw, l.vx0); }
	else if (z > 1.f || mw > aw) { l.mx = l.vx0 + (vw - l.mw) / 2.f; }
	if (l.mh > vh) { l.my = std::clamp(l.my, l.vy1 - l.mh, l.vy0); }
	return l;
}

/// Verschiebung nach dem Begrenzen zurueckschreiben (sonst "klebt" sie am Rand)
void clampView()
{
	const Layout l = layout();
	s_view.px = l.mx - (l.cx - l.mw / 2.f);
	s_view.py = l.my - (l.cy - l.mh / 2.f);
}

int sectorAt(const Layout &l, int x, int y)
{
	if (x < l.vx0 || x >= l.vx1 || y < l.vy0 || y >= l.vy1) { return -1; }   // (05.12. M4) linke Leiste, Balken
	if (x < l.mx || y < l.my || x >= l.mx + l.mw || y >= l.my + l.mh) { return -1; }
	const int c = std::clamp(static_cast<int>((static_cast<float>(x) - l.mx) / l.mw * static_cast<float>(s_d.cols)), 0, s_d.cols - 1);
	const int r = std::clamp(static_cast<int>((static_cast<float>(y) - l.my) / l.mh * static_cast<float>(s_d.rows)), 0, s_d.rows - 1);
	return r * s_d.cols + c;
}

void sectorRect(const Layout &l, int idx, float &x0, float &y0, float &x1, float &y1)
{
	const Sector &s = s_d.sectors[static_cast<size_t>(idx)];
	x0 = l.mx + l.mw * static_cast<float>(s.c) / static_cast<float>(s_d.cols); x1 = l.mx + l.mw * static_cast<float>(s.c + 1) / static_cast<float>(s_d.cols);
	y0 = l.my + l.mh * static_cast<float>(s.r) / static_cast<float>(s_d.rows); y1 = l.my + l.mh * static_cast<float>(s.r + 1) / static_cast<float>(s_d.rows);
}

// (Wunsch 04.12. 16:41/16:42 "das UI verdeckt oft die Karte, Einheiten, Sektoren ... sollte der Bereich, um den es geht, verdeckt werden,
// dann einfach in diesem Fall etwas verschieben. Bisher mag ich das mit in der Mitte"): Fenster bleiben an ihrem gewohnten Platz; nur wenn
// sie den Sektor verdecken, um den es gerade geht (gewaehlter Sektor, gewaehlter Verband und sein Ziel, Angriffs-/Kampfmeldung), werden sie
// so wenig wie moeglich daneben geschoben (darueber/darunter/links/rechts, innerhalb des Bildschirms zwischen den Leisten)
int s_uiSelected = -1;   // Spiegel von WzConquestTitleUI::selected fuer die Platz-Rechnung
int s_uiHover = -1;      // Sektor unter der Maus

/// withHover: ist nichts gewaehlt, weicht das Info-Fenster auch dem Sektor unter der Maus aus (es zeigt dann genau diesen Sektor an -
/// ohne Wahl hat es keine Knoepfe, also springt nie ein Knopf unter dem Mauszeiger weg)
std::vector<int> focusSectors(bool withHover = false)
{
	std::vector<int> f;
	auto add = [&f](int s) { if (s >= 0 && s < static_cast<int>(s_d.sectors.size()) && std::find(f.begin(), f.end(), s) == f.end()) { f.push_back(s); } };
	if (s_c.alert >= 0) { add(s_c.alert); }
	if (s_fight >= 0 && s_fight < static_cast<int>(s_armies.size())) { add(s_armies[static_cast<size_t>(s_fight)].sector); add(s_armies[static_cast<size_t>(s_fight)].target); }
	add(s_uiSelected);
	if (s_selArmy >= 0 && s_selArmy < static_cast<int>(s_armies.size())) { add(s_armies[static_cast<size_t>(s_selArmy)].sector); add(s_armies[static_cast<size_t>(s_selArmy)].target); }
	if (withHover && s_uiSelected < 0 && s_selArmy < 0) { add(s_uiHover); }
	return f;
}

/// Verschiebung (dx, dy), damit das Rechteck keinen der Fokus-Sektoren verdeckt; (0, 0), wenn es nichts verdeckt oder kein Platz ist
Vector2f avoidFocus(const Layout &l, float x0, float y0, float x1, float y1, const std::vector<int> &focus)
{
	if (focus.empty() || s_d.sectors.empty()) { return Vector2f(0.f, 0.f); }
	std::vector<std::array<float, 4>> fr;
	std::array<float, 4> uni = {1e9f, 1e9f, -1e9f, -1e9f};
	for (int s : focus)
	{
		float a, b, c, d; sectorRect(l, s, a, b, c, d);
		fr.push_back({a - 6.f, b - 6.f, c + 6.f, d + 6.f});
		uni = {std::min(uni[0], a - 6.f), std::min(uni[1], b - 6.f), std::max(uni[2], c + 6.f), std::max(uni[3], d + 6.f)};
	}
	auto hits = [&fr](float ax0, float ay0, float ax1, float ay1) {
		for (const auto &r : fr) { if (ax0 < r[2] && ax1 > r[0] && ay0 < r[3] && ay1 > r[1]) { return true; } }
		return false;
	};
	if (!hits(x0, y0, x1, y1)) { return Vector2f(0.f, 0.f); }
	const float w = x1 - x0, h = y1 - y0;
	const float minX = 8.f, maxX = static_cast<float>(l.W) - 8.f, minY = static_cast<float>(l.barH) + 6.f, maxY = static_cast<float>(l.H - l.barH) - 6.f;
	std::vector<Vector2f> cand;
	fr.push_back(uni);
	for (const auto &r : fr)
	{
		cand.push_back(Vector2f(0.f, r[1] - 4.f - y1));   // darueber
		cand.push_back(Vector2f(0.f, r[3] + 4.f - y0));   // darunter
		cand.push_back(Vector2f(r[0] - 4.f - x1, 0.f));   // links
		cand.push_back(Vector2f(r[2] + 4.f - x0, 0.f));   // rechts
	}
	fr.pop_back();
	Vector2f best(0.f, 0.f);
	float bestCost = 1e9f;
	for (Vector2f d : cand)
	{
		float nx0 = std::clamp(x0 + d.x, minX, std::max(minX, maxX - w)), ny0 = std::clamp(y0 + d.y, minY, std::max(minY, maxY - h));
		if (hits(nx0, ny0, nx0 + w, ny0 + h)) { continue; }
		const float cost = std::fabs(nx0 - x0) + std::fabs(ny0 - y0);
		if (cost < bestCost) { bestCost = cost; best = Vector2f(nx0 - x0, ny0 - y0); }
	}
	return best;
}

// Knoepfe in der unteren Leiste (selbst gezeichnet, Stil wie die Balken im Video)
// (Wunsch 05.12. 01:11 M5 "Untergrund-Variante ... die ein oder andere Topographiedarstellung, die es schon in der Ingame-Minimap gibt.
// Auch mit Ressourcenanzeigen usw."): Kartendarstellungen (Knopf / Taste T schaltet weiter)
// (Nutzer 05.12. 10:26 "eine Topographievariante in diesem Stil mit diesen Farben" - Bild: gruene Vektor-Weltkarte auf Schwarz wie im Film
// WarGames): TOPO_RADAR - schwarz, gruene Kuestenlinie mit Nachleuchten, Hoehenlinien, Laengen-/Breitengitter, rote Linien durch den Sektor
// (Nutzer 05.12. 10:53/10:56 "diese Icons auch dazu nehmen und generieren. Den Mapstil als Topographievariante auch" - Bilder im Stil von
// DEFCON): TOPO_DEFCON - dunkles Marineblau, Land als blaues Leuchten, weiss-blaue Kuestenlinien; Basen als Neon-Umrisssymbole
// (Radarschuessel, Werfer, Flugfeld, Fabrik, Silo, Satellit, Forschung), Siedlungen/Hauptquartier als Raute mit Namen in Grossbuchstaben,
// Verbaende als Panzer bzw. Flugzeug - eigene gruen, Feinde rot
enum TopoMode { TOPO_MOSAIC = 0, TOPO_RELIEF, TOPO_HEIGHT, TOPO_COMBINED, TOPO_OWNERS, TOPO_RESOURCES, TOPO_UNDER, TOPO_RADAR, TOPO_DEFCON, TOPO_COUNT };

/// Linien der Radar-Karte aus dem Hoehenbild der Region (Meer = 0): Kueste und drei Hoehenlinien, Koordinaten 0..1 ueber die ganze Karte
struct RadarLines { std::string path; std::vector<glm::vec4> coast; std::array<std::vector<glm::vec4>, 3> iso; };
RadarLines s_radar;

/// Marching Squares: Schwellwert-Linie durch das Graustufenbild
void radarIso(const std::vector<float> &px, int w, int h, float thr, std::vector<glm::vec4> &out)
{
	const float sx = 1.f / static_cast<float>(std::max(1, w - 1)), sy = 1.f / static_cast<float>(std::max(1, h - 1));
	auto lerp = [thr](float a, float b) { const float d = b - a; return std::abs(d) < 1e-6f ? 0.5f : std::clamp((thr - a) / d, 0.f, 1.f); };
	for (int y = 0; y + 1 < h; ++y)
	{
		for (int x = 0; x + 1 < w; ++x)
		{
			const float a = px[static_cast<size_t>(y * w + x)], b = px[static_cast<size_t>(y * w + x + 1)];
			const float c = px[static_cast<size_t>((y + 1) * w + x + 1)], d = px[static_cast<size_t>((y + 1) * w + x)];
			const int idx = (a > thr ? 8 : 0) | (b > thr ? 4 : 0) | (c > thr ? 2 : 0) | (d > thr ? 1 : 0);
			if (idx == 0 || idx == 15) { continue; }
			const float fx = static_cast<float>(x), fy = static_cast<float>(y);
			const glm::vec2 T((fx + lerp(a, b)) * sx, fy * sy), R((fx + 1.f) * sx, (fy + lerp(b, c)) * sy);
			const glm::vec2 B((fx + lerp(d, c)) * sx, (fy + 1.f) * sy), L(fx * sx, (fy + lerp(a, d)) * sy);
			auto seg = [&](const glm::vec2 &p, const glm::vec2 &q) { out.emplace_back(p.x, p.y, q.x, q.y); };
			switch (idx)
			{
			case 1: case 14: seg(L, B); break;
			case 2: case 13: seg(B, R); break;
			case 3: case 12: seg(L, R); break;
			case 4: case 11: seg(T, R); break;
			case 6: case 9: seg(T, B); break;
			case 7: case 8: seg(L, T); break;
			case 5: seg(L, T); seg(B, R); break;
			case 10: seg(T, R); seg(L, B); break;
			default: break;
			}
		}
	}
}

void radarPrepare()
{
	if (s_radar.path == s_d.imgHeight) { return; }
	s_radar = RadarLines();
	s_radar.path = s_d.imgHeight;
	if (s_d.imgHeight.empty() || !PHYSFS_exists(s_d.imgHeight.c_str())) { return; }
	iV_Image im;
	if (!iV_loadImage_PNG2(s_d.imgHeight.c_str(), im, false, true) || im.bmp() == nullptr) { return; }
	const int w = static_cast<int>(im.width()), h = static_cast<int>(im.height());
	const unsigned ch = std::max(1u, im.channels());
	std::vector<float> px(static_cast<size_t>(w) * static_cast<size_t>(h));
	float top = 0.f;
	for (size_t i = 0; i < px.size(); ++i) { px[i] = static_cast<float>(im.bmp()[i * ch]) / 255.f; top = std::max(top, px[i]); }
	radarIso(px, w, h, 0.5f / 255.f, s_radar.coast);
	for (int k = 0; k < 3; ++k) { radarIso(px, w, h, top * (0.25f + 0.22f * static_cast<float>(k)), s_radar.iso[static_cast<size_t>(k)]); }
}

/// (DEFCON) Linien mit Nachleuchten: erst breit und blass, dann scharf
void neonLines(const std::vector<glm::ivec4> &v, PIELIGHT c)
{
	if (v.empty()) { return; }
	std::vector<glm::ivec4> g;
	g.reserve(v.size() * 4);
	for (const glm::ivec4 &l : v)
	{
		g.emplace_back(l.x + 1, l.y, l.z + 1, l.w); g.emplace_back(l.x - 1, l.y, l.z - 1, l.w);
		g.emplace_back(l.x, l.y + 1, l.z, l.w + 1); g.emplace_back(l.x, l.y - 1, l.z, l.w - 1);
	}
	iV_Lines(g, rgba(c.byte.r, c.byte.g, c.byte.b, c.byte.a / 3));
	iV_Lines(v, c);
}

enum DefconIcon { DI_RADAR = 0, DI_AIRBASE, DI_FACTORY, DI_SILO, DI_SAT, DI_LAB, DI_TANK, DI_PLANE, DI_ARTY, DI_BATTLESHIP, DI_CARRIER, DI_SUB, DI_PORT, DI_BOMBER,
                  DI_MISSILE, DI_CROSSHAIR, DI_LAUNCHER, DI_DESTROYER };

/// Neon-Umrisssymbol im Stil von DEFCON, unten mittig auf (cx, by), Groesse s (halbe Breite)
/// gefuelltes Dreieck (Bildschirmkoordinaten) aus waagerechten Linien
void fillTriangle(glm::vec2 a, glm::vec2 b, glm::vec2 c, PIELIGHT col)
{
	if (a.y > b.y) { std::swap(a, b); }
	if (a.y > c.y) { std::swap(a, c); }
	if (b.y > c.y) { std::swap(b, c); }
	std::vector<glm::ivec4> f;
	for (float y = std::ceil(a.y); y <= c.y; y += 1.f)
	{
		auto ix = [&](glm::vec2 p, glm::vec2 q) { return std::abs(q.y - p.y) < 0.01f ? p.x : p.x + (q.x - p.x) * (y - p.y) / (q.y - p.y); };
		const float x0 = ix(a, c), x1 = y < b.y ? ix(a, b) : ix(b, c);
		f.emplace_back(static_cast<int>(std::min(x0, x1)), static_cast<int>(y), static_cast<int>(std::max(x0, x1)), static_cast<int>(y));
	}
	iV_Lines(f, col);
}

/// Neon-Umrisssymbol (eigene Zeichnung nach den DEFCON-Bildern des Nutzers, bewusst abgewandelt), unten mittig auf (cx, by), Groesse s
/// (halbe Breite); rot dreht um die Mitte (Flugzeuge, Raketen); ticks = Vorratsstriche (Flugbasis: Flugzeuge, Werfer: Raketen), -1 Standard
void defconIcon(int kind, float cx, float by, float s, PIELIGHT c, float rot = 0.f, int ticks = -1)
{
	std::vector<glm::ivec4> o;
	const float cr = std::cos(rot), sr = std::sin(rot);
	auto P = [&](float x, float y) {   // y 1 = Boden, -1 = oben; rot dreht um die Mitte des Symbols (Flugzeuge in Flugrichtung)
		const float rx = x * cr - y * sr, ry = x * sr + y * cr;
		return glm::vec2(cx + rx * s, by + (ry - 1.f) * s);
	};
	auto L = [&](float ax, float ay, float bx, float byy) { const glm::vec2 a = P(ax, ay), b = P(bx, byy); o.emplace_back(static_cast<int>(a.x), static_cast<int>(a.y), static_cast<int>(b.x), static_cast<int>(b.y)); };
	auto poly = [&](std::initializer_list<float> pts, bool closed) {
		std::vector<float> v(pts);
		const size_t n = v.size() / 2;
		for (size_t k = 0; k + 1 < n + (closed ? 1 : 0); ++k) { const size_t j = (k + 1) % n; L(v[k * 2], v[k * 2 + 1], v[j * 2], v[j * 2 + 1]); }
	};
	auto circle = [&](float x, float y, float r, int n) {
		for (int k = 0; k < n; ++k)
		{
			const float a0 = 6.2831853f * static_cast<float>(k) / static_cast<float>(n), a1 = 6.2831853f * static_cast<float>(k + 1) / static_cast<float>(n);
			L(x + r * std::cos(a0), y + r * std::sin(a0), x + r * std::cos(a1), y + r * std::sin(a1));
		}
	};
	// Vorratskamm: Grundlinie mit n Strichen nach unten (n Flugzeuge / Raketen bereit)
	auto comb = [&](float x0, float x1, float y, int n) {
		L(x0, y, x1, y);
		for (int k = 0; k < n; ++k) { const float x = x0 + (x1 - x0) * (static_cast<float>(k) + 0.5f) / 8.f; L(x, y, x, y + 0.2f); }
	};
	std::vector<std::array<glm::vec2, 3>> fills;
	auto fill = [&](float ax, float ay, float bx, float byy, float qx, float qy) { fills.push_back({P(ax, ay), P(bx, byy), P(qx, qy)}); };
	switch (kind)
	{
	case DI_RADAR:      // Parabolschuessel auf schraegem Fuss
		poly({-0.95f, -0.85f, -0.85f, -0.35f, -0.55f, -0.02f, -0.1f, 0.12f, 0.3f, 0.05f}, false);
		L(-0.95f, -0.85f, 0.3f, 0.05f);
		L(-0.32f, -0.4f, 0.15f, -0.9f); L(0.15f, -0.9f, 0.3f, -0.85f);   // Empfaenger
		L(-0.15f, 0.08f, -0.35f, 0.8f); L(-0.05f, 0.1f, 0.25f, 0.8f); L(-0.55f, 0.8f, 0.45f, 0.8f);
		break;
	case DI_AIRBASE:    // Flugbasis: Kontrollturm links, Rollbahn nach rechts, Striche = Flugzeuge bereit
		circle(-0.62f, -0.55f, 0.2f, 10);
		L(-0.62f, -0.35f, -0.62f, 0.75f);
		comb(-0.62f, 0.95f, 0.75f, ticks < 0 ? 4 : std::min(ticks, 7));
		break;
	case DI_LAUNCHER:   // Raketenwerfer auf Pfosten (Silo in Abwehrstellung), Striche = Raketen bereit
		poly({-0.75f, -0.25f, 0.45f, -0.95f, 0.75f, -0.45f, -0.45f, 0.25f}, true);
		L(-0.25f, -0.45f, 0.25f, -0.75f);
		L(0.f, -0.1f, 0.f, 0.75f);
		comb(-0.7f, 0.7f, 0.78f, ticks < 0 ? 3 : std::min(ticks, 7));
		break;
	case DI_FACTORY:    // Halle mit Saegezahn-Dach und Schlot
		poly({-0.9f, 0.8f, -0.9f, -0.2f, -0.45f, -0.55f, -0.45f, -0.2f, 0.f, -0.55f, 0.f, -0.2f, 0.45f, -0.55f, 0.45f, 0.8f}, true);
		poly({0.55f, 0.8f, 0.55f, -0.95f, 0.8f, -0.95f, 0.8f, 0.8f}, false);
		L(-0.3f, 0.8f, -0.3f, 0.35f); L(-0.3f, 0.35f, 0.05f, 0.35f); L(0.05f, 0.35f, 0.05f, 0.8f);
		break;
	case DI_SILO:       // Dreieck (Silo in Startstellung)
		poly({0.f, -0.95f, 0.95f, 0.8f, -0.95f, 0.8f}, true);
		poly({0.f, -0.55f, 0.6f, 0.55f, -0.6f, 0.55f}, true);
		break;
	case DI_SAT:        // Satellit mit Sonnenflaechen
		poly({-0.2f, -0.4f, 0.2f, -0.4f, 0.2f, 0.2f, -0.2f, 0.2f}, true);
		poly({-0.95f, -0.3f, -0.35f, -0.3f, -0.35f, 0.1f, -0.95f, 0.1f}, true);
		poly({0.35f, -0.3f, 0.95f, -0.3f, 0.95f, 0.1f, 0.35f, 0.1f}, true);
		L(0.f, 0.2f, 0.f, 0.75f); L(-0.4f, 0.78f, 0.4f, 0.78f);
		break;
	case DI_LAB:        // Kolben
		poly({-0.18f, -0.95f, -0.18f, -0.35f, -0.75f, 0.75f, 0.75f, 0.75f, 0.18f, -0.35f, 0.18f, -0.95f}, false);
		L(-0.45f, 0.2f, 0.45f, 0.2f);
		break;
	case DI_TANK:       // Panzer von der Seite
		poly({-0.95f, 0.75f, -0.75f, 0.2f, 0.85f, 0.2f, 0.95f, 0.75f}, true);
		poly({-0.45f, 0.2f, -0.35f, -0.25f, 0.35f, -0.25f, 0.45f, 0.2f}, false);
		L(0.35f, -0.08f, 1.05f, -0.2f);
		for (float x = -0.6f; x <= 0.65f; x += 0.3f) { L(x, 0.5f, x + 0.05f, 0.5f); }
		break;
	case DI_PLANE:      // Jaeger von oben (Spitze oben): gerade Fluegel, Leitwerk - kreuzfoermig
		L(0.f, -0.95f, 0.f, 0.8f);
		poly({-0.85f, -0.05f, -0.1f, -0.25f, 0.1f, -0.25f, 0.85f, -0.05f, 0.85f, 0.1f, -0.85f, 0.1f}, true);
		L(-0.38f, 0.75f, 0.38f, 0.75f); L(-0.38f, 0.75f, 0.f, 0.55f); L(0.38f, 0.75f, 0.f, 0.55f);
		break;
	case DI_BOMBER:     // Bomber von oben (Spitze oben): Pfeil mit Kerbe hinten
		poly({0.f, -0.95f, 0.85f, 0.8f, 0.f, 0.35f, -0.85f, 0.8f}, true);
		L(0.f, -0.5f, 0.f, 0.35f);
		break;
	case DI_BATTLESHIP: // Schlachtschiff: langer Rumpf mit spitzem Bug, Bruecke, Reihe von Geschuetztuermen
		poly({-1.f, 0.3f, 0.75f, 0.3f, 1.f, 0.05f, 0.85f, 0.75f, -0.85f, 0.75f}, true);
		poly({-0.55f, 0.3f, -0.55f, -0.3f, -0.25f, -0.3f, -0.25f, 0.3f}, false);
		for (int k = 0; k < 4; ++k) { const float x = -0.1f + static_cast<float>(k) * 0.2f; L(x, 0.3f, x, 0.08f); L(x, 0.08f, x + 0.1f, -0.02f); }
		break;
	case DI_CARRIER:    // Flugzeugtraeger: flaches Deck, hohe Insel hinten, Flugzeuge an Deck (gefuellt)
		poly({-1.f, 0.25f, 1.f, 0.25f, 0.82f, 0.78f, -0.85f, 0.78f}, true);
		poly({-0.7f, 0.25f, -0.7f, -0.6f, -0.45f, -0.6f, -0.45f, 0.25f}, false);
		L(-0.6f, -0.6f, -0.6f, -0.85f);
		for (int k = 0; k < 3; ++k) { const float x = -0.15f + static_cast<float>(k) * 0.32f; fill(x, 0.25f, x + 0.22f, 0.25f, x + 0.11f, 0.02f); }
		break;
	case DI_DESTROYER:  // Begleitschiff: Rumpf, Schornstein, schraeges Geschuetz vorn
		poly({-1.f, 0.35f, 0.8f, 0.35f, 1.f, 0.15f, 0.85f, 0.78f, -0.85f, 0.78f}, true);
		poly({-0.5f, 0.35f, -0.5f, -0.45f, -0.22f, -0.45f, -0.22f, 0.35f}, false);
		poly({-0.22f, 0.35f, -0.22f, 0.05f, 0.15f, 0.05f, 0.15f, 0.35f}, false);
		L(0.45f, 0.35f, 0.45f, 0.18f); L(0.45f, 0.18f, 0.9f, -0.12f); L(0.5f, 0.24f, 0.95f, -0.04f);
		break;
	case DI_SUB:        // U-Boot: flacher Rumpf, kleiner Turm
		poly({-1.f, 0.55f, -0.75f, 0.32f, 0.75f, 0.32f, 1.f, 0.55f, 0.75f, 0.8f, -0.75f, 0.8f}, true);
		poly({-0.25f, 0.32f, -0.2f, 0.f, 0.2f, 0.f, 0.25f, 0.32f}, false);
		L(0.f, 0.f, 0.f, -0.3f);
		break;
	case DI_MISSILE:    // Rakete im Flug (Spitze oben): runde Spitze, schlanker Koerper, kleines Leitwerk
		poly({0.f, -0.95f, 0.1f, -0.85f, 0.14f, -0.65f, 0.14f, 0.55f, 0.3f, 0.85f, -0.3f, 0.85f, -0.14f, 0.55f, -0.14f, -0.65f, -0.1f, -0.85f}, true);
		break;
	case DI_CROSSHAIR:  // Zielkreuz: Ring mit vier gefuellten Zacken nach innen
		circle(0.f, 0.f, 0.85f, 28); circle(0.f, 0.f, 0.72f, 28);
		for (int k = 0; k < 4; ++k)
		{
			const float a = 1.5707963f * static_cast<float>(k), ca = std::cos(a), sa = std::sin(a);
			fill(0.72f * ca - 0.18f * sa, 0.72f * sa + 0.18f * ca, 0.72f * ca + 0.18f * sa, 0.72f * sa - 0.18f * ca, 0.42f * ca, 0.42f * sa);
		}
		break;
	case DI_PORT:       // Anker (Marinebasis)
		poly({-0.15f, -0.95f, 0.15f, -0.95f, 0.15f, -0.65f, -0.15f, -0.65f}, true);
		L(0.f, -0.65f, 0.f, 0.8f); L(-0.45f, -0.4f, 0.45f, -0.4f);
		poly({-0.8f, 0.15f, -0.6f, 0.6f, -0.2f, 0.82f, 0.2f, 0.82f, 0.6f, 0.6f, 0.8f, 0.15f}, false);
		L(-0.8f, 0.15f, -0.95f, 0.35f); L(0.8f, 0.15f, 0.95f, 0.35f);
		break;
	case DI_ARTY:       // Geschuetz mit langem Rohr
		poly({-0.8f, 0.75f, -0.6f, 0.25f, 0.4f, 0.25f, 0.6f, 0.75f}, true);
		L(-0.2f, 0.25f, 0.85f, -0.85f); L(-0.05f, 0.25f, 0.95f, -0.75f);
		break;
	default: break;
	}
	neonLines(o, c);
	for (const auto &t : fills) { fillTriangle(t[0], t[1], t[2], c); }
}

/// gefuellte Raute (Stadt) mit Rand
void defconDiamond(float cx, float cy, float r, PIELIGHT c)
{
	std::vector<glm::ivec4> f;
	for (float y = -r; y <= r; y += 1.f) { const float w = r - std::abs(y); f.emplace_back(static_cast<int>(cx - w), static_cast<int>(cy + y), static_cast<int>(cx + w), static_cast<int>(cy + y)); }
	iV_Lines(f, rgba(c.byte.r, c.byte.g, c.byte.b, 150));
	neonLines({glm::ivec4(cx, cy - r, cx + r, cy), glm::ivec4(cx + r, cy, cx, cy + r), glm::ivec4(cx, cy + r, cx - r, cy), glm::ivec4(cx - r, cy, cx, cy - r)}, c);
}

/// (DEFCON) weiches Land-Leuchten: Landmaske aus dem Hoehenbild, mehrfach weichgezeichnet, mit grossen hellen und dunklen Flecken
struct DefconLand { std::string path; gfx_api::texture *tex = nullptr; };
DefconLand s_dcLand;

void boxBlur(std::vector<float> &v, int w, int h, int r)
{
	std::vector<float> t(v.size());
	for (int pass = 0; pass < 3; ++pass)
	{
		for (int y = 0; y < h; ++y)
		{
			float acc = 0.f; int n = 0;
			for (int x = -r; x < w + r; ++x)
			{
				if (x + r < w) { acc += v[static_cast<size_t>(y * w + std::max(0, x + r))]; ++n; }
				if (x - r - 1 >= 0) { acc -= v[static_cast<size_t>(y * w + x - r - 1)]; --n; }
				if (x >= 0 && x < w) { t[static_cast<size_t>(y * w + x)] = n > 0 ? acc / static_cast<float>(n) : 0.f; }
			}
		}
		for (int x = 0; x < w; ++x)
		{
			float acc = 0.f; int n = 0;
			for (int y = -r; y < h + r; ++y)
			{
				if (y + r < h) { acc += t[static_cast<size_t>(std::max(0, y + r) * w + x)]; ++n; }
				if (y - r - 1 >= 0) { acc -= t[static_cast<size_t>((y - r - 1) * w + x)]; --n; }
				if (y >= 0 && y < h) { v[static_cast<size_t>(y * w + x)] = n > 0 ? acc / static_cast<float>(n) : 0.f; }
			}
		}
	}
}

void defconPrepare()
{
	if (s_dcLand.path == s_d.imgHeight && s_dcLand.tex != nullptr) { return; }
	delete s_dcLand.tex; s_dcLand.tex = nullptr;
	s_dcLand.path = s_d.imgHeight;
	if (s_d.imgHeight.empty() || !PHYSFS_exists(s_d.imgHeight.c_str())) { return; }
	iV_Image im;
	if (!iV_loadImage_PNG2(s_d.imgHeight.c_str(), im, false, true) || im.bmp() == nullptr) { return; }
	const int W = static_cast<int>(im.width()), H = static_cast<int>(im.height()), F = 4;
	const int w = std::max(8, W / F), h = std::max(8, H / F);
	const unsigned ch = std::max(1u, im.channels());
	std::vector<float> mask(static_cast<size_t>(w) * static_cast<size_t>(h), 0.f);
	for (int y = 0; y < h; ++y)
	{
		for (int x = 0; x < w; ++x)
		{
			int land = 0;
			for (int dy = 0; dy < F; ++dy) { for (int dx = 0; dx < F; ++dx) { const int sx = std::min(W - 1, x * F + dx), sy = std::min(H - 1, y * F + dy); land += im.bmp()[(static_cast<size_t>(sy) * static_cast<size_t>(W) + static_cast<size_t>(sx)) * ch] > 0 ? 1 : 0; } }
			mask[static_cast<size_t>(y * w + x)] = static_cast<float>(land) / static_cast<float>(F * F);
		}
	}
	// Kopien ueber assign: GCC 16 meldet beim Kopier-Konstruktor sonst "argument 1 value is zero" (-Walloc-zero, Arch-Build bricht ab)
	std::vector<float> soft, wide, edge;
	soft.reserve(mask.size()); wide.reserve(mask.size()); edge.reserve(mask.size());
	soft.assign(mask.begin(), mask.end()); wide.assign(mask.begin(), mask.end()); edge.assign(mask.begin(), mask.end());
	boxBlur(soft, w, h, 3);
	boxBlur(wide, w, h, 12);
	boxBlur(edge, w, h, 1);
	// helle und dunkle Flecken: Wertrauschen in drei Groessen, weich verbunden (keine Kaestchen)
	auto noise = [&](float u, float v, int gw, uint32_t seed) {
		const float gx = u * static_cast<float>(gw), gy = v * static_cast<float>(gw) * static_cast<float>(h) / static_cast<float>(w);
		const int ix = static_cast<int>(gx), iy = static_cast<int>(gy);
		float fx = gx - static_cast<float>(ix), fy = gy - static_cast<float>(iy);
		fx = fx * fx * fx * (fx * (fx * 6.f - 15.f) + 10.f); fy = fy * fy * fy * (fy * (fy * 6.f - 15.f) + 10.f);
		auto G = [&](int a, int b) { uint32_t hh = (static_cast<uint32_t>(a) * 73856093u) ^ (static_cast<uint32_t>(b) * 19349663u) ^ seed; hh ^= hh >> 15; hh *= 0x2c1b3c6du; hh ^= hh >> 12; hh *= 0x297a2d39u; hh ^= hh >> 15; return static_cast<float>(hh & 1023u) / 1023.f; };
		return (G(ix, iy) * (1 - fx) + G(ix + 1, iy) * fx) * (1 - fy) + (G(ix, iy + 1) * (1 - fx) + G(ix + 1, iy + 1) * fx) * fy;
	};
	iV_Image out;
	out.allocate(static_cast<unsigned>(w), static_cast<unsigned>(h), 4, true);
	unsigned char *o = out.bmp_w();
	for (int y = 0; y < h; ++y)
	{
		for (int x = 0; x < w; ++x)
		{
			const float u = static_cast<float>(x) / static_cast<float>(w), v = static_cast<float>(y) / static_cast<float>(h);
			const float nz = 0.5f * noise(u, v, 5, 0x51u) + 0.32f * noise(u, v, 11, 0x9au) + 0.18f * noise(u, v, 23, 0x3cu);
			const size_t i = static_cast<size_t>(y * w + x);
			const float band = std::max(0.f, 1.f - std::abs(edge[i] - 0.5f) * 2.f);                     // Kuestenstreifen
			const float in = soft[i] * (0.28f + 0.62f * nz * nz * 1.6f) + band * 0.45f + wide[i] * (1.f - soft[i]) * 0.38f;
			const float a = std::clamp(in, 0.f, 1.f), b = std::clamp(in - 0.85f, 0.f, 0.5f) * 2.f;
			o[i * 4 + 0] = static_cast<unsigned char>(std::clamp(3.f + a * 30.f + b * 60.f, 0.f, 255.f));
			o[i * 4 + 1] = static_cast<unsigned char>(std::clamp(5.f + a * 40.f + b * 70.f, 0.f, 255.f));
			o[i * 4 + 2] = static_cast<unsigned char>(std::clamp(30.f + a * 185.f + b * 30.f, 0.f, 255.f));
			o[i * 4 + 3] = 255;
		}
	}
	s_dcLand.tex = gfx_api::context::get().loadTextureFromUncompressedImage(std::move(out), gfx_api::texture_type::user_interface, "mem::conquest_defcon_land");
}

/// DEFCON-Karte: Grund, Land-Leuchten, Kuesten
void drawDefconMap(const Layout &l)
{
	radarPrepare();
	defconPrepare();
	const float ax = std::max(l.mx, l.vx0), ay = std::max(l.my, l.vy0), bx = std::min(l.mx + l.mw, l.vx1), by = std::min(l.my + l.mh, l.vy1);
	pie_UniTransBoxFill(ax, ay, bx, by, rgba(3, 6, 34, 255));
	if (s_dcLand.tex != nullptr)
	{
		iV_DrawImageAnisotropic(*s_dcLand.tex, Vector2i(static_cast<int>(l.mx), static_cast<int>(l.my)), Vector2f(0.f, 0.f), Vector2f(l.mw, l.mh), 0.f, rgba(255, 255, 255, 255));
	}
	auto inView = [&](float x, float y) { return x >= ax && x <= bx && y >= ay && y <= by; };
	std::vector<glm::ivec4> lines;
	lines.reserve(s_radar.coast.size());
	for (const glm::vec4 &v : s_radar.coast)
	{
		const float x0 = l.mx + v.x * l.mw, y0 = l.my + v.y * l.mh, x1 = l.mx + v.z * l.mw, y1 = l.my + v.w * l.mh;
		if (inView(x0, y0) && inView(x1, y1)) { lines.emplace_back(static_cast<int>(x0), static_cast<int>(y0), static_cast<int>(x1), static_cast<int>(y1)); }
	}
	neonLines(lines, rgba(190, 220, 255, 220));
}

/// (DEFCON) Reichweitenringe: Kreise werden zu einer Flaeche verschmolzen (innen gruener Schimmer), Rand nur dort, wo er nicht in
/// einem anderen Kreis liegt - wie die Radarabdeckung in DEFCON
void drawRings(const Layout &l, const std::vector<glm::vec3> &cs, PIELIGHT fill, PIELIGHT edge)
{
	if (cs.empty()) { return; }
	const float ax = std::max(l.mx, l.vx0), ay = std::max(l.my, l.vy0), bx = std::min(l.mx + l.mw, l.vx1), by = std::min(l.my + l.mh, l.vy1);
	if (fill.byte.a > 0)
	{
		float top = by, bot = ay;
		for (const glm::vec3 &c : cs) { top = std::min(top, c.y - c.z); bot = std::max(bot, c.y + c.z); }
		std::vector<glm::ivec4> fl;
		std::vector<std::pair<float, float>> iv;
		for (int y = static_cast<int>(std::max(ay, top)); y <= static_cast<int>(std::min(by, bot)); ++y)
		{
			iv.clear();
			for (const glm::vec3 &c : cs)
			{
				const float dy = static_cast<float>(y) - c.y;
				if (std::abs(dy) >= c.z) { continue; }
				const float hw = std::sqrt(c.z * c.z - dy * dy);
				iv.emplace_back(std::max(ax, c.x - hw), std::min(bx, c.x + hw));
			}
			std::sort(iv.begin(), iv.end());
			for (size_t k = 0; k < iv.size();)
			{
				float a0 = iv[k].first, a1 = iv[k].second;
				size_t j = k + 1;
				while (j < iv.size() && iv[j].first <= a1) { a1 = std::max(a1, iv[j].second); ++j; }
				if (a1 > a0) { fl.emplace_back(static_cast<int>(a0), y, static_cast<int>(a1), y); }
				k = j;
			}
		}
		iV_Lines(fl, fill);
	}
	std::vector<glm::ivec4> ln;
	for (size_t i = 0; i < cs.size(); ++i)
	{
		const glm::vec3 &c = cs[i];
		const int N = std::clamp(static_cast<int>(c.z * 0.5f), 48, 220);
		for (int k = 0; k < N; ++k)
		{
			const float a0 = 6.2831853f * static_cast<float>(k) / static_cast<float>(N), a1 = 6.2831853f * static_cast<float>(k + 1) / static_cast<float>(N);
			const float x0 = c.x + c.z * std::cos(a0), y0 = c.y + c.z * std::sin(a0), x1 = c.x + c.z * std::cos(a1), y1 = c.y + c.z * std::sin(a1);
			const float mx = (x0 + x1) / 2.f, my = (y0 + y1) / 2.f;
			if (mx < ax || mx > bx || my < ay || my > by) { continue; }
			bool inside = false;
			for (size_t j = 0; j < cs.size() && !inside; ++j) { if (j != i) { const float dx = mx - cs[j].x, dy = my - cs[j].y; inside = dx * dx + dy * dy < (cs[j].z - 0.5f) * (cs[j].z - 0.5f); } }
			if (!inside) { ln.emplace_back(static_cast<int>(x0), static_cast<int>(y0), static_cast<int>(x1), static_cast<int>(y1)); }
		}
	}
	neonLines(ln, edge);
}

/// (DEFCON) gestrichelte Bahn mit Pfeilspitze (marschierende Verbaende)
void dashedArrow(float x0, float y0, float x1, float y1, PIELIGHT c)
{
	const float dx = x1 - x0, dy = y1 - y0, len = std::sqrt(dx * dx + dy * dy);
	if (len < 4.f) { return; }
	const float ux = dx / len, uy = dy / len, ph = static_cast<float>(realTime % 600) / 600.f * 12.f;
	std::vector<glm::ivec4> v;
	for (float t = ph; t < len - 8.f; t += 12.f) { const float t1 = std::min(len - 8.f, t + 6.f); v.emplace_back(static_cast<int>(x0 + ux * t), static_cast<int>(y0 + uy * t), static_cast<int>(x0 + ux * t1), static_cast<int>(y0 + uy * t1)); }
	const float ang = std::atan2(dy, dx), al = 11.f;
	for (float sd : {-0.45f, 0.45f}) { v.emplace_back(static_cast<int>(x1), static_cast<int>(y1), static_cast<int>(x1 - al * std::cos(ang + sd)), static_cast<int>(y1 - al * std::sin(ang + sd))); }
	neonLines(v, c);
}

// (DEFCON-Bilder 05.12.) Einschlaege auf der Feldzug-Karte: Artillerie und Atomraketen fliegen als gestrichelte Boegen, am Ziel ein
// weisses Aufleuchten; der Lasersatellit schlaegt senkrecht von oben ein. Nur Anzeige, wird nicht gespeichert.
struct StrikeFx { int from = -1, to = -1, kind = SK_SHELL, owner = 1; UDWORD t0 = 0; };
std::vector<StrikeFx> s_fx;

void addStrikeFx(int from, int to, int kind, int owner)
{
	if (s_fx.size() >= 48) { s_fx.erase(s_fx.begin()); }
	UDWORD t0 = realTime;
	for (const StrikeFx &f : s_fx) { if (f.t0 + 140 > t0) { t0 = f.t0 + 140; } }   // nacheinander abfeuern, nicht alle auf einmal
	StrikeFx f; f.from = from; f.to = to; f.kind = kind; f.owner = owner; f.t0 = t0;
	s_fx.push_back(f);
}

/// Strahlenwarnzeichen: drei Keile um einen Punkt (in DEFCON: Atomrakete im Anflug / Start)
void trefoil(float cx, float cy, float r, PIELIGHT c)
{
	std::vector<glm::ivec4> f;
	for (int k = 0; k < 3; ++k)
	{
		const float a0 = -1.5708f + 2.0944f * static_cast<float>(k) - 0.5236f, a1 = a0 + 1.0472f;
		for (float a = a0; a <= a1; a += 0.03f)
		{
			f.emplace_back(static_cast<int>(cx + r * 0.38f * std::cos(a)), static_cast<int>(cy + r * 0.38f * std::sin(a)), static_cast<int>(cx + r * std::cos(a)), static_cast<int>(cy + r * std::sin(a)));
		}
	}
	iV_Lines(f, c);
}

void drawStrikeFx(const Layout &l, bool defcon)
{
	const int ns = static_cast<int>(s_d.sectors.size());
	// Atomraketen in der Luft: Warnzeichen an Ziel und Silo, Zaehler am Ziel, grosse Meldung
	{
		std::map<int, int> inFlight;
		std::set<int> silos;
		for (const StrikeFx &f : s_fx)
		{
			if (f.kind == SK_NUKE && realTime >= f.t0 && realTime < f.t0 + 2200 && f.to >= 0 && f.to < ns) { inFlight[f.to]++; if (f.from >= 0 && f.from < ns) { silos.insert(f.from); } }
		}
		static WzText s_flightTxt, s_launchTxt;
		const bool blink = (realTime / 250) % 2 == 0;
		for (const auto &it : inFlight)
		{
			float x0, y0, x1, y1; sectorRect(l, it.first, x0, y0, x1, y1);
			const float cx = (x0 + x1) / 2.f, cy = (y0 + y1) / 2.f, r = (x1 - x0) * 0.22f;
			trefoil(cx, cy, r, rgba(255, 30, 60, blink ? 240 : 170));
			s_flightTxt.setText(WzString::fromUtf8(astringf(_("%d IN FLIGHT"), it.second)), font_small);
			s_flightTxt.render(cx - static_cast<float>(s_flightTxt.width()) / 2.f, cy - r - 4.f, rgba(255, 40, 60, 255));
		}
		for (int si : silos)
		{
			float x0, y0, x1, y1; sectorRect(l, si, x0, y0, x1, y1);
			trefoil((x0 + x1) / 2.f, (y0 + y1) / 2.f, (x1 - x0) * 0.26f, rgba(255, 220, 20, 235));
		}
		if (!inFlight.empty() && defcon)
		{
			s_launchTxt.setText(_("LAUNCH DETECTED"), font_large);
			s_launchTxt.render(l.mx + l.mw / 2.f - static_cast<float>(s_launchTxt.width()) / 2.f, std::max(l.my, l.vy0) + 60.f, rgba(255, 255, 255, blink ? 255 : 200));
		}
	}
	for (size_t k = 0; k < s_fx.size();)
	{
		const StrikeFx &f = s_fx[k];
		const UDWORD fly = f.kind == SK_NUKE ? 2200 : (f.kind == SK_LASER ? 350 : (f.kind == SK_MISSILE ? 1500 : (f.kind == SK_BOMBER ? 3400 : (f.kind == SK_TORPEDO ? 1600 : 900))));
		const UDWORD glow = f.kind == SK_NUKE ? 2600 : (f.kind == SK_LASER ? 900 : (f.kind == SK_MISSILE ? 1600 : (f.kind == SK_BOMBER ? 300 : (f.kind == SK_TORPEDO ? 900 : 1100))));
		if (f.to < 0 || f.to >= ns || realTime > f.t0 + fly + glow) { s_fx.erase(s_fx.begin() + static_cast<std::ptrdiff_t>(k)); continue; }
		++k;
		if (realTime < f.t0) { continue; }
		const bool seen = s_d.sectors[static_cast<size_t>(f.to)].owner == 1 || seenBy(1, f.to) || (f.from >= 0 && f.from < ns && (s_d.sectors[static_cast<size_t>(f.from)].owner == 1 || seenBy(1, f.from)));
		if (!seen) { continue; }
		float tx0, ty0, tx1, ty1; sectorRect(l, f.to, tx0, ty0, tx1, ty1);
		const float ex = (tx0 + tx1) / 2.f, ey = (ty0 + ty1) / 2.f, sw = tx1 - tx0;
		float sx = ex, sy = ey - sw * 4.f;
		if (f.kind != SK_LASER && f.from >= 0 && f.from < ns) { float fx0, fy0, fx1, fy1; sectorRect(l, f.from, fx0, fy0, fx1, fy1); sx = (fx0 + fx1) / 2.f; sy = (fy0 + fy1) / 2.f; }
		const PIELIGHT col = (f.kind == SK_NUKE || f.kind == SK_MISSILE) ? rgba(230, 240, 255, 240) : (f.owner == 1 ? rgba(90, 255, 140, 230) : rgba(255, 64, 96, 230));
		const float t = std::min(1.f, static_cast<float>(realTime - f.t0) / static_cast<float>(fly));
		if (f.kind == SK_BOMBER)
		{
			// hin (Bogen links), ueber dem Ziel drei kleine Einschlaege, zurueck (Bogen rechts); gestrichelte Spur hinter dem Flugzeug
			const bool back = t > 0.5f;
			const float u = back ? (t - 0.5f) * 2.f : t * 2.f;
			const float ax = back ? ex : sx, ay = back ? ey : sy, bx = back ? sx : ex, byy = back ? sy : ey;
			const float dx = bx - ax, dy = byy - ay, dist = std::max(1.f, std::sqrt(dx * dx + dy * dy));
			const float side = back ? -0.28f : 0.28f;
			const float qx = (ax + bx) / 2.f - dy / dist * dist * side, qy = (ay + byy) / 2.f + dx / dist * dist * side;
			auto B = [&](float w) { const float a = (1 - w) * (1 - w), b = 2 * (1 - w) * w, c = w * w; return glm::vec2(a * ax + b * qx + c * bx, a * ay + b * qy + c * byy); };
			std::vector<glm::ivec4> v;
			for (int k2 = 0; k2 < 14; ++k2)
			{
				const float w0 = std::max(0.f, u - 0.45f + 0.45f * static_cast<float>(k2) / 14.f), w1 = std::max(0.f, u - 0.45f + 0.45f * (static_cast<float>(k2) + 0.5f) / 14.f);
				if (w1 <= w0) { continue; }
				const glm::vec2 p0 = B(w0), p1 = B(w1);
				v.emplace_back(static_cast<int>(p0.x), static_cast<int>(p0.y), static_cast<int>(p1.x), static_cast<int>(p1.y));
			}
			neonLines(v, rgba(col.byte.r, col.byte.g, col.byte.b, 170));
			const glm::vec2 hp = B(u), hp2 = B(std::min(1.f, u + 0.02f));
			defconIcon(DI_BOMBER, hp.x, hp.y + sw * 0.18f, sw * 0.18f, col, std::atan2(hp2.y - hp.y, hp2.x - hp.x) + 1.5707963f);
			if (t > 0.46f && t < 0.62f)
			{
				for (int k2 = 0; k2 < 3; ++k2)
				{
					const float bt = (t - 0.46f) / 0.16f - static_cast<float>(k2) * 0.25f;
					if (bt < 0.f || bt > 1.f) { continue; }
					const float bx2 = ex + (static_cast<float>(k2) - 1.f) * sw * 0.15f, by2 = ey + (static_cast<float>(k2 % 2) - 0.5f) * sw * 0.1f, rr = sw * 0.09f * (0.5f + bt);
					pie_DrawRoundedBox(bx2 - rr, by2 - rr, bx2 + rr, by2 + rr, rgba(255, 250, 230, static_cast<int>(230.f * (1.f - bt))), rr);
				}
			}
			continue;
		}
		if (f.kind == SK_TORPEDO)
		{
			// Torpedo: gerade, flach durchs Wasser - feine Strichspur, am Ziel eine kleine weisse Wassersaeule
			const float hx = sx + (ex - sx) * t, hy = sy + (ey - sy) * t;
			std::vector<glm::ivec4> v;
			const float len = std::sqrt((hx - sx) * (hx - sx) + (hy - sy) * (hy - sy));
			if (len > 2.f)
			{
				const float ux = (hx - sx) / len, uy = (hy - sy) / len;
				for (float d0 = 0.f; d0 < len; d0 += 7.f) { const float d1 = std::min(len, d0 + 3.f); v.emplace_back(static_cast<int>(sx + ux * d0), static_cast<int>(sy + uy * d0), static_cast<int>(sx + ux * d1), static_cast<int>(sy + uy * d1)); }
				const float fade = realTime > f.t0 + fly ? 1.f - static_cast<float>(realTime - f.t0 - fly) / static_cast<float>(glow) : 1.f;
				iV_Lines(v, rgba(170, 230, 255, static_cast<int>(200.f * fade)));
				if (t < 1.f) { iV_Lines({glm::ivec4(static_cast<int>(hx - ux * 6.f), static_cast<int>(hy - uy * 6.f), static_cast<int>(hx), static_cast<int>(hy))}, rgba(255, 255, 255, 255)); }
			}
			if (realTime >= f.t0 + fly)
			{
				const float g = static_cast<float>(realTime - f.t0 - fly) / static_cast<float>(glow), rr = sw * 0.16f * (0.6f + 0.6f * g);
				pie_DrawRoundedBox(ex - rr, ey - rr, ex + rr, ey + rr, rgba(220, 245, 255, static_cast<int>(180.f * (1.f - g))), rr);
			}
			continue;
		}
		if (f.kind == SK_LASER)
		{
			if (t < 1.f || realTime < f.t0 + fly + 250) { neonLines({glm::ivec4(static_cast<int>(sx), static_cast<int>(sy), static_cast<int>(ex), static_cast<int>(sy + (ey - sy) * t))}, rgba(255, 120, 230, 240)); }
		}
		else
		{
			// Bogen (quadratische Kurve, nach oben gewoelbt), gestrichelt bis zur Spitze
			const float dx = ex - sx, dy = ey - sy, dist = std::sqrt(dx * dx + dy * dy);
			const float cx = (sx + ex) / 2.f + (dist > 1.f ? dy / dist : 0.f) * dist * 0.18f, cy = (sy + ey) / 2.f - dist * (f.kind == SK_NUKE ? 0.38f : 0.25f);
			auto B = [&](float u) { const float a = (1 - u) * (1 - u), b = 2 * (1 - u) * u, c = u * u; return glm::vec2(a * sx + b * cx + c * ex, a * sy + b * cy + c * ey); };
			std::vector<glm::ivec4> v;
			const int steps = std::max(8, static_cast<int>(dist / 5.f));
			for (int s2 = 0; s2 < steps; ++s2)
			{
				const float u0 = static_cast<float>(s2) / static_cast<float>(steps), u1 = static_cast<float>(s2 + 1) / static_cast<float>(steps);
				if (u0 >= t) { break; }
				if (s2 % 2 == 1) { continue; }
				const glm::vec2 p0 = B(u0), p1 = B(std::min(u1, t));
				v.emplace_back(static_cast<int>(p0.x), static_cast<int>(p0.y), static_cast<int>(p1.x), static_cast<int>(p1.y));
			}
			const float fade = realTime > f.t0 + fly ? 1.f - static_cast<float>(realTime - f.t0 - fly) / static_cast<float>(glow) : 1.f;
			neonLines(v, rgba(col.byte.r, col.byte.g, col.byte.b, static_cast<int>(static_cast<float>(col.byte.a) * fade)));
			if (t < 1.f)
			{
				const glm::vec2 hp = B(t);
				if (f.kind == SK_NUKE || f.kind == SK_MISSILE)
				{
					const glm::vec2 hp2 = B(std::min(1.f, t + 0.02f));   // Raketen-Symbol in Flugrichtung
					const float rs = sw * (f.kind == SK_NUKE ? 0.16f : 0.12f);
					defconIcon(DI_MISSILE, hp.x, hp.y + rs, rs, col, std::atan2(hp2.y - hp.y, hp2.x - hp.x) + 1.5707963f);
				}
				else { pie_DrawRoundedBox(hp.x - 2.5f, hp.y - 2.5f, hp.x + 2.5f, hp.y + 2.5f, rgba(255, 255, 255, 255), 2.5f); }
			}
		}
		if (realTime >= f.t0 + fly)
		{
			// weisses Aufleuchten, schnell gross, langsam verglimmend
			const float g = static_cast<float>(realTime - f.t0 - fly) / static_cast<float>(glow);
			const float R = sw * (f.kind == SK_NUKE ? 0.75f : (f.kind == SK_MISSILE ? 0.48f : 0.32f)) * (0.55f + 0.45f * std::min(1.f, g * 4.f));
			const float a = (1.f - g) * (1.f - g);
			for (int ring = 4; ring >= 1; --ring)
			{
				const float rr = R * static_cast<float>(ring) / 4.f;
				pie_DrawRoundedBox(ex - rr, ey - rr, ex + rr, ey + rr, rgba(ring == 1 ? 255 : 210, ring == 1 ? 255 : 235, 255, static_cast<int>(a * (ring == 1 ? 250.f : 70.f))), rr);
			}
		}
	}
}

/// Radar-Karte zeichnen (nur Linien im Sichtfenster der Karte)
void drawRadarMap(const Layout &l, int selectedSector)
{
	radarPrepare();
	const float ax = std::max(l.mx, l.vx0), ay = std::max(l.my, l.vy0), bx = std::min(l.mx + l.mw, l.vx1), by = std::min(l.my + l.mh, l.vy1);
	pie_UniTransBoxFill(ax, ay, bx, by, rgba(0, 6, 4, 255));
	auto inView = [&](float x, float y) { return x >= ax && x <= bx && y >= ay && y <= by; };
	auto toScreen = [&](const std::vector<glm::vec4> &src, float dx, float dy, std::vector<glm::ivec4> &dst) {
		dst.clear();
		dst.reserve(src.size());
		for (const glm::vec4 &v : src)
		{
			const float x0 = l.mx + v.x * l.mw + dx, y0 = l.my + v.y * l.mh + dy, x1 = l.mx + v.z * l.mw + dx, y1 = l.my + v.w * l.mh + dy;
			if (inView(x0, y0) && inView(x1, y1)) { dst.emplace_back(static_cast<int>(x0), static_cast<int>(y0), static_cast<int>(x1), static_cast<int>(y1)); }
		}
	};
	// Laengen- und Breitengitter (alle 10 Grad durchgezogen, dazwischen gestrichelt)
	if (s_region >= 0 && s_region < static_cast<int>(s_regions.size()))
	{
		const RegionInfo &ri = s_regions[static_cast<size_t>(s_region)];
		const float lonSpan = ri.lon1 - ri.lon0, latSpan = ri.lat1 - ri.lat0;
		if (lonSpan > 0.f && latSpan > 0.f)
		{
			std::vector<glm::ivec4> solid, dash;
			for (int lon = static_cast<int>(std::ceil(ri.lon0 / 5.f)) * 5; static_cast<float>(lon) <= ri.lon1; lon += 5)
			{
				const float x = l.mx + (static_cast<float>(lon) - ri.lon0) / lonSpan * l.mw;
				if (x < ax || x > bx) { continue; }
				if (lon % 10 == 0) { solid.emplace_back(static_cast<int>(x), static_cast<int>(ay), static_cast<int>(x), static_cast<int>(by)); }
				else { for (float y = ay; y < by; y += 12.f) { dash.emplace_back(static_cast<int>(x), static_cast<int>(y), static_cast<int>(x), static_cast<int>(std::min(by, y + 6.f))); } }
			}
			for (int lat = static_cast<int>(std::ceil(ri.lat0 / 5.f)) * 5; static_cast<float>(lat) <= ri.lat1; lat += 5)
			{
				const float y = l.my + (ri.lat1 - static_cast<float>(lat)) / latSpan * l.mh;
				if (y < ay || y > by) { continue; }
				if (lat % 10 == 0) { solid.emplace_back(static_cast<int>(ax), static_cast<int>(y), static_cast<int>(bx), static_cast<int>(y)); }
				else { for (float x = ax; x < bx; x += 12.f) { dash.emplace_back(static_cast<int>(x), static_cast<int>(y), static_cast<int>(std::min(bx, x + 6.f)), static_cast<int>(y)); } }
			}
			iV_Lines(solid, rgba(40, 170, 90, 120));
			iV_Lines(dash, rgba(40, 170, 90, 80));
		}
	}
	std::vector<glm::ivec4> lines;
	for (size_t k = 0; k < s_radar.iso.size(); ++k)
	{
		toScreen(s_radar.iso[k], 0.f, 0.f, lines);
		iV_Lines(lines, rgba(50, 190, 100, static_cast<int>(70 + 25 * k)));
	}
	// Kueste mit Nachleuchten (Phosphor)
	toScreen(s_radar.coast, 1.f, 0.f, lines); iV_Lines(lines, rgba(60, 255, 150, 70));
	toScreen(s_radar.coast, 0.f, 1.f, lines); iV_Lines(lines, rgba(60, 255, 150, 70));
	toScreen(s_radar.coast, 0.f, 0.f, lines); iV_Lines(lines, rgba(130, 255, 170, 255));
	// rote Linien durch den gewaehlten Sektor
	if (selectedSector >= 0 && selectedSector < static_cast<int>(s_d.sectors.size()))
	{
		float x0, y0, x1, y1; sectorRect(l, selectedSector, x0, y0, x1, y1);
		const float cx = (x0 + x1) / 2.f, cy = (y0 + y1) / 2.f;
		std::vector<glm::ivec4> red;
		if (cy >= ay && cy <= by) { red.emplace_back(static_cast<int>(ax), static_cast<int>(cy), static_cast<int>(bx), static_cast<int>(cy)); red.emplace_back(static_cast<int>(ax), static_cast<int>(cy) + 1, static_cast<int>(bx), static_cast<int>(cy) + 1); }
		if (cx >= ax && cx <= bx) { red.emplace_back(static_cast<int>(cx), static_cast<int>(ay), static_cast<int>(cx), static_cast<int>(by)); }
		iV_Lines(red, rgba(235, 50, 40, 200));
		pie_UniTransBoxFill(cx - 3.f, cy - 3.f, cx + 3.f, cy + 3.f, rgba(235, 60, 40, 255));
	}
}
enum Btn { BTN_BACK = 0, BTN_TOPO, BTN_OWNERS, BTN_CLEAR, BTN_NEW, BTN_RESEARCH, BTN_FLEETS, BTN_SAVES, BTN_FRONTS, BTN_COUNT };
struct BtnRect { float x0, y0, x1, y1; };

/// (07.12.) Platz einer Fenster-Kategorie: bei 2 / 4 Bildschirmen ihr fester Platz auf den Fenster-Bildschirmen, dazu die vom Spieler
/// gezogene Verschiebung; immer ganz im Bild (auch nach einer Aenderung der Fenstergroesse). Ergebnis: Verschiebung der Ein-Bildschirm-Lage.
Vector2f uiPlace(const Layout &l, int id, float x0, float y0, float x1, float y1)
{
	const float W = static_cast<float>(l.W), H = static_cast<float>(l.H), bar = static_cast<float>(l.barH);
	const float w = x1 - x0, h = y1 - y0;
	float bx = 0.f, by = 0.f;
	if (l.screens >= 2 && id != UIP_CARDS)   // die Einheiten-Leiste setzt sich selbst (cardsPanel)
	{
		float tx = x0, ty = y0;
		if (id == UIP_INFO) { tx = W / 2.f + 20.f; ty = bar + 12.f; }
		else if (id == UIP_MINI)
		{
			tx = (l.screens == 4) ? 20.f : W / 2.f + 20.f;
			ty = (l.screens == 4) ? H / 2.f + bar + 12.f : H - bar - 12.f - h;
		}
		bx = tx - x0; by = ty - y0;
	}
	UiPanelState &st = s_uiPanels[static_cast<size_t>(id)];
	const float lo = 4.f + UI_BORDER;
	const float dx = std::clamp(bx + st.dx, lo - x0, std::max(lo - x0, W - lo - x0 - w));
	const float dy = std::clamp(by + st.dy, lo - y0, std::max(lo - y0, H - lo - y0 - h));
	st.dx = dx - bx; st.dy = dy - by;   // geklemmt zurueckschreiben, sonst "klebt" das Fenster nach dem Ziehen ueber den Rand
	return Vector2f(dx, dy);
}
bool uiMoved(int id) { const UiPanelState &st = s_uiPanels[static_cast<size_t>(id)]; return st.dx != 0.f || st.dy != 0.f; }

std::array<BtnRect, BTN_COUNT> buttons(const Layout &l)
{
	std::array<BtnRect, BTN_COUNT> b;
	const float h = static_cast<float>(l.barH) * 0.62f, y0 = static_cast<float>(l.H - l.barH) + (static_cast<float>(l.barH) - h) / 2.f;
	const float backW = std::max(110.f, static_cast<float>(l.W) * 0.085f), gap = 8.f;
	b[BTN_BACK] = {20.f, y0, 20.f + backW, y0 + h};
	// (06.12.) die rechten Knoepfe duerfen nicht ueber die Zeitknoepfe neben "Zurueck" reichen (der vierte lag unter "Research" - ein
	// Klick dort schaltete die Zeit um statt die Forschung zu oeffnen): Breite so, dass alle acht zwischen Zeitknoepfe und Rand passen
	const float tw = std::max(46.f, h * 1.15f), timeEnd = 20.f + backW + 30.f + 4.f * (tw + 6.f) - 6.f;
	const float w = std::min(backW, (static_cast<float>(l.W) - 20.f - timeEnd - 16.f - 7.f * gap) / 8.f);
	float x = static_cast<float>(l.W) - 20.f;
	for (int i : {BTN_NEW, BTN_SAVES, BTN_CLEAR, BTN_FRONTS, BTN_OWNERS, BTN_TOPO, BTN_FLEETS, BTN_RESEARCH}) { b[static_cast<size_t>(i)] = {x - w, y0, x, y0 + h}; x -= w + gap; }
	return b;
}

// Zeitknopf (L1): angehalten / langsam / normal / sehr schnell - in der unteren Leiste neben "Zurueck"
std::array<BtnRect, 4> timeButtons(const Layout &l)
{
	std::array<BtnRect, 4> b;
	const float h = static_cast<float>(l.barH) * 0.62f, y0 = static_cast<float>(l.H - l.barH) + (static_cast<float>(l.barH) - h) / 2.f;
	const float w = std::max(46.f, h * 1.15f), gap = 6.f;
	float x = 20.f + std::max(110.f, static_cast<float>(l.W) * 0.085f) + 30.f;   // rechts neben "Zurueck" (rechts liegen die anderen Knoepfe)
	for (auto &r : b) { r = {x, y0, x + w, y0 + h}; x += w + gap; }
	return b;
}

// Angriffsmeldung von New Paradigm: Fenster in der Mitte mit "Verteidigen" / "Raeumen"
struct AlertRect { float x0, y0, x1, y1; BtnRect defend, autoRes, yield; };
AlertRect alertPanel(const Layout &l)
{
	AlertRect a;
	const float w = std::max(640.f, static_cast<float>(l.W) * 0.42f), h = 320.f;   // (04.12.) Rome-TW-Stil: beide Seiten und Kraefteverhaeltnis
	a.x0 = (static_cast<float>(l.W) - w) / 2.f; a.y0 = (static_cast<float>(l.H) - h) / 2.f; a.x1 = a.x0 + w; a.y1 = a.y0 + h;
	const float bw = (w - 80.f) / 3.f, by0 = a.y1 - 60.f, by1 = a.y1 - 18.f;
	a.defend = {a.x0 + 20.f, by0, a.x0 + 20.f + bw, by1};
	a.autoRes = {a.x0 + 40.f + bw, by0, a.x0 + 40.f + 2.f * bw, by1};
	a.yield = {a.x1 - 20.f - bw, by0, a.x1 - 20.f, by1};
	const Vector2f d = avoidFocus(l, a.x0, a.y0, a.x1, a.y1, focusSectors());
	auto mv = [&d](BtnRect &r) { r.x0 += d.x; r.x1 += d.x; r.y0 += d.y; r.y1 += d.y; };
	a.x0 += d.x; a.x1 += d.x; a.y0 += d.y; a.y1 += d.y;
	mv(a.defend); mv(a.autoRes); mv(a.yield);
	return a;
}

bool inBtn(const BtnRect &r, int x, int y) { return x >= r.x0 && x < r.x1 && y >= r.y0 && y < r.y1; }

// --- (07.12.) ziehbare Fenster: Lagen speichern/laden, Rahmen mit Knoepfen "Reset" und "Sperren", Ziehen am Rahmen
void uiSave()
{
	nlohmann::json j = nlohmann::json::object();
	nlohmann::json ps = nlohmann::json::array();
	for (const UiPanelState &st : s_uiPanels) { ps.push_back({{"dx", st.dx}, {"dy", st.dy}, {"lock", st.locked}}); }
	j["panels"] = ps;
	j["screens"] = s_uiScreenMode;
	saveJSONToFile(j, FILE_UI);
}
void uiLoad()
{
	if (s_uiLoaded) { return; }
	s_uiLoaded = true;
	if (!PHYSFS_exists(FILE_UI)) { return; }
	auto j = parseJsonFile(FILE_UI);
	if (!j.has_value() || !j->is_object()) { return; }
	const nlohmann::json ps = j->value("panels", nlohmann::json::array());
	for (size_t i = 0; i < s_uiPanels.size() && i < ps.size(); ++i)
	{
		s_uiPanels[i].dx = ps[i].value("dx", 0.f);
		s_uiPanels[i].dy = ps[i].value("dy", 0.f);
		s_uiPanels[i].locked = ps[i].value("lock", false);
	}
	s_uiScreenMode = j->value("screens", 0);
}
/// dicker Rand um ein Fenster mit zwei kleinen Knoepfen (Reset, Sperren) oben rechts; merkt sich den Rahmen fuer Ziehen und Knoepfe
void uiDrawFrame(int id, float x0, float y0, float x1, float y1, int mxp, int myp)
{
	UiFrame &f = s_uiFrames[static_cast<size_t>(id)];
	const UiPanelState &st = s_uiPanels[static_cast<size_t>(id)];
	const float b = UI_BORDER;
	f.valid = true;
	f.x0 = x0 - b; f.y0 = y0 - b; f.x1 = x1 + b; f.y1 = y1 + b;
	const float s = 13.f;
	f.lx1 = f.x1 - 4.f; f.lx0 = f.lx1 - s; f.ly0 = f.y0 - 4.f; f.ly1 = f.ly0 + s;
	f.rx1 = f.lx0 - 4.f; f.rx0 = f.rx1 - s; f.ry0 = f.ly0; f.ry1 = f.ly1;
	const bool overFrame = mxp >= f.x0 && mxp < f.x1 && myp >= f.y0 && myp < f.y1 && !(mxp >= x0 && mxp < x1 && myp >= y0 && myp < y1);
	const bool dragging = s_uiDragPanel == id;
	const PIELIGHT band = dragging ? rgba(150, 210, 180, 215) : (overFrame && !st.locked ? rgba(105, 165, 145, 200) : (st.locked ? rgba(92, 84, 52, 185) : rgba(52, 84, 76, 185)));
	pie_UniTransBoxFill(f.x0, f.y0, f.x1, y0, band);
	pie_UniTransBoxFill(f.x0, y1, f.x1, f.y1, band);
	pie_UniTransBoxFill(f.x0, y0, x0, y1, band);
	pie_UniTransBoxFill(x1, y0, f.x1, y1, band);
	pie_DrawRoundedBox(f.x0, f.y0, f.x1, f.y1, rgba(0, 0, 0, 0), 3.f, st.locked ? rgba(230, 200, 120, 200) : rgba(140, 210, 185, 170), 1.f);
	// Reset: Kreispfeil angedeutet; Sperren: Schloss (gefuellt = gesperrt)
	const bool overR = mxp >= f.rx0 && mxp < f.rx1 && myp >= f.ry0 && myp < f.ry1;
	const bool overL = mxp >= f.lx0 && mxp < f.lx1 && myp >= f.ly0 && myp < f.ly1;
	pie_DrawRoundedBox(f.rx0, f.ry0, f.rx1, f.ry1, overR ? rgba(60, 110, 100, 245) : rgba(20, 44, 42, 240), 2.f, rgba(160, 230, 200, 230), 1.f);
	pie_DrawRoundedBox(f.rx0 + 3.5f, f.ry0 + 3.5f, f.rx1 - 3.5f, f.ry1 - 3.5f, rgba(0, 0, 0, 0), 3.f, rgba(200, 245, 220, 240), 1.2f);
	pie_UniTransBoxFill(f.rx1 - 5.f, f.ry0 + 2.f, f.rx1 - 2.f, f.ry0 + 5.f, rgba(200, 245, 220, 240));
	pie_DrawRoundedBox(f.lx0, f.ly0, f.lx1, f.ly1, overL ? rgba(60, 110, 100, 245) : rgba(20, 44, 42, 240), 2.f, st.locked ? rgba(255, 210, 110, 240) : rgba(160, 230, 200, 230), 1.f);
	pie_DrawRoundedBox(f.lx0 + 3.f, f.ly0 + 6.f, f.lx1 - 3.f, f.ly1 - 2.5f, st.locked ? rgba(255, 210, 110, 240) : rgba(0, 0, 0, 0), 1.f, st.locked ? rgba(255, 210, 110, 240) : rgba(200, 245, 220, 240), 1.f);
	pie_DrawRoundedBox(f.lx0 + 4.5f, f.ly0 + 2.f, f.lx1 - 4.5f, f.ly0 + 7.f, rgba(0, 0, 0, 0), 2.f, st.locked ? rgba(255, 210, 110, 240) : rgba(200, 245, 220, 240), 1.f);
}
/// Eingaben der Fensterrahmen; true = die Eingabe gehoerte einem Rahmen
bool uiHandleInput(int x, int y)
{
	if (s_uiDragPanel >= 0)
	{
		UiPanelState &st = s_uiPanels[static_cast<size_t>(s_uiDragPanel)];
		if (mouseDown(MOUSE_LMB))
		{
			st.dx += static_cast<float>(x - s_uiDragX);
			st.dy += static_cast<float>(y - s_uiDragY);
			s_uiDragX = x; s_uiDragY = y;
			return true;
		}
		s_uiDragPanel = -1;
		uiSave();
		return true;
	}
	for (int id = 0; id < UIP_COUNT; ++id)
	{
		const UiFrame &f = s_uiFrames[static_cast<size_t>(id)];
		if (!f.valid) { continue; }
		UiPanelState &st = s_uiPanels[static_cast<size_t>(id)];
		const bool onReset = x >= f.rx0 && x < f.rx1 && y >= f.ry0 && y < f.ry1;
		const bool onLock = x >= f.lx0 && x < f.lx1 && y >= f.ly0 && y < f.ly1;
		if (onReset || onLock)
		{
			if (mouseReleased(MOUSE_LMB))
			{
				if (onReset) { st.dx = 0.f; st.dy = 0.f; st.locked = false; }   // zurueck an den Platz der Kategorie
				else { st.locked = !st.locked; }                                 // Lage festhalten (gespeichert)
				uiSave();
			}
			if (mousePressed(MOUSE_LMB) || mouseReleased(MOUSE_LMB)) { return true; }
		}
		const float b = UI_BORDER;
		const bool inFrame = x >= f.x0 && x < f.x1 && y >= f.y0 && y < f.y1;
		const bool inContent = x >= f.x0 + b && x < f.x1 - b && y >= f.y0 + b && y < f.y1 - b;
		if (inFrame && !inContent)
		{
			if (mousePressed(MOUSE_LMB) && !st.locked) { s_uiDragPanel = id; s_uiDragX = x; s_uiDragY = y; }
			if (mousePressed(MOUSE_LMB) || mouseReleased(MOUSE_LMB)) { return true; }
		}
	}
	return false;
}

// (Wunsch 04.12. 14:15 "Gegner zuschaltbar, reiner Kartenmodus"): Fenster "Neuer Feldzug" - Gegner an/aus, nur Karte, Start/Abbrechen
bool s_setupOpen = false;
bool s_setupConfirm = false;   // (Nutzer 04.12. 22:56 "den Button New Campaign mit Nachfrage absichern") zweiter Schritt: wirklich?
bool s_savesOpen = false;      // Fenster "Spielstaende"
struct SavesRect { float x0, y0, x1, y1; float rowY[SAVE_SLOTS + 1]; BtnRect save[SAVE_SLOTS + 1], load[SAVE_SLOTS + 1], close; };
SavesRect savesPanel(const Layout &l)
{
	SavesRect r;
	const float w = std::max(780.f, static_cast<float>(l.W) * 0.5f), rowH = 40.f, h = 96.f + rowH * static_cast<float>(SAVE_SLOTS + 1) + 70.f;
	r.x0 = (static_cast<float>(l.W) - w) / 2.f; r.y0 = (static_cast<float>(l.H) - h) / 2.f; r.x1 = r.x0 + w; r.y1 = r.y0 + h;
	for (int k = 0; k <= SAVE_SLOTS; ++k)
	{
		const float y = r.y0 + 84.f + rowH * static_cast<float>(k);
		r.rowY[k] = y;
		r.save[k] = {r.x1 - 250.f, y + 4.f, r.x1 - 140.f, y + rowH - 4.f};
		r.load[k] = {r.x1 - 130.f, y + 4.f, r.x1 - 20.f, y + rowH - 4.f};
	}
	r.close = {r.x0 + w / 2.f - 120.f, r.y1 - 56.f, r.x0 + w / 2.f + 120.f, r.y1 - 16.f};
	return r;
}
int s_setupEnemies = (1 << 2) | (1 << 3);
const int SETUP_OWNER[4] = {2, 4, 5, 3};   // New Paradigm, Kollektiv, Nexus, Scavenger
struct SetupRect { float x0, y0, x1, y1; BtnRect tog[4], start, cancel; };
SetupRect setupPanel(const Layout &l)
{
	SetupRect r;
	const float w = std::max(600.f, static_cast<float>(l.W) * 0.38f), h = 240.f;
	r.x0 = (static_cast<float>(l.W) - w) / 2.f; r.y0 = (static_cast<float>(l.H) - h) / 2.f; r.x1 = r.x0 + w; r.y1 = r.y0 + h;
	const float bw = (w - 40.f - 30.f) / 4.f, ty0 = r.y0 + 92.f, ty1 = ty0 + 40.f;
	for (int k = 0; k < 4; ++k) { r.tog[k] = {r.x0 + 20.f + static_cast<float>(k) * (bw + 10.f), ty0, r.x0 + 20.f + static_cast<float>(k) * (bw + 10.f) + bw, ty1}; }
	const float cw = (w - 60.f) / 2.f;
	r.start = {r.x0 + 20.f, r.y1 - 58.f, r.x0 + 20.f + cw, r.y1 - 18.f};
	r.cancel = {r.x1 - 20.f - cw, r.y1 - 58.f, r.x1 - 20.f, r.y1 - 18.f};
	return r;
}
struct ReportRect { float x0, y0, x1, y1; BtnRect ok; };
ReportRect reportPanel(const Layout &l)
{
	ReportRect r;
	const float w = std::max(600.f, static_cast<float>(l.W) * 0.38f), h = 250.f;
	r.x0 = (static_cast<float>(l.W) - w) / 2.f; r.y0 = (static_cast<float>(l.H) - h) / 2.f; r.x1 = r.x0 + w; r.y1 = r.y0 + h;
	r.ok = {r.x0 + w / 2.f - 120.f, r.y1 - 58.f, r.x0 + w / 2.f + 120.f, r.y1 - 18.f};
	return r;
}

struct CardsRect { bool ok = false; float x0 = 0, y0 = 0, x1 = 0, y1 = 0; BtnRect toggle{0, 0, 0, 0}; };
/// einklappbare Einheiten-Leiste rechts neben dem Kartenbild (Wunsch 18:11 "bitte rechts"; nur wenn dort Platz ist)
CardsRect cardsPanel(const Layout &l)
{
	CardsRect r;
	const float right = static_cast<float>(l.W) - (l.mx + l.mw);
	r.ok = right >= 200.f;
	r.x0 = l.mx + l.mw + 10.f; r.x1 = static_cast<float>(l.W) - 8.f; r.y0 = static_cast<float>(l.barH) + 12.f;
	float yEnd = static_cast<float>(l.H - l.barH) - 12.f;
	if (l.screens >= 2)
	{
		// (07.12.) eigener Platz am rechten Rand des Fenster-Bildschirms (bei 4 Bildschirmen unten rechts)
		r.x0 = std::max(r.x0, r.x1 - 460.f);
		if (l.screens == 4) { r.y0 = static_cast<float>(l.H) / 2.f + static_cast<float>(l.barH) + 12.f; }
	}
	r.y1 = s_cardsOpen ? yEnd : r.y0 + 30.f;
	const Vector2f d = uiPlace(l, UIP_CARDS, r.x0, r.y0, r.x1, r.y1);
	r.x0 += d.x; r.x1 += d.x; r.y0 += d.y; r.y1 += d.y;
	r.toggle = {r.x0, r.y0, r.x1, r.y0 + 30.f};
	return r;
}

bool setupValid() { return (s_setupEnemies & ((1 << 2) | (1 << 3) | (1 << 4) | (1 << 5))) != 0; }

/// Gebiete nach der Wahl verteilen: Kollektiv im Nordwesten, Nexus im Norden (aus Scavenger-Land); New Paradigm aus -> Scavenger-Land;
/// Scavenger aus -> ihr Land faellt an die naechste eingeschaltete Fraktion
void applySetupTerritory()
{
	const int cols = s_d.cols, rows = s_d.rows;
	for (Sector &q : s_d.sectors)
	{
		if (q.land < 0.15f) { continue; }
		if (factionOn(4) && q.owner == 3 && q.c <= cols * 35 / 100 && q.r <= rows * 35 / 100) { q.owner = 4; }
		if (factionOn(5) && q.owner == 3 && q.c >= cols * 40 / 100 && q.c <= cols * 75 / 100 && q.r <= rows * 25 / 100) { q.owner = 5; }
	}
	if (!factionOn(2)) { for (Sector &q : s_d.sectors) { if (q.owner == 2) { q.owner = 3; } } }
	if (!factionOn(3) && (factionOn(2) || factionOn(4) || factionOn(5)))
	{
		std::vector<int> snap;
		for (const Sector &q : s_d.sectors) { snap.push_back(q.owner); }
		for (int i = 0; i < static_cast<int>(s_d.sectors.size()); ++i)
		{
			if (snap[static_cast<size_t>(i)] != 3) { continue; }
			int best = -1, bd = 1 << 20;
			for (int k = 0; k < static_cast<int>(s_d.sectors.size()); ++k)
			{
				if (!isFaction(snap[static_cast<size_t>(k)]) || !factionOn(snap[static_cast<size_t>(k)])) { continue; }
				const int d = chebDist(i, k);
				if (d < bd) { bd = d; best = snap[static_cast<size_t>(k)]; }
			}
			if (best > 0) { s_d.sectors[static_cast<size_t>(i)].owner = best; }
		}
	}
}

// Info-Fenster oben rechts im Kartenbild; mit Knopf "Angreifen" darunter, wenn ein fremder Sektor gewaehlt ist
struct PanelRect { float x0, y0, x1, y1, bx0, by0, bx1, by1, ax0 = 0, ax1 = 0; };
PanelRect infoPanel(const Layout &l, bool withButton, bool demolishRow = false)
{
	PanelRect r;
	const float pw = std::max(300.f, static_cast<float>(l.W) * 0.24f), lh = static_cast<float>(iV_GetTextLineSize(font_regular)) + 4.f;
	const float bh = withButton ? lh + 22.f : 0.f;
	const float dh = demolishRow ? lh + 18.f : 0.f;   // (06.12.) eigene Zeile fuer "Basis abreissen" ganz unten
	const float ph = static_cast<float>(iV_GetTextLineSize(font_large)) + 5.f * lh + 30.f + bh + dh;
	r.x0 = l.mx + l.mw - pw - 14.f; r.y0 = l.my + 14.f; r.x1 = r.x0 + pw; r.y1 = r.y0 + ph;
	r.bx0 = r.x0 + 22.f; r.bx1 = r.x1 - 14.f; r.by1 = r.y1 - dh - 10.f; r.by0 = r.by1 - (lh + 8.f);
	r.ax1 = r.bx1; r.ax0 = r.bx0 + (r.bx1 - r.bx0) * 0.56f; r.bx1 = r.ax0 - 8.f;   // links selbst spielen, rechts abstrakt rechnen
	const float phMax = static_cast<float>(iV_GetTextLineSize(font_large)) + 5.f * lh + 30.f + lh + 22.f + dh;
	// (07.12.) vom Spieler gezogen oder auf einem eigenen Bildschirm: kein Ausweichen vor den gewaehlten Sektoren
	Vector2f d = (uiMoved(UIP_INFO) || l.screens >= 2) ? Vector2f(0.f, 0.f) : avoidFocus(l, r.x0, r.y0, r.x1, r.y0 + phMax, focusSectors(true));
	d += uiPlace(l, UIP_INFO, r.x0 + d.x, r.y0 + d.y, r.x1 + d.x, r.y0 + d.y + phMax);
	r.x0 += d.x; r.x1 += d.x; r.bx0 += d.x; r.bx1 += d.x; r.ax0 += d.x; r.ax1 += d.x;
	r.y0 += d.y; r.y1 += d.y; r.by0 += d.y; r.by1 += d.y;
	return r;
}

// (04.12.) Zeile 5 im Info-Fenster eines Sektors: Basis und ihre Wirkung, Beschuss, Basis von New Paradigm
std::string sectorStatus(int idx)
{
	const Sector &s = s_d.sectors[static_cast<size_t>(idx)];
	const int under = s.shelled * 3 / 10;
	if (s.owner == 1)
	{
		if (idx == s_d.hq[1]) { return _("Headquarters: raise a company below"); }
		const char *bn = gettext(BASE_NAME[std::clamp(s.kind, 0, BK_COUNT - 1)]);
		if (s.baseReady > 0.0 && s.baseOwner == 1) { return astringf(_("%s under construction (day %d)"), bn, static_cast<int>(s.baseReady)); }
		if (s.base && s.baseOwner == 1)
		{
			switch (s.kind)
			{
			case BK_SENSOR: return astringf(_("Sensor base: sees enemy sectors up to %d away"), sensorRange(1));
			case BK_FIRE: return astringf(_("Fire base (range %d): %d targets in sight"), fireRange(1), static_cast<int>(fireTargets(idx).size()));
			case BK_AIR: return astringf(_("Air base: air cover up to %d sectors away"), AIR_RANGE);
			case BK_TOWN:
				if (s.townLv > 0) { return astringf(_("High-rise settlement: +%d manpower per day"), townManpower(1)); }
				if (s.townReady > 0.0) { return astringf(_("Hut settlement: +%d manpower per day - high-rises ready on day %d"), townManpower(0), static_cast<int>(s.townReady)); }
				return astringf(_("Hut settlement: +%d manpower per day (high-rises: +%d)"), townManpower(0), townManpower(1));
			case BK_NUKE: return astringf(_("Nuclear missile base: next strike on day %d"), std::max(static_cast<int>(s_c.day) + 1, s_c.lastNukeDay + NUKE_EVERY_DAYS));
			case BK_SAT: return _("Laser satellite: weakens every enemy sector each day");
			case BK_LAB: return astringf(_("Research base: +1 research slot (%d slots in total)"), modcqunits::slotCount());
			case BK_NAVAL: return astringf(_("Naval base: launch a fleet below (%d of %d fleets)"), static_cast<int>(s_fleets.size()), MAX_FLEETS);
			default: return _("Base: raise a company below");
			}
		}
		if (under > 0) { return astringf(_("Under fire: defence -%d %%"), under); }
		return astringf(_("Land: %d %% - build a base below"), static_cast<int>(s.land * 100.f + 0.5f));
	}
	if (enemyBaseVisible(idx)) { return astringf(_("Enemy %s - taking the sector destroys it"), gettext(BASE_NAME[std::clamp(s.kind, 0, BK_COUNT - 1)])); }
	if (under > 0 && (seenBy(1, idx) || nextTo(idx, 1))) { return astringf(_("Under our fire: defence -%d %%"), under); }
	return _("Select a strike force, then click here");
}

/// Erklaerung beim Zeigen auf einen Bau-Knopf
std::string baseKindHint(int k)
{
	const char *bn = gettext(BASE_NAME[k]);
	switch (k)
	{
	case BK_SENSOR: return astringf(_("%s: %d energy, %d days - sees enemy sectors %d around"), bn, BASE_KIND_COST[k], BASE_KIND_DAYS[k], sensorRange(1));
	case BK_FIRE: return astringf(_("%s: %d energy, %d days - shells seen sectors up to %d away"), bn, BASE_KIND_COST[k], BASE_KIND_DAYS[k], fireRange(1));
	case BK_AIR: return astringf(_("%s: %d energy, %d days - air cover %d around, airlifts"), bn, BASE_KIND_COST[k], BASE_KIND_DAYS[k], AIR_RANGE);
	case BK_TOWN: return astringf(_("%s: %d energy, %d days - huts, +%d manpower per day (later high-rises: +%d)"), bn, BASE_KIND_COST[k], BASE_KIND_DAYS[k], townManpower(0), townManpower(1));
	case BK_NUKE: return astringf(_("%s: %d energy, %d days - every %d days a nuclear strike on the strongest enemy sector"), bn, BASE_KIND_COST[k], BASE_KIND_DAYS[k], NUKE_EVERY_DAYS);
	case BK_SAT: return astringf(_("%s: %d energy, %d days - laser satellite weakens all enemy sectors"), bn, BASE_KIND_COST[k], BASE_KIND_DAYS[k]);
	case BK_LAB: return astringf(_("%s: %d energy, %d days - one more research slot (at most %d)"), bn, BASE_KIND_COST[k], BASE_KIND_DAYS[k], modcqunits::MAX_SLOTS);
	case BK_NAVAL: return astringf(_("%s: %d energy, %d days - only on the coast; launches battleships, carriers and submarines"), bn, BASE_KIND_COST[k], BASE_KIND_DAYS[k]);
	default: return astringf(_("%s: %d energy, %d days - raise companies, +10 %% defence"), bn, BASE_KIND_COST[k], BASE_KIND_DAYS[k]);
	}
}

// (04.12.) Knopf "Basis ansehen" oben rechts im Info-Fenster (eigene Basis / Hauptquartier gewaehlt)
BtnRect inspectButton(const PanelRect &pr)
{
	const float lh = static_cast<float>(iV_GetTextLineSize(font_regular)) + 4.f;
	const float w = std::max(150.f, static_cast<float>(iV_GetTextWidth(_("Inspect base"), font_regular_bold)) + 28.f);
	return {pr.x1 - 12.f - w, pr.y0 + 10.f, pr.x1 - 12.f, pr.y0 + 10.f + lh + 8.f};
}

// (Nutzer 06.12. 21:45 "die Moeglichkeit, eigene Basen im Conquest-Modus abreissen zu koennen"): unter "Basis ansehen"; zweiter Klick
// innerhalb von 4 s bestaetigt (das Hauptquartier laesst sich nicht abreissen)
BtnRect demolishButton(const PanelRect &pr)
{
	const float lh = static_cast<float>(iV_GetTextLineSize(font_regular)) + 4.f;
	const float w = std::max(150.f, static_cast<float>(iV_GetTextWidth(_("Really demolish?"), font_regular_bold)) + 28.f);
	return {pr.x1 - 14.f - w, pr.y1 - 10.f - (lh + 8.f), pr.x1 - 14.f, pr.y1 - 10.f};
}
int s_demolishAsk = -1;        // Sektor, dessen Abriss gerade nachgefragt wird
UDWORD s_demolishAskAt = 0;
bool canDemolish(int idx)
{
	if (idx < 0 || idx >= static_cast<int>(s_d.sectors.size()) || idx == s_d.hq[1]) { return false; }
	const Sector &q = s_d.sectors[static_cast<size_t>(idx)];
	return q.owner == 1 && q.baseOwner == 1 && (q.base || q.baseReady > 0.0);
}
/// hat das Info-Fenster des gewaehlten Sektors die Knopfzeile (wie im Zeichnen: Hauptquartier, Basis bauen, Hochhaeuser, Flotte, Sondermission)
bool infoHasButtons(int idx)
{
	if (idx < 0 || idx >= static_cast<int>(s_d.sectors.size())) { return false; }
	const Sector &q = s_d.sectors[static_cast<size_t>(idx)];
	const bool ownBase = isBase(idx);
	return (ownBase && canRaise(idx)) || (q.owner == 1 && !ownBase) || townUpgradable(idx) || (ownBase && navalBase(idx)) || idx == s_special.sector;
}

// Verbands-Zeichen im Sektor: bis zu 4 je Sektor (2 x 2)
BtnRect armyTokenRect(const Layout &l, int army)
{
	const Army &a = s_armies[static_cast<size_t>(army)];
	int slot = 0;
	for (int i = 0; i < army; ++i) { slot += s_armies[static_cast<size_t>(i)].sector == a.sector ? 1 : 0; }
	float x0, y0, x1, y1; sectorRect(l, a.sector, x0, y0, x1, y1);
	const float sw = x1 - x0, w = sw * 0.44f, h = sw * 0.30f;
	const float cx = x0 + sw * (slot % 2 == 0 ? 0.27f : 0.73f), cy = y0 + (y1 - y0) * (slot / 2 % 2 == 0 ? 0.30f : 0.72f);
	return {cx - w / 2.f, cy - h / 2.f, cx + w / 2.f, cy + h / 2.f};
}

/// Flotten-Zeichen: im Sektor unten, nebeneinander
BtnRect fleetTokenRect(const Layout &l, int fleet)
{
	const Fleet &f = s_fleets[static_cast<size_t>(fleet)];
	int slot = 0, n = 0;
	for (int i = 0; i < static_cast<int>(s_fleets.size()); ++i) { if (s_fleets[static_cast<size_t>(i)].sector == f.sector) { slot += i < fleet ? 1 : 0; ++n; } }
	float x0, y0, x1, y1; sectorRect(l, f.sector, x0, y0, x1, y1);
	const float sw = x1 - x0, w = sw * 0.42f, h = sw * 0.24f;
	const float base = seaSector(f.sector) ? 0.56f : 0.24f;   // im Hafen oben, damit das Hafenzeichen frei bleibt
	const float cx = x0 + sw * 0.5f + (static_cast<float>(slot) - static_cast<float>(n - 1) / 2.f) * sw * 0.3f, cy = y0 + (y1 - y0) * (base + 0.1f * static_cast<float>(slot % 2));
	return {cx - w / 2.f, cy - h / 2.f, cx + w / 2.f, cy + h / 2.f};
}

int fleetTokenAt(const Layout &l, int x, int y)
{
	for (int i = static_cast<int>(s_fleets.size()) - 1; i >= 0; --i)
	{
		const BtnRect r = fleetTokenRect(l, i);
		if (x >= r.x0 && x < r.x1 && y >= r.y0 && y < r.y1) { return i; }
	}
	return -1;
}

std::string fleetName(const Fleet &f) { return gettext(FLEET_NAME[std::clamp(f.kind, 0, FK_COUNT - 1)]); }

int armyTokenAt(const Layout &l, int x, int y)
{
	for (int i = static_cast<int>(s_armies.size()) - 1; i >= 0; --i)
	{
		const BtnRect r = armyTokenRect(l, i);
		if (x >= r.x0 && x < r.x1 && y >= r.y0 && y < r.y1) { return i; }
	}
	return -1;
}

// Knopfreihe im Info-Fenster: am Hauptquartier 5 Knoepfe "Verband aufstellen", bei einem Verband 2 (verstaerken / verkleinern)
std::vector<BtnRect> panelButtons(const PanelRect &pr, int n)
{
	std::vector<BtnRect> v;
	const float x0 = pr.bx0, x1 = pr.ax1 > 0 ? pr.ax1 : pr.bx1, gap = 6.f, w = (x1 - x0 - gap * static_cast<float>(n - 1)) / static_cast<float>(n);
	for (int i = 0; i < n; ++i) { v.push_back({x0 + static_cast<float>(i) * (w + gap), pr.by0, x0 + static_cast<float>(i) * (w + gap) + w, pr.by1}); }
	return v;
}

int raiseCost(int type, int fromSize, int toSize) { return (SIZE_UNITS[toSize] - SIZE_UNITS[fromSize]) * TYPE_COST[type]; }
int raiseCrew(int type, int fromSize, int toSize) { return (SIZE_UNITS[toSize] - SIZE_UNITS[fromSize]) * TYPE_CREW[type]; }

std::string latLon(float lat, float lon)
{
	return astringf("%.0f%s %s  %.0f%s %s", std::fabs(lat), "\xc2\xb0", lat >= 0 ? "N" : "S", std::fabs(lon), "\xc2\xb0", lon < 0 ? "W" : "E");
}
// Einheiten des Verbands in der Schlacht aufstellen: um das eigene Hauptquartier (sonst um den ersten eigenen Lastwagen), nur auf
// befahrbaren freien Feldern
void spawnArmyUnits(const Army &a, unsigned player, Vector2i c = Vector2i(-1, -1))
{
	for (const STRUCTURE *st : gameWorld.objects.structures[player])
	{
		if (c.x >= 0) { break; }   // (06.12.) Sudden Strike / Nachschub: fester Sammelpunkt
		if (st != nullptr && !st->died && st->pStructureType->type == REF_HQ) { c = map_coord(st->pos.xy()); break; }
	}
	if (c.x < 0)
	{
		for (const DROID *d : gameWorld.objects.droids[player]) { if (d != nullptr && !d->died) { c = map_coord(d->pos.xy()); break; } }
	}
	if (c.x < 0) { return; }
	const std::vector<const modcqunits::Design *> list = modcqunits::armyDesigns(a.type);
	if (list.empty()) { debug(LOG_INFO, "Eroberungskarte: %s - noch kein Entwurf frei", armyName(a).c_str()); return; }
	// (Wunsch 06.12. "man startet mit vielen davon"): dazu Mannschafts-Lkw (ScavAPCNexus, 8 Infanteristen - modapc besetzt sie beim Bau)
	DROID_TEMPLATE *crewTruck = nullptr;
	enumerateTemplates(static_cast<int>(player), [&](DROID_TEMPLATE *t) {
		if (t != nullptr && t->asParts[COMP_BODY] < asBodyStats.size() && asBodyStats[t->asParts[COMP_BODY]].id.startsWith("ScavAPCNexus")) { crewTruck = t; return false; }
		return true;
	});
	const int trucks = crewTruck != nullptr ? std::clamp(2 + a.size, 3, 6) : 0;
	const int n = armyUnits(a) + trucks;
	int placed = 0, ring = 3;
	std::vector<DROID *> fighters;   // (06.12.) fuer den Commander
	const bool oldMulti = bMultiMessages;
	bMultiMessages = false;
	for (int k = 0; placed < n && ring < 18; ++k)
	{
		// Spirale: Felder auf einem Ring um das Hauptquartier, jedes zweite (Abstand zwischen den Einheiten)
		const int per = ring * 8;
		if (k >= per) { k = -1; ring += 2; continue; }
		const float ang = 6.2831853f * static_cast<float>(k) / static_cast<float>(per);
		const int tx = c.x + static_cast<int>(std::lround(std::cos(ang) * ring)), ty = c.y + static_cast<int>(std::lround(std::sin(ang) * ring));
		if (tx < 2 || ty < 2 || tx >= gameWorld.map.width - 2 || ty >= gameWorld.map.height - 2) { continue; }
		if (fpathBlockingTile(gameWorld.map, tx, ty, PROPULSION_TYPE_WHEELED) || TileHasStructure(mapTile(gameWorld.map, tx, ty)) || TileHasFeature(mapTile(gameWorld.map, tx, ty))) { continue; }
		if ((k & 1) != 0) { continue; }
		DROID_TEMPLATE tmpl;
		if (placed < trucks) { tmpl = *crewTruck; }   // zuerst die Mannschafts-Lkw, am naechsten am Hauptquartier
		else
		{
			const modcqunits::Design &dsg = *list[static_cast<size_t>(placed - trucks) % list.size()];
			if (!modcqunits::buildTemplate(dsg, tmpl) || !intValidTemplate(&tmpl, tmpl.name.toUtf8().c_str(), false, static_cast<int>(player))) { ++placed; continue; }
		}
		DROID *d = buildDroid(gameWorld, &tmpl, static_cast<UDWORD>(world_coord(tx) + TILE_UNITS / 2), static_cast<UDWORD>(world_coord(ty) + TILE_UNITS / 2), player, false, nullptr, Rotation(static_cast<uint16_t>(iAtan2(tx - c.x, ty - c.y)), 0, 0));
		if (d != nullptr) { addDroid(d, gameWorld.objects.droids); if (placed >= trucks) { fighters.push_back(d); } }
		++placed;
	}
	// (Nutzer 06.12. 14:04 "jede Strikeforce soll einen Commander als Leader haben"): Commander-Turm auf dem Rumpf/Antrieb des ersten
	// Entwurfs, die Kampfeinheiten in seiner Gruppe (so viele er fuehren kann); Gruppenrueckzug nach 50 % Verlusten (im Commander-Menue
	// umstellbar: Sieg oder Tod, 75/50/25 %)
	const int brain = getCompFromName(COMP_BRAIN, WzString::fromUtf8("CommandBrain01"));
	DROID_TEMPLATE cmdT;
	if (brain >= 0 && !fighters.empty() && modcqunits::buildTemplate(*list[0], cmdT))
	{
		cmdT.asParts[COMP_BRAIN] = static_cast<uint16_t>(brain);
		cmdT.numWeaps = 0;
		for (auto &w : cmdT.asWeaps) { w = 0; }
		cmdT.asParts[COMP_SENSOR] = 0; cmdT.asParts[COMP_ECM] = 0; cmdT.asParts[COMP_REPAIRUNIT] = 0; cmdT.asParts[COMP_CONSTRUCT] = 0;
		cmdT.modSlots = ModSlots();
		cmdT.droidType = DROID_COMMAND;
		cmdT.name = WzString::fromUtf8(_("Commander"));
		const Vector2i at = map_coord(fighters.front()->pos.xy());
		DROID *cmd = buildDroid(gameWorld, &cmdT, static_cast<UDWORD>(world_coord(at.x) + TILE_UNITS / 2), static_cast<UDWORD>(world_coord(at.y) + TILE_UNITS / 2) + TILE_UNITS,
		                        player, false, nullptr, fighters.front()->rot);
		if (cmd != nullptr)
		{
			addDroid(cmd, gameWorld.objects.droids);
			cmd->modGroupRetreat = 2;   // 50 %
			for (DROID *f : fighters) { if (!cmdDroidAddDroid(cmd, f)) { break; } }
		}
	}
	bMultiMessages = oldMulti;
	debug(LOG_INFO, "Eroberungskarte: %s mit %d Einheiten in der Schlacht aufgestellt", armyName(a).c_str(), n);
}

// (Wunsch 04.12. 14:28 "im 3D dann als 4er Batterie dicht nebeneinander, mit Mayday-Mauern") die Basenart in der Schlacht und bei der
// Besichtigung sichtbar machen: neben dem Hauptquartier aufbauen - Feuerbasis = Viererbatterie (T1 Moerser, T2 Ripple, ab T3 Archangel)
// in einem Mayday-Mauerring mit Tor, Sensorbasis = Sensorturm (ab T2 mit Gegenbatterie-Turm, ab T3 Breitband), Flugbasis = VTOL-Fabrik mit
// vier Landeplaetzen, Siedlung = Huetten (ausgebaut Hochhaeuser)
STRUCTURE_STATS *structByName(std::initializer_list<const char *> ids)
{
	for (const char *id : ids)
	{
		const int idx = getStructStatFromName(WzString::fromUtf8(id));
		if (idx >= 0) { return &asStructureStats[idx]; }
	}
	return nullptr;
}

bool areaFree(int x0, int y0, int x1, int y1)
{
	for (int y = y0; y <= y1; ++y)
	{
		for (int x = x0; x <= x1; ++x)
		{
			if (x < 3 || y < 3 || x >= gameWorld.map.width - 3 || y >= gameWorld.map.height - 3) { return false; }
			const MAPTILE *t = mapTile(gameWorld.map, x, y);
			if (TileHasStructure(t) || TileHasFeature(t) || fpathBlockingTile(gameWorld.map, x, y, PROPULSION_TYPE_WHEELED)) { return false; }
		}
	}
	return true;
}

/// Struktur mit der linken oberen Kachel (tx, ty)
void putStruct(STRUCTURE_STATS *st, int tx, int ty, uint16_t dir, unsigned player)
{
	if (st == nullptr) { return; }
	const Vector2i sz = st->size(dir);
	Vector2i pos(world_coord(tx) + sz.x * TILE_UNITS / 2, world_coord(ty) + sz.y * TILE_UNITS / 2);
	STRUCTURE_STATS *use = modsettle::isSet(st) ? modsettle::chooseVariant(st, player, pos, dir) : st;
	STRUCTURE *b = buildStructureDir(gameWorld, use, static_cast<UDWORD>(pos.x), static_cast<UDWORD>(pos.y), dir, player, false, generateSynchronisedObjectId(), false, true, true);
	if (b == nullptr) { return; }
	b->status = SS_BUILT;   // sofort fertig (wie modcrates/modoil)
	buildingComplete(b, gameWorld);
}

// ------------------------------------------------------------------------------------------------- Stuetzpunkt-Vorlagen
// (Wunsch 04.12. 18:48 "So sieht eine Base im Conquest-Modus aus (sogar die Main-Base) ... Warum nicht eine dieser coolen Templates? Zum
// Beispiel die mit den Hardcrete-Mauern? Die Fortress koennte die Main-Base sein. Da fehlen auch ATC und Landefeld (eine Landezone wie in
// WZ), Baracken usw."): statt der zusammengewuerfelten Startbasis der Karte steht der Stuetzpunkt als Vorlage aus dem Schlachtplan -
// Hauptquartier = "Betonbasis: Festung", jeder andere Stuetzpunkt = "Betonbasis: Bunkerring" (Hardcrete, Bauwerke nach Technikstufe);
// dazu eine Landezone wie in der Kampagne (3x3 Landefeld mit Lichtern), Flugleitturm und Baracken. Bohrtuerme der Karte bleiben stehen.
bool s_kindDone[MAX_PLAYERS] = {};   // (05.12.) das Bauwerk der Basenart steht schon im Innenhof (Stuetzpunkt-Erzeuger)

/// Bauwerk mit Mittelpunkt (Welt) aufstellen, wenn seine Grundflaeche frei ist
bool putAtWorld(STRUCTURE_STATS *st, const Vector2i &world, uint16_t dir, unsigned player)
{
	if (st == nullptr) { return false; }
	const Vector2i sz = st->size(dir);
	const int x0 = map_coord(world.x) - sz.x / 2, y0 = map_coord(world.y) - sz.y / 2;
	if (!areaFree(x0, y0, x0 + sz.x - 1, y0 + sz.y - 1)) { return false; }
	putStruct(st, x0, y0, dir, player);
	return true;
}

Vector2i planWorld(const Vector2i &t) { return Vector2i(t.x * DIST_TILE + DIST_TILE / 2, t.y * DIST_TILE + DIST_TILE / 2); }

/// Hauptquartier eines Spielers (Weltmitte), (-1, -1) ohne
Vector2i hqWorldOf(unsigned player)
{
	if (player >= MAX_PLAYERS) { return Vector2i(-1, -1); }
	for (const STRUCTURE *st : gameWorld.objects.structures[player])
	{
		if (st != nullptr && !st->died && st->pStructureType->type == REF_HQ) { return st->pos.xy(); }
	}
	return Vector2i(-1, -1);
}

/// Landefeld 3x3 wie in der Kampagne (Kachelbilder aus cam1a / sub2-1 / cam3a, mit Drehung und Spiegelung)
bool paintLandingZone(int cx, int cy)
{
	static const uint16_t AZ[3][3] = { { 0x9014, 0x9015, 0x3014 }, { 0x8015, 0x004d, 0x0015 }, { 0x1014, 0xb015, 0xb014 } };
	static const uint16_t UR[3][3] = { { 0x083d, 0x304a, 0x103d }, { 0x204a, 0x004a, 0x004a }, { 0x303d, 0x004a, 0x203d } };
	static const uint16_t RK[3][3] = { { 0x2014, 0x3015, 0x3014 }, { 0x2015, 0x0016, 0x0015 }, { 0x1014, 0x1015, 0x0014 } };
	const uint16_t (*pat)[3] = currentMapTileset == MAP_TILESET::ROCKIES ? RK : (currentMapTileset == MAP_TILESET::URBAN ? UR : AZ);
	for (int dy = -1; dy <= 1; ++dy)
	{
		for (int dx = -1; dx <= 1; ++dx)
		{
			const int x = cx + dx, y = cy + dy;
			if (x < 3 || y < 3 || x >= gameWorld.map.width - 3 || y >= gameWorld.map.height - 3) { return false; }
			const MAPTILE *t = mapTile(gameWorld.map, x, y);
			if (TileHasStructure(t) || terrainType(t) == TER_CLIFFFACE || terrainType(t) == TER_WATER) { return false; }
			if (TileHasFeature(t) && static_cast<const FEATURE *>(t->psObject)->psStats->subType == FEAT_OIL_RESOURCE) { return false; }
		}
	}
	for (int dy = -1; dy <= 1; ++dy)
	{
		for (int dx = -1; dx <= 1; ++dx)
		{
			MAPTILE *t = mapTile(gameWorld.map, cx + dx, cy + dy);
			if (TileHasFeature(t)) { removeFeature(static_cast<FEATURE *>(t->psObject), gameWorld); }   // Steine/Baeume vom Landefeld
			t->texture = pat[dy + 1][dx + 1];
		}
	}
	mapRefreshTileGround(cx - 1, cy - 1, cx + 1, cy + 1);
	return true;
}

/// (Nutzer 05.12. "viele Oelquellen auf der Map sind den Basen im Weg"): Oelquellen samt Bohrtuermen im Grundriss der Vorlage (Halbmesser
/// belt Plan-Kacheln um die Mitte) auf dem Strahl von der Mitte nach aussen knapp vor den Guertel verlegen (freies, befahrbares Feld)
void relocateOil(const Vector2i &centre, int belt)
{
	if (oilResFeature == nullptr) { return; }
	const int half = (belt + 1) * DIST_TILE;
	auto inside = [&](const Position &p) { return std::abs(p.x - centre.x) <= half && std::abs(p.y - centre.y) <= half; };
	// Bohrtuerme abbauen (die Oelquelle kommt zurueck), Besitzer merken
	std::vector<std::pair<Vector2i, std::pair<unsigned, STRUCTURE_STATS *>>> derricks;
	for (unsigned pl = 0; pl < MAX_PLAYERS; ++pl)
	{
		std::vector<STRUCTURE *> rm;
		for (STRUCTURE *st : gameWorld.objects.structures[pl])
		{
			if (st != nullptr && !st->died && st->pStructureType->type == REF_RESOURCE_EXTRACTOR && inside(st->pos)) { rm.push_back(st); }
		}
		for (STRUCTURE *st : rm)
		{
			derricks.push_back({ map_coord(st->pos.xy()), { pl, st->pStructureType } });
			removeStruct(st, true, gameWorld);
		}
	}
	std::vector<FEATURE *> oils;
	for (FEATURE *f : gameWorld.objects.features[0])
	{
		if (f != nullptr && !f->died && f->psStats->subType == FEAT_OIL_RESOURCE && inside(f->pos)) { oils.push_back(f); }
	}
	int moved = 0;
	for (FEATURE *f : oils)
	{
		const Vector2i from = map_coord(f->pos.xy());
		const int dx = f->pos.x - centre.x, dy = f->pos.y - centre.y;
		const int cheb = std::max(1, std::max(std::abs(dx), std::abs(dy)));
		const Vector2i perp = std::abs(dx) >= std::abs(dy) ? Vector2i(0, 1) : Vector2i(1, 0);
		Vector2i to(-1, -1);
		for (int k = belt + 2; k <= belt + 7 && to.x < 0; ++k)
		{
			const float sc = static_cast<float>(k * DIST_TILE) / static_cast<float>(cheb);
			const Vector2i w(centre.x + static_cast<int>(std::lround(static_cast<float>(dx) * sc)), centre.y + static_cast<int>(std::lround(static_cast<float>(dy) * sc)));
			for (int sh : { 0, 1, -1, 2, -2, 3, -3 })
			{
				const Vector2i t = map_coord(w) + perp * sh;
				if (areaFree(t.x - 1, t.y - 1, t.x + 1, t.y + 1)) { to = t; break; }
			}
		}
		if (to.x < 0) { continue; }
		removeFeature(f, gameWorld);
		buildFeature(gameWorld, oilResFeature, static_cast<UDWORD>(world_coord(to.x) + TILE_UNITS / 2), static_cast<UDWORD>(world_coord(to.y) + TILE_UNITS / 2), false);
		for (const auto &d : derricks)
		{
			if (d.first == from) { putStruct(d.second.second, to.x, to.y, 0, d.second.first); }
		}
		++moved;
	}
	if (moved > 0) { debug(LOG_INFO, "Eroberungskarte: %d Oelquellen aus dem Grundriss verlegt", moved); }
}

/// (05.12.) Bauteil einer Basenart: linke obere Kachel relativ zur Mitte (Rasterkacheln)
struct KindPiece { STRUCTURE_STATS *st; int dx, dy; uint16_t dir; };

std::vector<KindPiece> kindPieces(int kind, int tech, int owner)
{
	std::vector<KindPiece> v;
	auto put = [&v](STRUCTURE_STATS *st, int dx, int dy, uint16_t dir) { if (st != nullptr) { v.push_back({ st, dx, dy, dir }); } };
	switch (kind)
	{
	case BK_FIRE:
	{
		STRUCTURE_STATS *gun = tech >= 3 ? structByName({"Emplacement-HvART-pit", "Emplacement-MdART-pit", "Emplacement-Rocket06-IDF", "Emplacement-MortarPit01"})
		                                 : (tech == 2 ? structByName({"Emplacement-Rocket06-IDF", "Emplacement-MortarPit01"}) : structByName({"Emplacement-MortarPit01"}));
		for (int dy = -1; dy <= 0; ++dy) { for (int dx = -1; dx <= 0; ++dx) { put(gun, dx, dy, 0); } }
		// (Nutzer 04.12. 19:49 "Fuer Artillerie-Basen mit T3 auch die Hardcrete-Mauern verwenden, aber nur mit 1 Ring")
		STRUCTURE_STATS *wall = tech >= 3 ? structByName({"A0HardcreteMk1Wall"}) : structByName({"A0MaydayWall", "A0HardcreteMk1Wall"});
		STRUCTURE_STATS *gate = tech >= 3 ? structByName({"A0HardcreteMk1Gate"}) : structByName({"A0MaydayGate", "A0HardcreteMk1Gate"});
		for (int x = -3; x <= 2; ++x) { put(wall, x, -3, 0); put((x == -1 || x == 0) ? gate : wall, x, 2, 0); }
		for (int y = -2; y <= 1; ++y) { put(wall, -3, y, 0x4000); put(wall, 2, y, 0x4000); }
		break;
	}
	case BK_SENSOR:
		// (C2 Variante 2: "MF-Teleport ... im Feldzug: 3D-Modell der Sensorbasis") Gegner-Fraktionen zeigen ihren MF-Teleport daneben
		if (owner == 2 || owner == 4 || owner == 5) { put(structByName({owner == 2 ? "MFS_X9" : (owner == 4 ? "MFS_Y9" : "MFS_Z9")}), -2, 0, 0); }
		put(tech >= 3 ? structByName({"Sys-SensoTowerWS", "Sys-SensoTower02"}) : structByName({"Sys-SensoTower02", "Sys-SensoTower01"}), 0, 0, 0);
		if (tech >= 2) { put(structByName({"Sys-CB-Tower01"}), 2, 0, 0); }
		break;
	case BK_AIR:
		put(structByName({"A0VTolFactory1"}), -2, -1, 0);
		for (int k = 0; k < 4; ++k) { put(structByName({"A0VtolPad"}), 1 + (k % 2) * 2, -2 + (k / 2) * 3, 0); }
		break;
	case BK_TOWN:
		if (tech >= 3)
		{
			STRUCTURE_STATS *city = structByName({"A0SettleCity"});
			for (int k = 0; k < 4; ++k) { put(city, -3 + (k % 2) * 3, -3 + (k / 2) * 3, 0); }
		}
		else
		{
			STRUCTURE_STATS *hut = structByName({"A0BaBaHut"});
			for (int k = 0; k < 6; ++k) { put(hut, -2 + (k % 3) * 2, -2 + (k / 3) * 3, static_cast<uint16_t>((k * 0x4000) & 0xffff)); }
		}
		break;
	case BK_NUKE:   // Atomraketen-Silo im Betonring
	{
		put(structByName({"A0NukeSilo", "A0RocketSilo"}), -1, -1, 0);
		STRUCTURE_STATS *wall = structByName({"A0MaydayWall", "A0HardcreteMk1Wall"});
		STRUCTURE_STATS *gate = structByName({"A0MaydayGate", "A0HardcreteMk1Gate"});
		for (int x = -3; x <= 2; ++x) { put(wall, x, -3, 0); put(x == -1 || x == 0 ? gate : wall, x, 2, 0); }
		for (int y = -2; y <= 1; ++y) { put(wall, -3, y, 0x4000); put(wall, 2, y, 0x4000); }
		break;
	}
	case BK_LAB:    // Forschungsbasis: Forschungsanlage(n) mit Modul, ab T3 zwei
	{
		STRUCTURE_STATS *lab = structByName({"A0ResearchFacility"});
		STRUCTURE_STATS *mod = structByName({"A0ResearchModule1"});
		const int nLab = tech >= 3 ? 2 : 1;
		for (int k = 0; k < nLab; ++k)
		{
			put(lab, -2 + k * 3, -1, 0);
			if (tech >= 2) { put(mod, -2 + k * 3, -1, 0); }
		}
		break;
	}
	case BK_SAT:    // NASDA: Lasersatelliten-Kommandoposten mit Uplink
		put(structByName({"A0LasSatCommand"}), -2, -1, 0);
		put(structByName({"A0MaydaySatStation", "A0Sat-linkCentre"}), 1, -1, 0);
		break;
	case BK_NAVAL:  // Marinebasis: Werkhalle, Reparatur, Kuestenbunker
		put(structByName({"A0LightFactory"}), -2, -1, 0);
		put(structByName({"A0RepairCentre3"}), 2, -1, 0);
		for (int k = 0; k < 2; ++k) { put(structByName({tech >= 3 ? "Emplacement-HvyATrocket" : "PillBox1", "PillBox1"}), -2 + k * 4, 2, 0); }
		break;
	default: break;
	}
	return v;
}


/// (Wunsch 05.12. 16:02 "jede Basis soll in Zukunft mehr so aussehen. Eher mit Knick, manche mit Nischen ... die meisten mit nur einem Knick.
/// Der kann auch manchmal laenger oder kuerzer sein. Aber nicht langgezogen. Und dieses Setup mit den Panzersperren und Stacheldraht. Es soll
/// eben immer ein Feeling von militaerischer Basis sein. Scheinwerfertuerme ... Sensortuerme ... ein Projekt-Kraftwerk (ohne Modul) ... bei
/// einer Forschungsbasis ein Forschungszentrum. Diese Layouts selber und immer automatisch generieren." / 16:09 "wie Area 51" / 16:22 "an der
/// Vorderseite kann der Draht auch zweilagig sein"): jeder Stuetzpunkt wird neu erzeugt (Zufall je Sektor, immer gleich fuer denselben):
///  - Betonmauer (Mayday) als Rechteck mit meist einem Knick (eine Ecke eingezogen, 2-4 Felder), selten Nischen (1-2); Tor mit Torpfeilern
///    vorn (zur Kartenmitte) und hinten
///  - davor zwei Betonbunker neben der Strasse; Igel-Feld (Panzersperren) zwei bis vier Felder vor der Mauer; Stacheldraht (Rolle) dem Umriss
///    folgend, vorn doppelt; aussen ein Maschendrahtzaun mit Tor; Strassen durch die Tore
///  - innen: Hauptquartier, Landezone mit Flugleitturm, Bauwerk der Basenart, Projekt-Kraftwerk mit Umspannwerk und Masten, Fabrik (Haupt-
///    und Grundbasis), Scheinwerfer- und Sensortuerme (bei der Sensorbasis ist ihr grosser Turm der Radarturm)
/// Gibt die Mitte (Kachel) zurueck oder (-1, -1).
Vector2i generateBase(bool isHQ, int kind, int tech, unsigned player, bool own, uint32_t seed, int owner)
{
	const Vector2i c = hqWorldOf(player);
	if (c.x < 0 || player >= MAX_PLAYERS) { return Vector2i(-1, -1); }
	const bool oldMulti = bMultiMessages;
	bMultiMessages = false;
	s_kindDone[player] = false;
	std::vector<STRUCTURE *> old;   // Startbasis der Karte abraeumen (ausser Bohrtuermen - die verlegt relocateOil)
	for (STRUCTURE *st : gameWorld.objects.structures[player])
	{
		if (st != nullptr && !st->died && st->pStructureType->type != REF_RESOURCE_EXTRACTOR) { old.push_back(st); }
	}
	for (STRUCTURE *st : old) { removeStruct(st, true, gameWorld); }

	std::mt19937 rng(seed * 2654435761u + player * 97u + 12345u);
	auto rnd = [&](int lo, int hi) { return hi <= lo ? lo : lo + static_cast<int>(rng() % static_cast<unsigned>(hi - lo + 1)); };
	auto chance = [&](int pct) { return static_cast<int>(rng() % 100u) < pct; };
	const Vector2i ct(c.x / DIST_TILE, c.y / DIST_TILE);
	const Vector2i toMid = map_coord(Vector2i(world_coord(gameWorld.map.width) / 2, world_coord(gameWorld.map.height) / 2)) - map_coord(c);
	const Vector2i f = std::abs(toMid.x) > std::abs(toMid.y) ? Vector2i(toMid.x > 0 ? 1 : -1, 0) : Vector2i(0, toMid.y >= 0 ? 1 : -1);   // vorn
	const Vector2i l(-f.y, f.x);   // quer
	auto W = [&](int a, int b) { return ct + l * a + f * b; };
	const int hx = rnd(6, 7) + (isHQ ? 1 : 0), hy = rnd(5, 6) + (isHQ ? 1 : 0);
	constexpr int WIRE = 7, FENCE = 12;
	const int G = std::max(hx, hy) + FENCE + 3, N = 2 * G + 1;
	auto idx = [&](int a, int b) { return static_cast<size_t>((b + G) * N + (a + G)); };
	auto onGrid = [&](int a, int b) { return a >= -G && a <= G && b >= -G && b <= G; };
	std::vector<uint8_t> in(static_cast<size_t>(N * N), 0);
	for (int b = -hy; b <= hy; ++b) { for (int a = -hx; a <= hx; ++a) { in[idx(a, b)] = 1; } }
	// Knick: eine Ecke eingezogen (meist), Laenge 2-4, nie langgezogen
	if (chance(isHQ ? 70 : 85))
	{
		const int sa = chance(50) ? 1 : -1, sb = chance(50) ? 1 : -1;
		const int kx = rnd(2, std::min(4, hx - 3)), ky = rnd(2, std::min(4, hy - 2));
		for (int b = -hy; b <= hy; ++b) { for (int a = -hx; a <= hx; ++a) { if (sa * a >= hx - kx + 1 && sb * b >= hy - ky + 1) { in[idx(a, b)] = 0; } } }
	}
	// Nischen: selten eine, ganz selten zwei - an den Seiten oder hinten, nicht an den Toren, nicht im Knick
	const int niches = chance(10) ? 2 : (chance(25) ? 1 : 0);
	for (int n = 0; n < niches; ++n)
	{
		for (int tries = 0; tries < 12; ++tries)
		{
			const int side = rnd(0, 2);   // 0 links, 1 rechts, 2 hinten
			const int w = rnd(2, 3), d = rnd(1, 2);
			std::vector<Vector2i> cells;
			if (side < 2)
			{
				const int sg = side == 0 ? -1 : 1, b0 = rnd(-hy + 2, hy - 2 - w + 1);
				for (int b = b0; b < b0 + w; ++b) { for (int k = 0; k < d; ++k) { cells.push_back(Vector2i(sg * (hx - k), b)); } }
			}
			else
			{
				const int a0 = chance(50) ? rnd(3, hx - 2 - w + 1) : -rnd(3, hx - 2 - w + 1) - w + 1;
				for (int a = a0; a < a0 + w; ++a) { for (int k = 0; k < d; ++k) { cells.push_back(Vector2i(a, -(hy - k))); } }
			}
			bool fine = true;   // ganze Nische noch innerhalb (nicht im Knick), Nachbarn daneben auch
			for (const Vector2i &q : cells) { fine = fine && onGrid(q.x, q.y) && in[idx(q.x, q.y)] != 0 && std::abs(q.x) >= 2; }
			if (!fine) { continue; }
			for (const Vector2i &q : cells) { in[idx(q.x, q.y)] = 0; }
			break;
		}
	}
	auto inside = [&](int a, int b) { return onGrid(a, b) && in[idx(a, b)] != 0; };
	auto isWall = [&](int a, int b) {
		if (!inside(a, b)) { return false; }
		for (int db = -1; db <= 1; ++db) { for (int da = -1; da <= 1; ++da) { if (!inside(a + da, b + db)) { return true; } } }
		return false;
	};
	auto interior = [&](int a, int b) { return inside(a, b) && !isWall(a, b); };
	// Abstand nach aussen (Felder, Schachbrett-Metrik)
	std::vector<int> dist(static_cast<size_t>(N * N), 999);
	std::deque<Vector2i> qu;
	for (int b = -G; b <= G; ++b) { for (int a = -G; a <= G; ++a) { if (inside(a, b)) { dist[idx(a, b)] = 0; qu.push_back(Vector2i(a, b)); } } }
	while (!qu.empty())
	{
		const Vector2i p = qu.front(); qu.pop_front();
		for (int db = -1; db <= 1; ++db) { for (int da = -1; da <= 1; ++da)
		{
			const int a = p.x + da, b = p.y + db;
			if (!onGrid(a, b) || dist[idx(a, b)] <= dist[idx(p.x, p.y)] + 1) { continue; }
			dist[idx(a, b)] = dist[idx(p.x, p.y)] + 1; qu.push_back(Vector2i(a, b));
		} }
	}
	const bool backGate = isWall(0, -hy) && isWall(-1, -hy) && isWall(1, -hy);
	auto lane = [&](int a, int b, int w) { return std::abs(a) <= w && (b > hy || (backGate && b < -hy)); };

	// Platz schaffen: Oelquellen (samt Bohrtuermen) nach draussen, Felsen/Baeume im Grundriss weg
	relocateOil(c, std::max(hx, hy) + FENCE + 1);
	{
		const int half = (std::max(hx, hy) + FENCE + 1) * DIST_TILE;
		std::vector<FEATURE *> rm;
		for (FEATURE *ft : gameWorld.objects.features[0])
		{
			if (ft != nullptr && !ft->died && ft->psStats->subType != FEAT_OIL_RESOURCE && std::abs(ft->pos.x - c.x) <= half && std::abs(ft->pos.y - c.y) <= half) { rm.push_back(ft); }
		}
		for (FEATURE *ft : rm) { removeFeature(ft, gameWorld); }
	}

	auto dirAlong = [&](const Vector2i &axis) -> uint16_t { return axis.x != 0 ? 0 : 0x4000; };
	auto putCell = [&](STRUCTURE_STATS *st, int a, int b, uint16_t dir) { if (st != nullptr) { putAtWorld(st, planWorld(W(a, b)), dir, player); } };
	// ---- Mauer, Tore
	STRUCTURE_STATS *wallS = structByName({"A0MaydayWall", "A0HardcreteMk1Wall", "A0BaBaHorizontalWall"});
	STRUCTURE_STATS *gateS = structByName({"A0MaydayGate", "A0HardcreteMk1Gate", "A0BaBaGate"});
	STRUCTURE_STATS *postS = structByName({"A0MaydayGatePost"});
	for (int b = -G; b <= G; ++b)
	{
		for (int a = -G; a <= G; ++a)
		{
			if (!isWall(a, b)) { continue; }
			const bool row = (b == hy || b == -hy) && std::abs(a) <= 1 && (b == hy || backGate);
			const bool alongL = !(isWall(a, b - 1) && isWall(a, b + 1) && !isWall(a - 1, b) && !isWall(a + 1, b));
			const uint16_t dir = alongL ? dirAlong(l) : dirAlong(f);
			if (row && a == 0) { putCell(gateS, a, b, dirAlong(l)); }
			else if (row) { putCell(postS != nullptr ? postS : wallS, a, b, dirAlong(l)); }
			else { putCell(wallS, a, b, dir); }
		}
	}
	// ---- Strassen (A0Road je Rasterkachel) durch die Tore bis hinter den Zaun
	if (STRUCTURE_STATS *road = structByName({"A0Road"}))
	{
		auto roadCell = [&](int a, int b) {
			const Vector2i p = W(a, b);
			const int m0x = p.x * DIST_TILE / TILE_UNITS, m0y = p.y * DIST_TILE / TILE_UNITS, n = std::max(1, DIST_TILE / TILE_UNITS);
			for (int y = m0y; y < m0y + n; ++y) { for (int x = m0x; x < m0x + n; ++x) { if (areaFree(x, y, x, y)) { putStruct(road, x, y, 0, player); } } }
		};
		for (int b = hy + 1; b <= hy + FENCE + 6; ++b) { if (dist[idx(0, std::min(b, G))] != FENCE) { roadCell(0, b); } }
		if (backGate) { for (int b = -hy - 1; b >= -hy - FENCE - 4; --b) { if (dist[idx(0, std::max(b, -G))] != FENCE) { roadCell(0, b); } } }
	}
	// ---- vor der Mauer: Betonbunker an der Strasse, Igel-Feld, Stacheldraht (vorn doppelt), Maschendrahtzaun mit Tor
	STRUCTURE_STATS *bunkerS = structByName({"A0BaBaBunkerConcrete", "PillBox1"});
	STRUCTURE_STATS *hedgeS = structByName({"A0BaBaHedgehog", "A0TankTrap"});
	STRUCTURE_STATS *wireS = structByName({"A0BarbedWire"});
	STRUCTURE_STATS *fenceS = structByName({"A0ChainFence", "A0BarbedWire"});
	STRUCTURE_STATS *fgateS = structByName({"A0BaBaGate"});
	auto faceOut = [&](const Vector2i &d) -> uint16_t { const Vector2i w = d; return w.y < 0 ? 0x8000 : (w.y > 0 ? 0 : (w.x > 0 ? 0x4000 : 0xC000)); };
	auto frontEdge = [&](int a) { int b = hy; while (b > -hy && !inside(a, b)) { --b; } return b; };
	for (int s2 : { -3, 3 })
	{
		const int b = frontEdge(s2) + 2;
		if (bunkerS != nullptr) { putAtWorld(bunkerS, planWorld(W(s2, b)), static_cast<uint16_t>((faceOut(f) - bunkerS->frontDir) & 0xFFFF), player); }
	}
	if (backGate && isHQ && bunkerS != nullptr)
	{
		for (int s2 : { -3, 3 }) { putAtWorld(bunkerS, planWorld(W(s2, -hy - 2)), static_cast<uint16_t>((faceOut(-f) - bunkerS->frontDir) & 0xFFFF), player); }
	}
	for (int b = -G; b <= G; ++b)
	{
		for (int a = -G; a <= G; ++a)
		{
			const int d = dist[idx(a, b)];
			if (d >= 3 && d <= 5 && !lane(a, b, 2) && ((a + b + d) & 1) == 0 && chance(85)) { putCell(hedgeS, a, b, 0); }
			else if ((d == WIRE || (d == WIRE + 1 && b > hy)) && !lane(a, b, 1)) { putCell(wireS, a, b, 0); }
			else if (d == FENCE)
			{
				if (lane(a, b, 0)) { putCell(fgateS, a, b, dirAlong(l)); }
				else { putCell(fenceS, a, b, 0); }
			}
		}
	}

	// ---- Innenhof: Belegung in Plan-Kacheln (Weltlage), Gasse von den Toren zur Mitte bleibt frei
	std::set<std::pair<int, int>> used;
	auto localOf = [&](const Vector2i &p) { const Vector2i d = p - ct; return Vector2i(d.x * l.x + d.y * l.y, d.x * f.x + d.y * f.y); };
	auto freeCell = [&](const Vector2i &p, bool nearWallOk) {
		const Vector2i q = localOf(p);
		if (!interior(q.x, q.y) || used.count({ p.x, p.y }) != 0) { return false; }
		if (q.x == 0 && (q.y > 0 || backGate)) { return false; }   // Gasse
		if (std::abs(q.x) <= 1 && (q.y >= hy - 1 || (backGate && q.y <= -hy + 1))) { return false; }   // vor den Toren
		(void)nearWallOk;
		return true;
	};
	const int plPerMap = TILE_UNITS;   // Rasterkacheln -> Plan-Kacheln
	auto planSize = [&](STRUCTURE_STATS *st) {
		const Vector2i sz = st->size(0);
		return Vector2i(std::max(1, (sz.x * plPerMap + DIST_TILE - 1) / DIST_TILE), std::max(1, (sz.y * plPerMap + DIST_TILE - 1) / DIST_TILE));
	};
	// Rechteck (Weltlage, Plan-Kacheln) moeglichst nahe am Wunschpunkt (lokal) suchen; gibt die linke obere Ecke zurueck
	auto findRect = [&](Vector2i sz, Vector2i wantLocal, Vector2i &tl) {
		const Vector2i want = W(wantLocal.x, wantLocal.y);
		int best = 1 << 30;
		for (int y = ct.y - G; y <= ct.y + G; ++y)
		{
			for (int x = ct.x - G; x <= ct.x + G; ++x)
			{
				bool okR = true;
				for (int yy = y; yy < y + sz.y && okR; ++yy) { for (int xx = x; xx < x + sz.x && okR; ++xx) { okR = freeCell(Vector2i(xx, yy), false); } }
				if (!okR) { continue; }
				const int cx2 = 2 * x + sz.x - 1 - 2 * want.x, cy2 = 2 * y + sz.y - 1 - 2 * want.y;
				const int score = cx2 * cx2 + cy2 * cy2;
				if (score < best) { best = score; tl = Vector2i(x, y); }
			}
		}
		return best < (1 << 30);
	};
	auto occupy = [&](const Vector2i &tl, const Vector2i &sz) { for (int y = tl.y; y < tl.y + sz.y; ++y) { for (int x = tl.x; x < tl.x + sz.x; ++x) { used.insert({ x, y }); } } };
	auto rectWorld = [&](const Vector2i &tl, const Vector2i &sz) { return Vector2i(tl.x * DIST_TILE + sz.x * DIST_TILE / 2, tl.y * DIST_TILE + sz.y * DIST_TILE / 2); };
	auto place = [&](STRUCTURE_STATS *st, Vector2i want) -> bool {
		if (st == nullptr) { return false; }
		const Vector2i sz = planSize(st);
		Vector2i tl;
		if (!findRect(sz, want, tl)) { return false; }
		occupy(tl, sz);
		return putAtWorld(st, rectWorld(tl, sz), 0, player);
	};
	// Hauptquartier zuerst (die Karte braucht es als Mitte)
	place(structByName({"A0CommandCentre", "A0CommandCentreNP", "A0CommandCentreCO", "A0CommandCentreNE"}), Vector2i(-2, 0));
	// Landezone (3x3 Rasterkacheln) mit Flugleitturm daneben - vorn, seitlich der Gasse
	{
		const int lzN = std::max(1, (3 * TILE_UNITS + DIST_TILE - 1) / DIST_TILE);
		Vector2i tl;
		const int side = chance(50) ? 1 : -1;
		if (findRect(Vector2i(lzN, lzN), Vector2i(side * (hx - 3), hy - 3), tl) || findRect(Vector2i(lzN, lzN), Vector2i(-side * (hx - 3), hy - 3), tl))
		{
			const Vector2i g = map_coord(rectWorld(tl, Vector2i(lzN, lzN)));
			if (paintLandingZone(g.x, g.y))
			{
				occupy(tl, Vector2i(lzN, lzN));
				debug(LOG_INFO, "Eroberungskarte: Landezone bei (%d, %d)", g.x, g.y);
				if (own && player == selectedPlayer) { setNoGoArea(static_cast<uint16_t>(g.x - 1), static_cast<uint16_t>(g.y - 1), static_cast<uint16_t>(g.x + 1), static_cast<uint16_t>(g.y + 1), 0); }
				const Vector2i lzL = localOf(tl);
				place(structByName({"A0BaBaATC"}), lzL + Vector2i(side * 2, -2));
			}
		}
	}
	// Bauwerk der Basenart im Innenhof (Siedlung: eigener Ort draussen, wie bisher)
	if (!isHQ && kind != BK_BASE && kind != BK_TOWN)
	{
		std::vector<KindPiece> pieces;
		if (kind == BK_LAB)   // (05.12. "bei einer Forschungsbasis ein Forschungszentrum")
		{
			if (STRUCTURE_STATS *lab = structByName({"A0ResearchFacility-Orig", "A0ResearchFacility"})) { pieces.push_back({ lab, 0, 0, 0 }); }
		}
		else if (kind == BK_FIRE)   // Geschuetzgruben ohne eigene Mauer
		{
			STRUCTURE_STATS *gun = tech >= 3 ? structByName({"Emplacement-HvART-pit", "Emplacement-MdART-pit", "Emplacement-Rocket06-IDF", "Emplacement-MortarPit01"})
			                                 : (tech == 2 ? structByName({"Emplacement-Rocket06-IDF", "Emplacement-MortarPit01"}) : structByName({"Emplacement-MortarPit01"}));
			if (gun != nullptr) { for (int k = 0; k < 4; ++k) { pieces.push_back({ gun, (k % 2) * gun->size(0).x, (k / 2) * gun->size(0).y, 0 }); } }
		}
		else if (kind == BK_NUKE)   // Silo ohne eigenen Betonring
		{
			if (STRUCTURE_STATS *silo = structByName({"A0NukeSilo", "A0RocketSilo"})) { pieces.push_back({ silo, 0, 0, 0 }); }
		}
		else { pieces = kindPieces(kind, tech, owner); }
		if (!pieces.empty())
		{
			int bx0 = 1 << 20, by0 = 1 << 20, bx1 = -(1 << 20), by1 = -(1 << 20);
			for (const KindPiece &p : pieces)
			{
				const Vector2i sz = p.st->size(p.dir);
				bx0 = std::min(bx0, p.dx); by0 = std::min(by0, p.dy); bx1 = std::max(bx1, p.dx + sz.x - 1); by1 = std::max(by1, p.dy + sz.y - 1);
			}
			const Vector2i szPl(std::max(1, ((bx1 - bx0 + 1) * TILE_UNITS + DIST_TILE - 1) / DIST_TILE), std::max(1, ((by1 - by0 + 1) * TILE_UNITS + DIST_TILE - 1) / DIST_TILE));
			Vector2i tl;
			if (findRect(szPl, Vector2i(chance(50) ? hx - 3 : -(hx - 3), -(hy - 3)), tl))
			{
				occupy(tl, szPl);
				const int mx = tl.x * DIST_TILE / TILE_UNITS, my = tl.y * DIST_TILE / TILE_UNITS;
				for (const KindPiece &p : pieces) { putStruct(p.st, mx + p.dx - bx0, my + p.dy - by0, p.dir, player); }
				if (kind == BK_LAB && tech >= 2) { if (STRUCTURE_STATS *m = structByName({"A0ResearchModule1-Orig", "A0ResearchModule1"})) { putStruct(m, mx, my, 0, player); } }
				s_kindDone[player] = true;
			}
		}
	}
	// Projekt-Kraftwerk (ohne Modul, helles Betongrau und Rot) mit Umspannwerk; Fabrik bei Haupt- und Grundbasis; Baracken bei der Hauptbasis
	const int ps = chance(50) ? 1 : -1;
	place(structByName({"A0PowerGenerator-Orig", "A0PowerGenerator"}), Vector2i(ps * (hx - 3), 0));
	place(structByName({"A0Substation"}), Vector2i(ps * (hx - 2), 2));
	if (isHQ || kind == BK_BASE) { place(structByName({"A0LightFactory", "A0BaBaFactory"}), Vector2i(-ps * (hx - 3), 1)); }
	if (isHQ) { place(structByName({"A0CryoFarm", "A0CyborgFactory"}), Vector2i(-ps * (hx - 3), -(hy - 3))); }
	for (const Vector2i &pl : { Vector2i(2, 2), Vector2i(-2, -2), Vector2i(ps * (hx - 2), -(hy - 2)) }) { place(structByName({"A0PowerPole"}), pl); }
	// Scheinwerfertuerme in den Ecken, ein Sensorturm (die Sensorbasis hat ihren grossen Radarturm)
	STRUCTURE_STATS *lightS = structByName({"A0BaBaSearchlight"});
	const Vector2i corners[4] = { Vector2i(-(hx - 1), hy - 1), Vector2i(hx - 1, -(hy - 1)), Vector2i(hx - 1, hy - 1), Vector2i(-(hx - 1), -(hy - 1)) };
	for (int k = 0; k < (isHQ ? 4 : 2); ++k) { place(lightS, corners[k]); }
	if (kind != BK_SENSOR) { place(structByName({"Sys-SensoTower02", "Sys-SensoTower01"}), corners[isHQ ? 0 : 2] + Vector2i(corners[isHQ ? 0 : 2].x > 0 ? -1 : 1, 0)); }
	bMultiMessages = oldMulti;
	debug(LOG_INFO, "Eroberungskarte: Stuetzpunkt erzeugt (Spieler %u, %s, Basenart %d, Mauer %dx%d, Knick/Nischen zufaellig, Basenart innen %d)",
	      player, isHQ ? "Hauptbasis" : "Basis", kind, 2 * hx + 1, 2 * hy + 1, s_kindDone[player] ? 1 : 0);
	return map_coord(c);
}

/// gibt die Mitte des Aufbaus zurueck (Kachel), (-1, -1) wenn kein Platz war
Vector2i placeBaseKind(int kind, int tech, unsigned player, int owner = 1)
{
	if (player >= MAX_PLAYERS) { return Vector2i(-1, -1); }
	Vector2i c(-1, -1);
	for (const STRUCTURE *st : gameWorld.objects.structures[player])
	{
		if (st != nullptr && !st->died && st->pStructureType->type == REF_HQ) { c = map_coord(st->pos.xy()); break; }
	}
	if (c.x < 0) { return Vector2i(-1, -1); }
	if (s_kindDone[player]) { return c; }   // (05.12.) steht schon im Innenhof des erzeugten Stuetzpunkts
	const std::vector<KindPiece> pieces = kindPieces(kind, tech, owner);
	if (pieces.empty()) { return Vector2i(-1, -1); }
	// Umriss aller Teile (Rasterkacheln relativ zur Mitte)
	int bx0 = 1 << 20, by0 = 1 << 20, bx1 = -(1 << 20), by1 = -(1 << 20);
	for (const KindPiece &p : pieces)
	{
		const Vector2i sz = p.st->size(p.dir);
		bx0 = std::min(bx0, p.dx); by0 = std::min(by0, p.dy);
		bx1 = std::max(bx1, p.dx + sz.x - 1); by1 = std::max(by1, p.dy + sz.y - 1);
	}
	Vector2i at(-1, -1);
	const int R = (kind == BK_FIRE || kind == BK_TOWN || kind == BK_NUKE) ? 3 : 2;
	for (int ring = R + 5; ring <= 24 && at.x < 0; ring += 2)
	{
		for (int k = 0; k < 16 && at.x < 0; ++k)
		{
			const float ang = 6.2831853f * static_cast<float>(k) / 16.f;
			const int cx = c.x + static_cast<int>(std::lround(std::cos(ang) * ring)), cy = c.y + static_cast<int>(std::lround(std::sin(ang) * ring));
			if (areaFree(cx - R - 1, cy - R - 1, cx + R, cy + R)) { at = Vector2i(cx, cy); }
		}
	}
	if (at.x < 0) { debug(LOG_INFO, "Eroberungskarte: kein Platz fuer die Basenart %d", kind); return Vector2i(-1, -1); }
	const bool oldMulti = bMultiMessages;
	bMultiMessages = false;
	for (const KindPiece &p : pieces) { putStruct(p.st, at.x + p.dx, at.y + p.dy, p.dir, player); }
	bMultiMessages = oldMulti;
	debug(LOG_INFO, "Eroberungskarte: Basenart %d (Technik %d) fuer Spieler %u bei (%d, %d) aufgebaut", kind, tech, player, at.x, at.y);
	return at;
}

} // namespace

/// (05.12. M4) Platz der Gebietskarte in der linken Leiste (unter dem Lagebild); ok = false, wenn kein Platz ist
struct MiniRect { bool ok = false; float x0 = 0, y0 = 0, x1 = 0, y1 = 0, mx0 = 0, my0 = 0, mx1 = 0, my1 = 0; };
MiniRect miniRect(const Layout &l)
{
	MiniRect r;
	const float x0 = 10.f, x1 = (l.screens >= 2) ? 10.f + 340.f : std::min(l.fx - 10.f, 10.f + 340.f);   // (07.12.) eigener Platz bei 2/4 Bildschirmen
	if (x1 - x0 < 150.f || s_regions.size() < 2) { return r; }
	const float by0 = static_cast<float>(l.barH) + 10.f;
	const float by1 = std::min(by0 + (x1 - x0) * 0.92f, static_cast<float>(l.H - l.barH) - 10.f);
	const float title = static_cast<float>(iV_GetTextLineSize(font_small)) + 6.f;
	const float mw = (x1 - x0) - 12.f, mh = mw * (s_mini.lat1 - s_mini.lat0) / std::max(1.f, s_mini.lon1 - s_mini.lon0);
	r.x0 = x0; r.x1 = x1; r.y0 = by1 + 8.f; r.y1 = r.y0 + title + mh + title + 10.f;
	if (r.y1 > static_cast<float>(l.H - l.barH) - 6.f) { return r; }
	r.mx0 = x0 + 6.f; r.mx1 = r.mx0 + mw; r.my0 = r.y0 + title; r.my1 = r.my0 + mh;
	r.ok = true;
	const Vector2f d = uiPlace(l, UIP_MINI, r.x0, r.y0, r.x1, r.y1);   // (07.12.) ziehbar / eigener Platz
	r.x0 += d.x; r.x1 += d.x; r.mx0 += d.x; r.mx1 += d.x;
	r.y0 += d.y; r.y1 += d.y; r.my0 += d.y; r.my1 += d.y;
	return r;
}

/// Region unter dem Punkt (Gebietskarte), sonst -1
int miniRegionAt(const MiniRect &r, int x, int y)
{
	if (!r.ok || x < r.mx0 || x >= r.mx1 || y < r.my0 || y >= r.my1) { return -1; }
	const float lon = s_mini.lon0 + (static_cast<float>(x) - r.mx0) / (r.mx1 - r.mx0) * (s_mini.lon1 - s_mini.lon0);
	const float lat = s_mini.lat1 - (static_cast<float>(y) - r.my0) / (r.my1 - r.my0) * (s_mini.lat1 - s_mini.lat0);
	for (size_t k = 0; k < s_regions.size(); ++k)
	{
		const RegionInfo &R = s_regions[k];
		if (lon >= R.lon0 && lon < R.lon1 && lat >= R.lat0 && lat < R.lat1) { return static_cast<int>(k); }
	}
	return -1;
}

// (07.12.) Tunnelnetz in der Untergrund-Ansicht: offene Abschnitte bernsteinfarben leuchtend, verschuettete grau gestrichelt mit Kreuz,
// Scavenger-Sperren rot, Freigraben gestrichelt mit Fortschritt; Zugaenge als kleine Schaechte, Tiefenbasen als grosse Symbole
struct TunnelMark { float x0, y0, x1, y1; int tunnel; };
std::vector<TunnelMark> s_tunnelMarks;
BtnRect s_deepBtn{0, 0, 0, 0};
bool s_deepBtnValid = false;
Vector2f sectorCentreXY(const Layout &l, int idx)
{
	float x0, y0, x1, y1; sectorRect(l, idx, x0, y0, x1, y1);
	return Vector2f((x0 + x1) * 0.5f, (y0 + y1) * 0.5f);
}
void drawTunnels(const Layout &l, int mxp, int myp, int sel)
{
	s_tunnelMarks.clear();
	s_deepBtnValid = false;
	std::vector<glm::ivec4> open, dig, coll, scav;
	auto dashed = [](std::vector<glm::ivec4> &out, Vector2f a, Vector2f b, float on, float off) {
		const Vector2f d = b - a;
		const float len = glm::length(d);
		if (len < 1.f) { return; }
		const Vector2f u = d / len;
		for (float t = 0.f; t < len; t += on + off)
		{
			const Vector2f p0 = a + u * t, p1 = a + u * std::min(len, t + on);
			out.emplace_back(static_cast<int>(p0.x), static_cast<int>(p0.y), static_cast<int>(p1.x), static_cast<int>(p1.y));
		}
	};
	for (size_t i = 0; i < s_tunnels.size(); ++i)
	{
		const Tunnel &t = s_tunnels[i];
		const Vector2f a = sectorCentreXY(l, t.a), b = sectorCentreXY(l, t.b), m = (a + b) * 0.5f;
		if (t.state == TUN_OPEN) { open.emplace_back(static_cast<int>(a.x), static_cast<int>(a.y), static_cast<int>(b.x), static_cast<int>(b.y)); continue; }
		if (t.state == TUN_DIGGING) { dashed(dig, a, b, 9.f, 5.f); }
		else if (t.state == TUN_COLLAPSED) { dashed(coll, a, b, 6.f, 6.f); }
		else { scav.emplace_back(static_cast<int>(a.x), static_cast<int>(a.y), static_cast<int>(b.x), static_cast<int>(b.y)); }
		s_tunnelMarks.push_back({m.x - 9.f, m.y - 9.f, m.x + 9.f, m.y + 9.f, static_cast<int>(i)});
	}
	neonLines(open, rgba(240, 175, 70, 225));
	neonLines(dig, rgba(240, 210, 120, 200));
	iV_Lines(coll, rgba(150, 150, 150, 210));
	neonLines(scav, rgba(255, 70, 50, 220));
	for (const TunnelMark &mk : s_tunnelMarks)
	{
		const Tunnel &t = s_tunnels[static_cast<size_t>(mk.tunnel)];
		const bool over = mxp >= mk.x0 && mxp < mk.x1 && myp >= mk.y0 && myp < mk.y1;
		if (t.state == TUN_COLLAPSED)
		{
			// durchgestrichener Marker: eingestuerzt - Klick: freigraben
			pie_DrawRoundedBox(mk.x0, mk.y0, mk.x1, mk.y1, over ? rgba(70, 70, 70, 240) : rgba(30, 30, 30, 230), 3.f, rgba(200, 200, 200, 230), 1.f);
			std::vector<glm::ivec4> x{{static_cast<int>(mk.x0 + 4), static_cast<int>(mk.y0 + 4), static_cast<int>(mk.x1 - 4), static_cast<int>(mk.y1 - 4)},
			                          {static_cast<int>(mk.x1 - 4), static_cast<int>(mk.y0 + 4), static_cast<int>(mk.x0 + 4), static_cast<int>(mk.y1 - 4)}};
			iV_Lines(x, rgba(255, 120, 90, 255));
		}
		else if (t.state == TUN_SCAV)
		{
			pie_DrawRoundedBox(mk.x0, mk.y0, mk.x1, mk.y1, over ? rgba(140, 30, 20, 245) : rgba(90, 16, 12, 235), 3.f, rgba(255, 110, 80, 240), 1.f);
			pie_UniTransBoxFill(mk.x0 + 6.f, mk.y0 + 5.f, mk.x1 - 6.f, mk.y1 - 5.f, rgba(255, 220, 60, 230));
		}
		else
		{
			const float f = std::clamp(1.f - static_cast<float>((t.until - s_c.day) / std::max(DIG_DAYS, 0.01)), 0.f, 1.f);
			pie_DrawRoundedBox(mk.x0, mk.y0, mk.x1, mk.y1, rgba(40, 34, 20, 235), 3.f, rgba(240, 210, 120, 230), 1.f);
			pie_UniTransBoxFill(mk.x0 + 3.f, mk.y1 - 6.f, mk.x0 + 3.f + (mk.x1 - mk.x0 - 6.f) * f, mk.y1 - 3.f, rgba(240, 210, 120, 255));
		}
	}
	for (int n : s_tunnelNodes)
	{
		const Vector2f c = sectorCentreXY(l, n);
		const DeepBase *d = deepAt(n);
		if (d != nullptr)
		{
			const bool ready = d->ready <= s_c.day;
			pie_DrawRoundedBox(c.x - 9.f, c.y - 9.f, c.x + 9.f, c.y + 9.f, ready ? rgba(10, 60, 70, 245) : rgba(30, 40, 44, 235), 4.f, rgba(90, 230, 255, ready ? 255 : 150), 2.f);
			pie_UniTransBoxFill(c.x - 3.f, c.y - 6.f, c.x + 3.f, c.y + 6.f, rgba(90, 230, 255, ready ? 255 : 140));
		}
		else
		{
			pie_DrawRoundedBox(c.x - 4.f, c.y - 4.f, c.x + 4.f, c.y + 4.f, rgba(20, 16, 8, 235), 2.f, rgba(240, 175, 70, 230), 1.f);
		}
	}
	// Knopf "Tiefenbasis bauen" am gewaehlten eigenen Sektor mit Basis und Tunnelzugang
	if (sel >= 0 && isTunnelNode(sel) && deepAt(sel) == nullptr && s_d.sectors[static_cast<size_t>(sel)].owner == 1 && s_d.sectors[static_cast<size_t>(sel)].base)
	{
		const Vector2f c = sectorCentreXY(l, sel);
		static WzText label;
		label.setText(WzString::fromUtf8(astringf(_("Build deep base (%d)"), DEEP_COST)), font_small);
		const float w = static_cast<float>(label.width()) + 16.f, h = static_cast<float>(iV_GetTextLineSize(font_small)) + 8.f;
		s_deepBtn = {c.x + 14.f, c.y - h / 2.f, c.x + 14.f + w, c.y + h / 2.f};
		s_deepBtnValid = true;
		const bool over = inBtn(s_deepBtn, mxp, myp);
		pie_DrawRoundedBox(s_deepBtn.x0, s_deepBtn.y0, s_deepBtn.x1, s_deepBtn.y1, over ? rgba(20, 90, 100, 245) : rgba(10, 40, 46, 240), 3.f, rgba(90, 230, 255, 240), 1.f);
		label.render(s_deepBtn.x0 + 8.f, s_deepBtn.y1 - 5.f, rgba(200, 245, 255, 255));
	}
}

// (11.12.) Strassennetz auf der Karte: dunkles Band mit hellen Raendern und gelbem Mittelstreifen; im Bau gestrichelt mit Fortschritt.
// Am gewaehlten eigenen Sektor der Knopf "Build road" (dann den Nachbarsektor anklicken); im Baumodus leuchten die moeglichen Nachbarn.
BtnRect s_roadBtn{0, 0, 0, 0};
bool s_roadBtnValid = false;
bool roadTargetOk(int from, int to)
{
	if (from < 0 || to < 0 || from == to) { return false; }
	const Sector &a = s_d.sectors[static_cast<size_t>(from)], &b = s_d.sectors[static_cast<size_t>(to)];
	return std::abs(a.c - b.c) <= 1 && std::abs(a.r - b.r) <= 1 && a.owner == 1 && b.owner == 1 && b.land >= 0.15f && roadBetween(from, to) == nullptr;
}
void drawRoads(const Layout &l, int mxp, int myp, int sel)
{
	s_roadBtnValid = false;
	std::vector<glm::ivec4> band, edge, mid, building;
	for (const Road &r : s_roads)
	{
		const Vector2f a = sectorCentreXY(l, r.a), b = sectorCentreXY(l, r.b);
		const Vector2f d = b - a;
		const float len = glm::length(d);
		if (len < 2.f) { continue; }
		const Vector2f u = d / len, n(-u.y, u.x);
		if (r.ready > s_c.day)
		{
			// im Bau: gestrichelt, Fortschritt als durchgezogener Anfang
			const float f = std::clamp(1.f - static_cast<float>((r.ready - s_c.day) / ROAD_DAYS), 0.f, 1.f);
			for (float t = 0.f; t < len; t += 10.f)
			{
				const Vector2f p0 = a + u * t, p1 = a + u * std::min(len, t + (t < len * f ? 10.f : 5.f));
				building.emplace_back(static_cast<int>(p0.x), static_cast<int>(p0.y), static_cast<int>(p1.x), static_cast<int>(p1.y));
			}
			continue;
		}
		for (int k = -4; k <= 4; ++k)
		{
			const Vector2f o = n * static_cast<float>(k);
			(std::abs(k) == 4 ? edge : band).emplace_back(static_cast<int>(a.x + o.x), static_cast<int>(a.y + o.y), static_cast<int>(b.x + o.x), static_cast<int>(b.y + o.y));
		}
		for (float t = 6.f; t + 5.f < len - 4.f; t += 11.f)
		{
			const Vector2f p0 = a + u * t, p1 = a + u * (t + 5.f);
			mid.emplace_back(static_cast<int>(p0.x), static_cast<int>(p0.y), static_cast<int>(p1.x), static_cast<int>(p1.y));
		}
	}
	iV_Lines(band, rgba(46, 46, 50, 235));
	iV_Lines(edge, rgba(170, 170, 160, 200));
	iV_Lines(mid, rgba(250, 214, 70, 240));
	iV_Lines(building, rgba(230, 210, 150, 220));
	if (sel < 0 || sel >= static_cast<int>(s_d.sectors.size()) || s_d.sectors[static_cast<size_t>(sel)].owner != 1) { s_roadMode = false; return; }
	// moegliche Nachbarn
	bool any = false;
	const Sector &ss = s_d.sectors[static_cast<size_t>(sel)];
	for (size_t i = 0; i < s_d.sectors.size(); ++i)
	{
		const Sector &q = s_d.sectors[i];
		if (std::abs(q.c - ss.c) > 1 || std::abs(q.r - ss.r) > 1 || !roadTargetOk(sel, static_cast<int>(i))) { continue; }
		any = true;
		if (s_roadMode)
		{
			const Vector2f c = sectorCentreXY(l, static_cast<int>(i));
			const float pulse_ = 0.6f + 0.4f * std::sin(static_cast<float>(realTime % 1000) / 1000.f * 6.2831853f);
			pie_DrawRoundedBox(c.x - 7.f, c.y - 7.f, c.x + 7.f, c.y + 7.f, rgba(60, 50, 10, static_cast<uint8_t>(160 * pulse_)), 3.f, rgba(250, 214, 70, 240), 2.f);
		}
	}
	if (!any) { s_roadMode = false; return; }
	const Vector2f c = sectorCentreXY(l, sel);
	static WzText label;
	label.setText(WzString::fromUtf8(s_roadMode ? std::string(_("Click a neighbouring own sector")) : astringf(_("Build road (%d)"), ROAD_COST)), font_small);
	const float w = static_cast<float>(label.width()) + 16.f, h = static_cast<float>(iV_GetTextLineSize(font_small)) + 8.f;
	s_roadBtn = {c.x + 14.f, c.y + 12.f, c.x + 14.f + w, c.y + 12.f + h};
	s_roadBtnValid = true;
	const bool over = inBtn(s_roadBtn, mxp, myp);
	pie_DrawRoundedBox(s_roadBtn.x0, s_roadBtn.y0, s_roadBtn.x1, s_roadBtn.y1, over || s_roadMode ? rgba(90, 76, 20, 245) : rgba(44, 38, 12, 240), 3.f, rgba(250, 214, 70, 240), 1.f);
	label.render(s_roadBtn.x0 + 8.f, s_roadBtn.y1 - 5.f, rgba(255, 240, 190, 255));
}

void drawRegionMap(const Layout &l, int mxp, int myp)
{
	const MiniRect r = miniRect(l);
	if (!r.ok) { return; }
	if (!s_mini.tried)
	{
		s_mini.tried = true;
		if (!s_mini.image.empty() && PHYSFS_exists(s_mini.image.c_str())) { s_mini.tex = gfx_api::context::get().loadTextureFromFile(s_mini.image.c_str(), gfx_api::texture_type::user_interface, -1, -1, true); }
	}
	static WzText title, name;
	uiDrawFrame(UIP_MINI, r.x0, r.y0, r.x1, r.y1, mxp, myp);   // (07.12.) ziehbarer Rahmen
	pie_DrawRoundedBox(r.x0, r.y0, r.x1, r.y1, rgba(2, 12, 6, 238), 4.f, rgba(70, 200, 100, 190), 1.5f);
	title.setText(_("Regions"), font_small);
	title.render(r.x0 + 8.f, r.y0 + static_cast<float>(iV_GetTextLineSize(font_small)) * 0.85f, rgba(110, 255, 130, 255));
	if (s_mini.tex != nullptr) { iV_DrawImageAnisotropic(*s_mini.tex, Vector2i(static_cast<int>(r.mx0), static_cast<int>(r.my0)), Vector2f(0.f, 0.f), Vector2f(r.mx1 - r.mx0, r.my1 - r.my0), 0.f, rgba(255, 255, 255, 255)); }
	else { pie_UniTransBoxFill(r.mx0, r.my0, r.mx1, r.my1, rgba(30, 60, 60, 255)); }
	const int hov = miniRegionAt(r, mxp, myp);
	auto toX = [&](float lon) { return r.mx0 + (lon - s_mini.lon0) / (s_mini.lon1 - s_mini.lon0) * (r.mx1 - r.mx0); };
	auto toY = [&](float lat) { return r.my0 + (s_mini.lat1 - lat) / (s_mini.lat1 - s_mini.lat0) * (r.my1 - r.my0); };
	for (size_t k = 0; k < s_regions.size(); ++k)
	{
		const RegionInfo &R = s_regions[k];
		const float a = toX(R.lon0), b = toX(R.lon1), c = toY(R.lat1), d = toY(R.lat0);
		const bool cur = static_cast<int>(k) == s_region, over = static_cast<int>(k) == hov;
		if (cur) { pie_UniTransBoxFill(a, c, b, d, rgba(80, 255, 110, 60)); }
		else if (over) { pie_UniTransBoxFill(a, c, b, d, rgba(250, 236, 170, 50)); }
		const auto al = s_regionAlert.find(R.id);
		if (!cur && al != s_regionAlert.end() && s_c.day - al->second < 3.0 && (realTime / 300) % 2 == 0) { pie_UniTransBoxFill(a, c, b, d, rgba(255, 60, 40, 70)); }   // (N4) dort ist etwas passiert
		const PIELIGHT lc = cur ? rgba(110, 255, 130, 255) : (over ? rgba(250, 236, 170, 255) : rgba(200, 220, 200, 150));
		iV_Lines({glm::ivec4(static_cast<int>(a), static_cast<int>(c), static_cast<int>(b), static_cast<int>(c)), glm::ivec4(static_cast<int>(b), static_cast<int>(c), static_cast<int>(b), static_cast<int>(d)),
		          glm::ivec4(static_cast<int>(b), static_cast<int>(d), static_cast<int>(a), static_cast<int>(d)), glm::ivec4(static_cast<int>(a), static_cast<int>(d), static_cast<int>(a), static_cast<int>(c))}, lc);
	}
	// Verbaende im Durchzug als blinkende Punkte am Ziel
	if ((realTime / 400) % 2 == 0)
	{
		for (const Transit &t : s_transit)
		{
			for (size_t k = 0; k < s_regions.size(); ++k)
			{
				if (s_regions[k].id != t.region) { continue; }
				const RegionLite &rl = regionLite(static_cast<int>(k));
				if (t.sector < 0 || t.sector >= static_cast<int>(rl.sec.size())) { continue; }
				const float px = toX(rl.sec[static_cast<size_t>(t.sector)].lon), py = toY(rl.sec[static_cast<size_t>(t.sector)].lat);
				pie_UniTransBoxFill(px - 2.f, py - 2.f, px + 2.f, py + 2.f, rgba(80, 255, 110, 255));
			}
		}
	}
	std::string label = s_regions[static_cast<size_t>(hov >= 0 ? hov : s_region)].title;
	if (hov >= 0 && hov != s_region) { label = astringf(s_selArmy >= 0 ? _("Click: send the strike force to %s") : _("Click: show %s"), label.c_str()); }
	name.setText(WzString::fromUtf8(label), font_small);
	name.render(r.x0 + 8.f, r.y1 - 7.f, rgba(80, 200, 110, 255));
}

// (Wunsch 05.12. 01:11 M1 "Mayday-Missionsbesprechung ... gruenes Gelaendegitternetz ... im Conquest-Modus am linken Rand oben ...
// Einheitensymbole je nach Besetzung des Feldes"): Lagebild des Sektors - Besatzung, Anlagen, Verbaende, Anmarsch, Oel, Beschuss
namespace
{
void drawBriefing(const Layout &l, int idx)
{
	if (idx < 0 || idx >= static_cast<int>(s_d.sectors.size())) { return; }
	const float x0 = 10.f, x1 = (l.screens >= 2) ? 10.f + 340.f : std::min(l.fx - 10.f, 10.f + 340.f);   // (05.12. M4) feste Breite der linken Leiste (die Karte kann darunter liegen); (07.12.) bei 2/4 Bildschirmen immer
	if (x1 - x0 < 150.f) { return; }
	const float y0 = static_cast<float>(l.barH) + 10.f;
	const float y1 = std::min(y0 + (x1 - x0) * 0.92f, static_cast<float>(l.H - l.barH) - 10.f);
	const Sector &s = s_d.sectors[static_cast<size_t>(idx)];
	using namespace modcqbrief;
	View v;
	v.sector = idx; v.col = s.c; v.row = s.r; v.terrain = s.terrain; v.land = s.land;
	v.title = s.name;
	v.subtitle = s.land < 0.15f ? std::string(_("Open sea")) : astringf("%s  -  %s", gettext(s.terrain.c_str()), ownerName(s.owner).c_str());
	auto ownerCol = [](int o) { return (o >= 0 && o < static_cast<int>(s_d.owners.size())) ? s_d.owners[static_cast<size_t>(o)].colour : WZCOL_WHITE; };
	const bool mine = s.owner == 1;
	const bool known = mine || seenBy(1, idx) || nextTo(idx, 1);
	auto add = [&](Glyph g, Frame f, PIELIGHT c, bool inst) -> Symbol & {
		Symbol y; y.glyph = g; y.frame = f; y.colour = c; y.installation = inst;
		v.symbols.push_back(y);
		return v.symbols.back();
	};
	// Anlagen: Hauptquartier, Basis (je Art)
	for (int o = 1; o < 6; ++o)
	{
		if (s_d.hq[o] == idx && s.owner == o) { Symbol &y = add(G_HQ, o == 1 ? F_FRIEND : F_HOSTILE, ownerCol(o), true); y.unconfirmed = o != 1 && !known; }
	}
	if (s.base && s.owner == s.baseOwner && (mine || enemyBaseVisible(idx)))
	{
		static const Glyph KG[BK_COUNT] = {G_BASE, G_SENSOR, G_FIRE, G_AIRBASE, G_TOWN, G_NUKE, G_SAT, G_LAB, G_PORT};
		const Glyph kg = (s.kind == BK_TOWN && s.townLv > 0) ? G_CITY : KG[std::clamp(s.kind, 0, BK_COUNT - 1)];
		Symbol &y = add(kg, s.baseOwner == 1 ? F_FRIEND : F_HOSTILE, ownerCol(s.baseOwner), true);
		y.unconfirmed = s.baseReady > s_c.day;   // noch im Bau
	}
	// Besatzung feindlicher Sektoren: Scavenger-Banden bzw. Garnison der Fraktion (nicht aufgeklaert: gestrichelt, unbekannt)
	if (s.land >= 0.15f && !mine && s.owner > 0)
	{
		const PIELIGHT c = ownerCol(s.owner);
		if (!known) { Symbol &y = add(G_UNKNOWN, F_HOSTILE, c, false); y.unconfirmed = true; }
		else if (s.owner == 3) { add(G_INF, F_HOSTILE, c, false).echelon = 1; add(G_ARMOUR, F_HOSTILE, c, false).echelon = 1; }
		else
		{
			const int sh = std::clamp(100 - s.shelled, 20, 100);
			Symbol &a = add(G_INF, F_HOSTILE, c, false); a.echelon = 2; a.strength = sh;
			Symbol &b = add(G_ARMOUR, F_HOSTILE, c, false); b.echelon = 2; b.strength = sh;
			if (s.base) { Symbol &d = add(G_ARTY, F_HOSTILE, c, false); d.echelon = 1; d.strength = sh; }
		}
	}
	// eigene Verbaende: im Sektor, auf dem Weg hierher (am Rand mit Pfeil nach innen), abmarschierend (Pfeil nach aussen)
	static const Glyph AG[AT_COUNT] = {G_INF, G_ARMOUR, G_ARTY, G_AA, G_MIXED, G_AIR};
	const PIELIGHT pc = ownerCol(1);
	for (const Army &a : s_armies)
	{
		const bool here = a.sector == idx, coming = a.target == idx && a.sector != idx;
		if (!here && !coming) { continue; }
		Symbol &y = add(AG[std::clamp(a.type, 0, AT_COUNT - 1)], F_FRIEND, pc, false);
		y.echelon = std::clamp(a.size, 1, 4); y.strength = a.strength;
		const int other = coming ? a.sector : a.target;
		if (other >= 0 && other < static_cast<int>(s_d.sectors.size()) && (coming || a.target >= 0))
		{
			const Sector &q = s_d.sectors[static_cast<size_t>(other)];
			y.edgeDx = static_cast<float>(q.c - s.c); y.edgeDy = static_cast<float>(q.r - s.r);
			y.outward = here;
			if (y.edgeDx == 0.f && y.edgeDy == 0.f) { y.edgeDy = 1.f; }
		}
	}
	// feindliche Verbaende im Anmarsch
	for (const EnemyArmy &e : s_enemy)
	{
		if (e.target != idx) { continue; }
		Symbol &y = add(G_ARMOUR, F_HOSTILE, ownerCol(e.owner), false);
		y.echelon = std::clamp(e.size, 1, 4); y.strength = e.strength;
		if (e.from >= 0 && e.from < static_cast<int>(s_d.sectors.size()))
		{
			const Sector &q = s_d.sectors[static_cast<size_t>(e.from)];
			y.edgeDx = static_cast<float>(q.c - s.c); y.edgeDy = static_cast<float>(q.r - s.r);
		}
		if (y.edgeDx == 0.f && y.edgeDy == 0.f) { y.edgeDy = -1.f; }
	}
	// Sondermission
	if (s_special.sector == idx && s_special.until > s_c.day)
	{
		static const Glyph SG[SP_COUNT] = {G_RESCUE, G_CONVOY, G_PILOT};
		add(SG[std::clamp(s_special.type, 0, SP_COUNT - 1)], F_FRIEND, rgba(250, 230, 90, 255), false);
	}
	// Oelfelder und Beschuss-Krater am Boden
	if (s.oil > 0 && s.land >= 0.15f) { add(G_OIL, F_NONE, rgba(250, 200, 80, 255), false).count = s.oil; }
	if (s.shelled > 0) { add(G_CRATER, F_NONE, rgba(255, 140, 60, 255), false).count = std::clamp(1 + s.shelled / 20, 1, 4); }
	draw(x0, y0, x1, y1, v);
}
}

namespace modconquestui
{
void shutdown()
{
	freeTextures();
	modcqbrief::shutdown();
	modcqresearch::shutdown();
}
}

namespace modconquest
{
// (Konzept M6, Nutzer 05.12. 10:26 bestaetigt): Fraktionen in der Eroberung nur mit ihrer eigenen Ausruestung (Lore: New Paradigm = GDI -
// Raketen/Lenkwaffen plus normales Militaer; Kollektiv = Borg/Cybran - Laser, EMP; Nexus = Nod - Flammen, Brandwaffen, EMP, Nexus-Link).
// Maschinengewehre hat jede Fraktion (Infanterie, fruehe Technikstufen). Was die Forschung freischaltet, wird regelmaessig wieder gesperrt.
bool factionWeapon(int owner, const WEAPON_STATS &w)
{
	const std::string id = w.id.toUtf8();
	const auto has = [&](const char *t) { return id.find(t) != std::string::npos; };
	const WEAPON_SUBCLASS c = w.weaponSubClass;
	if (c == WSC_MGUN || c == WSC_COMMAND) { return true; }
	switch (owner)
	{
	case 2:   // New Paradigm
		return c == WSC_ROCKET || c == WSC_MISSILE || c == WSC_SLOWROCKET || c == WSC_SLOWMISSILE || c == WSC_CANNON || c == WSC_MORTARS ||
		       c == WSC_AAGUN || c == WSC_LAS_SAT || (c == WSC_BOMB && !has("Phosphor") && !has("Thermite") && !has("Plasmite"));
	case 4:   // Kollektiv
		return c == WSC_ENERGY || c == WSC_EMP;
	case 5:   // Nexus
		return c == WSC_FLAME || c == WSC_EMP || c == WSC_ELECTRONIC || c == WSC_AAGUN ||
		       has("Incend") || has("Inferno") || has("Plasmite") || has("Thermite") || has("Phosphor") || has("Napalm");
	default: return true;
	}
}

void stripFaction(unsigned player, int owner)
{
	if (player >= MAX_PLAYERS || !isFaction(owner)) { return; }
	int nw = 0, ns = 0;
	for (size_t i = 0; i < asWeaponStats.size(); ++i)
	{
		UBYTE &a = apCompLists[player][COMP_WEAPON][i];
		if (a == AVAILABLE && !factionWeapon(owner, asWeaponStats[i])) { a = UNAVAILABLE; ++nw; }
	}
	for (UDWORD i = 0; i < numStructureStats; ++i)
	{
		const STRUCTURE_STATS &st = asStructureStats[i];
		if (st.numWeaps == 0 || st.psWeapStat[0] == nullptr || apStructTypeLists[player][i] != AVAILABLE) { continue; }
		if (!factionWeapon(owner, *st.psWeapStat[0])) { apStructTypeLists[player][i] = UNAVAILABLE; ++ns; }
	}
	if (nw + ns > 0) { debug(LOG_INFO, "Feldzug: Fraktion %d (Spieler %u) - %d Waffen und %d Verteidigungen gesperrt", owner, player, nw, ns); }
}

// (Wunsch 06.12.) laufende Schlacht des Feldzugs (nicht Besichtigung/Forschung/Sondermission) - im Spielmenue gibt es dann "Waffenstillstand"
bool battleActive()
{
	return s_battle >= 0 && challengeActive && !s_inspect && !s_battleSpecial;
}

// Waffenstillstand: Unentschieden; Anteil des Spielers = Kraefteverhaeltnis (Trefferpunkte der Einheiten und Bauwerke) in diesem Moment
void declareDraw()
{
	if (!battleActive() || selectedPlayer >= MAX_PLAYERS) { return; }
	int64_t mine = 0, theirs = 0;
	for (unsigned p = 0; p < MAX_PLAYERS; ++p)
	{
		int64_t sum = 0;
		for (const DROID *d : gameWorld.objects.droids[p]) { if (d != nullptr && !d->died) { sum += d->body; } }
		for (const STRUCTURE *st : gameWorld.objects.structures[p]) { if (st != nullptr && !st->died) { sum += st->body / 2; } }
		if (p == selectedPlayer) { mine += sum; }
		else if (!aiCheckAlliances(p, selectedPlayer)) { theirs += sum; }
	}
	s_drawShare = mine + theirs > 0 ? static_cast<int>(mine * 100 / (mine + theirs)) : 50;
	s_result = 2;
}

bool consumeAutostart()
{
	const bool r = s_autostart && s_battle >= 0 && challengeActive;
	s_autostart = false;
	return r;
}

bool battleGreen()
{
	return s_battle >= 0 && s_green && challengeActive;
}

bool battleDesert()
{
	return s_battle >= 0 && s_desert && challengeActive;
}

void tick()
{
	if (s_battle < 0 || !challengeActive || selectedPlayer >= MAX_PLAYERS) { return; }
	// (Nutzer 04.12. 21:25) Forschung des Feldzugs eintragen, Fabriken nur mit den freien Entwuerfen; der Gegner forscht wie bisher nach
	// seiner Technikstufe (nur in einer frischen Schlacht - ein geladener Spielstand hat das schon)
	if (!s_gameApplied && gameTime > 100)
	{
		s_gameApplied = true;
		if (gameTime < 20000)
		{
			modcqunits::applyToGame(selectedPlayer);
			if (!s_inspect && s_battle < static_cast<int>(s_d.sectors.size()))
			{
				const Sector &q = s_d.sectors[static_cast<size_t>(s_battle)];
				const int opp = s_c.defend ? s_alertOwner : q.owner;
				modcqunits::applyTier(selectedPlayer == 0 ? 1u : 0u, isFaction(opp) ? techOf(opp) : 1);
			}
		}
	}
	// (M6) Fraktions-Ausruestung des Gegners: alle paar Sekunden nachziehen (seine Forschung schaltet weiter frei)
	if (s_gameApplied && !s_inspect && s_battle < static_cast<int>(s_d.sectors.size()) && gameTime >= s_stripAt)
	{
		s_stripAt = gameTime + 5000;
		const Sector &q = s_d.sectors[static_cast<size_t>(s_battle)];
		stripFaction(selectedPlayer == 0 ? 1u : 0u, s_c.defend ? s_alertOwner : q.owner);
	}
	// Startkasse der Schlacht = zugeteilte Energie (L4); danach laufend merken, was der Spieler hat (Rueckbuchung beim Verlassen)
	if (!s_powerSet && gameTime > 1500)
	{
		if (!s_inspect) { setPower(selectedPlayer, s_c.allot); }
		s_powerSet = true;
	}
	// (06.12.) Sudden Strike: der Spieler hat keine Basis - Startaufbau und Lastwagen entfernen, Startplatz als Sammelpunkt merken
	if (s_sudden && !s_suddenCleared && gameTime > 300)
	{
		s_suddenCleared = true;
		if (gameTime > 20000) { s_reinf.clear(); }   // geladener Spielstand: der Aufbau steht schon (nichts entfernen, kein Nachschub)
	}
	if (s_sudden && s_suddenCleared && s_suddenAt.x < 0 && gameTime > 300 && gameTime <= 20000)
	{
		for (const STRUCTURE *st : gameWorld.objects.structures[selectedPlayer])
		{
			if (st != nullptr && !st->died && st->pStructureType->type == REF_HQ) { s_suddenAt = map_coord(st->pos.xy()); break; }
		}
		if (s_suddenAt.x < 0)
		{
			for (const DROID *d : gameWorld.objects.droids[selectedPlayer]) { if (d != nullptr && !d->died) { s_suddenAt = map_coord(d->pos.xy()); break; } }
		}
		if (s_suddenAt.x < 0) { s_suddenAt = Vector2i(gameWorld.map.width / 4, gameWorld.map.height / 4); }
		std::vector<STRUCTURE *> rmS;
		for (STRUCTURE *st : gameWorld.objects.structures[selectedPlayer]) { if (st != nullptr && !st->died) { rmS.push_back(st); } }
		for (STRUCTURE *st : rmS) { removeStruct(st, true, gameWorld); }
		std::vector<DROID *> rmD;
		for (DROID *d : gameWorld.objects.droids[selectedPlayer]) { if (d != nullptr && !d->died) { rmD.push_back(d); } }
		for (DROID *d : rmD) { vanishDroid(d, gameWorld.objects); }
		// sofort den Verband aufstellen (sonst zaehlt die Siegpruefung den Spieler ohne Einheiten als besiegt)
		if (!s_armySpawned && s_battleArmy >= 0 && s_battleArmy < static_cast<int>(s_armies.size()))
		{
			s_armySpawned = true;
			spawnArmyUnits(s_armies[static_cast<size_t>(s_battleArmy)], selectedPlayer, s_suddenAt);
			setViewPos(static_cast<UDWORD>(world_coord(s_suddenAt.x)), static_cast<UDWORD>(world_coord(s_suddenAt.y)), true);
		}
		std::string txt = _("Sudden strike: only your strike force - no base, no reinforcements");
		if (!s_reinf.empty())
		{
			txt = astringf(_("Sudden strike: only your strike force - %d more strike force(s) on the march, first in %u min"),
			               static_cast<int>(s_reinf.size()), (s_reinf.front().due - 3000) / 60000u);
		}
		addConsoleMessage(txt.c_str(), DEFAULT_JUSTIFY, SYSTEM_MESSAGE);
	}
	if (!s_armySpawned && gameTime > 2000)
	{
		s_armySpawned = true;
		if (s_inspect)
		{
			// Besichtigung: alle Verbaende, die im Sektor stehen, aufstellen
			for (const Army &a : s_armies) { if (a.sector == s_battle) { spawnArmyUnits(a, selectedPlayer); } }
		}
		else if (s_battleArmy >= 0 && s_battleArmy < static_cast<int>(s_armies.size()))
		{
			spawnArmyUnits(s_armies[static_cast<size_t>(s_battleArmy)], selectedPlayer, s_sudden ? s_suddenAt : Vector2i(-1, -1));
			if (s_sudden) { setViewPos(static_cast<UDWORD>(world_coord(s_suddenAt.x)), static_cast<UDWORD>(world_coord(s_suddenAt.y)), true); }
		}
	}
	// (06.12.) Sudden Strike: Nachschub am Kartenrand auf der Seite des Spielers (naechster Rand zum Sammelpunkt, 3 Felder herein)
	for (Reinforcement &r : s_reinf)
	{
		if (r.spawned || gameTime < r.due || r.army < 0 || r.army >= static_cast<int>(s_armies.size())) { continue; }
		r.spawned = true;
		const int W = gameWorld.map.width, H = gameWorld.map.height;
		const int sx = std::clamp(s_suddenAt.x, 0, W - 1), sy = std::clamp(s_suddenAt.y, 0, H - 1);
		const int dl = sx, dr = W - 1 - sx, dt = sy, db = H - 1 - sy;
		Vector2i e(sx, sy);
		const int m = std::min({dl, dr, dt, db});
		if (m == dl) { e.x = 4; } else if (m == dr) { e.x = W - 5; } else if (m == dt) { e.y = 4; } else { e.y = H - 5; }
		spawnArmyUnits(s_armies[static_cast<size_t>(r.army)], selectedPlayer, e);
		addConsoleMessage(astringf(_("Reinforcements: %s has arrived at the map edge"), armyName(s_armies[static_cast<size_t>(r.army)]).c_str()).c_str(), DEFAULT_JUSTIFY, SYSTEM_MESSAGE);
	}
	if (!s_basePlaced && gameTime > 400)
	{
		s_basePlaced = true;
		// nur in einer frischen Schlacht (nach dem Laden eines Spielstands steht alles schon)
		if (gameTime < 20000 && s_battle >= 0 && s_battle < static_cast<int>(s_d.sectors.size()))
		{
			const Sector &q = s_d.sectors[static_cast<size_t>(s_battle)];
			if (isBase(s_battle))
			{
				const Vector2i at = generateBase(s_battle == s_d.hq[1], q.kind, s_c.tech, selectedPlayer, true, static_cast<uint32_t>(s_battle), 1);
				if (s_inspect && at.x >= 0 && (s_battle == s_d.hq[1] || q.kind == BK_BASE)) { setViewPos(static_cast<UDWORD>(at.x), static_cast<UDWORD>(at.y), true); }
			}
			else if (!s_inspect && isFaction(q.owner) && (s_battle == s_d.hq[q.owner] || (q.base && q.baseOwner == q.owner)))
			{
				generateBase(s_battle == s_d.hq[q.owner], q.base ? q.kind : BK_BASE, techOf(q.owner), selectedPlayer == 0 ? 1u : 0u, false, static_cast<uint32_t>(s_battle) + 7919u, q.owner);
			}
		}
	}
	if (!s_kindPlaced && gameTime > 2600)
	{
		s_kindPlaced = true;
		if (gameTime < 20000 && s_battle >= 0 && s_battle < static_cast<int>(s_d.sectors.size()))
		{
			const Sector &q = s_d.sectors[static_cast<size_t>(s_battle)];
			if (isBase(s_battle) && s_battle != s_d.hq[1] && q.kind != BK_BASE)
			{
				const Vector2i at = placeBaseKind(q.kind, q.kind == BK_TOWN ? (q.townLv > 0 ? 3 : 1) : s_c.tech, selectedPlayer);
				if (s_inspect && at.x >= 0) { setViewPos(static_cast<UDWORD>(at.x), static_cast<UDWORD>(at.y), true); }   // Besichtigung: Blick auf den Aufbau
			}
			// Sensor-/Feuerbasis von New Paradigm im angegriffenen Sektor: beim Gegner (Platz 2) aufbauen
			else if (q.base && isFaction(q.baseOwner) && q.owner == q.baseOwner && !s_inspect) { placeBaseKind(q.kind, techOf(q.baseOwner), selectedPlayer == 0 ? 1u : 0u, q.baseOwner); }
		}
	}
	if (s_powerSet) { s_lastPower = getPower(selectedPlayer); }
}

void onGameOver(bool won)
{
	if (s_battle < 0) { return; }
	if (selectedPlayer < MAX_PLAYERS && s_powerSet) { s_lastPower = getPower(selectedPlayer); }
	if (won) { s_result = 1; }
	else if (s_result < 0) { s_result = 0; }
}

bool titleReturn()
{
	if (s_battle < 0 || s_autostart) { return false; }
	const int idx = s_battle;
	s_battle = -1;
	challengeActive = false;
	challengeFileName = "";
	modcqunits::setBattle(false);
	if (s_inspect)
	{
		// Besichtigung beendet: nichts wird verrechnet
		s_inspect = false;
		s_battleArmy = -1;
		s_result = -1;
		if (loadData() && idx >= 0 && idx < static_cast<int>(s_d.sectors.size()))
		{
			showMsg(astringf(_("Back from inspecting %s."), s_d.sectors[static_cast<size_t>(idx)].name.c_str()));
		}
		s_textsDirty = true;
		return true;
	}
	if (loadData() && idx < static_cast<int>(s_d.sectors.size()))
	{
		Sector &s = s_d.sectors[static_cast<size_t>(idx)];
		// Rueckbuchung (L4): was von der Zuteilung uebrig ist, kommt zurueck; was die Schlacht selbst dazu gefoerdert hat, zur Haelfte
		const int endPower = s_lastPower < 0 ? s_c.allot : s_lastPower;
		const int back = endPower <= s_c.allot ? endPower : s_c.allot + (endPower - s_c.allot) / 2;
		s_c.power += back;
		const std::string before = ownerName(s.owner);
		int army = s_battleArmy;
		s_battleArmy = -1;
		s_fight = -1;
		if (s_battleSpecial)
		{
			// Sondermission: kein Mindestziel - Sieg bringt die Belohnung, der Sektor bleibt bei den Scavengern; der Verband kehrt zurueck
			s_battleSpecial = false;
			if (army >= 0 && army < static_cast<int>(s_armies.size())) { armyLosses(army, s_result == 1 ? 15 : (s_result == 0 ? 40 : 0)); }
			const int type = s_special.type;
			s_special = Special();
			s_msg = s_result == 1 ? astringf(_("Special mission accomplished: %s. Energy back: %d"), specialReward(type).c_str(), back)
			                      : std::string(_("The special mission failed."));
			s_c.allot = 0; s_c.crew = 0; s_c.defend = false;
			s_textsDirty = true;
			saveState();
			s_msgTime = realTime;
			s_result = -1;
			return true;
		}
		bool alive = true;
		int armyIdx = army;
		if (s_sudden && !s_reinf.empty())
		{
			// (06.12.) Sudden Strike: eingetroffene Nachschub-Verbaende haben mitgekaempft - gleiche Verluste, bei Sieg stehen sie im Sektor
			std::vector<int> came;
			for (const Reinforcement &r : s_reinf) { if (r.spawned && r.army >= 0 && r.army < static_cast<int>(s_armies.size()) && r.army != army) { came.push_back(r.army); } }
			std::sort(came.begin(), came.end(), std::greater<int>());
			for (int k : came)
			{
				s_armies[static_cast<size_t>(k)].target = -1;
				bool ok = true;
				if (s_result == 1) { ok = armyLosses(k, 30); if (ok && !s_c.defend) { s_armies[static_cast<size_t>(k)].sector = idx; } }
				else if (s_result == 0) { ok = armyLosses(k, 70); }
				else if (s_result == 2) { ok = armyLosses(k, 45); }
				if (!ok && k < armyIdx) { --armyIdx; }
			}
		}
		s_reinf.clear();
		s_sudden = false;
		army = armyIdx;
		if (army >= 0 && army < static_cast<int>(s_armies.size()))
		{
			s_armies[static_cast<size_t>(army)].target = -1;
			if (s_result == 1) { alive = armyLosses(army, 30); if (alive && !s_c.defend) { s_armies[static_cast<size_t>(army)].sector = idx; } }
			else if (s_result == 0) { alive = armyLosses(army, 70); }
			else if (s_result == 2) { alive = armyLosses(army, 45); }
		}
		(void)alive;
		if (s_result == 2)
		{
			// (Wunsch 06.12.) Waffenstillstand: Unentschieden - der Sektor bleibt beim Besitzer, die Front teilt ihn nach dem Kraefteverhaeltnis
			s_c.manpower += s_c.crew / 2;
			s.front = std::clamp(s_drawShare, 10, 90);
			s.frontOwner = s.owner;
			s.frontFoe = s_c.defend ? s_alertOwner : s.owner;
			s_msg = astringf(_("Ceasefire at %s - a draw. The front line splits the sector (%d %% yours, %d %% %s). Energy back: %d"),
			                 s.name.c_str(), s.front, 100 - s.front, ownerName(s_c.defend ? s_alertOwner : s.owner).c_str(), back);
			s_c.allot = 0;
			s_c.crew = 0;
			s_c.defend = false;
			s_c.alert = -1;
			findHQs();
			saveState();
			s_msgTime = realTime;
			s_result = -1;
			return true;
		}
		if (s_result == 1)
		{
			s_c.manpower += s_c.crew * 7 / 10;   // Sieg: 30 % der Mannschaft verloren
			if (s_c.defend)
			{
				s_msg = astringf(_("%s held! %s was beaten back. Energy back: %d"), s.name.c_str(), ownerName(s_alertOwner).c_str(), back);
			}
			else
			{
				s.owner = 1;
				s_msg = astringf(_("Victory! %s (sector %c%d) now belongs to %s. Energy back: %d"), s.name.c_str(), 'A' + s.c, s.r + 1, ownerName(1).c_str(), back);
			}
		}
		else if (s_result == 0)
		{
			s_c.manpower += s_c.crew * 3 / 10;   // Niederlage: 70 % verloren
			if (s_c.defend)
			{
				s.owner = s_alertOwner;
				s_msg = astringf(_("Defeat - %s has taken %s."), ownerName(s_alertOwner).c_str(), s.name.c_str());
			}
			else
			{
				s_msg = astringf(_("Defeat - %s stays with %s."), s.name.c_str(), before.c_str());
			}
		}
		else
		{
			s_c.manpower += s_c.crew;
			if (s_c.defend)
			{
				s.owner = s_alertOwner;
				s_msg = astringf(_("The defence of %s was broken off - %s takes the sector."), s.name.c_str(), ownerName(s_alertOwner).c_str());
			}
			else
			{
				s_msg = astringf(_("The battle for %s was broken off - nothing changes. Energy back: %d"), s.name.c_str(), back);
			}
		}
		s_c.allot = 0;
		s_c.crew = 0;
		s_c.defend = false;
		s_c.alert = -1;
		findHQs();
		saveState();
		s_msgTime = realTime;
	}
	s_result = -1;
	return true;
}
}

struct WzConquestTitleUI::Texts
{
	WzText title, hint, btn[BTN_COUNT], infoName, infoLines[5], noData, attack, msg, res, timeBtn[4], alertTitle, alertText, alertText2, alertBtn[3], banner, autoBtn, armyBtn[3], raiseBtn[AT_COUNT], tokenMark, inspectBtn, demolishBtn, hintLine, kindBtn[BK_COUNT], setupTitle, setupText, setupTog[4], setupBtn[2], forceHead[2], forceL[5], forceR[5], forceBar, reportHead, reportLine[5], reportOk, cardToggle, cardHead, cardText[12], saveTitle, saveRow[SAVE_SLOTS + 1], saveS[SAVE_SLOTS + 1], saveL[SAVE_SLOTS + 1], saveClose, lockHead, lockName[6], lockNeed[6];
};

WzConquestTitleUI::WzConquestTitleUI() : texts(std::make_unique<Texts>())
{
}

WzConquestTitleUI::~WzConquestTitleUI() = default;

void WzConquestTitleUI::start()
{
	widgDelete(psWScreen, FRONTEND_BACKDROP);
	uiLoad();   // MOD (07.12.): Fensterlagen
	modcqunits::reloadDesigns();   // eigene Entwuerfe koennen sich im Einheiten-Designer geaendert haben
	if (loadData())
	{
		if (s_freshRegion) { applySetupTerritory(); s_freshRegion = false; }
		ensureTextures();
		findHQs();
		startArmies();
		pullTransit();
	}
	s_lastClock = 0;
	startTime = realTime;
	selected = -1;
	selectTime = 0;
	textsFor = -2;
}

TITLECODE WzConquestTitleUI::run()
{
	screen_disableMapPreview();
	widgRunScreen(psWScreen);
	const Layout l = layout();
	const int x = mouseX(), y = mouseY();
	s_uiSelected = selected;
	s_uiHover = sectorAt(l, x, y);
	if (s_report.open)
	{
		// Gefechtsbericht: "Weiter" (oder Esc/Enter/Leertaste) schliesst ihn; bis dahin steht die Zeit
		if (keyPressed(KEY_ESC) || keyPressed(KEY_RETURN) || keyPressed(KEY_SPACE) || (mouseReleased(MOUSE_LMB) && inBtn(reportPanel(l).ok, x, y))) { s_report.open = false; }
		return TITLECODE_CONTINUE;
	}
	// (06.12.) Forschungsfenster auf der Karte: bekommt alle Eingaben, solange es offen ist (die Zeit steht dann)
	if (modcqresearch::input(static_cast<float>(l.W), static_cast<float>(l.H)))
	{
		const char *m = modcqresearch::takeMessage();
		if (m != nullptr && *m != '\0') { showMsg(m); saveState(); }
		if (!modcqresearch::isOpen()) { saveState(); s_textsDirty = true; }
		return TITLECODE_CONTINUE;
	}
	if (s_setupOpen && keyPressed(KEY_ESC)) { s_setupOpen = false; s_setupConfirm = false; return TITLECODE_CONTINUE; }
	if (s_savesOpen && keyPressed(KEY_ESC)) { s_savesOpen = false; return TITLECODE_CONTINUE; }
	if (keyPressed(KEY_ESC)) { changeTitleMode(SINGLE); return TITLECODE_CONTINUE; }
	if (!s_d.loaded)
	{
		if (mouseReleased(MOUSE_LMB)) { changeTitleMode(SINGLE); }
		return TITLECODE_CONTINUE;
	}
	if (zoomSector >= 0)
	{
		if (realTime - zoomStart >= ZOOM_MS + 600)
		{
			const int z = zoomSector;
			zoomSector = -1;
			std::string err;
			s_inspect = s_zoomInspect;
			s_zoomInspect = false;
			if (!launchBattle(z, s_zoomDefend, s_zoomArmy, err)) { s_msg = err; s_msgTime = realTime; s_battleSpecial = false; s_inspect = false; }
		}
		return TITLECODE_CONTINUE;
	}
	if (s_savesOpen)
	{
		if (mouseReleased(MOUSE_LMB))
		{
			const SavesRect r = savesPanel(l);
			for (int k = 0; k <= SAVE_SLOTS; ++k)
			{
				if (k > 0 && inBtn(r.save[k], x, y))
				{
					showMsg(saveSlot(k) ? astringf(_("Campaign saved in slot %d."), k) : std::string(_("Saving failed.")));
				}
				else if (s_slotMeta[static_cast<size_t>(k)].used && inBtn(r.load[k], x, y))
				{
					const bool ok = loadSlot(k);
					s_savesOpen = false;
					selected = -1;
					s_uiSelected = -1;
					textsFor = -2;
					startTime = realTime;
					showMsg(ok ? (k == 0 ? std::string(_("Campaign loaded (saved automatically).")) : astringf(_("Campaign loaded from slot %d - the previous one is under 'Saved automatically'."), k))
					           : std::string(_("Loading failed.")));
					return TITLECODE_CONTINUE;
				}
			}
			if (inBtn(r.close, x, y)) { s_savesOpen = false; }
		}
		return TITLECODE_CONTINUE;
	}
	if (s_setupOpen)
	{
		if (mouseReleased(MOUSE_LMB))
		{
			const SetupRect r = setupPanel(l);
			if (!s_setupConfirm) { for (int k = 0; k < 4; ++k) { if (inBtn(r.tog[k], x, y)) { s_setupEnemies ^= (1 << SETUP_OWNER[k]); } } }
			if (inBtn(r.cancel, x, y)) { s_setupOpen = false; s_setupConfirm = false; }
			if (inBtn(r.start, x, y) && setupValid() && !s_setupConfirm) { s_setupConfirm = true; return TITLECODE_CONTINUE; }   // erst nachfragen
			if (inBtn(r.start, x, y) && setupValid() && s_setupConfirm)
			{
				s_setupOpen = false;
				s_setupConfirm = false;
				saveSlot(0);   // der bisherige Feldzug bleibt unter "Automatisch gesichert" erhalten
				resetCampaign();
				s_c.enemies = s_setupEnemies;
				applySetupTerritory();
				ensureTextures();
				findHQs();
				startArmies();
				saveState();
				s_selArmy = -1;
				selected = -1;
				s_uiSelected = -1;
				textsFor = -2;
				startTime = realTime;
				showMsg(_("A new campaign has begun."));
			}
		}
		return TITLECODE_CONTINUE;
	}
	advanceClock();
	if (keyPressed(KEY_SPACE))
	{
		if (s_c.speed > 0) { s_resumeSpeed = s_c.speed; s_c.speed = 0; }
		else { s_c.speed = s_resumeSpeed; }
	}
	// Angriff von New Paradigm auf einen eigenen Sektor: erst entscheiden (die Zeit steht)
	if (s_c.alert >= 0 && s_c.alert < static_cast<int>(s_d.sectors.size()))
	{
		if (mouseReleased(MOUSE_LMB))
		{
			const AlertRect a = alertPanel(l);
			if (inBtn(a.defend, x, y))
			{
				selected = s_c.alert;
				selectTime = realTime;
				s_zoomDefend = true;
				s_zoomArmy = armyAt(s_c.alert);   // ein Verband im Sektor kaempft mit
				zoomSector = s_c.alert;
				zoomStart = realTime;
			}
			else if (inBtn(a.autoRes, x, y))
			{
				autoResolve(s_c.alert, true, armyAt(s_c.alert));
				textsFor = -2;
			}
			else if (inBtn(a.yield, x, y))
			{
				Sector &as = s_d.sectors[static_cast<size_t>(s_c.alert)];
				as.owner = s_alertOwner;
				s_c.alert = -1;
				findHQs();
				saveState();
				textsFor = -2;
				showMsg(astringf(_("%s was evacuated - %s takes the sector."), as.name.c_str(), ownerName(s_alertOwner).c_str()));
			}
		}
		return TITLECODE_CONTINUE;
	}
	// ein Verband steht vor einem feindlichen Sektor: angreifen (selbst spielen) / ausrechnen / zurueck
	if (s_fight >= 0 && s_fight < static_cast<int>(s_armies.size()))
	{
		if (mouseReleased(MOUSE_LMB))
		{
			const AlertRect a = alertPanel(l);
			Army &fa = s_armies[static_cast<size_t>(s_fight)];
			if (inBtn(a.defend, x, y))
			{
				if (s_c.power < ATTACK_MIN) { showMsg(astringf(_("Not enough energy for the battle (needs %d)"), ATTACK_MIN)); }
				else
				{
					selected = fa.target;
					selectTime = realTime;
					s_zoomDefend = false;
					s_zoomArmy = s_fight;
					zoomSector = fa.target;
					zoomStart = realTime;
				}
			}
			else if (inBtn(a.autoRes, x, y)) { autoResolve(fa.target, false, s_fight); textsFor = -2; }
			else if (inBtn(a.yield, x, y))
			{
				fa.target = -1;
				s_fight = -1;
				saveState();
				showMsg(astringf(_("%s holds its position."), armyName(fa).c_str()));
			}
		}
		return TITLECODE_CONTINUE;
	}
	else if (s_fight >= 0) { s_fight = -1; }
	// (Nutzer 07.12. 01:42 "Linksklick weiter, Rechtsklick zurueck ... nicht im Kreis drehen"): Kartenansichten der Reihe nach, an der
	// ersten und letzten Ansicht ist Schluss; Taste T weiter, Umschalt+T zurueck
	if (keyPressed(KEY_T)) { topoMode = (keyDown(KEY_LSHIFT) || keyDown(KEY_RSHIFT)) ? std::max(0, topoMode - 1) : std::min(TOPO_COUNT - 1, topoMode + 1); }
	if (keyPressed(KEY_TAB))
	{
		// (N4) naechste Region, in der man etwas hat (Gebiet, Verbaende, Durchzug) - schnell hin und her schalten
		const int n = static_cast<int>(s_regions.size());
		for (int step = 1; step < n; ++step)
		{
			const int k = (s_region + step) % n;
			if (regionHasPresence(k)) { switchRegion(k); selected = -1; textsFor = -2; break; }
		}
	}
	// (05.12. M4) Karte zoomen (Mausrad, um den Mauszeiger) und schieben (mittlere Maustaste ziehen, Pfeiltasten)
	{
		static int lastX = 0, lastY = 0;
		static bool panning = false;
		const bool overMap = x >= l.vx0 && x < l.vx1 && y >= l.vy0 && y < l.vy1;
		const float z0 = s_view.zoom;
		if (overMap && mousePressed(MOUSE_WUP)) { s_view.zoom = std::min(4.f, s_view.zoom * 1.25f); }
		if (overMap && mousePressed(MOUSE_WDN)) { s_view.zoom = std::max(1.f, s_view.zoom / 1.25f); }
		if (s_view.zoom != z0)
		{
			const float u = (static_cast<float>(x) - l.mx) / l.mw, v = (static_cast<float>(y) - l.my) / l.mh;
			const float nw = l.mw * s_view.zoom / z0, nh = l.mh * s_view.zoom / z0;
			const float cx = static_cast<float>(l.W) / 2.f, cy = static_cast<float>(l.barH) + (static_cast<float>(l.H - 2 * l.barH)) / 2.f;
			s_view.px = (static_cast<float>(x) - u * nw) - (cx - nw / 2.f);
			s_view.py = (static_cast<float>(y) - v * nh) - (cy - nh / 2.f);
			clampView();
		}
		if (mousePressed(MOUSE_MMB) && overMap) { panning = true; lastX = x; lastY = y; }
		if (panning && mouseDown(MOUSE_MMB)) { s_view.px += static_cast<float>(x - lastX); s_view.py += static_cast<float>(y - lastY); lastX = x; lastY = y; clampView(); }
		else { panning = false; }
		const float step = 14.f;
		if (keyDown(KEY_LEFTARROW)) { s_view.px += step; clampView(); }
		if (keyDown(KEY_RIGHTARROW)) { s_view.px -= step; clampView(); }
		if (keyDown(KEY_UPARROW)) { s_view.py += step; clampView(); }
		if (keyDown(KEY_DOWNARROW)) { s_view.py -= step; clampView(); }
	}
	// (07.12.) Fensterrahmen: ziehen, Reset, Sperren; F9 schaltet die Bildschirm-Aufteilung (automatisch / 1 / 2 / 4)
	if (uiHandleInput(x, y)) { return TITLECODE_CONTINUE; }
	// (11.12.) Strassennetz: Knopf "Build road" am gewaehlten Sektor, dann Klick auf den Nachbarsektor
	if (mouseReleased(MOUSE_LMB) && (s_roadMode || (s_roadBtnValid && inBtn(s_roadBtn, x, y))))
	{
		if (s_roadBtnValid && inBtn(s_roadBtn, x, y)) { s_roadMode = !s_roadMode; return TITLECODE_CONTINUE; }
		const int t = sectorAt(l, x, y);
		s_roadMode = false;
		if (t >= 0 && selected >= 0 && roadTargetOk(selected, t))
		{
			if (s_c.power < ROAD_COST) { showMsg(astringf(_("Not enough energy for a road (%d needed)."), ROAD_COST)); }
			else
			{
				s_c.power -= ROAD_COST;
				Road r; r.a = selected; r.b = t; r.ready = s_c.day + ROAD_DAYS;
				s_roads.push_back(r);
				showMsg(astringf(_("Road from %s to %s under construction - ready on day %d. Marching on it takes half the time, and it adds %d energy per day."),
				                 s_d.sectors[static_cast<size_t>(selected)].name.c_str(), s_d.sectors[static_cast<size_t>(t)].name.c_str(),
				                 static_cast<int>(std::ceil(r.ready)), ROAD_INCOME));
				saveState();
			}
			return TITLECODE_CONTINUE;
		}
		if (t >= 0 && t != selected) { showMsg(_("Roads connect two neighbouring sectors that you own.")); return TITLECODE_CONTINUE; }
	}
	// (07.12.) Untergrund: Tiefenbasis bauen, verschuettete Tunnel freigraben, Scavenger-Sperren raeumen
	if (topoMode == TOPO_UNDER && mouseReleased(MOUSE_LMB))
	{
		if (s_deepBtnValid && inBtn(s_deepBtn, x, y) && selected >= 0)
		{
			if (s_c.power < DEEP_COST) { showMsg(astringf(_("Not enough energy for a deep base (%d needed)."), DEEP_COST)); }
			else
			{
				s_c.power -= DEEP_COST;
				s_deep.push_back({selected, s_c.day + DEEP_DAYS});
				showMsg(astringf(_("Deep base in %s under construction - ready on day %d."), s_d.sectors[static_cast<size_t>(selected)].name.c_str(), static_cast<int>(s_c.day + DEEP_DAYS)));
				saveState();
			}
			return TITLECODE_CONTINUE;
		}
		for (const TunnelMark &mk : s_tunnelMarks)
		{
			if (x < mk.x0 || x >= mk.x1 || y < mk.y0 || y >= mk.y1) { continue; }
			Tunnel &t = s_tunnels[static_cast<size_t>(mk.tunnel)];
			const bool ownEnd = s_d.sectors[static_cast<size_t>(t.a)].owner == 1 || s_d.sectors[static_cast<size_t>(t.b)].owner == 1;
			if (t.state == TUN_COLLAPSED)
			{
				if (!ownEnd) { showMsg(_("To dig out a collapsed tunnel you need one of its two entrances.")); }
				else if (s_c.power < DIG_COST) { showMsg(astringf(_("Not enough energy to dig (%d needed)."), DIG_COST)); }
				else
				{
					s_c.power -= DIG_COST;
					t.state = TUN_DIGGING; t.until = s_c.day + DIG_DAYS;
					showMsg(astringf(_("Digging out the tunnel - open on day %d."), static_cast<int>(t.until)));
					saveState();
				}
			}
			else if (t.state == TUN_SCAV)
			{
				const bool armyThere = s_selArmy >= 0 && s_selArmy < static_cast<int>(s_armies.size()) && s_armies[static_cast<size_t>(s_selArmy)].type == AT_INF
					&& s_armies[static_cast<size_t>(s_selArmy)].target < 0
					&& (s_armies[static_cast<size_t>(s_selArmy)].sector == t.a || s_armies[static_cast<size_t>(s_selArmy)].sector == t.b);
				if (!armyThere) { showMsg(_("A scavenger outpost blocks this tunnel - select an infantry strike force at one of its entrances to clear it.")); }
				else
				{
					Army &sa = s_armies[static_cast<size_t>(s_selArmy)];
					sa.strength = std::max(1, sa.strength - CLEAR_LOSS);
					t.state = TUN_DIGGING; t.until = s_c.day + CLEAR_DAYS;
					showMsg(astringf(_("%s storms the scavenger outpost in the tunnel - cleared on day %d."), armyName(sa).c_str(), static_cast<int>(t.until)));
					saveState();
					textsFor = -2;
				}
			}
			return TITLECODE_CONTINUE;
		}
	}
	if (keyPressed(KEY_F9))
	{
		s_uiScreenMode = (s_uiScreenMode == 0) ? 1 : (s_uiScreenMode == 1 ? 2 : (s_uiScreenMode == 2 ? 4 : 0));
		uiSave();
		clampView();
		showMsg(s_uiScreenMode == 0 ? std::string(_("Screens: automatic")) : astringf(_("Screens: %d"), s_uiScreenMode));
		return TITLECODE_CONTINUE;
	}
	// (05.12. M4) Gebietskarte: Klick zeigt die Region - mit gewaehltem Verband: Marsch ueber die Grenze
	if (mouseReleased(MOUSE_LMB))
	{
		const int k = miniRegionAt(miniRect(l), x, y);
		if (k >= 0 && k != s_region)
		{
			if (s_selArmy >= 0) { sendToRegion(s_selArmy, k); }
			else { switchRegion(k); selected = -1; textsFor = -2; }
			return TITLECODE_CONTINUE;
		}
		if (k >= 0) { return TITLECODE_CONTINUE; }
	}
	if (mouseReleased(MOUSE_LMB))
	{
		const CardsRect cr = cardsPanel(l);
		if (cr.ok && inBtn(cr.toggle, x, y)) { s_cardsOpen = !s_cardsOpen; return TITLECODE_CONTINUE; }   // (04.12.) Einheiten-Leiste auf/zu
		if (cr.ok && s_cardsOpen && s_selArmy >= 0)
		{
			for (const LockedRow &lr : s_lockedRows)
			{
				if (x >= lr.x0 && x < lr.x1 && y >= lr.y0 && y < lr.y1)
				{
					modcqunits::setGoal(lr.topic);
					const modcqunits::Topic *tp = modcqunits::topic(lr.topic);
					saveState();
					showMsg(astringf(_("Research goal: %s (for %s) - the research slots work towards it day by day."), tp != nullptr ? tp->name.c_str() : lr.topic.c_str(), lr.name.c_str()));
					return TITLECODE_CONTINUE;
				}
			}
		}
	}
	if (mouseReleased(MOUSE_LMB))
	{
		const auto tb = timeButtons(l);
		for (int i = 0; i < 4; ++i)
		{
			if (inBtn(tb[static_cast<size_t>(i)], x, y)) { s_c.speed = i; if (i > 0) { s_resumeSpeed = i; } saveState(); return TITLECODE_CONTINUE; }
		}
		const auto b = buttons(l);
		int hit = -1;
		for (int i = 0; i < BTN_COUNT; ++i) { if (x >= b[i].x0 && x < b[i].x1 && y >= b[i].y0 && y < b[i].y1) { hit = i; } }
		// Info-Fenster: Verband verstaerken/verkleinern bzw. am Hauptquartier einen Verband aufstellen
		// Sondermission im gewaehlten Sektor: spielen / ausrechnen (ein eigener Verband daneben oder darin)
		if (hit < 0 && s_selArmy < 0 && selected >= 0 && selected == s_special.sector)
		{
			const PanelRect pr = infoPanel(l, true);
			if (x >= pr.x0 && x < pr.x1 && y >= pr.y0 && y < pr.y1)
			{
				const int an = armyNear(selected);
				const auto pb = panelButtons(pr, 2);
				if (an >= 0 && inBtn(pb[0], x, y))
				{
					if (s_c.power < ATTACK_MIN) { showMsg(astringf(_("Not enough energy for the battle (needs %d)"), ATTACK_MIN)); }
					else { s_battleSpecial = true; s_zoomDefend = false; s_zoomArmy = an; zoomSector = selected; zoomStart = realTime; }
				}
				else if (an >= 0 && inBtn(pb[1], x, y))
				{
					const Army &na = s_armies[static_cast<size_t>(an)];
					const int chance = std::clamp(60 + 2 * (armyUnits(na) - 10), 20, 95);
					uint32_t h = static_cast<uint32_t>(s_c.day * 1000.0) ^ static_cast<uint32_t>(selected) * 2246822519u ^ 0x5ec1a1u;
					h ^= h >> 15; h *= 0x2c1b3c6du; h ^= h >> 12;
					const bool ok = static_cast<int>(h % 100u) < chance;
					const int type = s_special.type;
					s_special = Special();
					armyLosses(an, ok ? 10 : 30);
					showMsg(ok ? astringf(_("Special mission accomplished (chance %d %%): %s"), chance, specialReward(type).c_str()) : astringf(_("The special mission failed (chance was %d %%)."), chance));
					saveState();
					textsFor = -2;
				}
				return TITLECODE_CONTINUE;
			}
		}
		const bool ownSel = selected >= 0 && selected < static_cast<int>(s_d.sectors.size()) && s_d.sectors[static_cast<size_t>(selected)].owner == 1;
		if (hit < 0 && (s_selArmy >= 0 || ownSel))
		{
			const PanelRect pr = infoPanel(l, true, s_selArmy < 0 && ownSel && canDemolish(selected));   // (06.12.) mit Abriss-Zeile wie gezeichnet
			if (x >= pr.x0 && x < pr.x1 && y >= pr.y0 && y < pr.y1)
			{
				if (s_selArmy < 0 && ownSel && canDemolish(selected) && inBtn(demolishButton(infoPanel(l, infoHasButtons(selected), true)), x, y))
				{
					if (s_demolishAsk != selected || realTime - s_demolishAskAt > 4000u)
					{
						s_demolishAsk = selected;
						s_demolishAskAt = realTime;
						return TITLECODE_CONTINUE;
					}
					Sector &q = s_d.sectors[static_cast<size_t>(selected)];
					const std::string nm = gettext(BASE_NAME[std::clamp(q.kind, 0, BK_COUNT - 1)]);
					q.base = false; q.baseReady = 0.0; q.townLv = 0; q.townReady = 0.0;
					s_demolishAsk = -1;
					syncResearchSlots();
					saveState();
					textsFor = -2;
					showMsg(astringf(_("%s at %s demolished."), nm.c_str(), q.name.c_str()));
					return TITLECODE_CONTINUE;
				}
				if (s_selArmy < 0 && ownSel && isBase(selected) && inBtn(inspectButton(pr), x, y))
				{
					// Basis in 3D ansehen (mit derselben Zoom-Einblendung wie vor einer Schlacht)
					s_zoomInspect = true;
					s_zoomDefend = false;
					s_zoomArmy = -1;
					zoomSector = selected;
					zoomStart = realTime;
					return TITLECODE_CONTINUE;
				}
				if (s_selArmy >= 0 && s_selArmy < static_cast<int>(s_armies.size()))
				{
					Army &sa = s_armies[static_cast<size_t>(s_selArmy)];
					const auto pb = panelButtons(pr, 3);
					if (inBtn(pb[2], x, y))
					{
						if (sa.target >= 0) { showMsg(_("The strike force is already on the move.")); }
						else if (!airliftFrom(sa.sector)) { showMsg(_("Airlifts start from a base, an air base or the headquarters.")); }
						else if (s_c.power < AIRLIFT_COST) { showMsg(astringf(_("An airlift needs %d energy."), AIRLIFT_COST)); }
						else { s_airliftMode = !s_airliftMode; showMsg(s_airliftMode ? astringf(_("Airlift: click a sector up to %d sectors away."), AIRLIFT_RANGE) : std::string(_("Airlift cancelled."))); }
					}
					else if (inBtn(pb[0], x, y))
					{
						if (sa.size >= 4) { showMsg(_("This strike force is already a division.")); }
						else if (sa.target >= 0) { showMsg(_("A marching strike force cannot be reinforced.")); }
						else
						{
							const int ec = raiseCost(sa.type, sa.size, sa.size + 1) + SIZE_UNITS[sa.size] * TYPE_COST[sa.type] * (100 - sa.strength) / 100;
							const int mc = raiseCrew(sa.type, sa.size, sa.size + 1);
							if (s_c.power < ec || s_c.manpower < mc) { showMsg(astringf(_("Reinforcing needs %d energy and %d manpower."), ec, mc)); }
							else { s_c.power -= ec; s_c.manpower -= mc; sa.size++; sa.strength = 100; saveState(); textsFor = -2; showMsg(astringf(_("Reinforced: %s."), armyName(sa).c_str())); }
						}
					}
					else if (inBtn(pb[1], x, y))
					{
						if (sa.size <= 1)
						{
							// Kompanie aufloesen: Mannschaft kommt zurueck
							s_c.manpower += SIZE_UNITS[1] * TYPE_CREW[sa.type] * sa.strength / 100;
							showMsg(astringf(_("%s disbanded."), armyName(sa).c_str()));
							s_armies.erase(s_armies.begin() + s_selArmy);
							s_selArmy = -1;
						}
						else
						{
							s_c.manpower += raiseCrew(sa.type, sa.size - 1, sa.size) * sa.strength / 100;
							s_c.power += raiseCost(sa.type, sa.size - 1, sa.size) / 2;
							sa.size--;
							showMsg(astringf(_("Reduced to %s."), armyName(sa).c_str()));
						}
						saveState();
						textsFor = -2;
					}
				}
				else if (!isBase(selected))
				{
					// eigener Sektor ohne Basis: Basis bauen
					Sector &bs = s_d.sectors[static_cast<size_t>(selected)];
					if (bs.baseReady > 0.0)
					{
						if (inBtn(panelButtons(pr, 1)[0], x, y)) { showMsg(astringf(_("The %s in %s is ready on day %d."), gettext(BASE_NAME[std::clamp(bs.kind, 0, BK_COUNT - 1)]), bs.name.c_str(), static_cast<int>(bs.baseReady))); }
					}
					else
					{
						const std::vector<int> kinds = buildableKinds(s_c.tech, selected);
						const auto pb = panelButtons(pr, static_cast<int>(kinds.size()));
						for (size_t kb = 0; kb < kinds.size(); ++kb)
						{
							const int k = kinds[kb];
							if (!inBtn(pb[kb], x, y)) { continue; }
							if (s_c.power < BASE_KIND_COST[k]) { showMsg(astringf(_("A %s needs %d energy."), gettext(BASE_NAME[k]), BASE_KIND_COST[k])); }
							else if (ownBaseCount() >= ownBaseLimit())
							{
								showMsg(astringf(_("Base limit reached: %d of %d - at most two thirds of your sectors can carry a base."), ownBaseCount(), ownBaseLimit()));
							}
							else
							{
								s_c.power -= BASE_KIND_COST[k];
								bs.baseReady = s_c.day + BASE_KIND_DAYS[k];
								bs.kind = k;
								bs.baseOwner = 1;
								saveState();
								textsFor = -2;
								showMsg(astringf(_("Construction of a %s in %s started - ready on day %d."), gettext(BASE_NAME[k]), bs.name.c_str(), static_cast<int>(bs.baseReady)));
							}
						}
					}
				}
				else if (townUpgradable(selected))
				{
					Sector &ts = s_d.sectors[static_cast<size_t>(selected)];
					if (inBtn(panelButtons(pr, 1)[0], x, y) && ts.townReady <= 0.0)
					{
						if (s_c.tech < TOWN_UP_TECH) { showMsg(astringf(_("High-rises need tech level %d."), TOWN_UP_TECH)); }
						else if (s_c.power < TOWN_UP_COST) { showMsg(astringf(_("High-rises need %d energy."), TOWN_UP_COST)); }
						else
						{
							s_c.power -= TOWN_UP_COST;
							ts.townReady = s_c.day + TOWN_UP_DAYS;
							saveState();
							textsFor = -2;
							showMsg(astringf(_("High-rises in %s under construction - ready on day %d."), ts.name.c_str(), static_cast<int>(ts.townReady)));
						}
					}
				}
				else if (navalBase(selected))
				{
					std::vector<int> fk;
					for (int k = 0; k < FK_COUNT; ++k) { if (s_c.tech >= FLEET_TECH[k]) { fk.push_back(k); } }
					const auto pb = panelButtons(pr, static_cast<int>(fk.size()));
					for (size_t fb = 0; fb < fk.size(); ++fb)
					{
						if (!inBtn(pb[fb], x, y)) { continue; }
						const int k = fk[fb];
						if (static_cast<int>(s_fleets.size()) >= MAX_FLEETS) { showMsg(astringf(_("At most %d fleets."), MAX_FLEETS)); }
						else if (s_c.power < FLEET_COST[k] || s_c.manpower < FLEET_CREW[k]) { showMsg(astringf(_("A %s needs %d energy and %d manpower."), gettext(FLEET_NAME[k]), FLEET_COST[k], FLEET_CREW[k])); }
						else
						{
							Fleet nf; nf.sector = selected; nf.kind = k;
							s_fleets.push_back(nf);
							s_c.power -= FLEET_COST[k]; s_c.manpower -= FLEET_CREW[k];
							s_selFleet = static_cast<int>(s_fleets.size()) - 1;
							saveState();
							textsFor = -2;
							showMsg(astringf(_("Launched: %s in %s - click open sea to sail."), gettext(FLEET_NAME[k]), s_d.sectors[static_cast<size_t>(selected)].name.c_str()));
						}
					}
				}
				else if (canRaise(selected))
				{
					const auto pb = panelButtons(pr, AT_COUNT);
					for (int t = 0; t < AT_COUNT; ++t)
					{
						if (!inBtn(pb[static_cast<size_t>(t)], x, y)) { continue; }
						const int ec = raiseCost(t, 0, 1), mc = raiseCrew(t, 0, 1);
						if (static_cast<int>(s_armies.size()) >= MAX_ARMIES) { showMsg(astringf(_("At most %d strike forces."), MAX_ARMIES)); }
						else if (t == AT_AIR && modcqunits::armyDesigns(AT_AIR).empty()) { showMsg(_("No aircraft design unlocked yet - research VTOL propulsion first.")); }
						else if (s_c.power < ec || s_c.manpower < mc) { showMsg(astringf(_("A company needs %d energy and %d manpower."), ec, mc)); }
						else
						{
							Army na; na.sector = selected; na.type = t; na.size = 1;
							s_armies.push_back(na);
							s_c.power -= ec; s_c.manpower -= mc;
							s_selArmy = static_cast<int>(s_armies.size()) - 1;
							saveState();
							textsFor = -2;
							showMsg(astringf(_("Raised: %s."), armyName(na).c_str()));
						}
					}
				}
				return TITLECODE_CONTINUE;   // Klick ins Fenster waehlt nichts darunter
			}
		}
		if (hit == BTN_BACK) { changeTitleMode(SINGLE); return TITLECODE_CONTINUE; }
		if (hit == BTN_TOPO) { topoMode = std::min(TOPO_COUNT - 1, topoMode + 1); }
		else if (hit == BTN_OWNERS) { showOwners = !showOwners; }
		else if (hit == BTN_FRONTS) { s_showFronts = !s_showFronts; }   // (06.12.) Frontlinien nach Unentschieden
		else if (hit == BTN_CLEAR) { s_d.strokes.clear(); saveState(); }
		else if (hit == BTN_RESEARCH)
		{
			// (Nutzer 06.12. 21:36 "soll ganz normal auf der Conquest-Map sein ... die 3D-Karten sind nur noch zum Kaempfen da"): Fenster auf der Karte
			syncResearchSlots();
			modcqresearch::open();
			return TITLECODE_CONTINUE;
		}
		else if (hit == BTN_FLEETS)
		{
			// Flotten-Menue mit dem Einheiten-Designer; von dort zurueck auf die Karte
			saveState();
			modcqunits::reloadDesigns();   // eigene Entwuerfe neu lesen, wenn man zurueckkommt
			modfleetsui::returnToConquest(true);
			changeTitleUI(std::make_shared<WzFleetTitleUI>());
			return TITLECODE_CONTINUE;
		}
		else if (hit == BTN_SAVES) { refreshSlots(); s_savesOpen = true; }
		else if (hit == BTN_NEW)
		{
			// (04.12.) Fenster "Neuer Feldzug": Gegner und Kartenmodus waehlen, dann Start
			s_newClick = 0;
			s_setupEnemies = s_c.enemies;
			s_setupConfirm = false;
			s_setupOpen = true;
		}
		else
		{
			const int tok = armyTokenAt(l, x, y);
			const int s = sectorAt(l, x, y);
			const int ftok = tok < 0 ? fleetTokenAt(l, x, y) : -1;
			if (ftok >= 0)
			{
				// Flotte waehlen
				s_selFleet = ftok; s_selArmy = -1; s_airliftMode = false;
				selected = -1; textsFor = -2;
				const Fleet &f = s_fleets[static_cast<size_t>(ftok)];
				static const char *const FLEET_DO[FK_COUNT] = {N_("shells enemy land up to %d sectors away"), N_("gives air cover up to %d sectors away"), N_("fires a missile every few days, range %d")};
				const int rng = f.kind == FK_BATTLESHIP ? BS_RANGE : (f.kind == FK_CARRIER ? CARRIER_RANGE : SUB_RANGE);
				showMsg(astringf("%s (%d %%): %s - %s", fleetName(f).c_str(), f.strength, astringf(gettext(FLEET_DO[std::clamp(f.kind, 0, FK_COUNT - 1)]), rng).c_str(), _("click open sea to sail")));
			}
			else if (s_selFleet >= 0 && s_selFleet < static_cast<int>(s_fleets.size()) && s >= 0)
			{
				Fleet &f = s_fleets[static_cast<size_t>(s_selFleet)];
				if (s == f.sector)
				{
					if (f.target >= 0) { f.target = -1; saveState(); showMsg(astringf(_("%s stops."), fleetName(f).c_str())); }
					else { s_selFleet = -1; }
				}
				else
				{
					const int d = seaDistance(f.sector, s, FLEET_MOVE);
					if (d < 0)
					{
						showMsg(astringf(_("Fleets sail only on open sea and into your naval bases (at most %d sectors per order)."), FLEET_MOVE));
						s_selFleet = -1;
					}
					else
					{
						f.target = s;
						f.arrive = s_c.day + std::max(1, (d + 1) / 2);
						saveState();
						showMsg(astringf(_("%s sails to %s (arrives on day %d)."), fleetName(f).c_str(), s_d.sectors[static_cast<size_t>(s)].name.c_str(), static_cast<int>(f.arrive)));
					}
				}
			}
			else if (tok >= 0)
			{
				s_selFleet = -1;
				s_selArmy = tok;   // Verband waehlen
				s_airliftMode = false;
				selected = s_armies[static_cast<size_t>(tok)].sector;
				selectTime = realTime;
				textsFor = -2;
			}
			else if (s_selArmy >= 0 && s_selArmy < static_cast<int>(s_armies.size()) && s >= 0 && s_d.sectors[static_cast<size_t>(s)].land >= 0.15f)
			{
				Army &sa = s_armies[static_cast<size_t>(s_selArmy)];
				const Sector &from = s_d.sectors[static_cast<size_t>(sa.sector)], &to = s_d.sectors[static_cast<size_t>(s)];
				if (s_airliftMode && s != sa.sector)
				{
					s_airliftMode = false;
					const int dist = std::max(std::abs(from.c - to.c), std::abs(from.r - to.r));
					if (dist > AIRLIFT_RANGE) { showMsg(astringf(_("Too far for an airlift (at most %d sectors)."), AIRLIFT_RANGE)); }
					else
					{
						// ueberflogene Zonen (Linie zwischen den Sektoren, ohne Start und Ziel): Luftabwehr von New Paradigm
						int hits = 0;
						for (int k = 1; k < dist; ++k)
						{
							const int c = from.c + (to.c - from.c) * k / dist, r = from.r + (to.r - from.r) * k / dist;
							if (!isFaction(s_d.sectors[static_cast<size_t>(r * s_d.cols + c)].owner)) { continue; }
							uint32_t h = static_cast<uint32_t>(s_c.day * 1000.0) ^ static_cast<uint32_t>(r * s_d.cols + c) * 2654435761u ^ static_cast<uint32_t>(s_selArmy) * 40503u;
							h ^= h >> 13; h *= 0x5bd1e995u; h ^= h >> 15;
							hits += (h % 100u) < 20u ? 1 : 0;
						}
						s_c.power -= AIRLIFT_COST;
						const std::string an = armyName(sa);
						if (hits > 0 && !armyLosses(s_selArmy, std::min(90, 25 * hits)))
						{
							showMsg(astringf(_("Flak shot down the transports - %s is lost."), an.c_str()));
						}
						else
						{
							Army &la = s_armies[static_cast<size_t>(s_selArmy)];
							la.target = s;
							la.arrive = s_c.day + 1.0;
							la.air = true;
							showMsg(hits > 0 ? astringf(_("Airlift to %s - flak hit %d transport(s) on the way."), to.name.c_str(), hits)
							                 : astringf(_("Airlift to %s - lands on day %d."), to.name.c_str(), static_cast<int>(la.arrive)));
						}
						saveState();
						textsFor = -2;
					}
				}
				else if (s == sa.sector)
				{
					if (sa.target >= 0) { sa.target = -1; saveState(); textsFor = -2; showMsg(astringf(_("%s stops."), armyName(sa).c_str())); }
				}
				else if (topoMode == TOPO_UNDER && sa.type == AT_INF && deepReady(sa.sector) && isTunnelNode(s))
				{
					// (07.12.) durch die Tunnel wie ein Nydus-Kanal: je Abschnitt drei Viertel Tag, taucht im Ziel auf (feindlich: Schlacht)
					const int legs = tunnelLegs(sa.sector, s);
					if (legs < 0) { showMsg(_("No open tunnel route there (collapsed or blocked by scavengers).")); }
					else
					{
						sa.target = s;
						sa.arrive = s_c.day + 0.5 + TUNNEL_DAYS_PER_LEG * static_cast<double>(legs);
						s_tunnelArmies.insert(s_selArmy);
						saveState();
						textsFor = -2;
						showMsg(astringf(_("%s moves through the tunnels to %s (%d sections, arrives on day %d)."), armyName(sa).c_str(), to.name.c_str(), legs, static_cast<int>(sa.arrive)));
					}
				}
				else if (std::abs(from.c - to.c) <= 1 && std::abs(from.r - to.r) <= 1)
				{
					// Marschbefehl in den Nachbarsektor: 2 Tage, ins Gebirge 3; (11.12.) auf einer fertigen Strasse 1 bzw. 1,5
					const Road *rd = roadBetween(sa.sector, s);
					const bool onRoad = rd != nullptr && rd->ready <= s_c.day;
					sa.target = s;
					sa.arrive = s_c.day + (to.terrain == "Mountains" ? 3.0 : 2.0) * (onRoad ? 0.5 : 1.0);
					saveState();
					textsFor = -2;
					showMsg(astringf(onRoad ? _("%s marches along the road to %s (arrives on day %d).") : _("%s marches to %s (arrives on day %d)."),
					                 armyName(sa).c_str(), to.name.c_str(), static_cast<int>(sa.arrive)));
				}
				else
				{
					s_selArmy = -1;
					s_airliftMode = false;
					selected = s;
					selectTime = realTime;
				}
			}
			else if (s >= 0 && s_d.sectors[static_cast<size_t>(s)].land >= 0.15f)
			{
				s_selArmy = -1;
				selected = s;
				selectTime = realTime;
			}
			else if (s >= 0) { selected = -1; s_selArmy = -1; s_selFleet = -1; s_airliftMode = false; }
		}
	}
	// selbst auf die Karte zeichnen: rechte Maustaste gedrueckt halten und ziehen
	const bool inMap = x >= l.mx && y >= l.my && x < l.mx + l.mw && y < l.my + l.mh;
	// (Wunsch 04.12. 16:41 "Rechtsklick soll im Feldzugmodus abwaehlen koennen"): kurzer Rechtsklick (ohne Ziehen) waehlt Sektor und Verband ab
	auto deselect = [&]() { selected = -1; s_uiSelected = -1; s_selArmy = -1; s_selFleet = -1; s_airliftMode = false; textsFor = -2; };
	if (mousePressed(MOUSE_RMB) && !inMap)
	{
		// Rechtsklick auf den Kartenansicht-Knopf: eine Ansicht zurueck (statt abwaehlen)
		const auto bt = buttons(l);
		const bool onTopo = x >= bt[BTN_TOPO].x0 && x < bt[BTN_TOPO].x1 && y >= bt[BTN_TOPO].y0 && y < bt[BTN_TOPO].y1;
		if (onTopo) { topoMode = std::max(0, topoMode - 1); }
		else { deselect(); }
	}
	if (mousePressed(MOUSE_RMB) && inMap)
	{
		drawing = true;
		s_d.strokes.push_back(Stroke());
	}
	if (drawing)
	{
		if (mouseDown(MOUSE_RMB))
		{
			const Vector2f p((static_cast<float>(x) - l.mx) / l.mw, (static_cast<float>(y) - l.my) / l.mh);
			auto &pts = s_d.strokes.back().pts;
			if (pts.empty() || std::hypot((p.x - pts.back().x) * l.mw, (p.y - pts.back().y) * l.mh) >= 6.f)
			{
				pts.push_back(Vector2f(std::clamp(p.x, 0.f, 1.f), std::clamp(p.y, 0.f, 1.f)));
			}
		}
		else
		{
			drawing = false;
			if (s_d.strokes.back().pts.size() < 2) { s_d.strokes.pop_back(); deselect(); }   // nur geklickt, nicht gezogen: abwaehlen
			else { saveState(); }
		}
	}
	return TITLECODE_CONTINUE;
}

void WzConquestTitleUI::render()
{
	if (s_textsDirty) { s_textsDirty = false; textsFor = -2; }
	s_uiSelected = selected;
	for (UiFrame &f : s_uiFrames) { f.valid = false; }   // (07.12.) Rahmen werden beim Zeichnen neu gemerkt
	const Layout l = layout();
	const float W = static_cast<float>(l.W), H = static_cast<float>(l.H), bar = static_cast<float>(l.barH);
	pie_UniTransBoxFill(0, 0, W, H, rgba(10, 20, 22, 255));
	if (!s_d.loaded)
	{
		texts->noData.setText(_("The conquest map data is missing (stats/modconquest.json). Click to go back."), font_regular);
		texts->noData.render((W - static_cast<float>(texts->noData.width())) / 2.f, H / 2.f, WZCOL_TEXT_BRIGHT);
		return;
	}
	const UDWORD age = realTime - startTime;
	// --- Zoom in den gewaehlten Sektor vor der Schlacht (Video 186,8 s: Quadrat -> schwarzes Gitter -> Lupe)
	if (zoomSector >= 0 && s_d.tex[LEVELS - 1] != nullptr)
	{
		const float t = std::min(1.f, static_cast<float>(realTime - zoomStart) / static_cast<float>(ZOOM_MS));
		const float e = t * t * (3.f - 2.f * t);
		float x0, y0, x1, y1; sectorRect(l, zoomSector, x0, y0, x1, y1);
		const float side = std::min(W, H - 2.f * bar) * 0.86f;
		const float k = 1.f + (side / (x1 - x0) - 1.f) * e;                 // Vergroesserung
		const float cx0 = (x0 + x1) / 2.f, cy0 = (y0 + y1) / 2.f;
		const float cx = cx0 + (W / 2.f - cx0) * e, cy = cy0 + (H / 2.f - cy0) * e;
		const float nmx = cx - (cx0 - l.mx) * k, nmy = cy - (cy0 - l.my) * k;
		gfx_api::texture *tx = (topoMode == TOPO_RELIEF && s_d.relief != nullptr) ? s_d.relief : s_d.tex[LEVELS - 1];
		iV_DrawImageAnisotropic(*tx, Vector2i(static_cast<int>(nmx), static_cast<int>(nmy)), Vector2f(0.f, 0.f), Vector2f(l.mw * k, l.mh * k), 0.f, rgba(255, 255, 255, 255));
		const float hs = (x1 - x0) * k / 2.f;
		const float sx0 = cx - hs, sy0 = cy - hs, sx1 = cx + hs, sy1 = cy + hs;
		// alles ausser dem Sektor abdunkeln, schwarzes Gitter im Sektor
		const PIELIGHT dim = rgba(6, 14, 16, static_cast<int>(200.f * e));
		pie_UniTransBoxFill(0, 0, W, sy0, dim); pie_UniTransBoxFill(0, sy1, W, H, dim);
		pie_UniTransBoxFill(0, sy0, sx0, sy1, dim); pie_UniTransBoxFill(sx1, sy0, W, sy1, dim);
		std::vector<glm::ivec4> grid;
		for (int i = 1; i < 8; ++i)
		{
			const int gx = static_cast<int>(sx0 + (sx1 - sx0) * static_cast<float>(i) / 8.f), gy = static_cast<int>(sy0 + (sy1 - sy0) * static_cast<float>(i) / 8.f);
			grid.push_back(glm::ivec4(gx, static_cast<int>(sy0), gx, static_cast<int>(sy1)));
			grid.push_back(glm::ivec4(static_cast<int>(sx0), gy, static_cast<int>(sx1), gy));
		}
		iV_Lines(grid, rgba(0, 0, 0, static_cast<int>(170.f * e)));
		iV_Box(static_cast<int>(sx0), static_cast<int>(sy0), static_cast<int>(sx1), static_cast<int>(sy1), rgba(240, 240, 220, 255));
		// Lupe: gruener Ring in der Mitte, waechst zum Schluss auf
		if (t > 0.55f)
		{
			const float u = std::min(1.f, (t - 0.55f) / 0.45f), rr = hs * (0.25f + 0.55f * u);
			pie_DrawRoundedBox(cx - rr, cy - rr, cx + rr, cy + rr, rgba(0, 0, 0, 0), rr, rgba(90, 255, 130, static_cast<int>(230.f * u)), 3.f);
			pie_DrawRoundedBox(cx - rr * 0.3f, cy - rr * 0.3f, cx + rr * 0.3f, cy + rr * 0.3f, rgba(0, 0, 0, 0), rr * 0.3f, rgba(90, 255, 130, static_cast<int>(200.f * u)), 2.f);
		}
		std::vector<glm::ivec4> scan;
		for (int y = 0; y < l.H; y += 3) { scan.push_back(glm::ivec4(0, y, l.W, y)); }
		iV_Lines(scan, rgba(0, 0, 0, 38));
		pie_UniTransBoxFill(0, 0, W, bar, rgba(30, 70, 80, 235));
		pie_UniTransBoxFill(0, H - bar, W, H, rgba(30, 70, 80, 235));
		const Sector &zs = s_d.sectors[static_cast<size_t>(zoomSector)];
		texts->msg.setText(WzString::fromUtf8(s_zoomInspect ? astringf(_("Inspecting the base at %s - sector %c%d"), zs.name.c_str(), 'A' + zs.c, zs.r + 1)
		                                                    : astringf(_("Battle for %s - sector %c%d"), zs.name.c_str(), 'A' + zs.c, zs.r + 1)), font_large);
		texts->msg.render((W - static_cast<float>(texts->msg.width())) / 2.f, bar / 2.f + static_cast<float>(iV_GetTextLineSize(font_large)) / 3.f, rgba(210, 240, 220, 255));
		return;
	}
	// --- Karte: Mosaik-Aufbau in Stufen (grob -> fein), anfangs gruenlich wie im Video
	int lvl = 0;
	for (int i = 0; i < LEVELS; ++i) { if (age >= BUILD_MS[i]) { lvl = i; } }
	const float green = age >= BUILD_END_MS ? 0.f : 1.f - static_cast<float>(age) / static_cast<float>(BUILD_END_MS);
	const float fadeIn = std::min(1.f, static_cast<float>(age) / 350.f);
	auto drawTex = [&](gfx_api::texture *t, float alpha) {
		if (t == nullptr || alpha <= 0.f) { return; }
		const int gr = static_cast<int>(255.f - 70.f * green), rb = static_cast<int>(255.f - 110.f * green);
		iV_DrawImageAnisotropic(*t, Vector2i(static_cast<int>(l.mx), static_cast<int>(l.my)), Vector2f(0.f, 0.f), Vector2f(l.mw, l.mh), 0.f, rgba(rb, gr, rb, static_cast<int>(255.f * alpha)));
	};
	// (05.12. M5) Darstellungen wie die Ingame-Minikarte (+ Rohstoffe, Untergrund)
	if (topoMode != TOPO_MOSAIC && age >= BUILD_END_MS)
	{
		switch (topoMode)
		{
		case TOPO_RELIEF: drawTex(s_d.relief != nullptr ? s_d.relief : s_d.tex[LEVELS - 1], 1.f); break;
		case TOPO_HEIGHT: drawTex(s_d.heightCol != nullptr ? s_d.heightCol : s_d.relief, 1.f); break;
		case TOPO_COMBINED: drawTex(s_d.relief != nullptr ? s_d.relief : s_d.tex[LEVELS - 1], 1.f); drawTex(s_d.heightCol, 0.45f); break;
		case TOPO_OWNERS: pie_UniTransBoxFill(l.mx, l.my, l.mx + l.mw, l.my + l.mh, rgba(14, 24, 26, 255)); drawTex(s_d.tex[LEVELS - 1], 0.18f); break;
		case TOPO_RESOURCES: drawTex(s_d.tex[LEVELS - 1], 1.f); pie_UniTransBoxFill(l.mx, l.my, l.mx + l.mw, l.my + l.mh, rgba(6, 12, 14, 150)); break;
		case TOPO_UNDER: drawTex(s_d.under != nullptr ? s_d.under : s_d.tex[LEVELS - 1], 1.f); break;
		case TOPO_RADAR: drawRadarMap(l, selected >= 0 ? selected : sectorAt(l, mouseX(), mouseY())); break;
		case TOPO_DEFCON: drawDefconMap(l); break;
		default: drawTex(s_d.tex[LEVELS - 1], 1.f); break;
		}
	}
	else
	{
		drawTex(s_d.tex[static_cast<size_t>(lvl)], fadeIn);
		if (lvl + 1 < LEVELS)   // kurzes Ueberblenden in die naechste Stufe ("klick")
		{
			const float f = std::clamp((static_cast<float>(age) - static_cast<float>(BUILD_MS[lvl + 1]) + 140.f) / 140.f, 0.f, 1.f);
			drawTex(s_d.tex[static_cast<size_t>(lvl + 1)], f);
		}
	}
	const bool built = age >= BUILD_MS[LEVELS - 1];
	if (built && topoMode == TOPO_UNDER) { drawTunnels(l, mouseX(), mouseY(), selected); }   // (07.12.) Tunnelnetz und Tiefenbasen
	else { s_tunnelMarks.clear(); s_deepBtnValid = false; }
	// --- Besitz der Sektoren (leicht eingefaerbt) und Grenzen zwischen verschiedenen Besitzern
	if (showOwners && built)
	{
		const float a = std::min(1.f, static_cast<float>(age - BUILD_MS[LEVELS - 1]) / 400.f);
		std::vector<glm::ivec4> border[6];   // (04.12.) auch Kollektiv (4) und Nexus (5); Scavenger (3) ohne Rahmen
		for (size_t i = 0; i < s_d.sectors.size(); ++i)
		{
			const Sector &s = s_d.sectors[i];
			if (s.owner < 1 || s.owner >= static_cast<int>(s_d.owners.size())) { continue; }
			float x0, y0, x1, y1; sectorRect(l, static_cast<int>(i), x0, y0, x1, y1);
			const PIELIGHT c = s_d.owners[static_cast<size_t>(s.owner)].colour;
			if (topoMode == TOPO_OWNERS && s.owner == 3) { pie_UniTransBoxFill(x0, y0, x1, y1, rgba(c.byte.r, c.byte.g, c.byte.b, static_cast<int>(70.f * a))); }
			if (s.owner == 3 || s.owner > 5) { continue; }
			pie_UniTransBoxFill(x0, y0, x1, y1, rgba(c.byte.r, c.byte.g, c.byte.b, static_cast<int>((topoMode == TOPO_OWNERS ? 150.f : ((topoMode == TOPO_RADAR || topoMode == TOPO_DEFCON) ? 22.f : (s.owner <= 2 ? 42.f : 60.f))) * a)));
			auto other = [&](int c2, int r2) { return c2 < 0 || r2 < 0 || c2 >= s_d.cols || r2 >= s_d.rows || s_d.sectors[static_cast<size_t>(r2 * s_d.cols + c2)].owner != s.owner; };
			const int ix0 = static_cast<int>(x0) + 1, iy0 = static_cast<int>(y0) + 1, ix1 = static_cast<int>(x1) - 1, iy1 = static_cast<int>(y1) - 1;
			if (other(s.c - 1, s.r)) { border[s.owner].push_back(glm::ivec4(ix0, iy0, ix0, iy1)); }
			if (other(s.c + 1, s.r)) { border[s.owner].push_back(glm::ivec4(ix1, iy0, ix1, iy1)); }
			if (other(s.c, s.r - 1)) { border[s.owner].push_back(glm::ivec4(ix0, iy0, ix1, iy0)); }
			if (other(s.c, s.r + 1)) { border[s.owner].push_back(glm::ivec4(ix0, iy1, ix1, iy1)); }
		}
		for (int o = 1; o <= 5 && o < static_cast<int>(s_d.owners.size()); ++o)
		{
			if (o == 3) { continue; }
			const PIELIGHT c = s_d.owners[static_cast<size_t>(o)].colour;
			if (!border[o].empty()) { iV_Lines(border[o], rgba(c.byte.r, c.byte.g, c.byte.b, static_cast<int>(200.f * a))); }
		}
	}
	// --- (Wunsch 06.12.) Frontlinien nach Unentschieden: der Sektor schraeg geteilt (Anteil des Spielers in seiner Farbe, zur eigenen
	// Seite hin), dazwischen eine gezackte Linie - rein zur Anzeige, abschaltbar
	if (s_showFronts && built)
	{
		const PIELIGHT pc = s_d.owners.size() > 1 ? s_d.owners[1].colour : rgba(80, 160, 255, 255);
		std::vector<glm::ivec4> fill, line, glow, foeFill[8];
		for (size_t i = 0; i < s_d.sectors.size(); ++i)
		{
			const Sector &s = s_d.sectors[i];
			if (s.front < 0 || s.owner != s.frontOwner) { continue; }
			float x0, y0, x1, y1; sectorRect(l, static_cast<int>(i), x0, y0, x1, y1);
			const float w = x1 - x0, hgt = y1 - y0;
			if (w < 6.f || hgt < 6.f) { continue; }
			// eigene Seite: links, ausser rechts liegt eigenes Gebiet und links nicht
			auto ownAt = [&](int c2, int r2) { return c2 >= 0 && r2 >= 0 && c2 < s_d.cols && r2 < s_d.rows && s_d.sectors[static_cast<size_t>(r2 * s_d.cols + c2)].owner == 1; };
			const bool mirror = ownAt(s.c + 1, s.r) && !ownAt(s.c - 1, s.r);
			const float f = static_cast<float>(s.front) / 100.f;
			const float slant = 0.42f;   // schraeg: oben weiter, unten weniger weit (Flaeche bleibt f)
			const int segs = 9;
			// Zacken je Sektor fest (Saat = Sektornummer)
			auto jag = [&](int k) { const uint32_t hh = (static_cast<uint32_t>(i) * 2654435761u) ^ (static_cast<uint32_t>(k) * 40503u); return ((hh >> 7) % 1000u) / 1000.f - 0.5f; };
			auto lineX = [&](float t) {   // t = 0 oben .. 1 unten; Anteil von der eigenen Seite gemessen
				float u = f + slant * (0.5f - t);
				const float kf = t * static_cast<float>(segs);
				const int k = static_cast<int>(kf);
				const float fr = kf - static_cast<float>(k);
				u += (jag(k) * (1.f - fr) + jag(k + 1) * fr) * 0.09f;
				u = std::clamp(u, 0.03f, 0.97f);
				return mirror ? x1 - u * w : x0 + u * w;
			};
			// eigener Sektor: die Seite des Gegners in dessen Farbe; fremder Sektor: die eigene Seite in der eigenen Farbe
			const bool ownSector = s.owner == 1;
			std::vector<glm::ivec4> &dst = ownSector ? foeFill[std::clamp(s.frontFoe, 0, 7)] : fill;
			for (int yy = static_cast<int>(y0) + 1; yy < static_cast<int>(y1); ++yy)
			{
				const float t = (static_cast<float>(yy) - y0) / hgt;
				const int lx = static_cast<int>(lineX(t));
				const bool leftPart = mirror == ownSector;   // Teil links der Linie?
				if (leftPart) { dst.emplace_back(static_cast<int>(x0) + 1, yy, lx, yy); } else { dst.emplace_back(lx, yy, static_cast<int>(x1) - 1, yy); }
			}
			const int steps = segs * 3;
			for (int k = 0; k < steps; ++k)
			{
				const float ta = static_cast<float>(k) / static_cast<float>(steps), tb = static_cast<float>(k + 1) / static_cast<float>(steps);
				const int ax2 = static_cast<int>(lineX(ta)), ay2 = static_cast<int>(y0 + ta * hgt), bx2 = static_cast<int>(lineX(tb)), by2 = static_cast<int>(y0 + tb * hgt);
				line.emplace_back(ax2, ay2, bx2, by2);
				glow.emplace_back(ax2 + 1, ay2, bx2 + 1, by2);
				glow.emplace_back(ax2 - 1, ay2, bx2 - 1, by2);
			}
		}
		if (!fill.empty()) { iV_Lines(fill, rgba(pc.byte.r, pc.byte.g, pc.byte.b, 70)); }
		for (int o = 0; o < 8; ++o)
		{
			if (foeFill[o].empty()) { continue; }
			const PIELIGHT fc = o < static_cast<int>(s_d.owners.size()) ? s_d.owners[static_cast<size_t>(o)].colour : rgba(255, 140, 120, 255);
			iV_Lines(foeFill[o], rgba(fc.byte.r, fc.byte.g, fc.byte.b, 90));
		}
		if (!glow.empty()) { iV_Lines(glow, rgba(255, 150, 60, 110)); }
		if (!line.empty()) { iV_Lines(line, rgba(255, 236, 190, 235)); }
	}
	// --- feines Sektor-Raster
	if (built)
	{
		std::vector<glm::ivec4> grid;
		for (int c = 1; c < s_d.cols; ++c) { const int gx = static_cast<int>(l.mx + l.mw * static_cast<float>(c) / static_cast<float>(s_d.cols)); grid.push_back(glm::ivec4(gx, static_cast<int>(l.my), gx, static_cast<int>(l.my + l.mh))); }
		for (int r = 1; r < s_d.rows; ++r) { const int gy = static_cast<int>(l.my + l.mh * static_cast<float>(r) / static_cast<float>(s_d.rows)); grid.push_back(glm::ivec4(static_cast<int>(l.mx), gy, static_cast<int>(l.mx + l.mw), gy)); }
		iV_Lines(grid, rgba(232, 232, 176, 34));
	}
	// --- (11.12.) Strassennetz - ueber Besitz-Faerbung, Fronten und Raster, unter Anlagen und Verbaenden
	if (built && topoMode != TOPO_UNDER) { drawRoads(l, mouseX(), mouseY(), selected); }
	else { s_roadBtnValid = false; s_roadMode = false; }
	// --- (05.12. M5) Rohstoffe: Oelfelder je Sektor (Bohrtuerme), Einkommen der gehaltenen, Basen
	if (built && topoMode == TOPO_RESOURCES)
	{
		std::vector<glm::ivec4> mine, other;
		const float sw = l.mw / static_cast<float>(s_d.cols);
		for (size_t i = 0; i < s_d.sectors.size(); ++i)
		{
			const Sector &s = s_d.sectors[i];
			if (s.land < 0.15f || s.oil <= 0) { continue; }
			float x0, y0, x1, y1; sectorRect(l, static_cast<int>(i), x0, y0, x1, y1);
			auto &dst = s.owner == 1 ? mine : other;
			const float hgt = std::clamp(sw * 0.34f, 5.f, 22.f), wd = hgt * 0.32f;
			for (int k = 0; k < s.oil; ++k)
			{
				const float cx = (x0 + x1) / 2.f + (static_cast<float>(k) - static_cast<float>(s.oil - 1) / 2.f) * wd * 2.6f, by = (y0 + y1) / 2.f + hgt / 2.f;
				auto L = [&](float ax, float ay, float bx, float byy) { dst.push_back(glm::ivec4(static_cast<int>(ax), static_cast<int>(ay), static_cast<int>(bx), static_cast<int>(byy))); };
				L(cx - wd, by, cx, by - hgt); L(cx + wd, by, cx, by - hgt); L(cx - wd * 0.6f, by - hgt * 0.35f, cx + wd * 0.6f, by - hgt * 0.35f);
				L(cx - wd * 0.3f, by - hgt * 0.7f, cx + wd * 0.3f, by - hgt * 0.7f); L(cx - wd * 1.3f, by, cx + wd * 1.3f, by);
			}
		}
		if (!other.empty()) { iV_Lines(other, rgba(220, 200, 150, 200)); }
		if (!mine.empty()) { iV_Lines(mine, rgba(255, 210, 80, 255)); }
	}
	// --- eigene Zeichnungen (Angriffsvektoren/Verteidigungslinien) mit Pfeilspitze am Ende
	{
		std::vector<glm::ivec4> lines;
		for (const auto &s : s_d.strokes)
		{
			for (size_t i = 1; i < s.pts.size(); ++i)
			{
				const int ax = static_cast<int>(l.mx + s.pts[i - 1].x * l.mw), ay = static_cast<int>(l.my + s.pts[i - 1].y * l.mh);
				const int bx = static_cast<int>(l.mx + s.pts[i].x * l.mw), by = static_cast<int>(l.my + s.pts[i].y * l.mh);
				for (int o = -1; o <= 1; ++o) { lines.push_back(glm::ivec4(ax + o, ay, bx + o, by)); lines.push_back(glm::ivec4(ax, ay + o, bx, by + o)); }
			}
			if (s.pts.size() >= 2 && !(drawing && &s == &s_d.strokes.back()))
			{
				const Vector2f e(l.mx + s.pts.back().x * l.mw, l.my + s.pts.back().y * l.mh);
				const size_t k = s.pts.size() >= 4 ? s.pts.size() - 4 : 0;
				const Vector2f b0(l.mx + s.pts[k].x * l.mw, l.my + s.pts[k].y * l.mh);
				const float ang = std::atan2(e.y - b0.y, e.x - b0.x), len = 26.f;
				for (float side : {-0.5f, 0.5f})
				{
					const int hx = static_cast<int>(e.x - len * std::cos(ang + side)), hy = static_cast<int>(e.y - len * std::sin(ang + side));
					for (int o = -1; o <= 1; ++o) { lines.push_back(glm::ivec4(static_cast<int>(e.x) + o, static_cast<int>(e.y), hx + o, hy)); lines.push_back(glm::ivec4(static_cast<int>(e.x), static_cast<int>(e.y) + o, hx, hy + o)); }
				}
			}
		}
		if (!lines.empty()) { iV_Lines(lines, rgba(255, 196, 60, 230)); }
	}
	// --- (DEFCON) Radarabdeckung der eigenen Sensorbasen als verschmolzene Ringe
	if (built && topoMode == TOPO_DEFCON)
	{
		std::vector<glm::vec3> rings;
		for (int i = 0; i < static_cast<int>(s_d.sectors.size()); ++i)
		{
			if (!hasKind(i, BK_SENSOR, 1)) { continue; }
			float x0, y0, x1, y1; sectorRect(l, i, x0, y0, x1, y1);
			rings.emplace_back((x0 + x1) / 2.f, (y0 + y1) / 2.f, (static_cast<float>(sensorRange(1)) + 0.5f) * (x1 - x0));
		}
		drawRings(l, rings, rgba(70, 255, 130, 46), rgba(235, 242, 255, 220));
	}
	// --- (DEFCON) Jaeger kreisen ueber eigenen Flugbasen und Traegern, mit gestricheltem Bogen dahinter
	if (built && topoMode == TOPO_DEFCON)
	{
		std::vector<int> cap;
		for (int i = 0; i < static_cast<int>(s_d.sectors.size()); ++i) { if (hasKind(i, BK_AIR, 1)) { cap.push_back(i); } }
		for (const Fleet &f : s_fleets) { if (f.kind == FK_CARRIER) { cap.push_back(f.sector); } }
		for (size_t ci = 0; ci < cap.size(); ++ci)
		{
			float x0, y0, x1, y1; sectorRect(l, cap[ci], x0, y0, x1, y1);
			const float cx = (x0 + x1) / 2.f, cy = (y0 + y1) / 2.f, R = (x1 - x0) * 0.95f;
			// Patrouille: Sechseck um die Basis, Jaeger fliegen die Kanten ab; Spur gestrichelt
			glm::vec2 hex[6];
			for (int k = 0; k < 6; ++k) { const float a = 1.0471976f * static_cast<float>(k) + 0.3f * static_cast<float>(ci); hex[k] = glm::vec2(cx + R * std::cos(a), cy + R * 0.75f * std::sin(a)); }
			std::vector<glm::ivec4> path;
			for (int k = 0; k < 6; ++k)
			{
				const glm::vec2 a = hex[k], b = hex[(k + 1) % 6];
				for (int d = 0; d < 6; d += 2) { const glm::vec2 p0 = a + (b - a) * (static_cast<float>(d) / 6.f), p1 = a + (b - a) * (static_cast<float>(d + 1) / 6.f); path.emplace_back(static_cast<int>(p0.x), static_cast<int>(p0.y), static_cast<int>(p1.x), static_cast<int>(p1.y)); }
			}
			iV_Lines(path, rgba(90, 255, 140, 70));
			for (int k = 0; k < 2; ++k)
			{
				const float u = std::fmod(static_cast<float>(realTime % 9000) / 9000.f * 6.f + static_cast<float>(k) * 3.f + static_cast<float>(ci) * 1.3f, 6.f);
				const int e = static_cast<int>(u);
				const glm::vec2 a = hex[e], b = hex[(e + 1) % 6], pos = a + (b - a) * (u - static_cast<float>(e));
				defconIcon(DI_PLANE, pos.x, pos.y + (x1 - x0) * 0.12f, (x1 - x0) * 0.12f, rgba(90, 255, 140, 240), std::atan2(b.y - a.y, b.x - a.x) + 1.5707963f);
			}
		}
	}
	// --- Hauptquartiere: gruene (eigene) bzw. rote Markierung mit pulsierendem Ring und Fadenkreuz-Strichen
	if (built && topoMode != TOPO_DEFCON)
	{
		for (int o = 1; o <= 2; ++o)
		{
			if (s_d.hq[o] < 0) { continue; }
			float x0, y0, x1, y1; sectorRect(l, s_d.hq[o], x0, y0, x1, y1);
			const float cx = (x0 + x1) / 2.f, cy = (y0 + y1) / 2.f, sw = x1 - x0;
			const PIELIGHT c = o == 1 ? rgba(80, 255, 120, 255) : rgba(255, 90, 70, 255);
			const float ph = static_cast<float>((realTime + static_cast<UDWORD>(o) * 700) % 1400) / 1400.f;
			const float rr = sw * (0.16f + 0.22f * ph);
			pie_DrawRoundedBox(cx - rr, cy - rr, cx + rr, cy + rr, rgba(0, 0, 0, 0), rr, rgba(c.byte.r, c.byte.g, c.byte.b, static_cast<int>(230.f * (1.f - ph))), 2.f);
			const float r0 = sw * 0.12f;
			pie_DrawRoundedBox(cx - r0, cy - r0, cx + r0, cy + r0, rgba(c.byte.r, c.byte.g, c.byte.b, 60), r0, c, 2.f);
			std::vector<glm::ivec4> ticks;
			const int ix = static_cast<int>(cx), iy = static_cast<int>(cy), a = static_cast<int>(sw * 0.20f), b = static_cast<int>(sw * 0.34f);
			for (int k = -1; k <= 0; ++k)
			{
				ticks.push_back(glm::ivec4(ix - b, iy + k, ix - a, iy + k)); ticks.push_back(glm::ivec4(ix + a, iy + k, ix + b, iy + k));
				ticks.push_back(glm::ivec4(ix + k, iy - b, ix + k, iy - a)); ticks.push_back(glm::ivec4(ix + k, iy + a, ix + k, iy + b));
			}
			iV_Lines(ticks, c);
		}
	}
	// --- (05.12.) Flotten: Schiffssymbole (in DEFCON als Neon-Umriss), Fahrt als gestrichelter Pfeil, gewaehlte Flotte mit Reichweitenring
	if (built)
	{
		const bool dc = topoMode == TOPO_DEFCON;
		for (int i = 0; i < static_cast<int>(s_fleets.size()); ++i)
		{
			const Fleet &f = s_fleets[static_cast<size_t>(i)];
			const BtnRect r = fleetTokenRect(l, i);
			const float cx = (r.x0 + r.x1) / 2.f, cy = (r.y0 + r.y1) / 2.f, w = r.x1 - r.x0;
			const bool sel = i == s_selFleet;
			if (f.target >= 0)
			{
				float tx0, ty0, tx1, ty1; sectorRect(l, f.target, tx0, ty0, tx1, ty1);
				dashedArrow(cx, cy, (tx0 + tx1) / 2.f, (ty0 + ty1) / 2.f, dc ? rgba(90, 255, 140, 210) : rgba(140, 200, 255, 230));
				if (dc) { defconIcon(DI_CROSSHAIR, (tx0 + tx1) / 2.f, (ty0 + ty1) / 2.f + (tx1 - tx0) * 0.22f, (tx1 - tx0) * 0.22f, rgba(70, 110, 255, 240)); }   // Fahrziel
			}
			if (sel)
			{
				float sx0, sy0, sx1, sy1; sectorRect(l, f.sector, sx0, sy0, sx1, sy1);
				const int rng = f.kind == FK_BATTLESHIP ? BS_RANGE : (f.kind == FK_CARRIER ? CARRIER_RANGE : SUB_RANGE);
				drawRings(l, {glm::vec3((sx0 + sx1) / 2.f, (sy0 + sy1) / 2.f, (static_cast<float>(rng) + 0.5f) * (sx1 - sx0))}, rgba(0, 0, 0, 0), f.kind == FK_CARRIER ? rgba(235, 242, 255, 200) : rgba(255, 64, 96, 210));
			}
			if (!dc) { pie_DrawRoundedBox(r.x0, r.y0, r.x1, r.y1, rgba(16, 34, 70, 225), 2.f, sel ? rgba(255, 255, 255, 255) : rgba(140, 200, 255, 230), sel ? 2.f : 1.f); }
			const int icon = f.kind == FK_CARRIER ? DI_CARRIER : (f.kind == FK_SUB ? DI_SUB : DI_BATTLESHIP);
			const int alpha = f.kind == FK_SUB ? (150 + static_cast<int>(60.f * std::sin(static_cast<float>(realTime % 2000) / 2000.f * 6.2831853f))) : 255;   // U-Boot: getaucht
			const PIELIGHT fc = sel ? rgba(255, 255, 255, 255) : (dc ? rgba(90, 255, 140, alpha) : rgba(190, 225, 255, alpha));
			if (dc && f.kind != FK_SUB)
			{
				// DEFCON: Verband - Begleitschiffe hinter dem Hauptschiff (Schlachtschiff: zwei, Traeger: eins)
				const int escorts = f.kind == FK_BATTLESHIP ? 2 : 1;
				for (int e = 0; e < escorts; ++e)
				{
					const float ex = cx - w * 0.35f + static_cast<float>(e) * w * 0.7f, ey = r.y1 - w * 0.32f;
					defconIcon(DI_DESTROYER, ex, ey, w * 0.32f, rgba(fc.byte.r, fc.byte.g, fc.byte.b, fc.byte.a * 3 / 4));
				}
			}
			defconIcon(icon, cx, r.y1 - (dc ? 0.f : 2.f), w * (dc ? 0.5f : 0.4f), fc);
			if (dc && sel)
			{
				// Auswahlring (duenner weisser Kreis) um den gewaehlten Verband
				std::vector<glm::ivec4> ring;
				const float rr = w * 0.75f;
				for (int k = 0; k < 32; ++k) { const float a0 = 0.19635f * static_cast<float>(k), a1 = a0 + 0.19635f; ring.emplace_back(static_cast<int>(cx + rr * std::cos(a0)), static_cast<int>(cy + rr * std::sin(a0)), static_cast<int>(cx + rr * std::cos(a1)), static_cast<int>(cy + rr * std::sin(a1))); }
				iV_Lines(ring, rgba(230, 236, 240, 200));
			}
			if (f.strength < 100) { pie_UniTransBoxFill(r.x0, r.y1 + 2.f, r.x0 + w * static_cast<float>(f.strength) / 100.f, r.y1 + 4.f, rgba(90, 200, 255, 200)); }
		}
	}
	// --- Verbaende (taktische Zeichen wie auf Lagekarten): Kaestchen mit Truppengattung, Groessenzeichen darueber, Staerkebalken darunter;
	//     marschierende Verbaende mit Pfeil zum Ziel
	if (built)
	{
		for (int i = 0; i < static_cast<int>(s_armies.size()); ++i)
		{
			const Army &a = s_armies[static_cast<size_t>(i)];
			const BtnRect r = armyTokenRect(l, i);
			const float cx = (r.x0 + r.x1) / 2.f, cy = (r.y0 + r.y1) / 2.f, w = r.x1 - r.x0, h = r.y1 - r.y0;
			const bool sel = i == s_selArmy;
			if (a.target >= 0 && topoMode != TOPO_DEFCON)
			{
				float tx0, ty0, tx1, ty1; sectorRect(l, a.target, tx0, ty0, tx1, ty1);
				const float ex = (tx0 + tx1) / 2.f, ey = (ty0 + ty1) / 2.f, ang = std::atan2(ey - cy, ex - cx), len = 14.f;
				std::vector<glm::ivec4> ln;
				for (int o = -1; o <= 1; ++o) { ln.push_back(glm::ivec4(static_cast<int>(cx), static_cast<int>(cy) + o, static_cast<int>(ex), static_cast<int>(ey) + o)); }
				for (float sd : {-0.5f, 0.5f})
				{
					ln.push_back(glm::ivec4(static_cast<int>(ex), static_cast<int>(ey), static_cast<int>(ex - len * std::cos(ang + sd)), static_cast<int>(ey - len * std::sin(ang + sd))));
					ln.push_back(glm::ivec4(static_cast<int>(ex) + 1, static_cast<int>(ey), static_cast<int>(ex - len * std::cos(ang + sd)) + 1, static_cast<int>(ey - len * std::sin(ang + sd))));
				}
				iV_Lines(ln, a.air ? rgba(120, 200, 255, 240) : rgba(120, 255, 150, 230));
			}
			if (topoMode == TOPO_DEFCON)
			{
				if (a.target >= 0)
				{
					float tx0, ty0, tx1, ty1; sectorRect(l, a.target, tx0, ty0, tx1, ty1);
					dashedArrow(cx, cy, (tx0 + tx1) / 2.f, (ty0 + ty1) / 2.f, rgba(90, 255, 140, 210));
					defconIcon(DI_CROSSHAIR, (tx0 + tx1) / 2.f, (ty0 + ty1) / 2.f + (tx1 - tx0) * 0.22f, (tx1 - tx0) * 0.22f, rgba(70, 110, 255, 240));   // Marschziel
				}
				defconIcon(a.air ? DI_PLANE : (a.type == AT_ARTY ? DI_ARTY : (a.type == AT_AIR ? DI_BOMBER : DI_TANK)), cx, r.y1, w * 0.55f, sel ? rgba(255, 255, 255, 255) : rgba(90, 255, 140, 255));
				if (sel)
				{
					std::vector<glm::ivec4> ring;
					const float rr = w * 0.8f;
					for (int k = 0; k < 32; ++k) { const float a0 = 0.19635f * static_cast<float>(k), a1 = a0 + 0.19635f; ring.emplace_back(static_cast<int>(cx + rr * std::cos(a0)), static_cast<int>(cy + rr * std::sin(a0)), static_cast<int>(cx + rr * std::cos(a1)), static_cast<int>(cy + rr * std::sin(a1))); }
					iV_Lines(ring, rgba(230, 236, 240, 200));
				}
				const float bw2 = w * static_cast<float>(a.strength) / 100.f;
				pie_UniTransBoxFill(r.x0, r.y1 + 2.f, r.x0 + bw2, r.y1 + 4.f, rgba(90, 255, 140, 200));
				continue;
			}
			pie_DrawRoundedBox(r.x0, r.y0, r.x1, r.y1, rgba(26, 90, 50, 235), 2.f, sel ? rgba(255, 220, 100, 255) : rgba(170, 255, 190, 240), sel ? 2.5f : 1.5f);
			std::vector<glm::ivec4> sym;
			const int ix0 = static_cast<int>(r.x0) + 2, iy0 = static_cast<int>(r.y0) + 2, ix1 = static_cast<int>(r.x1) - 2, iy1 = static_cast<int>(r.y1) - 2;
			if (a.type == AT_INF || a.type == AT_MIXED) { sym.push_back(glm::ivec4(ix0, iy0, ix1, iy1)); sym.push_back(glm::ivec4(ix0, iy1, ix1, iy0)); }
			if (a.type == AT_AA) { sym.push_back(glm::ivec4(ix0, iy1, static_cast<int>(cx), iy0 + 2)); sym.push_back(glm::ivec4(static_cast<int>(cx), iy0 + 2, ix1, iy1)); }
			if (!sym.empty()) { iV_Lines(sym, rgba(220, 255, 225, 255)); }
			if (a.type == AT_ARMOUR || a.type == AT_MIXED)
			{
				const float ew = w * 0.32f, eh = h * 0.26f;
				pie_DrawRoundedBox(cx - ew, cy - eh, cx + ew, cy + eh, rgba(0, 0, 0, 0), eh, rgba(220, 255, 225, 255), 1.5f);
			}
			if (a.type == AT_ARTY) { const float d = h * 0.18f; pie_DrawRoundedBox(cx - d, cy - d, cx + d, cy + d, rgba(220, 255, 225, 255), d); }
			if (a.type == AT_AIR)
			{
				// Luftwaffe (taktisches Zeichen): zwei liegende Schlaufen wie ein Propeller
				const float lw = w * 0.2f, lh = h * 0.22f;
				pie_DrawRoundedBox(cx - 2.f * lw, cy - lh, cx, cy + lh, rgba(0, 0, 0, 0), lh, rgba(220, 255, 225, 255), 1.5f);
				pie_DrawRoundedBox(cx, cy - lh, cx + 2.f * lw, cy + lh, rgba(0, 0, 0, 0), lh, rgba(220, 255, 225, 255), 1.5f);
			}
			// Groessenzeichen: I Kompanie, III Regiment, X Brigade, XX Division
			std::vector<glm::ivec4> mk;
			const int my0 = static_cast<int>(r.y0) - 9, my1 = static_cast<int>(r.y0) - 2, mcx = static_cast<int>(cx);
			if (a.size == 1) { mk.push_back(glm::ivec4(mcx, my0, mcx, my1)); }
			else if (a.size == 2) { for (int k = -1; k <= 1; ++k) { mk.push_back(glm::ivec4(mcx + k * 4, my0, mcx + k * 4, my1)); } }
			else
			{
				const int n = a.size == 3 ? 1 : 2;
				for (int k = 0; k < n; ++k)
				{
					const int ox = mcx + (n == 2 ? (k == 0 ? -5 : 5) : 0);
					mk.push_back(glm::ivec4(ox - 3, my0, ox + 3, my1)); mk.push_back(glm::ivec4(ox - 3, my1, ox + 3, my0));
				}
			}
			iV_Lines(mk, sel ? rgba(255, 230, 120, 255) : rgba(220, 255, 225, 255));
			// Staerkebalken
			const float bw = w * static_cast<float>(a.strength) / 100.f;
			pie_UniTransBoxFill(r.x0, r.y1 + 2.f, r.x1, r.y1 + 5.f, rgba(20, 20, 20, 200));
			pie_UniTransBoxFill(r.x0, r.y1 + 2.f, r.x0 + bw, r.y1 + 5.f, a.strength > 60 ? rgba(110, 230, 120, 240) : (a.strength > 30 ? rgba(240, 200, 80, 240) : rgba(240, 90, 70, 240)));
		}
	}
	// --- eigene Basen: kleines Festungszeichen unten rechts im Sektor (im Bau: gestrichelt)
	if (built)
	{
		for (int i = 0; i < static_cast<int>(s_d.sectors.size()); ++i)
		{
			const Sector &bs = s_d.sectors[static_cast<size_t>(i)];
			float x0, y0, x1, y1; sectorRect(l, i, x0, y0, x1, y1);
			// (04.12.) Beschuss: rote Schraffur, je staerker desto deutlicher
			if (bs.shelled > 0 && (bs.owner == 1 || seenBy(1, i) || nextTo(i, 1)))
			{
				std::vector<glm::ivec4> hs;
				const float sw0 = x1 - x0;
				for (float t = 0.2f; t < 2.f; t += 0.3f)
				{
					const float ax = x0 + sw0 * std::min(t, 1.f), ay = y0 + sw0 * std::max(0.f, t - 1.f), bx = x0 + sw0 * std::max(0.f, t - 1.f), by = y0 + sw0 * std::min(t, 1.f);
					hs.push_back(glm::ivec4(static_cast<int>(ax), static_cast<int>(ay), static_cast<int>(bx), static_cast<int>(std::min(by, y1))));
				}
				iV_Lines(hs, rgba(255, 70, 50, static_cast<UBYTE>(70 + 2 * bs.shelled)));
			}
			const bool mine = bs.owner == 1 && bs.baseOwner == 1 && (bs.base || bs.baseReady > 0.0) && i != s_d.hq[1];
			const bool theirs = enemyBaseVisible(i);
			if (topoMode == TOPO_DEFCON)
			{
				// Hauptquartiere als grosse Raute mit Namen; Basen als Neon-Symbol, Siedlungen als Raute mit Namen
				const float sw = x1 - x0, cx = (x0 + x1) / 2.f;
				const PIELIGHT col = (mine || (i == s_d.hq[1] && bs.owner == 1)) ? rgba(90, 255, 140, 255) : rgba(255, 64, 96, 255);
				const bool hqHere = (bs.owner >= 1 && bs.owner < 6 && s_d.hq[bs.owner] == i) && (bs.owner == 1 || seenBy(1, i) || nextTo(i, 1));
				bool label = false;
				if (hqHere) { defconDiamond(cx, (y0 + y1) / 2.f, sw * 0.13f, bs.owner == 1 ? rgba(90, 255, 140, 255) : rgba(255, 64, 96, 255)); label = true; }
				else if ((mine || theirs) && bs.base)
				{
					if (bs.kind == BK_TOWN) { defconDiamond(cx, (y0 + y1) / 2.f, sw * (bs.townLv > 0 ? 0.10f : 0.075f), col); label = true; }
					else
					{
						static const int KI[BK_COUNT] = {DI_FACTORY, DI_RADAR, DI_ARTY, DI_AIRBASE, DI_FACTORY, DI_LAUNCHER, DI_SAT, DI_LAB, DI_PORT};
						int icon = KI[std::clamp(bs.kind, 0, BK_COUNT - 1)], ticks = -1;
						if (bs.kind == BK_AIR)
						{
							// Striche = Flugzeuge am Boden (je Bomber in der Luft einer weniger)
							int out = 0;
							for (const StrikeFx &f : s_fx) { if (f.kind == SK_BOMBER && f.from == i && realTime >= f.t0) { ++out; } }
							ticks = std::max(0, 4 - out);
						}
						if (bs.kind == BK_NUKE)
						{
							// Silo: in Abwehrstellung Werfer mit Vorratsstrichen (laedt bis zum naechsten Schlag), schussbereit/startend Dreieck
							bool launching = false;
							for (const StrikeFx &f : s_fx) { if (f.kind == SK_NUKE && f.from == i && realTime >= f.t0 && realTime < f.t0 + 2200) { launching = true; } }
							const int since = static_cast<int>(s_c.day) - s_c.lastNukeDay;
							if (launching || (mine && since >= NUKE_EVERY_DAYS - 1)) { icon = DI_SILO; }
							else { ticks = std::clamp(since * 4 / std::max(1, NUKE_EVERY_DAYS), 0, 4); }
						}
						defconIcon(icon, cx, y1 - sw * 0.1f, sw * 0.3f, col, 0.f, ticks);
					}
				}
				else if (mine && bs.baseReady > 0.0) { defconIcon(DI_FACTORY, cx, y1 - sw * 0.1f, sw * 0.3f, rgba(90, 255, 140, 110)); }
				if (label || i == selected)
				{
					// Stadtname in Grossbuchstaben (zwischengespeichert)
					static std::map<std::string, std::unique_ptr<WzText>> s_lbl;
					std::string up = bs.name;
					for (char &ch : up) { ch = static_cast<char>(std::toupper(static_cast<unsigned char>(ch))); }
					auto &tx = s_lbl[up];
					if (!tx) { tx = std::make_unique<WzText>(WzString::fromUtf8(up), font_small); }
					tx->render(cx - static_cast<float>(tx->width()) / 2.f, (y0 + y1) / 2.f + sw * 0.13f + static_cast<float>(iV_GetTextLineSize(font_small)) * 0.8f, rgba(170, 200, 255, 230));
				}
				continue;
			}
			if (!mine && !theirs) { continue; }
			const float sw = x1 - x0, bx1 = x1 - sw * 0.06f, by1 = y1 - sw * 0.06f, bx0 = bx1 - sw * 0.30f, by0 = by1 - sw * 0.24f;   // (04.12.) groesser: Basenart erkennbar
			const PIELIGHT fg = theirs ? rgba(255, 210, 140, 255) : rgba(200, 255, 210, 255);
			if (bs.base)
			{
				pie_DrawRoundedBox(bx0, by0, bx1, by1, theirs ? rgba(110, 60, 10, 230) : rgba(30, 80, 46, 230), 1.f, fg, 1.5f);
				const int mx = static_cast<int>((bx0 + bx1) / 2.f), my = static_cast<int>((by0 + by1) / 2.f);
				const int u = std::max(2, static_cast<int>((bx1 - bx0) / 6.f));
				std::vector<glm::ivec4> sym;
				switch (bs.kind)
				{
				case BK_SENSOR:   // Mast mit Funkwellen
					sym = {glm::ivec4(mx, my + 2 * u, mx, my - u), glm::ivec4(mx - 2 * u, my - 2 * u, mx - u, my - u), glm::ivec4(mx + 2 * u, my - 2 * u, mx + u, my - u),
					       glm::ivec4(mx - u, my + 2 * u, mx + u, my + 2 * u)};
					break;
				case BK_FIRE:     // Viererbatterie: vier Rohre schraeg nach oben
					for (int k = 0; k < 4; ++k) { const int ox = mx - 2 * u + k * u + u / 2; sym.push_back(glm::ivec4(ox - u / 2, my + u, ox + u / 2, my - u)); }
					sym.push_back(glm::ivec4(mx - 2 * u, my + u + 1, mx + 2 * u, my + u + 1));
					break;
				case BK_AIR:      // Flugzeug von oben
					sym = {glm::ivec4(mx, my - 2 * u, mx, my + 2 * u), glm::ivec4(mx - 2 * u, my, mx + 2 * u, my), glm::ivec4(mx - u, my + 2 * u, mx + u, my + 2 * u)};
					break;
				case BK_TOWN:     // Huetten bzw. (ausgebaut) Hochhaeuser
				{
					if (bs.townLv > 0)
					{
						// drei Hochhaeuser verschiedener Hoehe mit Fensterreihen
						const int hs3[3] = {3 * u, 2 * u + u / 2, 2 * u};
						for (int k = 0; k < 3; ++k)
						{
							const int ox = mx - 2 * u + k * (3 * u / 2), top = my + 2 * u - hs3[k] - u;
							sym.push_back(glm::ivec4(ox, my + 2 * u, ox, top)); sym.push_back(glm::ivec4(ox, top, ox + u, top)); sym.push_back(glm::ivec4(ox + u, top, ox + u, my + 2 * u));
							for (int wy = top + u / 2 + 1; wy < my + 2 * u - 1; wy += std::max(2, u / 2 + 1)) { sym.push_back(glm::ivec4(ox + 1, wy, ox + u - 1, wy)); }
						}
						sym.push_back(glm::ivec4(mx - 3 * u, my + 2 * u, mx + 3 * u, my + 2 * u));
						break;
					}
					const int hh = u;
					sym = {glm::ivec4(mx - 2 * u, my + u, mx - 2 * u, my + u - hh), glm::ivec4(mx - 2 * u, my + u - hh, mx - u / 2, my + u - hh - u), glm::ivec4(mx - u / 2, my + u - hh - u, mx - u / 2, my + u),
					       glm::ivec4(mx + u / 2, my + u, mx + u / 2, my), glm::ivec4(mx + u / 2, my, mx + 2 * u, my - u), glm::ivec4(mx + 2 * u, my - u, mx + 2 * u, my + u), glm::ivec4(mx - 2 * u, my + u, mx + 2 * u, my + u)};
					break;
				}
				case BK_NUKE:     // Rakete
					sym = {glm::ivec4(mx, my - 2 * u, mx - u, my), glm::ivec4(mx, my - 2 * u, mx + u, my), glm::ivec4(mx - u, my, mx - u, my + 2 * u), glm::ivec4(mx + u, my, mx + u, my + 2 * u),
					       glm::ivec4(mx - 2 * u, my + 2 * u, mx + 2 * u, my + 2 * u)};
					break;
				case BK_LAB:      // Kolben
					sym = {glm::ivec4(mx - u / 2, my - 2 * u, mx - u / 2, my - u / 2), glm::ivec4(mx + u / 2, my - 2 * u, mx + u / 2, my - u / 2), glm::ivec4(mx - u / 2, my - u / 2, mx - 2 * u, my + 2 * u),
					       glm::ivec4(mx + u / 2, my - u / 2, mx + 2 * u, my + 2 * u), glm::ivec4(mx - 2 * u, my + 2 * u, mx + 2 * u, my + 2 * u), glm::ivec4(mx - u, my + u, mx + u, my + u)};
					break;
				case BK_NAVAL:    // Anker
					sym = {glm::ivec4(mx, my - 2 * u, mx, my + 2 * u), glm::ivec4(mx - u, my - u, mx + u, my - u), glm::ivec4(mx - 2 * u, my + u, mx - u, my + 2 * u),
					       glm::ivec4(mx - u, my + 2 * u, mx + u, my + 2 * u), glm::ivec4(mx + u, my + 2 * u, mx + 2 * u, my + u)};
					break;
				case BK_SAT:      // Satellit mit Sonnenflaechen
					sym = {glm::ivec4(mx - 2 * u, my - u, mx - u, my - u), glm::ivec4(mx - 2 * u, my + u, mx - u, my + u), glm::ivec4(mx - 2 * u, my - u, mx - 2 * u, my + u),
					       glm::ivec4(mx + u, my - u, mx + 2 * u, my - u), glm::ivec4(mx + u, my + u, mx + 2 * u, my + u), glm::ivec4(mx + 2 * u, my - u, mx + 2 * u, my + u),
					       glm::ivec4(mx - u, my, mx + u, my), glm::ivec4(mx, my - u, mx, my + u)};
					break;
				default:          // Basis: Fahne
					sym = {glm::ivec4(mx, static_cast<int>(by0) - 8, mx, static_cast<int>(by0)), glm::ivec4(mx, static_cast<int>(by0) - 8, mx + 6, static_cast<int>(by0) - 5), glm::ivec4(mx + 6, static_cast<int>(by0) - 5, mx, static_cast<int>(by0) - 3)};
					break;
				}
				iV_Lines(sym, fg);
			}
			else
			{
				std::vector<glm::ivec4> dash;
				for (float t = 0.f; t < 1.f; t += 0.25f)
				{
					dash.push_back(glm::ivec4(static_cast<int>(bx0 + (bx1 - bx0) * t), static_cast<int>(by0), static_cast<int>(bx0 + (bx1 - bx0) * (t + 0.12f)), static_cast<int>(by0)));
					dash.push_back(glm::ivec4(static_cast<int>(bx0 + (bx1 - bx0) * t), static_cast<int>(by1), static_cast<int>(bx0 + (bx1 - bx0) * (t + 0.12f)), static_cast<int>(by1)));
				}
				iV_Lines(dash, rgba(200, 255, 210, 220));
			}
		}
	}
	// --- (04.12.) gewaehlte Sensor-/Feuer-/Flugbasis: Reichweite als Rahmen, Ziele der Feuerbasis mit Fadenkreuz
	if (built && selected >= 0 && selected < static_cast<int>(s_d.sectors.size()))
	{
		const Sector &q = s_d.sectors[static_cast<size_t>(selected)];
		const bool visible = (q.owner == 1 && q.baseOwner == 1) || enemyBaseVisible(selected);
		if (q.base && visible && (q.kind == BK_SENSOR || q.kind == BK_FIRE || q.kind == BK_AIR))
		{
			const int r = q.kind == BK_SENSOR ? sensorRange(q.baseOwner) : (q.kind == BK_FIRE ? fireRange(q.baseOwner) : AIR_RANGE);
			const int c0 = std::max(0, q.c - r), c1 = std::min(s_d.cols - 1, q.c + r), r0 = std::max(0, q.r - r), r1 = std::min(s_d.rows - 1, q.r + r);
			float ax0, ay0, ax1, ay1, bx0, by0, bx1, by1;
			sectorRect(l, r0 * s_d.cols + c0, ax0, ay0, ax1, ay1);
			sectorRect(l, r1 * s_d.cols + c1, bx0, by0, bx1, by1);
			const PIELIGHT rc = q.kind == BK_FIRE ? rgba(255, 120, 80, 230) : (q.kind == BK_SENSOR ? rgba(120, 220, 255, 230) : rgba(200, 200, 255, 230));
			if (topoMode == TOPO_DEFCON)
			{
				float sx0, sy0, sx1, sy1; sectorRect(l, selected, sx0, sy0, sx1, sy1);
				drawRings(l, {glm::vec3((sx0 + sx1) / 2.f, (sy0 + sy1) / 2.f, (static_cast<float>(r) + 0.5f) * (sx1 - sx0))}, rgba(0, 0, 0, 0), q.kind == BK_FIRE ? rgba(255, 64, 96, 220) : rgba(235, 242, 255, 200));
			}
			else { pie_DrawRoundedBox(ax0, ay0, bx1, by1, rgba(0, 0, 0, 0), 2.f, rc, 2.f); }
			if (q.kind == BK_FIRE)
			{
				for (int t : fireTargets(selected))
				{
					float tx0, ty0, tx1, ty1; sectorRect(l, t, tx0, ty0, tx1, ty1);
					const int cx = static_cast<int>((tx0 + tx1) / 2.f), cy = static_cast<int>((ty0 + ty1) / 2.f), rr = static_cast<int>((tx1 - tx0) * 0.3f);
					iV_Lines({glm::ivec4(cx - rr, cy, cx + rr, cy), glm::ivec4(cx, cy - rr, cx, cy + rr)}, rgba(255, 90, 60, 240));
					pie_DrawRoundedBox(static_cast<float>(cx - rr / 2), static_cast<float>(cy - rr / 2), static_cast<float>(cx + rr / 2), static_cast<float>(cy + rr / 2), rgba(0, 0, 0, 0), static_cast<float>(rr / 2), rgba(255, 90, 60, 240), 1.5f);
				}
			}
		}
	}
	// --- Verbaende von New Paradigm im Anmarsch: rote Zeichen im Aufmarschsektor, Pfeil zum Ziel
	if (built)
	{
		for (const EnemyArmy &e : s_enemy)
		{
			float x0, y0, x1, y1; sectorRect(l, e.from, x0, y0, x1, y1);
			float tx0, ty0, tx1, ty1; sectorRect(l, e.target, tx0, ty0, tx1, ty1);
			const float sw = x1 - x0, cx = (x0 + x1) / 2.f, cy = y0 + (y1 - y0) * 0.5f, w = sw * 0.44f, h = sw * 0.30f;
			const float ex = (tx0 + tx1) / 2.f, ey = (ty0 + ty1) / 2.f, ang = std::atan2(ey - cy, ex - cx), len = 14.f;
			const bool blink = (realTime / 400) % 2 == 0;
			if (topoMode == TOPO_DEFCON)
			{
				dashedArrow(cx, cy, ex, ey, rgba(255, 64, 96, blink ? 230 : 160));
				defconIcon(DI_TANK, cx, cy + h / 2.f, w * 0.5f, rgba(255, 64, 96, 255));
				continue;
			}
			std::vector<glm::ivec4> ln;
			for (int o = -1; o <= 1; ++o) { ln.push_back(glm::ivec4(static_cast<int>(cx), static_cast<int>(cy) + o, static_cast<int>(ex), static_cast<int>(ey) + o)); }
			for (float sd : {-0.5f, 0.5f}) { ln.push_back(glm::ivec4(static_cast<int>(ex), static_cast<int>(ey), static_cast<int>(ex - len * std::cos(ang + sd)), static_cast<int>(ey - len * std::sin(ang + sd)))); }
			iV_Lines(ln, rgba(255, 90, 70, blink ? 240 : 150));
			// (04.12.) Rahmen in der Farbe der Fraktion, die anrueckt (New Paradigm, Kollektiv, Nexus)
			const PIELIGHT ec = e.owner >= 0 && e.owner < static_cast<int>(s_d.owners.size()) ? s_d.owners[static_cast<size_t>(e.owner)].colour : rgba(255, 150, 130, 240);
			pie_DrawRoundedBox(cx - w / 2.f, cy - h / 2.f, cx + w / 2.f, cy + h / 2.f, rgba(120, 30, 24, 235), 2.f, rgba(ec.byte.r, ec.byte.g, ec.byte.b, 240), 2.f);
			const int ix0 = static_cast<int>(cx - w / 2.f) + 2, iy0 = static_cast<int>(cy - h / 2.f) + 2, ix1 = static_cast<int>(cx + w / 2.f) - 2, iy1 = static_cast<int>(cy + h / 2.f) - 2;
			iV_Lines({glm::ivec4(ix0, iy0, ix1, iy1), glm::ivec4(ix0, iy1, ix1, iy0)}, rgba(255, 220, 210, 255));
			const float ew = w * 0.32f, eh = h * 0.26f;
			pie_DrawRoundedBox(cx - ew, cy - eh, cx + ew, cy + eh, rgba(0, 0, 0, 0), eh, rgba(255, 220, 210, 255), 1.5f);
			std::vector<glm::ivec4> mk;
			const int my0 = static_cast<int>(cy - h / 2.f) - 9, my1 = static_cast<int>(cy - h / 2.f) - 2, mcx = static_cast<int>(cx);
			for (int k = 0; k < e.size; ++k) { const int ox = mcx + (k * 2 - (e.size - 1)) * 3; mk.push_back(glm::ivec4(ox, my0, ox, my1)); }
			iV_Lines(mk, rgba(255, 200, 190, 255));
		}
	}
	// --- Sondermission: pulsierende gelbe Raute im Sektor
	if (built && s_special.sector >= 0)
	{
		float x0, y0, x1, y1; sectorRect(l, s_special.sector, x0, y0, x1, y1);
		const float cx = (x0 + x1) / 2.f, cy = (y0 + y1) / 2.f, ph = static_cast<float>(realTime % 1200) / 1200.f, r = (x1 - x0) * (0.16f + 0.05f * std::sin(ph * 6.2831853f));
		const PIELIGHT yc = rgba(255, 220, 60, 255);
		std::vector<glm::ivec4> d;
		for (int o = 0; o <= 1; ++o)
		{
			const float rr = r + static_cast<float>(o);
			d.push_back(glm::ivec4(static_cast<int>(cx), static_cast<int>(cy - rr), static_cast<int>(cx + rr), static_cast<int>(cy)));
			d.push_back(glm::ivec4(static_cast<int>(cx + rr), static_cast<int>(cy), static_cast<int>(cx), static_cast<int>(cy + rr)));
			d.push_back(glm::ivec4(static_cast<int>(cx), static_cast<int>(cy + rr), static_cast<int>(cx - rr), static_cast<int>(cy)));
			d.push_back(glm::ivec4(static_cast<int>(cx - rr), static_cast<int>(cy), static_cast<int>(cx), static_cast<int>(cy - rr)));
		}
		iV_Lines(d, yc);
		pie_DrawRoundedBox(cx - 3.f, cy - 3.f, cx + 3.f, cy + 3.f, yc, 3.f);
	}
	// --- Einschlaege (Boegen und Aufleuchten)
	if (built) { drawStrikeFx(l, topoMode == TOPO_DEFCON); }
	// --- (DEFCON) Randmarken: anrueckende Feinde (rot) und Atomziele (gelb) ausserhalb des Kartenausschnitts
	if (built && topoMode == TOPO_DEFCON)
	{
		const float ax = std::max(l.mx, l.vx0) + 14.f, ay = std::max(l.my, l.vy0) + 14.f, bx = std::min(l.mx + l.mw, l.vx1) - 14.f, by = std::min(l.my + l.mh, l.vy1) - 14.f;
		const float mcx = (ax + bx) / 2.f, mcy = (ay + by) / 2.f;
		auto edgeMark = [&](int sector, PIELIGHT col) {
			float x0, y0, x1, y1; sectorRect(l, sector, x0, y0, x1, y1);
			const float px = (x0 + x1) / 2.f, py = (y0 + y1) / 2.f;
			if (px >= ax && px <= bx && py >= ay && py <= by) { return; }
			const float dx = px - mcx, dy = py - mcy;
			const float t = std::min(dx != 0.f ? ((dx > 0 ? bx : ax) - mcx) / dx : 1e9f, dy != 0.f ? ((dy > 0 ? by : ay) - mcy) / dy : 1e9f);
			const glm::vec2 tip(mcx + dx * t, mcy + dy * t);
			const float ang = std::atan2(dy, dx), r = 11.f;
			const glm::vec2 b1(tip.x - r * std::cos(ang - 0.5f), tip.y - r * std::sin(ang - 0.5f)), b2(tip.x - r * std::cos(ang + 0.5f), tip.y - r * std::sin(ang + 0.5f));
			fillTriangle(tip, b1, b2, col);
		};
		for (const EnemyArmy &e : s_enemy) { edgeMark(e.from, rgba(255, 64, 96, 230)); }
		for (const StrikeFx &f : s_fx) { if (f.kind == SK_NUKE && realTime >= f.t0 && realTime < f.t0 + 2200 && f.to >= 0) { edgeMark(f.to, rgba(255, 220, 20, 240)); } }
	}
	// --- gewaehlter Sektor: graues Quadrat, das beim Klick hell aufblitzt (wie im Video)
	if (selected >= 0)
	{
		float x0, y0, x1, y1; sectorRect(l, selected, x0, y0, x1, y1);
		const float t = std::min(1.f, static_cast<float>(realTime - selectTime) / 450.f);
		const bool blink = realTime - selectTime < 300 && ((realTime - selectTime) / 75) % 2 == 1;
		if (topoMode == TOPO_DEFCON)
		{
			pie_UniTransBoxFill(x0, y0, x1, y1, rgba(140, 170, 255, blink ? 90 : static_cast<int>(70.f - 40.f * t)));
			neonLines({glm::ivec4(x0, y0, x1, y0), glm::ivec4(x1, y0, x1, y1), glm::ivec4(x1, y1, x0, y1), glm::ivec4(x0, y1, x0, y0)}, rgba(200, 220, 255, 220));
		}
		else
		{
			pie_UniTransBoxFill(x0, y0, x1, y1, rgba(206, 206, 200, blink ? 120 : static_cast<int>(235.f - 70.f * t)));
			iV_Box(static_cast<int>(x0), static_cast<int>(y0), static_cast<int>(x1), static_cast<int>(y1), rgba(240, 240, 220, 255));
		}
	}
	// --- waagerechte Bildzeilen wie auf einem Monitor
	{
		std::vector<glm::ivec4> scan;
		for (int y = static_cast<int>(l.my); y < static_cast<int>(l.my + l.mh); y += 3) { scan.push_back(glm::ivec4(static_cast<int>(l.mx), y, static_cast<int>(l.mx + l.mw), y)); }
		iV_Lines(scan, rgba(0, 0, 0, 38));
	}
	// --- Fadenkreuz: Linien ueber den ganzen Bildschirm an den Kanten des Sektors unter der Maus, Ring am Mauszeiger
	const int mxp = mouseX(), myp = mouseY();
	const int hover = built ? sectorAt(l, mxp, myp) : -1;
	s_uiHover = hover;
	if (hover >= 0)
	{
		float x0, y0, x1, y1; sectorRect(l, hover, x0, y0, x1, y1);
		std::vector<glm::ivec4> ch;
		for (float vx : {x0, x1}) { ch.push_back(glm::ivec4(static_cast<int>(vx), 0, static_cast<int>(vx), l.H)); ch.push_back(glm::ivec4(static_cast<int>(vx) + 4, 0, static_cast<int>(vx) + 4, l.H)); }
		for (float hy : {y0, y1}) { ch.push_back(glm::ivec4(0, static_cast<int>(hy), l.W, static_cast<int>(hy))); ch.push_back(glm::ivec4(0, static_cast<int>(hy) + 4, l.W, static_cast<int>(hy) + 4)); }
		iV_Lines(ch, rgba(240, 236, 170, 120));
		pie_DrawRoundedBox(static_cast<float>(mxp) - 9.f, static_cast<float>(myp) - 9.f, static_cast<float>(mxp) + 9.f, static_cast<float>(myp) + 9.f, rgba(0, 0, 0, 0), 9.f, rgba(240, 240, 220, 230), 1.5f);
	}
	// --- petrolfarbene Balken oben und unten mit hellen Linien
	pie_UniTransBoxFill(0, 0, W, bar, rgba(30, 70, 80, 235));
	pie_UniTransBoxFill(0, H - bar, W, H, rgba(30, 70, 80, 235));
	iV_Lines({glm::ivec4(0, l.barH - 3, l.W, l.barH - 3), glm::ivec4(0, l.H - l.barH + 2, l.W, l.H - l.barH + 2)}, rgba(200, 230, 210, 110));
	texts->title.setText(WzString::fromUtf8(astringf("%s - %s", _("CONQUEST"), s_d.title.c_str())), font_large);
	texts->title.render(24.f, bar / 2.f + static_cast<float>(iV_GetTextLineSize(font_large)) / 3.f, rgba(210, 240, 220, 255));
	// Kasse, Mannstaerke und Tag (Konzept: Zeit in Tagen, gemeinsame Kasse aus Oelfeldern)
	texts->res.setText(WzString::fromUtf8(astringf(_("Day %d     Researched %d/%d     Energy %d (+%d/day)     Manpower %d"), static_cast<int>(s_c.day), static_cast<int>(modcqunits::researchedCount()), static_cast<int>(modcqunits::topicCount()), s_c.power, incomePerDay(), s_c.manpower)), font_medium_bold);
	texts->res.render(W - static_cast<float>(texts->res.width()) - 24.f, bar / 2.f + static_cast<float>(iV_GetTextLineSize(font_medium_bold)) / 3.f, rgba(250, 236, 170, 255));
	texts->hint.setText(_("Left click: select sector   Right mouse drag: draw on the map   Wheel: zoom   Middle mouse / arrows: scroll   T: topography   Tab: next region   Space: pause   Esc: back"), font_small);
	{
		const float hx = std::max(l.mx, l.vx0), hy = std::min(l.my + l.mh, l.vy1);   // (05.12. M4) sichtbarer Teil der Karte
		pie_UniTransBoxFill(hx, hy - 22.f, hx + static_cast<float>(texts->hint.width()) + 16.f, hy, rgba(8, 26, 28, 170));
		texts->hint.render(hx + 8.f, hy - 7.f, rgba(170, 210, 200, 255));
	}
	// Zeitknopf
	{
		const auto tb = timeButtons(l);
		static const char *TL[4] = {"II", ">", ">>", ">>>"};
		for (int i = 0; i < 4; ++i)
		{
			const BtnRect &r = tb[static_cast<size_t>(i)];
			const bool on = s_c.speed == i, over = inBtn(r, mxp, myp);
			pie_DrawRoundedBox(r.x0, r.y0, r.x1, r.y1, on ? rgba(200, 170, 60, 240) : (over ? rgba(70, 130, 130, 240) : rgba(16, 44, 50, 230)), 3.f, rgba(240, 220, 150, 220), 1.f);
			texts->timeBtn[i].setText(TL[i], font_regular_bold);
			texts->timeBtn[i].render((r.x0 + r.x1 - static_cast<float>(texts->timeBtn[i].width())) / 2.f, (r.y0 + r.y1) / 2.f + static_cast<float>(iV_GetTextLineSize(font_regular_bold)) / 3.f,
			                         on ? rgba(30, 30, 20, 255) : rgba(225, 245, 230, 255));
		}
	}
	const auto b = buttons(l);
	int busy = 0;
	for (const auto &sl : modcqunits::slots()) { busy += sl.id.empty() ? 0 : 1; }
	const std::string resLabel = astringf(_("Research (%d/%d)"), busy, modcqunits::slotCount());
	static const char *const TOPO_NAME[TOPO_COUNT] = {N_("Map: mosaic"), N_("Map: relief"), N_("Map: height"), N_("Map: combined"), N_("Map: owners"), N_("Map: resources"), N_("Map: underground"), N_("Map: radar"), N_("Map: DEFCON")};
	const char *labels[BTN_COUNT] = {_("Back"), gettext(TOPO_NAME[std::clamp(topoMode, 0, TOPO_COUNT - 1)]), showOwners ? _("Hide owners") : _("Show owners"), _("Clear drawings"), _("New campaign"), resLabel.c_str(), _("Fleets & designer"), _("Saved campaigns"),
	                                   s_showFronts ? _("Hide front lines") : _("Show front lines")};
	for (int i = 0; i < BTN_COUNT; ++i)
	{
		const bool over = mxp >= b[i].x0 && mxp < b[i].x1 && myp >= b[i].y0 && myp < b[i].y1;
		pie_DrawRoundedBox(b[i].x0, b[i].y0, b[i].x1, b[i].y1, over ? rgba(70, 130, 130, 240) : rgba(16, 44, 50, 230), 3.f, rgba(150, 210, 190, 200), 1.f);
		texts->btn[i].setText(labels[i], font_regular);
		texts->btn[i].render((b[i].x0 + b[i].x1 - static_cast<float>(texts->btn[i].width())) / 2.f, (b[i].y0 + b[i].y1) / 2.f + static_cast<float>(iV_GetTextLineSize(font_regular)) / 3.f, rgba(225, 245, 230, 255));
	}
	// --- (05.12. M1) Lagebild links oben: Sektor unter der Maus, sonst der gewaehlte, sonst das Hauptquartier
	if (built && zoomSector < 0) { drawBriefing(l, hover >= 0 ? hover : (selected >= 0 ? selected : s_d.hq[1])); }
	if (built && zoomSector < 0) { drawRegionMap(l, mxp, myp); }   // (05.12. M4) Gebietskarte
	// --- Meldung nach einer Schlacht (Sieg/Niederlage/abgebrochen), unten in der Mitte des Kartenbilds
	if (!s_msg.empty() && realTime - s_msgTime < 9000)
	{
		texts->msg.setText(WzString::fromUtf8(s_msg), font_medium_bold);
		const float tw = static_cast<float>(texts->msg.width()) + 40.f, th = static_cast<float>(iV_GetTextLineSize(font_medium_bold)) + 18.f;
		const float vxa = std::max(l.mx, l.vx0), vxb = std::min(l.mx + l.mw, l.vx1), vyb = std::min(l.my + l.mh, l.vy1);
		float tx = vxa + (vxb - vxa - tw) / 2.f, tyy = vyb - th - 16.f;   // unten mittig - oben rechts liegt das Info-Fenster
		const Vector2f md = avoidFocus(l, tx, tyy, tx + tw, tyy + th, focusSectors());   // (04.12.) nie ueber dem Sektor, um den es geht
		tx += md.x; tyy += md.y;
		pie_DrawRoundedBox(tx, tyy, tx + tw, tyy + th, rgba(12, 40, 38, 225), 2.f, rgba(240, 236, 170, 230), 1.5f);
		texts->msg.render(tx + 20.f, tyy + th / 2.f + static_cast<float>(iV_GetTextLineSize(font_medium_bold)) / 3.f, rgba(250, 245, 200, 255));
	}
	// --- Info-Fenster oben rechts (wie das Einblendfenster im Video): Name, Lage, Gelaende, Besitzer - oder der gewaehlte Verband
	const int info = selected >= 0 ? selected : hover;
	auto drawBtn = [&](const BtnRect &r, const std::string &label, bool enabled, PIELIGHT fill, PIELIGHT fillOver, WzText &t, iV_fonts font) {
		const bool over = enabled && inBtn(r, mxp, myp);
		pie_DrawRoundedBox(r.x0, r.y0, r.x1, r.y1, enabled ? (over ? fillOver : fill) : rgba(40, 46, 46, 220), 3.f, enabled ? rgba(190, 230, 210, 230) : rgba(110, 120, 120, 200), 1.f);
		t.setText(WzString::fromUtf8(label), font);
		t.render((r.x0 + r.x1 - static_cast<float>(t.width())) / 2.f, (r.y0 + r.y1) / 2.f + static_cast<float>(iV_GetTextLineSize(font)) / 3.f, enabled ? rgba(240, 250, 240, 255) : rgba(160, 170, 170, 255));
	};
	if (s_selArmy >= 0 && s_selArmy < static_cast<int>(s_armies.size()))
	{
		const Army &sa = s_armies[static_cast<size_t>(s_selArmy)];
		if (textsFor != -100 - s_selArmy)
		{
			textsFor = -100 - s_selArmy;
			texts->infoName.setText(WzString::fromUtf8(armyName(sa)), font_large);
			texts->infoLines[0].setText(WzString::fromUtf8(astringf(_("Strength %d %%   -   %d units"), sa.strength, armyUnits(sa))), font_regular);
			texts->infoLines[1].setText(WzString::fromUtf8(astringf(_("Location: %s"), s_d.sectors[static_cast<size_t>(sa.sector)].name.c_str())), font_regular);
			texts->infoLines[2].setText(WzString::fromUtf8(sa.target >= 0 ? astringf(sa.air ? _("Flying to %s (lands on day %d)") : _("Marching to %s (arrives on day %d)"), s_d.sectors[static_cast<size_t>(sa.target)].name.c_str(), static_cast<int>(sa.arrive))
			                                                                : std::string(_("Waiting - click a neighbouring sector to march"))), font_regular);
			texts->infoLines[3].setText(WzString::fromUtf8(astringf(_("Crew: %d manpower"), armyUnits(sa) * TYPE_CREW[sa.type])), font_regular);
			texts->infoLines[4].setText(WzString::fromUtf8(sa.size < 4 ? astringf(_("Next: %s (+%d energy, +%d crew)"), gettext(SIZE_NAME[sa.size + 1]), raiseCost(sa.type, sa.size, sa.size + 1), raiseCrew(sa.type, sa.size, sa.size + 1))
			                                                         : std::string(_("Largest size reached"))), font_regular);
		}
		const PanelRect pr = infoPanel(l, true);
		const float lh = static_cast<float>(iV_GetTextLineSize(font_regular)) + 4.f;
		uiDrawFrame(UIP_INFO, pr.x0, pr.y0, pr.x1, pr.y1, mxp, myp);   // (07.12.) ziehbarer Rahmen
		pie_DrawRoundedBox(pr.x0, pr.y0, pr.x1, pr.y1, rgba(12, 40, 38, 215), 2.f, rgba(240, 210, 110, 230), 1.5f);
		pie_UniTransBoxFill(pr.x0 + 6.f, pr.y0 + 6.f, pr.x0 + 12.f, pr.y1 - 6.f, rgba(240, 200, 90, 220));
		float ty = pr.y0 + 10.f + static_cast<float>(iV_GetTextLineSize(font_large)) * 0.8f;
		texts->infoName.render(pr.x0 + 22.f, ty, rgba(255, 230, 150, 255));
		ty += 10.f;
		for (auto &t : texts->infoLines) { ty += lh; t.render(pr.x0 + 22.f, ty, rgba(230, 236, 210, 255)); }
		const auto pb = panelButtons(pr, 3);
		drawBtn(pb[0], _("Reinforce"), sa.size < 4 && sa.target < 0, rgba(40, 90, 50, 235), rgba(60, 130, 70, 245), texts->armyBtn[0], font_regular_bold);
		drawBtn(pb[1], sa.size > 1 ? _("Reduce") : _("Disband"), true, rgba(60, 50, 40, 235), rgba(100, 80, 60, 245), texts->armyBtn[1], font_regular_bold);
		drawBtn(pb[2], s_airliftMode ? _("Airlift: pick") : _("Airlift"), sa.target < 0 && airliftFrom(sa.sector), s_airliftMode ? rgba(120, 100, 30, 240) : rgba(40, 60, 90, 235), rgba(70, 100, 140, 245), texts->armyBtn[2], font_regular_bold);
	}
	else if (info >= 0 && s_d.sectors[static_cast<size_t>(info)].land >= 0.15f)
	{
		const Sector &s = s_d.sectors[static_cast<size_t>(info)];
		const bool ownBase = info == selected && isBase(info);
		const bool isHQ = ownBase && canRaise(info);   // Verbaende aufstellen nur am Hauptquartier und an normalen Basen
		const bool canBuildBase = info == selected && s.owner == 1 && !isBase(info);
		const bool canUpTown = info == selected && townUpgradable(info);
		int hoverKind = -1;   // Bau-Knopf unter der Maus: Erklaerung statt Zeile 5
		const bool special = info == s_special.sector;
		if (textsFor != info)
		{
			textsFor = info;
			texts->infoName.setText(WzString::fromUtf8(s.name), font_large);
			texts->infoLines[0].setText(WzString::fromUtf8(astringf(_("Sector %c%d   %s"), 'A' + s.c, s.r + 1, latLon(s.lat, s.lon).c_str())), font_regular);
			texts->infoLines[1].setText(WzString::fromUtf8(astringf(_("Terrain: %s"), s.terrain.c_str())), font_regular);
			texts->infoLines[2].setText(WzString::fromUtf8(astringf(_("Controlled by: %s"), ownerName(s.owner).c_str())), font_regular);
			texts->infoLines[3].setText(WzString::fromUtf8(astringf(_("Oil fields: %d (+%d energy/day when held)"), s.oil, s.oil * INCOME_PER_OIL)), font_regular);
			if (info == s_special.sector)
			{
				texts->infoLines[4].setText(WzString::fromUtf8(astringf(_("Special mission: %s (to day %d)"), gettext(SPECIAL_NAME[s_special.type]), static_cast<int>(s_special.until))), font_regular);
			}
			else texts->infoLines[4].setText(WzString::fromUtf8(sectorStatus(info)), font_regular);
		}
		const bool canFleet = ownBase && navalBase(info);
		const PanelRect pr = infoPanel(l, isHQ || canBuildBase || canUpTown || canFleet || (special && info == selected), info == selected && canDemolish(info));
		const float lh = static_cast<float>(iV_GetTextLineSize(font_regular)) + 4.f;
		const float px = pr.x0, py = pr.y0, ph = pr.y1 - pr.y0;
		uiDrawFrame(UIP_INFO, pr.x0, pr.y0, pr.x1, pr.y1, mxp, myp);   // (07.12.) ziehbarer Rahmen
		pie_DrawRoundedBox(px, py, pr.x1, pr.y1, rgba(12, 40, 38, 215), 2.f, rgba(120, 230, 150, 220), 1.5f);
		pie_UniTransBoxFill(px + 6.f, py + 6.f, px + 12.f, py + ph - 6.f, rgba(90, 230, 130, 200));
		float ty = py + 10.f + static_cast<float>(iV_GetTextLineSize(font_large)) * 0.8f;
		texts->infoName.render(px + 22.f, ty, rgba(150, 255, 170, 255));
		ty += 10.f;
		if (canBuildBase && s.baseReady <= 0.0)
		{
			const std::vector<int> kinds = buildableKinds(s_c.tech, selected);
			const auto pbk = panelButtons(pr, static_cast<int>(kinds.size()));
			for (size_t k = 0; k < kinds.size(); ++k) { if (inBtn(pbk[k], mxp, myp)) { hoverKind = kinds[k]; } }
		}
		for (int li = 0; li < 5; ++li)
		{
			ty += lh;
			if (li == 4 && hoverKind >= 0)
			{
				texts->hintLine.setText(WzString::fromUtf8(baseKindHint(hoverKind)), font_regular);
				if (static_cast<float>(texts->hintLine.width()) > pr.x1 - px - 30.f) { texts->hintLine.setText(WzString::fromUtf8(baseKindHint(hoverKind)), font_small); }
				texts->hintLine.render(px + 22.f, ty, rgba(255, 236, 170, 255));
				continue;
			}
			texts->infoLines[li].render(px + 22.f, ty, rgba(200, 236, 210, 255));
		}
		if (special && info == selected)
		{
			const int an = armyNear(info);
			const auto pb = panelButtons(pr, 2);
			const int chance = an >= 0 ? std::clamp(60 + 2 * (armyUnits(s_armies[static_cast<size_t>(an)]) - 10), 20, 95) : 0;
			drawBtn(pb[0], an >= 0 ? std::string(_("Play mission")) : std::string(_("No strike force near")), an >= 0, rgba(110, 80, 20, 235), rgba(150, 110, 30, 245), texts->armyBtn[0], font_regular_bold);
			drawBtn(pb[1], an >= 0 ? astringf(_("Calculate (%d %%)"), chance) : std::string("-"), an >= 0, rgba(30, 60, 66, 235), rgba(70, 110, 120, 245), texts->armyBtn[1], font_regular_bold);
		}
		if (canBuildBase)
		{
			if (s.baseReady > 0.0)
			{
				const auto pb = panelButtons(pr, 1);
				drawBtn(pb[0], astringf(_("%s ready on day %d"), gettext(BASE_NAME[std::clamp(s.kind, 0, BK_COUNT - 1)]), static_cast<int>(s.baseReady)), false, rgba(50, 70, 40, 235), rgba(80, 110, 60, 245), texts->armyBtn[0], font_regular_bold);
			}
			else
			{
				// (04.12.) Basenart waehlen: Basis, Sensor-, Feuer-, Flugbasis, Siedlung (Zeigen erklaert Kosten und Wirkung)
				const std::vector<int> kinds = buildableKinds(s_c.tech, selected);
				const auto pb = panelButtons(pr, static_cast<int>(kinds.size()));
				for (size_t k = 0; k < kinds.size(); ++k)
				{
					const int kk = kinds[k];
					drawBtn(pb[k], gettext(BASE_SHORT[kk]), s_c.power >= BASE_KIND_COST[kk], (kk == BK_NUKE || kk == BK_SAT) ? rgba(80, 40, 30, 235) : (kk == BK_LAB ? rgba(40, 50, 80, 235) : rgba(50, 70, 40, 235)),
					        (kk == BK_NUKE || kk == BK_SAT) ? rgba(120, 60, 40, 245) : (kk == BK_LAB ? rgba(70, 90, 140, 245) : rgba(80, 110, 60, 245)), texts->kindBtn[kk], font_small);
				}
			}
		}
		if (canUpTown)
		{
			const auto pb = panelButtons(pr, 1);
			const bool can = s.townReady <= 0.0 && s_c.tech >= TOWN_UP_TECH && s_c.power >= TOWN_UP_COST;
			const std::string lbl = s.townReady > 0.0 ? astringf(_("High-rises ready on day %d"), static_cast<int>(s.townReady))
			                                         : astringf(_("Build high-rises: %d energy, %d days"), TOWN_UP_COST, TOWN_UP_DAYS);
			drawBtn(pb[0], lbl, can, rgba(50, 70, 40, 235), rgba(80, 110, 60, 245), texts->armyBtn[0], font_regular_bold);
		}
		if (ownBase)
		{
			drawBtn(inspectButton(pr), _("Inspect base"), true, rgba(30, 60, 80, 235), rgba(60, 110, 140, 245), texts->inspectBtn, font_regular_bold);
		}
		if (info == selected && canDemolish(info))
		{
			const bool ask = s_demolishAsk == info && realTime - s_demolishAskAt <= 4000u;
			drawBtn(demolishButton(pr), ask ? _("Really demolish?") : _("Demolish base"), true, ask ? rgba(110, 30, 24, 240) : rgba(70, 36, 30, 235), rgba(150, 50, 40, 245), texts->demolishBtn, font_regular_bold);
		}
		if (canFleet)
		{
			std::vector<int> fk;
			for (int k = 0; k < FK_COUNT; ++k) { if (s_c.tech >= FLEET_TECH[k]) { fk.push_back(k); } }
			const auto pb = panelButtons(pr, static_cast<int>(fk.size()));
			static WzText s_fleetBtn[FK_COUNT];
			for (size_t fb = 0; fb < fk.size(); ++fb)
			{
				const int k = fk[fb];
				const bool can = s_c.power >= FLEET_COST[k] && s_c.manpower >= FLEET_CREW[k] && static_cast<int>(s_fleets.size()) < MAX_FLEETS;
				drawBtn(pb[fb], gettext(FLEET_SHORT[k]), can, rgba(30, 50, 80, 235), rgba(60, 90, 140, 245), s_fleetBtn[k], font_small);
			}
		}
		if (isHQ)
		{
			const auto pb = panelButtons(pr, AT_COUNT);
			for (int t = 0; t < AT_COUNT; ++t)
			{
				const bool can = s_c.power >= raiseCost(t, 0, 1) && s_c.manpower >= raiseCrew(t, 0, 1) && static_cast<int>(s_armies.size()) < MAX_ARMIES;
				drawBtn(pb[static_cast<size_t>(t)], gettext(ARMY_SHORT[t]), can, rgba(40, 70, 60, 235), rgba(60, 110, 90, 245), texts->raiseBtn[t], font_small);
			}
		}
	}
	// --- Feldzug gewonnen / verloren
	// (05.12. M4) verloren erst ohne eigenen Sektor in allen Regionen (und ohne Verband im Durchzug); "befreit" gilt der angezeigten Region
	int oOil = 0, oOwned = 0;
	otherRegionsOwned(oOil, oOwned);
	const int mine = ownedBy(1), land = ownedBy(1) + ownedBy(2) + ownedBy(3) + ownedBy(4) + ownedBy(5);
	const bool lost = mine + oOwned == 0 && s_transit.empty();
	if (lost || (mine > 0 && mine == land))
	{
		texts->banner.setText(lost ? _("CAMPAIGN LOST - start a new campaign at the bottom right") : WzString::fromUtf8(astringf(_("%s IS LIBERATED!"), s_d.title.c_str())), font_large);
		const float tw = static_cast<float>(texts->banner.width()) + 60.f, th = static_cast<float>(iV_GetTextLineSize(font_large)) + 30.f;
		const float tx = (W - tw) / 2.f, ty = l.vy0 + (l.vy1 - l.vy0) * 0.42f;
		pie_DrawRoundedBox(tx, ty, tx + tw, ty + th, rgba(10, 30, 32, 235), 3.f, lost ? rgba(255, 110, 90, 240) : rgba(120, 255, 150, 240), 2.f);
		texts->banner.render(tx + 30.f, ty + th / 2.f + static_cast<float>(iV_GetTextLineSize(font_large)) / 3.f, lost ? rgba(255, 190, 170, 255) : rgba(190, 255, 200, 255));
	}
	// --- (04.12.) Einheiten-Leiste: 3D-Karten der Einheiten des gewaehlten Verbands (einklappbar)
	{
		const CardsRect cr = cardsPanel(l);
		if (cr.ok && zoomSector < 0)
		{
			const bool over = inBtn(cr.toggle, mxp, myp);
			uiDrawFrame(UIP_CARDS, cr.x0, cr.y0, cr.x1, cr.y1, mxp, myp);   // (07.12.) ziehbarer Rahmen
			pie_DrawRoundedBox(cr.x0, cr.y0, cr.x1, cr.y1, rgba(10, 26, 28, 225), 3.f, rgba(120, 200, 170, 200), 1.f);
			pie_DrawRoundedBox(cr.toggle.x0, cr.toggle.y0, cr.toggle.x1, cr.toggle.y1, over ? rgba(40, 90, 80, 240) : rgba(20, 50, 48, 235), 3.f, rgba(150, 230, 190, 220), 1.f);
			const int army = (s_selArmy >= 0 && s_selArmy < static_cast<int>(s_armies.size())) ? s_selArmy : (selected >= 0 ? armyAt(selected) : -1);
			texts->cardToggle.setText(WzString::fromUtf8(astringf("%s %s", s_cardsOpen ? "[-]" : "[+]", _("Units"))), font_regular_bold);
			texts->cardToggle.render(cr.toggle.x0 + 10.f, (cr.toggle.y0 + cr.toggle.y1) / 2.f + static_cast<float>(iV_GetTextLineSize(font_regular_bold)) / 3.f, rgba(220, 255, 230, 255));
			if (s_cardsOpen)
			{
				// Bild oben (deutlich verkleinert): Basenart des gewaehlten Sektors bzw. Art des Verbands
				float imgBottom = cr.toggle.y1;
				int art = -1;
				std::string artTitle;
				if (army >= 0) { art = artForArmy(s_armies[static_cast<size_t>(army)].type); }
				else if (selected >= 0 && selected < static_cast<int>(s_d.sectors.size()))
				{
					const Sector &q = s_d.sectors[static_cast<size_t>(selected)];
					const bool own = isBase(selected), theirs = enemyBaseVisible(selected);
					if (own || theirs)
					{
						const int kind = (own && selected == s_d.hq[1]) ? BK_BASE : q.kind;
						art = artForKind(kind);
						artTitle = (own && selected == s_d.hq[1]) ? std::string(_("Headquarters")) : std::string(gettext(BASE_NAME[std::clamp(kind, 0, BK_COUNT - 1)]));
						if (theirs) { artTitle = astringf("%s - %s", ownerName(q.owner).c_str(), artTitle.c_str()); }
					}
				}
				gfx_api::texture *at = artTexture(art);
				if (at != nullptr)
				{
					const float iw = std::min(cr.x1 - cr.x0 - 20.f, 170.f), ix = (cr.x0 + cr.x1 - iw) / 2.f, iy = cr.toggle.y1 + 10.f;
					iV_DrawImageAnisotropic(*at, Vector2i(static_cast<int>(ix), static_cast<int>(iy)), Vector2f(0.f, 0.f), Vector2f(iw, iw), 0.f, rgba(255, 255, 255, 255));
					iV_Box(static_cast<int>(ix), static_cast<int>(iy), static_cast<int>(ix + iw), static_cast<int>(iy + iw), rgba(150, 230, 190, 200));
					imgBottom = iy + iw;
				}
				if (army < 0)
				{
					texts->cardHead.setText(artTitle.empty() ? WzString(_("Select a strike force to see its units.")) : WzString::fromUtf8(artTitle), font_small);
					texts->cardHead.render(cr.x0 + 10.f, imgBottom + 20.f, artTitle.empty() ? rgba(200, 220, 210, 255) : rgba(255, 236, 170, 255));
				}
				else
				{
					const Army &a = s_armies[static_cast<size_t>(army)];
					texts->cardHead.setText(WzString::fromUtf8(astringf("%s (%d %%)", armyName(a).c_str(), a.strength)), font_small);
					texts->cardHead.render(cr.x0 + 10.f, imgBottom + 20.f, rgba(255, 236, 170, 255));
					// Zusammensetzung wie in der Schlacht: die freien Entwuerfe des Verbands, reihum
					std::vector<std::pair<const modcqunits::Design *, int>> comp;
					const std::vector<const modcqunits::Design *> list = modcqunits::armyDesigns(a.type);
					const int n = list.empty() ? 0 : armyUnits(a);
					for (int k = 0; k < n; ++k)
					{
						const modcqunits::Design *dd = list[static_cast<size_t>(k) % list.size()];
						auto f = std::find_if(comp.begin(), comp.end(), [dd](const std::pair<const modcqunits::Design *, int> &e) { return e.first == dd; });
						if (f == comp.end()) { comp.push_back({dd, 1}); } else { f->second++; }
					}
					if (comp.empty())
					{
						texts->cardText[0].setText(_("No design unlocked yet - open Research."), font_small);
						texts->cardText[0].render(cr.x0 + 10.f, imgBottom + 44.f, rgba(255, 200, 150, 255));
					}
					// (Wunsch 18:19 "Einheiten am rechten Rand viel kleiner") je Einheit eine Zeile: kleines 3D-Bild, daneben Anzahl und Name
					const float icon = 40.f, rowH = icon + 6.f;
					float lastRowBottom = imgBottom + 50.f;
					for (size_t k = 0; k < comp.size() && k < 12; ++k)
					{
						const float cx0 = cr.x0 + 10.f, cy0 = imgBottom + 30.f + static_cast<float>(k) * rowH;
						if (cy0 + icon > cr.y1 - 6.f) { break; }
						const modcqunits::Design &dd = *comp[k].first;
						std::vector<std::string> turrets = dd.weapons;
						if (turrets.empty() && !dd.sensor.empty()) { turrets.push_back(dd.sensor); }
						const bool drawn = modfleetsui::drawUnitPreview(dd.body, dd.prop, turrets, static_cast<int>(cx0), static_cast<int>(cy0), static_cast<int>(cx0 + icon), static_cast<int>(cy0 + icon));
						if (!drawn) { pie_DrawRoundedBox(cx0, cy0, cx0 + icon, cy0 + icon, rgba(16, 30, 40, 235), 3.f, rgba(90, 160, 200, 200), 1.f); }
						std::string nm = dd.name;
						const size_t maxCh = static_cast<size_t>(std::max(10.f, (cr.x1 - cx0 - icon - 14.f) / 5.8f)) - 3;
						if (nm.size() > maxCh) { nm = nm.substr(0, maxCh - 1) + "."; }
						texts->cardText[k].setText(WzString::fromUtf8(astringf("%dx %s", comp[k].second, nm.c_str())), font_small);
						lastRowBottom = cy0 + icon;
						texts->cardText[k].render(cx0 + icon + 8.f, cy0 + icon / 2.f + 4.f, rgba(220, 240, 230, 255));
					}
					// noch gesperrte Entwuerfe dieser Art: was fehlt noch (Klick = Forschungsziel)
					s_lockedRows.clear();
					const std::vector<const modcqunits::Design *> locked = modcqunits::lockedFor(a.type);
					float ly = lastRowBottom + 26.f;
					if (!locked.empty() && ly + 40.f < cr.y1)
					{
						texts->lockHead.setText(_("Still locked (click = research goal):"), font_small);
						texts->lockHead.render(cr.x0 + 10.f, ly, rgba(255, 220, 150, 255));
						ly += 10.f;
					}
					const std::string goal = modcqunits::goal();
					for (size_t k = 0; k < locked.size() && k < 6; ++k)
					{
						int steps = 0;
						const std::vector<std::string> miss = modcqunits::missingFor(*locked[k], &steps);
						if (miss.empty()) { continue; }
						std::string need;
						for (const std::string &m : miss)
						{
							const modcqunits::Topic *tp = modcqunits::topic(m);
							need += (need.empty() ? "" : ", ") + (tp != nullptr ? tp->name : m);
						}
						const float y0r = ly + 6.f, y1r = y0r + 38.f;
						if (y1r > cr.y1 - 4.f) { break; }
						const bool isGoal = std::find(miss.begin(), miss.end(), goal) != miss.end();
						const bool overRow = mxp >= cr.x0 + 6.f && mxp < cr.x1 - 6.f && myp >= y0r && myp < y1r;
						pie_DrawRoundedBox(cr.x0 + 6.f, y0r, cr.x1 - 6.f, y1r, overRow ? rgba(60, 50, 20, 235) : rgba(30, 26, 14, 220), 3.f, isGoal ? rgba(255, 210, 90, 255) : rgba(140, 110, 60, 200), isGoal ? 2.f : 1.f);
						std::string nm = locked[k]->name;
						const size_t maxCh = static_cast<size_t>(std::max(12.f, (cr.x1 - cr.x0 - 24.f) / 5.8f));
						if (nm.size() > maxCh) { nm = nm.substr(0, maxCh - 1) + "."; }
						std::string line2 = astringf(_("missing: %s (%d steps)"), need.c_str(), steps);
						if (line2.size() > maxCh) { line2 = line2.substr(0, maxCh - 1) + "."; }
						texts->lockName[k].setText(WzString::fromUtf8(nm), font_small);
						texts->lockName[k].render(cr.x0 + 12.f, y0r + 15.f, rgba(240, 230, 210, 255));
						texts->lockNeed[k].setText(WzString::fromUtf8(line2), font_small);
						texts->lockNeed[k].render(cr.x0 + 12.f, y0r + 32.f, isGoal ? rgba(255, 220, 120, 255) : rgba(200, 180, 150, 255));
						s_lockedRows.push_back({cr.x0 + 6.f, y0r, cr.x1 - 6.f, y1r, miss.front(), locked[k]->name});
						ly = y1r;
					}
				}
			}
		}
	}
	// (04.12.) Rome-TW-Stil: links die eigene Seite, rechts der Gegner, darunter das Kraefteverhaeltnis als Balken
	auto ownerColour = [](int o) { return o >= 0 && o < static_cast<int>(s_d.owners.size()) ? s_d.owners[static_cast<size_t>(o)].colour : rgba(255, 140, 120, 255); };
	auto drawForces = [&](const AlertRect &a, const std::vector<std::string> &mine, const std::vector<std::string> &theirs, int chance, PIELIGHT ec) {
		const float lh2 = static_cast<float>(iV_GetTextLineSize(font_regular)) + 4.f, colW = (a.x1 - a.x0 - 60.f) / 2.f;
		const float cy0 = a.y0 + 70.f;
		texts->forceHead[0].setText(_("Your side"), font_regular_bold);
		texts->forceHead[0].render(a.x0 + 22.f, cy0, rgba(150, 255, 170, 255));
		texts->forceHead[1].setText(_("Enemy"), font_regular_bold);
		texts->forceHead[1].render(a.x0 + 38.f + colW, cy0, rgba(ec.byte.r, ec.byte.g, ec.byte.b, 255));
		for (size_t k = 0; k < 5; ++k)
		{
			const float yy = cy0 + lh2 * static_cast<float>(k + 1) + 4.f;
			if (k < mine.size()) { texts->forceL[k].setText(WzString::fromUtf8(mine[k]), font_regular); texts->forceL[k].render(a.x0 + 22.f, yy, rgba(220, 240, 225, 255)); }
			if (k < theirs.size()) { texts->forceR[k].setText(WzString::fromUtf8(theirs[k]), font_regular); texts->forceR[k].render(a.x0 + 38.f + colW, yy, rgba(240, 225, 215, 255)); }
		}
		pie_UniTransBoxFill(a.x0 + 30.f + colW, cy0 - 14.f, a.x0 + 31.f + colW, cy0 + lh2 * 5.5f, rgba(200, 200, 180, 120));
		const float bx0 = a.x0 + 22.f, bx1 = a.x1 - 22.f, by0 = a.y1 - 100.f, by1 = a.y1 - 76.f, mid = bx0 + (bx1 - bx0) * static_cast<float>(chance) / 100.f;
		pie_UniTransBoxFill(bx0, by0, mid, by1, rgba(60, 170, 90, 235));
		pie_UniTransBoxFill(mid, by0, bx1, by1, rgba(ec.byte.r / 2 + 60, ec.byte.g / 3 + 20, ec.byte.b / 3 + 20, 235));
		iV_Box(static_cast<int>(bx0), static_cast<int>(by0), static_cast<int>(bx1), static_cast<int>(by1), rgba(230, 230, 210, 220));
		texts->forceBar.setText(WzString::fromUtf8(astringf(_("Balance of power - chance %d %%"), chance)), font_regular_bold);
		texts->forceBar.render((bx0 + bx1 - static_cast<float>(texts->forceBar.width())) / 2.f, (by0 + by1) / 2.f + static_cast<float>(iV_GetTextLineSize(font_regular_bold)) / 3.f, rgba(255, 255, 245, 255));
	};
	// --- Angriff von New Paradigm: Entscheidung
	if (s_c.alert >= 0 && s_c.alert < static_cast<int>(s_d.sectors.size()) && zoomSector < 0)
	{
		const Sector &as = s_d.sectors[static_cast<size_t>(s_c.alert)];
		float x0, y0, x1, y1; sectorRect(l, s_c.alert, x0, y0, x1, y1);
		const bool blink = (realTime / 300) % 2 == 0;
		pie_UniTransBoxFill(x0, y0, x1, y1, rgba(255, 80, 60, blink ? 120 : 60));
		iV_Box(static_cast<int>(x0), static_cast<int>(y0), static_cast<int>(x1), static_cast<int>(y1), rgba(255, 140, 120, 255));
		const AlertRect a = alertPanel(l);
		pie_DrawRoundedBox(a.x0, a.y0, a.x1, a.y1, rgba(28, 14, 12, 240), 3.f, rgba(255, 120, 100, 240), 2.f);
		texts->alertTitle.setText(WzString::fromUtf8(astringf(_("%s attacks %s! (%s)"), ownerName(s_alertOwner).c_str(), as.name.c_str(), gettext(SIZE_NAME[std::clamp(s_alertSize, 1, 4)]))), font_medium_bold);
		texts->alertTitle.render(a.x0 + 22.f, a.y0 + 22.f + static_cast<float>(iV_GetTextLineSize(font_large)) * 0.8f, rgba(255, 210, 190, 255));
		{
			const int da = armyAt(s_c.alert);
			std::vector<std::string> ourSide, theirs;
			if (da >= 0) { const Army &aa = s_armies[static_cast<size_t>(da)]; ourSide.push_back(astringf(_("%s - %d units (%d %%)"), armyName(aa).c_str(), armyUnits(aa), aa.strength)); }
			else { ourSide.push_back(astringf(_("Militia: %d crew"), std::min(s_c.manpower, ATTACK_CREW))); }
			if (isBase(s_c.alert)) { ourSide.push_back(_("Base in the sector: +10 %")); }
			if (airCover(1, s_c.alert)) { ourSide.push_back(_("Air cover: +8 %")); }
			if (as.terrain == "Mountains") { ourSide.push_back(_("Mountains: +5 %")); }
			ourSide.push_back(astringf(_("Battle budget: %d energy"), std::max(ATTACK_ALLOT, std::min(s_c.power, ATTACK_ALLOT))));
			theirs.push_back(astringf("%s %s", ownerName(s_alertOwner).c_str(), gettext(SIZE_NAME[std::clamp(s_alertSize, 1, 4)])));
			theirs.push_back(astringf(_("about %d units"), SIZE_UNITS[std::clamp(s_alertSize, 1, 4)]));
			if (as.shelled > 0) { theirs.push_back(astringf(_("Our sector is under fire: -%d %%"), as.shelled * 3 / 10)); }
			drawForces(a, ourSide, theirs, autoChance(s_c.alert, true, da), ownerColour(s_alertOwner));
		}
		const BtnRect *br[3] = {&a.defend, &a.autoRes, &a.yield};
		const char *bl[3] = {_("DEFEND (play)"), _("Calculate"), _("Evacuate")};
		for (int i = 0; i < 3; ++i)
		{
			const bool over = inBtn(*br[i], mxp, myp);
			pie_DrawRoundedBox(br[i]->x0, br[i]->y0, br[i]->x1, br[i]->y1, i == 0 ? (over ? rgba(150, 60, 40, 245) : rgba(110, 40, 28, 235)) : (over ? rgba(70, 90, 90, 240) : rgba(40, 50, 50, 230)), 3.f, rgba(255, 190, 160, 220), 1.f);
			texts->alertBtn[i].setText(bl[i], font_regular_bold);
			texts->alertBtn[i].render((br[i]->x0 + br[i]->x1 - static_cast<float>(texts->alertBtn[i].width())) / 2.f, (br[i]->y0 + br[i]->y1) / 2.f + static_cast<float>(iV_GetTextLineSize(font_regular_bold)) / 3.f, rgba(255, 240, 230, 255));
		}
	}
	// --- Verband vor einem feindlichen Sektor: Entscheidung
	if (s_fight >= 0 && s_fight < static_cast<int>(s_armies.size()) && zoomSector < 0)
	{
		const Army &fa = s_armies[static_cast<size_t>(s_fight)];
		if (fa.target >= 0 && fa.target < static_cast<int>(s_d.sectors.size()))
		{
			const Sector &ts = s_d.sectors[static_cast<size_t>(fa.target)];
			float x0, y0, x1, y1; sectorRect(l, fa.target, x0, y0, x1, y1);
			const bool blink = (realTime / 300) % 2 == 0;
			pie_UniTransBoxFill(x0, y0, x1, y1, rgba(255, 200, 60, blink ? 110 : 50));
			iV_Box(static_cast<int>(x0), static_cast<int>(y0), static_cast<int>(x1), static_cast<int>(y1), rgba(255, 220, 120, 255));
			const AlertRect a = alertPanel(l);
			pie_DrawRoundedBox(a.x0, a.y0, a.x1, a.y1, rgba(14, 30, 22, 240), 3.f, rgba(240, 210, 110, 240), 2.f);
			texts->alertTitle.setText(WzString::fromUtf8(astringf(_("%s at %s (%s)"), armyName(fa).c_str(), ts.name.c_str(), ownerName(ts.owner).c_str())), font_medium_bold);
			texts->alertTitle.render(a.x0 + 22.f, a.y0 + 22.f + static_cast<float>(iV_GetTextLineSize(font_large)) * 0.8f, rgba(255, 235, 170, 255));
			{
				std::vector<std::string> ourSide, theirs;
				ourSide.push_back(astringf(_("%s - %d units (%d %%)"), armyName(fa).c_str(), armyUnits(fa), fa.strength));
				if (fa.type == AT_ARTY && isFaction(ts.owner)) { ourSide.push_back(_("Artillery against positions: +5 %")); }
				if (fa.type == AT_AA) { ourSide.push_back(_("Air defence on the ground: -8 %")); }
				if (airCover(1, fa.target)) { ourSide.push_back(_("Air cover: +8 %")); }
				ourSide.push_back(astringf(_("Battle budget: %d energy"), std::min(s_c.power, ATTACK_ALLOT)));
				theirs.push_back(isFaction(ts.owner) ? astringf(_("%s - garrison with base"), ownerName(ts.owner).c_str()) : astringf(_("%s - scattered bands"), ownerName(ts.owner).c_str()));
				if (isFaction(ts.owner)) { theirs.push_back(astringf(_("Neighbouring sectors: %d (-3 %% each)"), enemyNeighbours(fa.target))); }
				if (enemyBaseVisible(fa.target)) { theirs.push_back(astringf(_("Enemy %s in the sector"), gettext(BASE_NAME[std::clamp(ts.kind, 0, BK_COUNT - 1)]))); }
				if (ts.shelled > 0) { theirs.push_back(astringf(_("Under our fire: -%d %%"), ts.shelled * 3 / 10)); }
				if (ts.terrain == "Mountains") { theirs.push_back(_("Mountains: -5 % for the attacker")); }
				drawForces(a, ourSide, theirs, autoChance(fa.target, false, s_fight), ownerColour(ts.owner));
			}
			const BtnRect *br[3] = {&a.defend, &a.autoRes, &a.yield};
			const char *bl[3] = {_("ATTACK (play)"), _("Calculate"), _("Hold")};
			for (int i = 0; i < 3; ++i)
			{
				const bool over = inBtn(*br[i], mxp, myp);
				pie_DrawRoundedBox(br[i]->x0, br[i]->y0, br[i]->x1, br[i]->y1, i == 0 ? (over ? rgba(150, 60, 40, 245) : rgba(110, 40, 28, 235)) : (over ? rgba(70, 90, 90, 240) : rgba(40, 50, 50, 230)), 3.f, rgba(255, 220, 160, 220), 1.f);
				texts->alertBtn[i].setText(bl[i], font_regular_bold);
				texts->alertBtn[i].render((br[i]->x0 + br[i]->x1 - static_cast<float>(texts->alertBtn[i].width())) / 2.f, (br[i]->y0 + br[i]->y1) / 2.f + static_cast<float>(iV_GetTextLineSize(font_regular_bold)) / 3.f, rgba(255, 240, 230, 255));
			}
		}
	}
	// --- (04.12.) Gefechtsbericht nach dem Ausrechnen (Rome-TW-Stil)
	if (s_report.open)
	{
		pie_UniTransBoxFill(0.f, 0.f, W, H, rgba(0, 0, 0, 110));
		const ReportRect r = reportPanel(l);
		const PIELIGHT hc = s_report.won ? rgba(150, 255, 170, 255) : rgba(255, 150, 130, 255);
		pie_DrawRoundedBox(r.x0, r.y0, r.x1, r.y1, s_report.won ? rgba(12, 36, 24, 245) : rgba(36, 16, 14, 245), 3.f, hc, 2.f);
		texts->reportHead.setText(WzString::fromUtf8(astringf("%s - %s", s_report.head.c_str(), s_report.sector.c_str())), font_large);
		texts->reportHead.render(r.x0 + 22.f, r.y0 + 22.f + static_cast<float>(iV_GetTextLineSize(font_large)) * 0.8f, hc);
		const float lh3 = static_cast<float>(iV_GetTextLineSize(font_regular)) + 6.f;
		for (size_t k = 0; k < s_report.lines.size() && k < 5; ++k)
		{
			texts->reportLine[k].setText(WzString::fromUtf8(s_report.lines[k]), font_regular);
			texts->reportLine[k].render(r.x0 + 26.f, r.y0 + 84.f + lh3 * static_cast<float>(k), k + 1 == s_report.lines.size() ? rgba(255, 240, 190, 255) : rgba(225, 235, 225, 255));
		}
		const bool over = inBtn(r.ok, mxp, myp);
		pie_DrawRoundedBox(r.ok.x0, r.ok.y0, r.ok.x1, r.ok.y1, over ? rgba(70, 120, 100, 245) : rgba(40, 70, 60, 235), 3.f, rgba(190, 240, 210, 220), 1.f);
		texts->reportOk.setText(_("Continue"), font_regular_bold);
		texts->reportOk.render((r.ok.x0 + r.ok.x1 - static_cast<float>(texts->reportOk.width())) / 2.f, (r.ok.y0 + r.ok.y1) / 2.f + static_cast<float>(iV_GetTextLineSize(font_regular_bold)) / 3.f, rgba(240, 255, 240, 255));
	}
	// --- (04.12.) Fenster "Neuer Feldzug"
	if (s_setupOpen)
	{
		pie_UniTransBoxFill(0.f, 0.f, W, H, rgba(0, 0, 0, 120));
		const SetupRect r = setupPanel(l);
		pie_DrawRoundedBox(r.x0, r.y0, r.x1, r.y1, rgba(12, 34, 36, 245), 3.f, rgba(150, 230, 190, 240), 2.f);
		texts->setupTitle.setText(_("New campaign"), font_large);
		texts->setupTitle.render(r.x0 + 22.f, r.y0 + 22.f + static_cast<float>(iV_GetTextLineSize(font_large)) * 0.8f, rgba(190, 255, 210, 255));
		texts->setupText.setText(s_setupConfirm ? WzString::fromUtf8(astringf(_("Really start a new campaign? The current one (day %d) is kept under 'Saved campaigns - saved automatically'."), static_cast<int>(s_c.day)))
		                                        : WzString(_("Enemies (click to switch on/off) - the current campaign is saved automatically:")), font_regular);
		texts->setupText.render(r.x0 + 22.f, r.y0 + 78.f, rgba(220, 236, 225, 255));
		for (int k = 0; k < 4; ++k)
		{
			const int o = SETUP_OWNER[k];
			const bool on = (s_setupEnemies & (1 << o)) != 0, over = inBtn(r.tog[k], mxp, myp);
			const PIELIGHT oc = o < static_cast<int>(s_d.owners.size()) ? s_d.owners[static_cast<size_t>(o)].colour : rgba(200, 200, 200, 255);
			pie_DrawRoundedBox(r.tog[k].x0, r.tog[k].y0, r.tog[k].x1, r.tog[k].y1, on ? rgba(30, 80, 60, 240) : (over ? rgba(50, 60, 60, 235) : rgba(28, 34, 36, 235)), 3.f, on ? oc : rgba(110, 120, 120, 200), on ? 2.f : 1.f);
			texts->setupTog[k].setText(WzString::fromUtf8(astringf("%s %s", on ? "[x]" : "[  ]", ownerName(o).c_str())), font_regular_bold);
			texts->setupTog[k].render((r.tog[k].x0 + r.tog[k].x1 - static_cast<float>(texts->setupTog[k].width())) / 2.f, (r.tog[k].y0 + r.tog[k].y1) / 2.f + static_cast<float>(iV_GetTextLineSize(font_regular_bold)) / 3.f,
			                         on ? rgba(240, 255, 240, 255) : rgba(160, 170, 170, 255));
		}
		const bool ok = setupValid();
		const BtnRect *bb[2] = {&r.start, &r.cancel};
		const char *bl2[2] = {s_setupConfirm ? _("Yes, start a new campaign") : _("Start campaign"), s_setupConfirm ? _("No") : _("Cancel")};
		for (int k = 0; k < 2; ++k)
		{
			const bool over = inBtn(*bb[k], mxp, myp), en = k == 1 || ok;
			pie_DrawRoundedBox(bb[k]->x0, bb[k]->y0, bb[k]->x1, bb[k]->y1, !en ? rgba(30, 32, 32, 220) : (k == 0 ? (over ? rgba(60, 140, 80, 245) : rgba(40, 100, 56, 235)) : (over ? rgba(70, 90, 90, 240) : rgba(40, 50, 50, 230))), 3.f, rgba(180, 240, 200, 220), 1.f);
			texts->setupBtn[k].setText(bl2[k], font_regular_bold);
			texts->setupBtn[k].render((bb[k]->x0 + bb[k]->x1 - static_cast<float>(texts->setupBtn[k].width())) / 2.f, (bb[k]->y0 + bb[k]->y1) / 2.f + static_cast<float>(iV_GetTextLineSize(font_regular_bold)) / 3.f, en ? rgba(240, 255, 240, 255) : rgba(120, 130, 130, 255));
		}
	}
	// --- (Nutzer 04.12. 22:56) Fenster "Spielstaende"
	if (s_savesOpen)
	{
		pie_UniTransBoxFill(0.f, 0.f, W, H, rgba(0, 0, 0, 120));
		const SavesRect r = savesPanel(l);
		pie_DrawRoundedBox(r.x0, r.y0, r.x1, r.y1, rgba(12, 34, 36, 245), 3.f, rgba(150, 230, 190, 240), 2.f);
		texts->saveTitle.setText(_("Saved campaigns"), font_large);
		texts->saveTitle.render(r.x0 + 22.f, r.y0 + 22.f + static_cast<float>(iV_GetTextLineSize(font_large)) * 0.8f, rgba(190, 255, 210, 255));
		const float lh = static_cast<float>(iV_GetTextLineSize(font_regular)) / 3.f;
		for (int k = 0; k <= SAVE_SLOTS; ++k)
		{
			const SlotMeta &m = s_slotMeta[static_cast<size_t>(k)];
			const float y = r.rowY[k];
			if ((k & 1) == 0) { pie_UniTransBoxFill(r.x0 + 12.f, y, r.x1 - 12.f, y + 40.f, rgba(20, 50, 50, 120)); }
			const std::string head = k == 0 ? std::string(_("Saved automatically")) : astringf(_("Slot %d"), k);
			texts->saveRow[k].setText(WzString::fromUtf8(astringf("%s:  %s", head.c_str(), m.used ? m.label.c_str() : _("empty"))), font_regular);
			texts->saveRow[k].render(r.x0 + 22.f, y + 20.f + lh, m.used ? rgba(225, 245, 230, 255) : rgba(140, 160, 155, 255));
			const BtnRect *bb[2] = {&r.save[k], &r.load[k]};
			const bool en[2] = {k > 0, m.used};
			const char *bl[2] = {_("Save here"), _("Load")};
			for (int b2 = 0; b2 < 2; ++b2)
			{
				if (b2 == 0 && k == 0) { continue; }
				const bool over = en[b2] && inBtn(*bb[b2], mxp, myp);
				pie_DrawRoundedBox(bb[b2]->x0, bb[b2]->y0, bb[b2]->x1, bb[b2]->y1, !en[b2] ? rgba(30, 32, 32, 220) : (over ? rgba(60, 140, 80, 245) : rgba(36, 90, 56, 235)), 3.f, rgba(180, 240, 200, 200), 1.f);
				WzText &tx = b2 == 0 ? texts->saveS[k] : texts->saveL[k];
				tx.setText(bl[b2], font_regular_bold);
				tx.render((bb[b2]->x0 + bb[b2]->x1 - static_cast<float>(tx.width())) / 2.f, (bb[b2]->y0 + bb[b2]->y1) / 2.f + static_cast<float>(iV_GetTextLineSize(font_regular_bold)) / 3.f,
				          en[b2] ? rgba(240, 255, 240, 255) : rgba(120, 130, 130, 255));
			}
		}
		const bool over = inBtn(r.close, mxp, myp);
		pie_DrawRoundedBox(r.close.x0, r.close.y0, r.close.x1, r.close.y1, over ? rgba(70, 90, 90, 240) : rgba(40, 50, 50, 230), 3.f, rgba(180, 240, 200, 220), 1.f);
		texts->saveClose.setText(_("Close"), font_regular_bold);
		texts->saveClose.render((r.close.x0 + r.close.x1 - static_cast<float>(texts->saveClose.width())) / 2.f, (r.close.y0 + r.close.y1) / 2.f + static_cast<float>(iV_GetTextLineSize(font_regular_bold)) / 3.f, rgba(240, 255, 240, 255));
	}
	modcqresearch::draw(W, H);   // (06.12.) Forschungsfenster auf der Karte
}
