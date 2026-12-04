// SPDX-License-Identifier: GPL-2.0-or-later
// MOD: leere Testkarte aus dem Tutorial-Menue (siehe modtestmap.h)

#include "modtestmap.h"

#include <cstring>
#include <memory>

#include <nlohmann/json.hpp>
#include <physfs.h>

#include "lib/framework/frame.h"
#include "lib/gamelib/gtime.h"
#include "lib/ivis_opengl/piepalette.h"
#include "lib/ivis_opengl/piestate.h"
#include "lib/netplay/netplay.h"

#include "advvis.h"
#include "display.h"
#include "display3d.h"
#include "challenge.h"
#include "frontend.h"
#include "game.h"
#include "game_world.h"
#include "init.h"
#include "levels.h"
#include "loadsave.h"
#include "multiplay.h"
#include "power.h"
#include "visibility.h"
#include "titleui/multiplayer.h"
#include "titleui/titleui.h"

namespace modtestmap
{
namespace
{
const char *const LEVEL = "Sk-Testleer-T1";
const char *const FILE_SETUP = "userdata/testmap.json";
bool s_armed = false;       // die laufende Partie ist die Testkarte
bool s_autostart = false;
bool s_prepared = false;    // aufgedeckt und Kasse gefuellt
bool s_titleReturn = false;

bool onTestMap()
{
	return s_armed && challengeActive && std::strstr(game.map, "Testleer") != nullptr;
}
} // namespace

bool launch(std::string &err)
{
	// wie das Testgelaende des Einheiten-Designers: Suchpfad und Level-Liste fuer Gefechte mit dem Mod, dann direkt in die Karte
	ingame.side = InGameSide::HOST_OR_SINGLEPLAYER;
	rebuildSearchPath(mod_multiplay, true);
	levShutDown();
	levInitialise();
	pal_Init();
	if (!buildMapList(false)) { debug(LOG_ERROR, "Testkarte: Kartenliste konnte nicht neu aufgebaut werden"); }
	if (levFindDataSet(LEVEL) == nullptr) { err = _("Test map missing in the mod (Sk-Testleer-T1)"); return false; }
	// Platz 2 ohne Team = geschlossen: nur ein Team -> die Partie endet nie; volle Technik, keine Scavenger, keine Startbasis
	nlohmann::json j = nlohmann::json::object();
	j["challenge"] = {{"name", "Test map"}, {"description", "Empty test map"}, {"difficulty", "Easy"}, {"map", LEVEL}, {"maxPlayers", 2},
	                  {"bases", 0}, {"powerLevel", 2}, {"scavengers", 0}, {"techLevel", 4}, {"version", 2}};
	j["locked"] = {{"position", true}};
	j["player_0"] = {{"team", 0}, {"position", 0}, {"colour", 0}};
	PHYSFS_mkdir("userdata");
	if (!saveJSONToFile(j, FILE_SETUP)) { err = _("Could not write the test map setup"); return false; }
	s_armed = true;
	s_autostart = true;
	s_prepared = false;
	s_titleReturn = false;
	SPinit(LEVEL_TYPE::SKIRMISH);
	sstrcpy(game.map, LEVEL);
	game.hash = levGetMapNameHash(game.map);
	game.maxPlayers = 2;
	sstrcpy(sRequestResult, FILE_SETUP);
	challengeFileName = sRequestResult;
	challengeActive = true;
	changeTitleUI(std::make_shared<WzMultiplayerOptionsTitleUI>(wzTitleUICurrent));
	return true;
}

bool consumeAutostart()
{
	const bool r = s_autostart && s_armed && challengeActive;
	s_autostart = false;
	return r;
}

void tick()
{
	if (!onTestMap() || selectedPlayer >= MAX_PLAYERS) { return; }
	pie_SetFogSuppressed(true);   // hell: kein Fernnebel (das ferne Gelaende wurde sonst dunkel)
	if (s_prepared || gameTime < 600) { return; }
	s_prepared = true;
	// hell: wie der Aufdeck-Cheat - alles sichtbar und voll beleuchtet (sonst ist alles ausserhalb der Sichtweite der Lkw halb dunkel)
	godMode = true;
	revealAll(gameWorld.map, static_cast<UBYTE>(selectedPlayer));
	setRevealStatus(true);
	radarPermitted = true;
	preProcessVisibility(gameWorld.map);
	setPower(selectedPlayer, 1000000);
	debug(LOG_INFO, "Testkarte: aufgedeckt, Kasse gefuellt");
}

void shutdown()
{
	// interfaceShutDown laeuft auch beim Start der Partie - erst nach dem Vorbereiten gilt die Testkarte als verlassen
	if (s_armed && s_prepared)
	{
		pie_SetFogSuppressed(false);
		s_titleReturn = true;
		s_armed = false;
		s_prepared = false;
	}
}

bool titleReturn()
{
	if (!s_titleReturn) { return false; }
	s_titleReturn = false;
	challengeActive = false;
	challengeFileName = "";
	return true;
}
}
