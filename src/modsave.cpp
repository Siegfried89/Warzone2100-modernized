// SPDX-License-Identifier: GPL-2.0-or-later
// MOD: Mod-Zustand im Spielstand - siehe modsave.h
#include <nlohmann/json.hpp> // Must come before WZ includes

#include "modsave.h"
#include "modcarpet.h"
#include "modbiome.h"
#include "modguard.h"
#include "modlava.h"
#include "modparts.h"
#include "modinertia.h"
#include "modgroundfire.h"
#include "modruin.h"
#include "modrocket.h"
#include "modcontrol.h"
#include "modhelp.h"
#include "move.h"
#include "modroad.h"
#include "modburrow.h"
#include "modvoxel.h"
#include "modlayerdig.h"
#include "modrubble.h"
#include "modnestcrew.h"
#include "modgdiart.h"
#include "modduel.h"
#include "modairwar.h"
#include "modincoming.h"
#include "modfort.h"
#include "modbuild.h"
#include "modsalvage.h"
#include "modinvade.h"
#include "modicbm.h"
#include "modscfx.h"
#include "modsat.h"
#include "modnuke.h"
#include "modai.h"
#include "modrail.h"
#include "modmobilefactory.h"
#include "modairlift.h"
#include "modcombot.h"
#include "modcrates.h"
#include "modapc.h"
#include "modmines.h"
#include "modarty.h"
#include "modmorale.h"
#include "modtankguns.h"
#include "modammo.h"
#include "modslots_json.h"
#include "modshield.h"

#include "lib/framework/frame.h"
#include "lib/framework/physfs_ext.h"
#include "lib/framework/file.h"
#include "game.h"
#include "modfuel.h"
#include "modcybpower.h"
#include "modcable3d.h"
#include "modoil.h"
#include "modterrain.h"
#include "modwreck.h"
#include "modragdoll.h"
#include "modrecover.h"
#include "modlayer.h"
#include "modtunnel.h"
#include "modpaint.h"
#include "featuredef.h"
#include "feature.h"
#include "game_world.h"
#include "stats.h"

#include <vector>
#include "modbeam.h"
#include "modarms.h"

