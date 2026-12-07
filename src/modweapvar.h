// SPDX-License-Identifier: GPL-2.0-or-later
// MOD (Wunsch 07.12. 13:56 "die moeglichkeit auch alle waffen in der Hull forge zu modifizieren. das Modell zum Beispiel unabhaengig
// von der waffenart zu machen. Z.B. man kann eine Raketenbatterie Laser schiessen lassen. (und man koennte sogar die anzahl der
// laserstrahlen einstellen). Diese modularitaet einbauen."):
//  Waffen-Varianten = Wirkung (eine Waffe: Werte, Geschoss, Schaden, Forschung, Aufwertungen, KI) + Modell (eine beliebige andere Waffe:
//  Halterung, Rohr, Muendungen) + Zahl der Strahlen (Strahlwaffen). Gebaut in der Hull Forge (Seite "Weapons", modweapforge),
//  gespeichert in userdata/weapvariants/*.json, im Einheiten-Designer in der Waffenliste nach den Waffen (Kennzeichen "VAR").
//  Spielwerte bleiben die der Wirkungs-Waffe (keine eigenen Stats-Plaetze): Forschung, Aufwertungen, Netzspiel und KI unveraendert.
#pragma once

#include <cstddef>
#include <string>

struct DROID;
struct iIMDBaseShape;

namespace modweapvar
{

constexpr int MAX_BEAMS = 8;

struct Def
{
	std::string id;          ///< "WeapVar_<name>"
	std::string name;
	std::string effect;      ///< Waffen-ID: Wirkung
	std::string model;       ///< Waffen-ID: Aussehen
	int beams = 1;           ///< Strahlen je Schuss (nur Strahlwaffen, nur Anzeige - der Schaden bleibt der der Waffe)
	bool deleted = false;    ///< geloescht (Datei bleibt, damit alte Spielstaende/Entwuerfe laden)
	bool preset = false;     ///< aus dem Datenpaket
};

/// Ordner neu lesen: neue Varianten werden angehaengt, vorhandene aktualisiert (die Nummern bleiben in einer Sitzung gleich)
void refresh();
/// Zahl der Varianten (Nummer = Index + 1)
size_t count();
/// Variante mit Nummer skin (1..count), nullptr = keine
const Def *get(unsigned skin);
/// Nummer der Variante mit dieser ID (0 = unbekannt)
int skinOf(const std::string &id);
/// Index der Wirkungs-/Modell-Waffe in asWeaponStats (-1 = gibt es in diesem Datenpaket nicht)
int effectIndex(unsigned skin);
int modelIndex(unsigned skin);
/// Variante speichern (vergibt die ID beim ersten Speichern); err = Meldung
bool save(Def &d, std::string &err);
/// loeschen (geloescht markiert) / zurueckholen
bool remove(const std::string &id, std::string &err);
bool undelete(const std::string &id, std::string &err);

/// gueltige Variante der Waffe slot (Wirkung = die Waffe, die das Fahrzeug traegt), sonst 0
unsigned skin(const DROID *psDroid, int slot);
/// Modelle zum Zeichnen: das der Variante, sonst das der Waffe
const iIMDBaseShape *gunImd(const DROID *psDroid, int slot);
const iIMDBaseShape *mountImd(const DROID *psDroid, int slot);
/// fuer die Muendungslage (Spielzustand): im Netzspiel immer das Modell der Waffe selbst - gleich auf allen Rechnern
const iIMDBaseShape *gunImdSync(const DROID *psDroid, int slot);
const iIMDBaseShape *mountImdSync(const DROID *psDroid, int slot);
/// Strahlen je Schuss (1 ohne Variante)
int beams(const DROID *psDroid, int slot);

}