namespace modsave
{
namespace
{
std::string s_pending;

// (17.11.) Bauplan eines Wracks als Namen (robust gegen geaenderte Datenreihenfolge)
const COMPONENT_STATS *compStats(int type, uint32_t idx)
{
	switch (type)
	{
	case COMP_BODY: return idx < asBodyStats.size() ? &asBodyStats[idx] : nullptr;
	case COMP_BRAIN: return idx < asBrainStats.size() ? &asBrainStats[idx] : nullptr;
	case COMP_PROPULSION: return idx < asPropulsionStats.size() ? &asPropulsionStats[idx] : nullptr;
	case COMP_REPAIRUNIT: return idx < asRepairStats.size() ? &asRepairStats[idx] : nullptr;
	case COMP_ECM: return idx < asECMStats.size() ? &asECMStats[idx] : nullptr;
	case COMP_SENSOR: return idx < asSensorStats.size() ? &asSensorStats[idx] : nullptr;
	case COMP_CONSTRUCT: return idx < asConstructStats.size() ? &asConstructStats[idx] : nullptr;
	case COMP_WEAPON: return idx < asWeaponStats.size() ? &asWeaponStats[idx] : nullptr;
	default: return nullptr;
	}
}

nlohmann::json infoToJson(const modwreck::WreckInfo &in)
{
	nlohmann::json j = nlohmann::json::object();
	j["type"] = in.droidType;
	nlohmann::json parts = nlohmann::json::array();
	for (int c = 0; c < DROID_MAXCOMP; ++c)
	{
		const COMPONENT_STATS *s = compStats(c, in.parts[c]);
		parts.push_back(s != nullptr ? s->id.toUtf8() : std::string());
	}
	j["parts"] = parts;
	nlohmann::json weaps = nlohmann::json::array();
	for (unsigned i = 0; i < in.numWeaps && i < MAX_WEAPONS; ++i)
	{
		const COMPONENT_STATS *s = compStats(COMP_WEAPON, in.weaps[i]);
		weaps.push_back(s != nullptr ? s->id.toUtf8() : std::string());
	}
	j["weapons"] = weaps;
	if (in.slots.needsSave()) { j["modSlots"] = modslots::toJson(in.slots); }   // (23.11. 02:16)
	j["model"] = in.stats != nullptr ? in.stats->id.toUtf8() : std::string();
	return j;
}

bool infoFromJson(const nlohmann::json &j, modwreck::WreckInfo &out)
{
	if (!j.is_object()) { return false; }
	out = modwreck::WreckInfo();
	out.droidType = static_cast<uint8_t>(j.value("type", 0));
	const auto parts = j.find("parts");
	if (parts == j.end() || !parts->is_array()) { return false; }
	for (int c = 0; c < DROID_MAXCOMP && c < static_cast<int>(parts->size()); ++c)
	{
		const std::string nm = (*parts)[c].is_string() ? (*parts)[c].get<std::string>() : std::string();
		const int idx = nm.empty() ? 0 : getCompFromName(static_cast<COMPONENT_TYPE>(c), WzString::fromUtf8(nm));
		out.parts[c] = static_cast<uint32_t>(std::max(0, idx));
	}
	if (out.parts[COMP_BODY] == 0 && parts->size() > 0 && (*parts)[0].is_string() && !(*parts)[0].get<std::string>().empty())
	{
		const int idx = getCompFromName(COMP_BODY, WzString::fromUtf8((*parts)[0].get<std::string>()));
		if (idx < 0) { return false; }   // Rumpf gibt es nicht mehr
	}
	const auto weaps = j.find("weapons");
	if (weaps != j.end() && weaps->is_array())
	{
		for (const auto &w : *weaps)
		{
			if (out.numWeaps >= MAX_WEAPONS || !w.is_string()) { break; }
			const int idx = getCompFromName(COMP_WEAPON, WzString::fromUtf8(w.get<std::string>()));
			if (idx > 0) { out.weaps[out.numWeaps++] = static_cast<uint32_t>(idx); }
		}
	}
	const auto ms = j.find("modSlots");
	if (ms != j.end()) { modslots::fromJson(*ms, out.slots); }
	const std::string model = j.value("model", std::string());
	for (const FEATURE_STATS &fs : asFeatureStats) { if (fs.id.toUtf8() == model) { out.stats = &fs; break; } }
	return true;
}

template<typename T> void readArray(const nlohmann::json &j, const char *key, std::vector<T> &out)
{
	out.clear();
	const auto it = j.find(key);
	if (it == j.end() || !it->is_array()) { return; }
	for (const auto &v : *it)
	{
		if (v.is_number_integer()) { out.push_back(v.get<T>()); }
	}
}
}

/// (30.11.) der ganze Mod-Zustand als JSON (Spielstand und Schnappschuss im laufenden Spiel)
static nlohmann::json buildJson()
{
		nlohmann::json j = nlohmann::json::object();
		j["version"] = 1;
		j["biome"] = static_cast<int>(modbiome::active());   // MOD (01.12.): Gelaende-Variante (0 Standard, 1 Gruen, 2 Mayday-Wueste)
		{
			// MOD (03.12.): Welt-Aufbau (Planeten, Ebenen an/aus) und ob die Rohstoffe der weiteren Planeten schon gesetzt sind
			const modlayer::WorldConfig &wc = modlayer::config();
			j["world"] = nlohmann::json{ {"planets", wc.planets}, {"underground", wc.underground}, {"orbit", wc.orbit}, {"highOrbit", wc.highOrbit}, {"deep", wc.deep},
			                             {"emptySpace", wc.emptySpace} };
			j["worldExtras"] = modlayer::extrasPlaced();
		}
		std::vector<int> terrain, fuel;
		std::vector<int64_t> oil;
		modguard::run("modterrain", [&] { modterrain::saveState(terrain); });
		modguard::run("modfuel", [&] { modfuel::saveState(fuel); });
		modguard::run("modoil", [&] { modoil::saveState(oil); });
		std::vector<int> shields;
		modguard::run("modshield", [&] { modshield::saveState(shields); });   // MOD (18.11.): Schildkuppeln
		j["shields"] = shields;
		j["craters"] = terrain;
		j["fuel"] = fuel;
		{
			std::vector<int> cyb;
			modguard::run("modcybpower", [&] { modcybpower::saveState(cyb); });   // MOD (06.12.): Strom der Cyborgs
			j["cybPower"] = cyb;
		}
		j["oil"] = oil;
		std::vector<int64_t> basket;
		modguard::run("modlava", [&] { modlava::saveState(basket); });   // MOD (29.11.): Uranfaesser im Harvester-Korb
		j["uraniumBasket"] = basket;
		std::vector<int64_t> lava;
		modguard::run("modlava", [&] { modlava::saveFull(lava); });   // (Runde 2) Takt, Verteilungen, Restmengen der Lavafelder, Harvester
		j["lava"] = lava;
		// (Runde 4) Zustand je Einheit: Munition, Rumpf-MGs, Moral (Rueckzug nach schwerem Treffer)
		std::vector<int64_t> ammo, tankguns, morale;
		modguard::run("modammo", [&] { modammo::saveFull(ammo); }); modguard::run("modtankguns", [&] { modtankguns::saveFull(tankguns); }); modguard::run("modmorale", [&] { modmorale::saveFull(morale); });
		j["ammo"] = ammo; j["tankguns"] = tankguns; j["morale"] = morale;
		std::vector<int64_t> arty, mines;
		modguard::run("modarty", [&] { modarty::saveFull(arty); }); modguard::run("modmines", [&] { modmines::saveFull(mines); });   // Steilfeuer-Austritt, laufende Entschaerfungen
		j["arty"] = arty; j["mines"] = mines;
		std::vector<int64_t> craterq;
		modguard::run("modterrain", [&] { modterrain::saveFull(craterq); });   // noch einsinkende Krater, Entstehungszeiten
		j["craterq"] = craterq;
		std::vector<int64_t> parts;
		modguard::run("modparts", [&] { modparts::saveFull(parts); });   // Turm/Laufwerk je Einheit (Lebenspunkte, abgeschossen, gemerkte Waffen)
		j["partDamage"] = parts;
		std::vector<int64_t> inertia;
		modguard::run("modinertia", [&] { modinertia::saveFull(inertia); });   // Anlass-Verzoegerung beim Losfahren
		j["inertia"] = inertia;
		{ std::vector<int64_t> st_modgroundfire; modguard::run("modgroundfire", [&] { modgroundfire::saveFull(st_modgroundfire); }); j["groundfire"] = st_modgroundfire; }   // Bauwerke schiessen auf Bodenpunkt (Ziel, Ende)
		{ std::vector<int64_t> st_modruin; modguard::run("modruin", [&] { modruin::saveFull(st_modruin); }); j["ruins"] = st_modruin; }
		{ std::vector<int64_t> st_rocket; modguard::run("modrocket", [&] { modrocket::saveFull(st_rocket); }); j["rocketDest"] = st_rocket; }   // (04.12.) Raketenziel je Silo   // Ruinen (altes Bauwerk, Entstehungszeit, anstehende)
		{ std::vector<int64_t> st_modrecover; modguard::run("modrecover", [&] { modrecover::saveFull(st_modrecover); }); j["turretparts"] = st_modrecover; }   // abgeschossene Tuerme (Teile, wartende Fahrzeuge, Traeger)
		{ std::vector<int64_t> st_modpaint; modguard::run("modpaint", [&] { modpaint::saveFull(st_modpaint); }); j["paintorders"] = st_modpaint; }   // Schlachtplan-Befehle (Zeichnungen, Planauftraege, Minenraeumen, Bergetrupp)
		{ std::vector<int64_t> st_modcontrol; modguard::run("modcontrol", [&] { modcontrol::saveFull(st_modcontrol); }); j["playerorders"] = st_modcontrol; }   // Vorrang der Spieler-Befehle: Zeit des letzten Befehls je Einheit
		{ std::vector<int64_t> st_modhelp; modguard::run("modhelp", [&] { modhelp::saveFull(st_modhelp); }); j["helpcalls"] = st_modhelp; }   // Hilferufe: Sperrzeit je getroffener Einheit
		{ std::vector<int64_t> mv; modguard::run("modMove", [&] { modMoveSaveFull(mv); }); j["movement"] = mv; }   // Ausweich-Versuche, Anlauf der Laeufer
		{ std::vector<int64_t> st_modroad; modguard::run("modroad", [&] { modroad::saveFull(st_modroad); }); j["roads"] = st_modroad; }   // modroad
		{ std::vector<int64_t> st_modlayerdig; modguard::run("modlayerdig", [&] { modlayerdig::saveFull(st_modlayerdig); }); j["drills"] = st_modlayerdig; }   // modlayerdig
		{ std::vector<int64_t> st_burrow; modguard::run("modburrow", [&] { modburrow::saveFull(st_burrow); }); j["burrow"] = st_burrow; }   // (11.12.) Grabepanzer
		{ std::vector<int64_t> st_vox; modguard::run("modvoxel", [&] { modvoxel::saveFull(st_vox); }); j["voxel"] = st_vox; }   // (11.12.) Blockvolumen (Grabungen)
		{ std::vector<int64_t> st_rubble; modguard::run("modrubble", [&] { modrubble::saveFull(st_rubble); }); j["rubble"] = st_rubble; }   // (10.12.) Abbau-Brocken
		{ std::vector<int64_t> st_modnestcrew; modguard::run("modnestcrew", [&] { modnestcrew::saveFull(st_modnestcrew); }); j["nestcrew"] = st_modnestcrew; }   // modnestcrew
		{ std::vector<int64_t> st_modgdiart; modguard::run("modgdiart", [&] { modgdiart::saveFull(st_modgdiart); }); j["gdiart"] = st_modgdiart; }   // modgdiart
		{ std::vector<int64_t> st_modduel; modguard::run("modduel", [&] { modduel::saveFull(st_modduel); }); j["duels"] = st_modduel; }   // modduel
		{ std::vector<int64_t> st_modairwar; modguard::run("modairwar", [&] { modairwar::saveFull(st_modairwar); }); j["airwar"] = st_modairwar; }   // modairwar
		{ std::vector<int64_t> st_modincoming; modguard::run("modincoming", [&] { modincoming::saveFull(st_modincoming); }); j["incoming"] = st_modincoming; }   // modincoming
		{ std::vector<int64_t> st_modfort; modguard::run("modfort", [&] { modfort::saveFull(st_modfort); }); j["fortstuck"] = st_modfort; }   // modfort
		{ std::vector<int64_t> st_modbuild; modguard::run("modbuild", [&] { modbuild::saveFull(st_modbuild); }); j["fortbuild"] = st_modbuild; }   // Befestigungsbau: Auftraege, Zuschuett-Plaene, Helfer
		{ std::vector<int64_t> st_modsalvage; modguard::run("modsalvage", [&] { modsalvage::saveFull(st_modsalvage); }); j["salvage"] = st_modsalvage; }   // Beuteteile: Analysefortschritt
		{ std::vector<int64_t> st_modinvade; modguard::run("modinvade", [&] { modinvade::saveFull(st_modinvade); }); j["invade"] = st_modinvade; }   // Invade: laufende Uebernahmen, Verstaerker
		{ std::vector<int64_t> st_modicbm; modguard::run("modicbm", [&] { modicbm::saveFull(st_modicbm); }); j["icbm"] = st_modicbm; }   // modicbm
		{ std::vector<int64_t> st_modsat; modguard::run("modsat", [&] { modsat::saveFull(st_modsat); }); j["satellites"] = st_modsat; }   // modsat
		{ std::vector<int64_t> st_modnuke; modguard::run("modnuke", [&] { modnuke::saveFull(st_modnuke); }); j["nuke"] = st_modnuke; }   // modnuke
		{ std::vector<int64_t> st_modai; modguard::run("modai", [&] { modai::saveFull(st_modai); }); j["aiplanner"] = st_modai; }   // Computer-Spieler (Mod-Systeme): Zeitgeber und Zug-Phasen je Spieler
		{ std::vector<int64_t> st_modrail; modguard::run("modrail", [&] { modrail::saveFull(st_modrail); }); j["trains"] = st_modrail; }   // Zuege: Strecke, Lage, Tempo, gekuppelte Waggons
		{ std::vector<int64_t> st_modmobilefactory; modguard::run("modmobilefactory", [&] { modmobilefactory::saveFull(st_modmobilefactory); }); j["mobilefactory"] = st_modmobilefactory; }   // fahrende Fabrik: mitgefuehrter Sammelpunkt
		{ std::vector<int64_t> st_air; modguard::run("modairlift", [&] { modairlift::saveFull(st_air); }); j["airlift"] = st_air; }   // (03.12.) SupCom-Lufttransport: Faehren, Abholen, Evakuierung
		{ std::vector<int64_t> st_modcombot; modguard::run("modcombot", [&] { modcombot::saveFull(st_modcombot); }); j["combots"] = st_modcombot; }   // Combots: abgetrennte Teile, Teil-Trefferpunkte, Waffenmodus
		{ std::vector<int64_t> st_modcrates; modguard::run("modcrates", [&] { modcrates::saveFull(st_modcrates); }); j["crates"] = st_modcrates; }   // Munitionskisten: Lkw-Auftraege, Vorraete, Fabrik-Haufen
		{ std::vector<int64_t> st_modapc; modguard::run("modapc", [&] { modapc::saveFull(st_modapc); }); j["apc"] = st_modapc; }   // Insassen der Schuetzenpanzer/Truppenwaggons
		// (17.11.) Wracks (Alter, Lage, Bauplan) und Abschlepp-Lkw mit Ladung - nach dem Laden bergbar
		nlohmann::json wr = nlohmann::json::array();
		for (const modwreck::SavedWreck &w : modwreck::saveState())
		{
			nlohmann::json e = nlohmann::json::object();
			e["id"] = w.featureId; e["age"] = w.age; e["x"] = w.xe; e["y"] = w.ye;
			e["hh"] = w.halfH; e["hw"] = w.halfW; e["roll"] = w.rollTotal;
			if (w.hull) { e["hull"] = true; }
			if (w.full) { e["full"] = true; }   // (29.11.)
			if (w.hasInfo) { e["info"] = infoToJson(w.info); }
			wr.push_back(e);
		}
		j["wrecks"] = wr;
		nlohmann::json tw = nlohmann::json::array();
		for (const auto &t : modrecover::saveTows())
		{
			nlohmann::json e = nlohmann::json::object();
			e["droid"] = t.first;
			e["info"] = infoToJson(t.second);
			tw.push_back(e);
		}
		j["tows"] = tw;
		// (Wunsch 17.11.) Untergrund/Orbit: Ebene je Objekt + gebohrte Untergrund-Felder
		std::vector<int64_t> lobjs;
		std::vector<int> ldrills;
		modguard::run("modlayer", [&] { modlayer::saveState(lobjs, ldrills); });
		j["layerObjs"] = lobjs;
		j["layerDrills"] = ldrills;
		std::vector<int64_t> tunnels, plan;
		modguard::run("modtunnel", [&] { modtunnel::saveState(tunnels); });   // MOD (22.11.): Tunnel, Grabungen, Einheiten im Gang
		j["tunnels"] = tunnels;
		modguard::run("modpaint", [&] { modpaint::savePlan(plan); });        // MOD (22.11.): Angriffsplaner (Zonen, Brueckenkoepfe, Vektoren, Einheiten)
		j["planner"] = plan;
		return j;
}

void write(const std::string &folder)
{
	try
	{
		const nlohmann::json j = buildJson();
		const std::string path = folder + "/modstate.json";
		const std::string text = j.dump();
		if (!saveFile(path.c_str(), text.c_str(), text.size()))
		{
			debug(LOG_ERROR, "MOD: Mod-Zustand konnte nicht gespeichert werden (%s)", path.c_str());
		}
	}
	catch (const std::exception &e)
	{
		debug(LOG_ERROR, "MOD: Mod-Zustand: %s", e.what());
	}
}

void setPending(const std::string &folder)
{
	// (Runde 2, Sicherheit) Ordner des Spielstands: ".gam" am Ende abschneiden und doppelte '/' zusammenfassen - der Lader fuer das
	// neue Format uebergab "savegames//skirmish/<Name>.gam", modstate.json wurde darum nie gefunden: beim Laden gingen ALLE Mod-Zustaende
	// verloren (Krater, Tankfuellungen, Oelfaesser, Wracks, Schilde, Uran-Korb, Logistik)
	std::string f;
	f.reserve(folder.size());
	for (char c : folder) { if (c == '/' && !f.empty() && f.back() == '/') { continue; } f.push_back(c); }
	if (f.size() > 4 && f.compare(f.size() - 4, 4, ".gam") == 0) { f.resize(f.size() - 4); }
	while (!f.empty() && f.back() == '/') { f.pop_back(); }
	s_pending = f;
	// (03.12.) Ebene je Objekt schon jetzt (vor dem Laden der Objekte): Objekte anderer Ebenen nicht in die Heimatkarte eintragen
	const std::string path = f + "/modstate.json";
	std::vector<int64_t> lobjs;
	if (PHYSFS_exists(path.c_str()))
	{
		const auto j = parseJsonFile(path.c_str());
		if (j.has_value() && j->is_object()) { readArray(*j, "layerObjs", lobjs); }
	}
	modlayer::preloadObjectLayers(lobjs);
}

static void applyJson(const nlohmann::json *j);

void applyPending()
{
	if (s_pending.empty()) { return; }
	const std::string path = s_pending + "/modstate.json";
	s_pending.clear();
	if (!PHYSFS_exists(path.c_str()))
	{
		debug(LOG_INFO, "MOD: kein Mod-Zustand im Spielstand (%s) - Mod-Werte starten frisch", path.c_str());
		modlayer::setConfig(modlayer::WorldConfig{ 1, true, true, false });   // aeltere Spielstaende: Untergrund + Orbit
		modlayer::setExtrasPlaced(true);
		modbiome::setActive(modbiome::Biome::Standard);
		modguard::run("modbiome", [&] { modbiome::syncAfterLoad(); });
		return;
	}
	const auto j = parseJsonFile(path.c_str());
	if (!j.has_value() || !j->is_object()) { return; }
	applyJson(&*j);
}

/// (30.11.) Mod-Zustand aus JSON einsetzen (die Module sind leer: neues Spiel bzw. resetSimState)
static void applyJson(const nlohmann::json *j)
{
	try
	{
		// MOD (01.12.): Gelaende-Variante zuerst - aeltere Spielstaende ohne Eintrag sind Standard
		{
			const int bv = (j->contains("biome") && (*j)["biome"].is_number_integer()) ? (*j)["biome"].get<int>() : 0;
			modbiome::setActive(modbiome::fromInt(bv));
		}
		modguard::run("modbiome", [&] { modbiome::syncAfterLoad(); });
		{
			modlayer::WorldConfig wc{ 1, true, true, false };   // aeltere Spielstaende: Untergrund + Orbit, ein Planet
			if (j->contains("world") && (*j)["world"].is_object())
			{
				const nlohmann::json &w = (*j)["world"];
				wc.planets = w.value("planets", 1);
				wc.underground = w.value("underground", true);
				wc.deep = w.value("deep", true);   // (11.12.) aeltere Spielstaende: Tief-Untergrund kommt dazu (massiver Fels)
				wc.orbit = w.value("orbit", true);
				wc.highOrbit = w.value("highOrbit", false);
				wc.emptySpace = w.value("emptySpace", false);   // (11.12.)
			}
			modlayer::setConfig(wc);
			modlayer::setExtrasPlaced(!(j->contains("worldExtras") && (*j)["worldExtras"].is_boolean()) || (*j)["worldExtras"].get<bool>());
		}
		std::vector<int> terrain, fuel;
		std::vector<int64_t> oil;
		readArray(*j, "craters", terrain);
		readArray(*j, "fuel", fuel);
		readArray(*j, "oil", oil);
		modguard::run("modterrain", [&] { modterrain::loadState(terrain); });
		modguard::run("modfuel", [&] { modfuel::loadState(fuel); });
		{
			std::vector<int> cyb;
			readArray(*j, "cybPower", cyb);
			modguard::run("modcybpower", [&] { modcybpower::loadState(cyb); });
		}
		modguard::run("modoil", [&] { modoil::loadState(oil); });
		std::vector<int64_t> basket;
		readArray(*j, "uraniumBasket", basket);
		modguard::run("modlava", [&] { modlava::loadState(basket); });
		std::vector<int64_t> lava;
		readArray(*j, "lava", lava);
		modguard::run("modlava", [&] { modlava::loadFull(lava); });
		std::vector<int64_t> ammo, tankguns, morale;
		readArray(*j, "ammo", ammo); readArray(*j, "tankguns", tankguns); readArray(*j, "morale", morale);
		modguard::run("modammo", [&] { modammo::loadFull(ammo); }); modguard::run("modtankguns", [&] { modtankguns::loadFull(tankguns); }); modguard::run("modmorale", [&] { modmorale::loadFull(morale); });
		std::vector<int64_t> arty, mines;
		readArray(*j, "arty", arty); readArray(*j, "mines", mines);
		modguard::run("modarty", [&] { modarty::loadFull(arty); }); modguard::run("modmines", [&] { modmines::loadFull(mines); });
		std::vector<int64_t> craterq;
		readArray(*j, "craterq", craterq);
		modguard::run("modterrain", [&] { modterrain::loadFull(craterq); });   // nach loadState (die Krater-Zellen muessen schon da sein)
		std::vector<int64_t> parts;
		readArray(*j, "partDamage", parts);
		modguard::run("modparts", [&] { modparts::loadFull(parts); });
		std::vector<int64_t> inertia;
		readArray(*j, "inertia", inertia);
		modguard::run("modinertia", [&] { modinertia::loadFull(inertia); });
		modguard::run("modgroundfire", [&] { std::vector<int64_t> st_modgroundfire; readArray(*j, "groundfire", st_modgroundfire); modgroundfire::loadFull(st_modgroundfire); });
		modguard::run("modruin", [&] { std::vector<int64_t> st_modruin; readArray(*j, "ruins", st_modruin); modruin::loadFull(st_modruin); });
		modguard::run("modrocket", [&] { std::vector<int64_t> st_rocket; readArray(*j, "rocketDest", st_rocket); modrocket::loadFull(st_rocket); });
		modguard::run("modrecover", [&] { std::vector<int64_t> st_modrecover; readArray(*j, "turretparts", st_modrecover); modrecover::loadFull(st_modrecover); });
		modguard::run("modpaint", [&] { std::vector<int64_t> st_modpaint; readArray(*j, "paintorders", st_modpaint); modpaint::loadFull(st_modpaint); });
		modguard::run("modcontrol", [&] { std::vector<int64_t> st_modcontrol; readArray(*j, "playerorders", st_modcontrol); modcontrol::loadFull(st_modcontrol); });
		modguard::run("modhelp", [&] { std::vector<int64_t> st_modhelp; readArray(*j, "helpcalls", st_modhelp); modhelp::loadFull(st_modhelp); });
		modguard::run("modMove", [&] { std::vector<int64_t> mv; readArray(*j, "movement", mv); modMoveLoadFull(mv); });
		modguard::run("modroad", [&] { std::vector<int64_t> st_modroad; readArray(*j, "roads", st_modroad); modroad::loadFull(st_modroad); });
		modguard::run("modlayerdig", [&] { std::vector<int64_t> st_modlayerdig; readArray(*j, "drills", st_modlayerdig); modlayerdig::loadFull(st_modlayerdig); });
		modguard::run("modburrow", [&] { std::vector<int64_t> st_burrow; readArray(*j, "burrow", st_burrow); modburrow::loadFull(st_burrow); });
		modguard::run("modvoxel", [&] { std::vector<int64_t> st_vox; readArray(*j, "voxel", st_vox); modvoxel::loadFull(st_vox); });
		modguard::run("modrubble", [&] { std::vector<int64_t> st_rubble; readArray(*j, "rubble", st_rubble); modrubble::loadFull(st_rubble); });
		modguard::run("modnestcrew", [&] { std::vector<int64_t> st_modnestcrew; readArray(*j, "nestcrew", st_modnestcrew); modnestcrew::loadFull(st_modnestcrew); });
		modguard::run("modgdiart", [&] { std::vector<int64_t> st_modgdiart; readArray(*j, "gdiart", st_modgdiart); modgdiart::loadFull(st_modgdiart); });
		modguard::run("modduel", [&] { std::vector<int64_t> st_modduel; readArray(*j, "duels", st_modduel); modduel::loadFull(st_modduel); });
		modguard::run("modairwar", [&] { std::vector<int64_t> st_modairwar; readArray(*j, "airwar", st_modairwar); modairwar::loadFull(st_modairwar); });
		modguard::run("modincoming", [&] { std::vector<int64_t> st_modincoming; readArray(*j, "incoming", st_modincoming); modincoming::loadFull(st_modincoming); });
		modguard::run("modfort", [&] { std::vector<int64_t> st_modfort; readArray(*j, "fortstuck", st_modfort); modfort::loadFull(st_modfort); });
		modguard::run("modbuild", [&] { std::vector<int64_t> st_modbuild; readArray(*j, "fortbuild", st_modbuild); modbuild::loadFull(st_modbuild); });
		modguard::run("modsalvage", [&] { std::vector<int64_t> st_modsalvage; readArray(*j, "salvage", st_modsalvage); modsalvage::loadFull(st_modsalvage); });
		modguard::run("modinvade", [&] { std::vector<int64_t> st_modinvade; readArray(*j, "invade", st_modinvade); modinvade::loadFull(st_modinvade); });
		modguard::run("modicbm", [&] { std::vector<int64_t> st_modicbm; readArray(*j, "icbm", st_modicbm); modicbm::loadFull(st_modicbm); });
		modguard::run("modsat", [&] { std::vector<int64_t> st_modsat; readArray(*j, "satellites", st_modsat); modsat::loadFull(st_modsat); });
		modguard::run("modnuke", [&] { std::vector<int64_t> st_modnuke; readArray(*j, "nuke", st_modnuke); modnuke::loadFull(st_modnuke); });
		modguard::run("modai", [&] { std::vector<int64_t> st_modai; readArray(*j, "aiplanner", st_modai); modai::loadFull(st_modai); });
		modguard::run("modrail", [&] { std::vector<int64_t> st_modrail; readArray(*j, "trains", st_modrail); modrail::loadFull(st_modrail); });
		modguard::run("modmobilefactory", [&] { std::vector<int64_t> st_modmobilefactory; readArray(*j, "mobilefactory", st_modmobilefactory); modmobilefactory::loadFull(st_modmobilefactory); });
		modguard::run("modairlift", [&] { std::vector<int64_t> st_air; readArray(*j, "airlift", st_air); modairlift::loadFull(st_air); });
		modguard::run("modcombot", [&] { std::vector<int64_t> st_modcombot; readArray(*j, "combots", st_modcombot); modcombot::loadFull(st_modcombot); });
		modguard::run("modcrates", [&] { std::vector<int64_t> st_modcrates; readArray(*j, "crates", st_modcrates); modcrates::loadFull(st_modcrates); });
		modguard::run("modapc", [&] { std::vector<int64_t> st_modapc; readArray(*j, "apc", st_modapc); modapc::loadFull(st_modapc); });
		std::vector<int> shields;
		readArray(*j, "shields", shields);
		modguard::run("modshield", [&] { modshield::loadState(shields); });
		std::vector<modwreck::SavedWreck> wrecks;
		const auto wr = j->find("wrecks");
		if (wr != j->end() && wr->is_array())
		{
			for (const auto &e : *wr)
			{
				if (!e.is_object()) { continue; }
				modwreck::SavedWreck w;
				w.featureId = e.value("id", 0u);
				w.age = e.value("age", 0u);
				w.xe = e.value("x", 0); w.ye = e.value("y", 0);
				w.halfH = e.value("hh", 12); w.halfW = e.value("hw", 12); w.rollTotal = e.value("roll", 90);
				w.hull = e.value("hull", false);
				w.full = e.value("full", false);   // (29.11.)
				const auto in = e.find("info");
				w.hasInfo = in != e.end() && infoFromJson(*in, w.info);
				wrecks.push_back(w);
			}
		}
		modguard::run("modwreck", [&] { modwreck::loadState(wrecks, gameWorld); });
		std::vector<std::pair<uint32_t, modwreck::WreckInfo>> tows;
		const auto tw = j->find("tows");
		if (tw != j->end() && tw->is_array())
		{
			for (const auto &e : *tw)
			{
				modwreck::WreckInfo info;
				const auto in = e.is_object() ? e.find("info") : e.end();
				if (e.is_object() && in != e.end() && infoFromJson(*in, info)) { tows.emplace_back(e.value("droid", 0u), info); }
			}
		}
		modguard::run("modrecover", [&] { modrecover::loadTows(tows); });
		std::vector<int64_t> lobjs;
		std::vector<int> ldrills;
		readArray(*j, "layerObjs", lobjs);
		readArray(*j, "layerDrills", ldrills);
		modguard::run("modlayer", [&] { modlayer::loadState(lobjs, ldrills); });   // eingesetzt im ersten Spielschritt (wenn die Zusatzkarten stehen)
		// (27.11.) "crew" aelterer Spielstaende (MF-Besatzung, entfernt) wird ignoriert
		std::vector<int64_t> tunnels, plan;
		readArray(*j, "tunnels", tunnels);
		modguard::run("modtunnel", [&] { modtunnel::loadState(tunnels); });
		readArray(*j, "planner", plan);
		modguard::run("modpaint", [&] { modpaint::loadPlan(plan); });
		debug(LOG_INFO, "MOD: Mod-Zustand geladen (%zu Krater, %zu Tankfuellungen)", terrain.size() / 6, fuel.size() / 2);
	}
	catch (const std::exception &e)
	{
		debug(LOG_ERROR, "MOD: Mod-Zustand: %s", e.what());
	}
}

/// (30.11.) Spielzustand aller Mod-Module leeren (wie zwischen zwei Spielen), vor dem Einsetzen eines Schnappschusses
static void resetSimState()
{
	modoil::reset(); modwreck::reset(); modragdoll::reset(); modparts::reset(); modmorale::reset(); modincoming::reset(); modrecover::reset();
	modnestcrew::reset(); modcrates::reset(); modcontrol::reset(); modairlift::reset(); modtunnel::reset(); modterrain::reset();
	modfort::reset(); modbuild::reset(); modhelp::reset(); modammo::reset(); modtankguns::reset(); modinertia::reset();
	modmines::reset(); modfuel::reset(); modcybpower::reset(); modcable3d::reset(); modai::reset(); modshield::reset(); modmobilefactory::reset(); modairwar::reset();
	modgdiart::reset(); modarty::reset(); modapc::reset(); modrail::reset(); modroad::reset(); modnuke::reset(); modicbm::reset(); modscfx::reset();
	modsat::reset(); modbeam::reset(); modarms::reset(); modinvade::reset(); modlava::reset(); modsalvage::reset(); modlayerdig::reset(); modburrow::reset(); modrubble::reset(); modduel::reset();
	modcarpet::reset();
	modcombot::resetState(); modMoveClearState();
}

std::string captureState()
{
	try
	{
		return buildJson().dump();
	}
	catch (const std::exception &e)
	{
		debug(LOG_ERROR, "MOD: Mod-Zustand fuer den Schnappschuss: %s", e.what());
		return std::string();
	}
}

void restoreState(const std::string &text)
{
	resetSimState();
	if (text.empty()) { return; }
	const nlohmann::json j = nlohmann::json::parse(text, nullptr, false);
	if (!j.is_object()) { debug(LOG_ERROR, "MOD: Mod-Zustand des Schnappschusses unlesbar"); return; }
	applyJson(&j);
}
}
