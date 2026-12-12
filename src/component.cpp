/*
	This file is part of Warzone 2100.
	Copyright (C) 1999-2004  Eidos Interactive
	Copyright (C) 2005-2020  Warzone 2100 Project

	Warzone 2100 is free software; you can redistribute it and/or modify
	it under the terms of the GNU General Public License as published by
	the Free Software Foundation; either version 2 of the License, or
	(at your option) any later version.

	Warzone 2100 is distributed in the hope that it will be useful,
	but WITHOUT ANY WARRANTY; without even the implied warranty of
	MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the
	GNU General Public License for more details.

	You should have received a copy of the GNU General Public License
	along with Warzone 2100; if not, write to the Free Software
	Foundation, Inc., 51 Franklin St, Fifth Floor, Boston, MA 02110-1301 USA
*/
/**
 * @file component.c
 * Draws component objects - oh yes indeed.
*/

#include <physfs.h>   // MOD (21.11.)
#include <deque>
#include <unordered_map>
#include "lib/framework/frame.h"
#include "lib/framework/trig.h"
#include <unordered_map>
#include <unordered_set>
#include <algorithm>
#include <map>
#include <tuple>
#include <cmath>
#include "lib/ivis_opengl/piematrix.h"
#include "lib/ivis_opengl/ivisdef.h"
#include "lib/netplay/netplay.h"

#include "action.h"
#include "component.h"
#include "modsub.h"
#include "modarms.h"   // MOD (03.12.): Cyborgs mit Armen
#include "modairlift.h" // MOD (03.12.): SupCom-Lufttransport
#include "modlava.h"
#include "modcompbody.h" // MOD (23.11.)
#include "modfxparticles.h" // MOD (06.12.): Partikel der Hull-Forge-Effekte
#include "modoil.h"
#include "modimpostor.h"
#include "modtactical.h"
#include "display3d.h"
#include "lib/ivis_opengl/pielighting.h"
#include "warzoneconfig.h"
#include "effects.h"
#include "intdisplay.h"
#include "loop.h"
#include "map.h"
#include "miscimd.h"
#include "projectile.h"
#include "terrain.h"
#include "transporter.h"
#include "mission.h"
#include "faction.h"
#include "modcombot.h"
#include "modlayer.h"
#include "modgdiart.h"
#include "modicbm.h"
#include "lib/ivis_opengl/piepalette.h"
#include "modbuild.h"
#include "modduel.h"
#include "modrecoil.h"
#include "modflail.h"   // MOD (17.11. 20:06): Minenraeumer vor dem Bug
#include "modburrow.h"
#include "modparts.h"
#include "modrecover.h"
#include "modpick.h"
#include "modfort.h"      // MOD (21.11.): Schuss-Animation in Stellungen
#include "modterrain.h"   // MOD (21.11.): Krater als Deckung
#include "modcmdantenna.h"   // MOD (23.11.): Antennen der Kommandeurs-Gruppen
#include "modextparts.h"   // MOD (07.12. E11): Anbauteile/Kosmetik
#include "featuredef.h"
#ifndef GLM_ENABLE_EXPERIMENTAL
	#define GLM_ENABLE_EXPERIMENTAL
#endif
#include <glm/gtx/transform.hpp>

#define GetRadius(x) ((x)->sradius)

#define	DEFAULT_COMPONENT_TRANSLUCENCY	128
#define	DROID_EMP_SPREAD	(20 - rand()%40)

//VTOL weapon connector start
#define VTOL_CONNECTOR_START 5

static bool		leftFirst;

// Colour Lookups
// use col = MAX_PLAYERS for anycolour (see multiint.c)
bool setPlayerColour(UDWORD player, UDWORD col)
{
	ASSERT_OR_RETURN(false, player < NetPlay.players.size(), "Invalid player: %u", player);
	if (player >= MAX_PLAYERS)
	{
		NetPlay.players[player].colour = MAX_PLAYERS;
		return true;
	}
	// Allow color values from 0 to 15 (MOD: 16 = Wuestentarn, 17 = keine Spielerfarbe)
	ASSERT_OR_RETURN(false, col < MOD_NUM_PLAYER_COLOURS, "Bad colour setting");
	NetPlay.players[player].colour = col;
	return true;
}

UBYTE getPlayerColour(UDWORD pl)
{
	if (pl >= MAX_PLAYERS)
	{
		return 0; // baba, or spectator slot
	}
	return NetPlay.players[pl].colour;
}

static glm::mat4 setMatrix(const Vector3i *Position, const Vector3i *Rotation, int scale)
{
	return glm::translate(glm::vec3(*Position)) *
		glm::rotate(UNDEG(DEG(Rotation->x)), glm::vec3(1.f, 0.f, 0.f)) *
		glm::rotate(UNDEG(DEG(Rotation->y)), glm::vec3(0.f, 1.f, 0.f)) *
		glm::rotate(UNDEG(DEG(Rotation->z)), glm::vec3(0.f, 0.f, 1.f)) *
		glm::scale(glm::vec3(scale / 100.f));
}

UDWORD getComponentDroidRadius(const DROID *)
{
	return 100;
}


UDWORD getComponentDroidTemplateRadius(const DROID_TEMPLATE *psTemplate)
{
	// MOD (18.11.): grosse Ruempfe (Schiffe, ueberlange/superschwere Ruempfe) ragten aus der Vorschau im Designer - ab einer gewissen
	// Rumpfgroesse wird die Vorschau kleiner gezeichnet (normale Ruempfe bleiben wie bisher)
	if (psTemplate != nullptr && psTemplate->asParts[COMP_BODY] < asBodyStats.size())
	{
		const BODY_STATS *psBody = psTemplate->getBodyStats();
		const iIMDShape *imd = (psBody != nullptr && psBody->pIMD != nullptr) ? psBody->pIMD->displayModel() : nullptr;
		if (imd != nullptr)
		{
			// (18.11. 12:31 "grosse Modelle gehen immer noch ueber das UI hinaus") auch das Fahrwerk zaehlt - beim Zerstoerer ist der
			// Schiffsrumpf das Antriebsmodell (prhnaval3), der Rumpf nur der Aufbau
			auto extOf = [](const iIMDShape *m) {
				int e = 0;
				for (const iIMDShape *l = m; l != nullptr; l = l->next.get())
				{
					e = std::max({e, std::abs(l->min.x), std::abs(l->max.x), std::abs(l->min.z), std::abs(l->max.z), (l->max.y - l->min.y) * 2 / 3});
				}
				return e;
			};
			int ext = extOf(imd);
			// (Wunsch 23.11. 17:55, Designer-Fehler "Car MG"): Waffen, deren Halterung hoch ueber dem Anschluss sitzt (Scav-Schuetze steht auf
			// der Ladeflaeche), ragten oben aus der Vorschau - Oberkante von Halterung und Waffe zaehlt mit
			for (unsigned w = 0; w < psTemplate->numWeaps && w < MAX_WEAPONS; ++w)
			{
				const unsigned wi = psTemplate->asWeaps[w];
				if (wi >= asWeaponStats.size()) { continue; }
				const WEAPON_STATS &ws = asWeaponStats[wi];
				const iIMDShape *mount = ws.pMountGraphic != nullptr ? ws.pMountGraphic->displayModel() : nullptr;
				const iIMDShape *gun = ws.pIMD != nullptr ? ws.pIMD->displayModel() : nullptr;
				const size_t ci = imd->connectors.size() > w ? w : 0;
				const int cy = imd->connectors.empty() ? 0 : imd->connectors[ci].z;   // Anschluss: x, Tiefe, Hoehe
				int top = cy;
				if (mount != nullptr) { top = std::max(top, cy + mount->max.y); }
				if (gun != nullptr) { top = std::max(top, cy + (mount != nullptr && !mount->connectors.empty() ? mount->connectors[0].z : 0) + gun->max.y); }
				ext = std::max(ext, (top - imd->min.y) * 2 / 3);
			}
			const size_t prop = psTemplate->asParts[COMP_PROPULSION];
			for (int side = 0; side < NUM_PROP_SIDES; ++side)
			{
				const size_t k = prop * NUM_PROP_SIDES + static_cast<size_t>(side);
				if (k < psBody->ppIMDList.size() && psBody->ppIMDList[k] != nullptr) { ext = std::max(ext, extOf(psBody->ppIMDList[k]->displayModel())); }
			}
			return static_cast<UDWORD>(std::max(100, ext * 100 / 60));
		}
	}
	return 100;
}


// MOD (20.11. Log mit 2060 gleichen Asserts "No ComponentIMD" in 2,5 Minuten, Konstrukteur/Fabrikliste): Bauteil ohne Modell nur EINMAL
// melden, mit Namen und Kennung - so ist im Log zu sehen, welches Bauteil fehlt, und das Log laeuft nicht voll
static void modWarnNoComponentImd(const BASE_STATS *psStat, const char *where)
{
	static std::unordered_set<const BASE_STATS *> s_warned;
	if (psStat == nullptr || !s_warned.insert(psStat).second) { return; }
	debug(LOG_INFO, "MOD: Bauteil ohne Modell (%s): %s [%s]", where, getStatsName(psStat), psStat->id.toUtf8().c_str());
}


UDWORD getComponentRadius(const BASE_STATS *psComponent) // DISPLAY ONLY
{
	const iIMDShape *ComponentIMD = nullptr;
	const iIMDShape *MountIMD = nullptr;
	SDWORD compID;

	compID = StatIsComponent(psComponent);
	if (compID >= 0)
	{
		StatGetComponentIMD(psComponent, compID, &ComponentIMD, &MountIMD);
		if (ComponentIMD)
		{
			// MOD (Wunsch 23.11. 17:55, "Car MG"): ist die Halterung viel groesser als die Waffe (Scav-Schuetze mit kleiner Muendung),
			// zaehlt die Halterung - sonst wird das Knopf-Bild riesig und ragt ueber den Knopf hinaus
			const int r = GetRadius(ComponentIMD);
			if (MountIMD != nullptr)
			{
				const int m = std::max({std::abs(MountIMD->min.x), std::abs(MountIMD->max.x), std::abs(MountIMD->min.z), std::abs(MountIMD->max.z),
				                        std::abs(MountIMD->min.y), std::abs(MountIMD->max.y)});
				if (m > 2 * r) { return static_cast<UDWORD>(m); }
			}
			return r;
		}
	}

	/* VTOL bombs are only stats allowed to have NULL ComponentIMD */
	if (StatIsComponent(psComponent) != COMP_WEAPON
	    || (((const WEAPON_STATS *)psComponent)->weaponSubClass != WSC_BOMB
	        && ((const WEAPON_STATS *)psComponent)->weaponSubClass != WSC_EMP))
	{
		modWarnNoComponentImd(psComponent, "Radius");   // MOD (20.11.): einmal je Bauteil mit Namen statt Assert in jedem Bild
	}

	return COMPONENT_RADIUS;
}


UDWORD getResearchRadius(const BASE_STATS *Stat) // DISPLAY ONLY
{
	const iIMDShape *ResearchIMD = safeGetDisplayModelFromBase(((const RESEARCH *)Stat)->pIMD);

	if (ResearchIMD)
	{
		return GetRadius(ResearchIMD);
	}

	debug(LOG_ERROR, "ResearchPIE == NULL");

	return 100;
}


UDWORD getStructureSizeMax(const STRUCTURE *psStructure) // DISPLAY ONLY
{
	//radius based on base plate size
	return MAX(psStructure->pStructureType->baseWidth, psStructure->pStructureType->baseBreadth);
}

UDWORD getStructureStatSizeMax(const STRUCTURE_STATS *Stats) // DISPLAY ONLY
{
	//radius based on base plate size
	return MAX(Stats->baseWidth, Stats->baseBreadth);
}

UDWORD getStructureStatHeight(const STRUCTURE_STATS *psStat) // DISPLAY ONLY
{
	if (psStat->pIMD[0])
	{
		const auto pDisplayIMD = psStat->pIMD[0]->displayModel();
		return (pDisplayIMD->max.y - pDisplayIMD->min.y);
	}

	return 0;
}

static void draw_player_3d_shape(uint32_t player_index, const iIMDShape *shape, const glm::mat4 &modelMatrix)
{
	int team = getPlayerColour(player_index);
	for (const iIMDShape *imd = getFactionDisplayIMD(getPlayerFaction(player_index), shape); imd != nullptr; imd = imd->next.get())
	{
		const PIELIGHT teamcolour = imd->getTeamColourForModel(team);
		pie_Draw3DButton(imd, teamcolour, modelMatrix, glm::mat4(1.f));
	}
}

void displayIMDButton(const iIMDShape *IMDShape, const Vector3i *Rotation, const Vector3i *Position, int scale)
{
	draw_player_3d_shape(selectedPlayer, IMDShape, setMatrix(Position, Rotation, scale));
}

static void sharedStructureButton(const STRUCTURE_STATS *Stats, const iIMDBaseShape *strBaseImd, const Vector3i *Rotation, const Vector3i *Position, int scale)
{
	if (!strBaseImd) { return; }

	const iIMDBaseShape *baseImd, *mountImd[MAX_WEAPONS], *weaponImd[MAX_WEAPONS];
	Vector3i pos = *Position;

	const iIMDShape *strImd = strBaseImd->displayModel();

	if (!strImd)
	{
		return;
	}

	/* HACK HACK HACK!
	if its a 'tall thin (ie tower)' structure stat with something on the top - offset the position to show the object on top */
	if (!strImd->connectors.empty() && scale == SMALL_STRUCT_SCALE && getStructureStatHeight(Stats) > TOWER_HEIGHT)
	{
		pos.y -= 20;
	}

	/* MOD: Metal-Fatigue-Gebaeude sind sehr unterschiedlich gross - Icon automatisch auf die Modellgroesse einpassen
	   (Skalierung nach Bounding-Box-Diagonale, senkrecht zentriert), damit nichts aus dem Knopf ragt */
	if (Stats->id.startsWith("MFS_"))
	{
		const float dx = static_cast<float>(strImd->max.x - strImd->min.x);
		const float dy = static_cast<float>(strImd->max.y - strImd->min.y);
		const float dz = static_cast<float>(strImd->max.z - strImd->min.z);
		const float diag = std::max(24.f, std::sqrt(dx * dx + dy * dy + dz * dz));
		scale = std::max(4, std::min(160, static_cast<int>(100.f * 118.f / diag)));
		pos.y -= static_cast<int>((strImd->min.y + strImd->max.y) * 0.5f * scale / 100.f);
	}

	const glm::mat4 matrix = setMatrix(&pos, Rotation, scale);

	/* Draw the building's base first */
	baseImd = Stats->pBaseIMD;

	if (baseImd != nullptr)
	{
		draw_player_3d_shape(selectedPlayer, baseImd->displayModel(), matrix);
	}
	draw_player_3d_shape(selectedPlayer, strImd, matrix);

	//and draw the turret
	if (!strImd->connectors.empty())
	{
		weaponImd[0] = nullptr;
		mountImd[0] = nullptr;
		for (int i = 0; i < Stats->numWeaps; i++)
		{
			weaponImd[i] = nullptr;//weapon is gun ecm or sensor
			mountImd[i] = nullptr;
		}
		//get an imd to draw on the connector priority is weapon, ECM, sensor
		//check for weapon
		//can only have the MAX_WEAPONS
		for (int i = 0; i < MAX(1, Stats->numWeaps); i++)
		{
			//can only have the one
			if (Stats->psWeapStat[i] != nullptr)
			{
				weaponImd[i] = Stats->psWeapStat[i]->pIMD;
				mountImd[i] = Stats->psWeapStat[i]->pMountGraphic;
			}

			if (weaponImd[i] == nullptr)
			{
				//check for ECM
				if (Stats->pECM != nullptr)
				{
					weaponImd[i] =  Stats->pECM->pIMD;
					mountImd[i] =  Stats->pECM->pMountGraphic;
				}
			}

			if (weaponImd[i] == nullptr)
			{
				//check for sensor
				if (Stats->pSensor != nullptr)
				{
					weaponImd[i] =  Stats->pSensor->pIMD;
					mountImd[i]  =  Stats->pSensor->pMountGraphic;
				}
			}
		}

		//draw Weapon/ECM/Sensor for structure
		if (weaponImd[0] != nullptr)
		{
			for (uint32_t i = 0; i < MAX(1, Stats->numWeaps); i++)
			{
				if (i >= strImd->connectors.size())
				{
					break;
				}
				glm::mat4 localMatrix = glm::translate(glm::vec3(strImd->connectors[i].xzy()));
				if (mountImd[i] != nullptr)
				{
					auto displayModel = mountImd[i]->displayModel();
					draw_player_3d_shape(selectedPlayer, displayModel, matrix * localMatrix);
					if (!displayModel->connectors.empty())
					{
						localMatrix *= glm::translate(glm::vec3(displayModel->connectors[0].xzy()));
					}
				}
				draw_player_3d_shape(selectedPlayer, weaponImd[i]->displayModel(), matrix * localMatrix);
				//we have a droid weapon so do we draw a muzzle flash
			}
		}
	}
}

void displayStructureButton(const STRUCTURE *psStructure, const Vector3i *rotation, const Vector3i *Position, int scale)
{
	sharedStructureButton(psStructure->pStructureType, psStructure->sDisplay.imd, rotation, Position, scale);
}

void displayStructureStatButton(const STRUCTURE_STATS *Stats, const Vector3i *rotation, const Vector3i *Position, int scale)
{
	ASSERT_OR_RETURN(, Stats != nullptr, "Stats is NULL");
	if (Stats->pIMD.empty() || Stats->pIMD[0] == nullptr)
	{
		return; // error with loaded stats/models - probably due to a mod
	}
	sharedStructureButton(Stats, Stats->pIMD[0], rotation, Position, scale);
}

// Render a component given a BASE_STATS structure.
//
void displayComponentButton(const BASE_STATS *Stat, const Vector3i *Rotation, const Vector3i *Position, int scale)
{
	const iIMDShape *ComponentIMD = nullptr;
	const iIMDShape *MountIMD = nullptr;
	int compID = StatIsComponent(Stat);

	if (compID >= 0)
	{
		StatGetComponentIMD(Stat, compID, &ComponentIMD, &MountIMD);
	}
	else
	{
		return;
	}
	glm::mat4 matrix = setMatrix(Position, Rotation, scale);

	/* VTOL bombs are only stats allowed to have NULL ComponentIMD */
	if (StatIsComponent(Stat) != COMP_WEAPON
	    || (((const WEAPON_STATS *)Stat)->weaponSubClass != WSC_BOMB
	        && ((const WEAPON_STATS *)Stat)->weaponSubClass != WSC_EMP))
	{
		if (!ComponentIMD) { modWarnNoComponentImd(Stat, "Knopf"); }   // MOD (20.11.): einmal je Bauteil mit Namen statt Assert in jedem Bild
	}

	// MOD (23.11. 17:55, "Car MG"): schwebt die Halterung weit ueber dem Ursprung (Scav-Schuetze), mittig ins Knopf-Bild ruecken
	if (MountIMD && MountIMD->min.y > 0 && MountIMD->min.y > (MountIMD->max.y - MountIMD->min.y) / 2)
	{
		matrix *= glm::translate(glm::vec3(0.f, -static_cast<float>(MountIMD->min.y + MountIMD->max.y) * 0.5f, 0.f));
	}
	if (MountIMD)
	{
		draw_player_3d_shape(selectedPlayer, MountIMD, matrix);

		/* translate for weapon mount point */
		if (!MountIMD->connectors.empty())
		{
			matrix *= glm::translate(glm::vec3(MountIMD->connectors[0].xzy()));
		}
	}
	if (ComponentIMD)
	{
		draw_player_3d_shape(selectedPlayer, ComponentIMD, matrix);
	}
}


// Render a research item given a BASE_STATS structure.
//
void displayResearchButton(const BASE_STATS *Stat, const Vector3i *Rotation, const Vector3i *Position, int scale)
{
	ASSERT_OR_RETURN(, Stat != nullptr, "Stat is NULL");
	const iIMDBaseShape *ResearchIMD = ((const RESEARCH *)Stat)->pIMD;
	const iIMDBaseShape *MountIMD = ((const RESEARCH *)Stat)->pIMD2;

	ASSERT(ResearchIMD, "ResearchIMD is NULL");
	if (ResearchIMD)
	{
		const glm::mat4 &matrix = setMatrix(Position, Rotation, scale);

		if (MountIMD)
		{
			draw_player_3d_shape(selectedPlayer, MountIMD->displayModel(), matrix);
		}
		draw_player_3d_shape(selectedPlayer, ResearchIMD->displayModel(), matrix);
	}
}


// MOD (Wunsch 24.11. 01:23 "alle Antriebe ... nicht sichtbar" / 02:13 "natuerlich ALLE Antriebe einbauen"): hat der Rumpf fuer einen
// Antrieb kein eigenes Laufwerk-Modell (z.B. Luftkissen auf einem Pluenderer-Auto, Hubschrauber auf einem Panzer), zeigt das Fahrzeug das
// Modell des Antriebs selbst (bei Scav-Fassungen ohne eigenes Modell das des WZ-Originals). Nicht bei Infanterie/Cyborgs/Transportern,
// nicht bei Lauf-Beinen (eigene Zeichnung) und nicht fuer Raeder/Ketten an Rumpfen mit eingebautem Fahrwerk (kein Boden-Laufwerk-Modell).
static const iIMDBaseShape *modPropFallback(const DROID *psDroid)
{
	const unsigned bodyStat = psDroid->asBits[COMP_BODY], propStat = psDroid->asBits[COMP_PROPULSION];
	if (bodyStat >= asBodyStats.size() || propStat >= asPropulsionStats.size()) { return nullptr; }
	switch (psDroid->droidType)
	{
	case DROID_CYBORG: case DROID_CYBORG_SUPER: case DROID_CYBORG_CONSTRUCT: case DROID_CYBORG_REPAIR:
	case DROID_PERSON: case DROID_TRANSPORTER: case DROID_SUPERTRANSPORTER:
		return nullptr;
	default:
		break;
	}
	const PROPULSION_STATS &ps = asPropulsionStats[propStat];
	if (ps.walkerIMD != nullptr || ps.propulsionType == PROPULSION_TYPE_LEGGED) { return nullptr; }
	const BODY_STATS &bs = asBodyStats[bodyStat];
	const bool ground = ps.propulsionType == PROPULSION_TYPE_WHEELED || ps.propulsionType == PROPULSION_TYPE_HALF_TRACKED || ps.propulsionType == PROPULSION_TYPE_TRACKED;
	if (ground)
	{
		static std::vector<int8_t> s_hasGround;   // je Rumpf: -1 unbekannt, 0 eingebautes Fahrwerk, 1 hat Boden-Laufwerk-Modelle
		if (s_hasGround.size() != asBodyStats.size()) { s_hasGround.assign(asBodyStats.size(), -1); }
		if (s_hasGround[bodyStat] < 0)
		{
			int8_t has = 0;
			for (size_t k = 0; k < asPropulsionStats.size() && k * NUM_PROP_SIDES + LEFT_PROP < bs.ppIMDList.size(); ++k)
			{
				if (bs.ppIMDList[k * NUM_PROP_SIDES + LEFT_PROP] != nullptr && asPropulsionStats[k].propulsionType != PROPULSION_TYPE_LIFT) { has = 1; break; }
			}
			s_hasGround[bodyStat] = has;
		}
		if (s_hasGround[bodyStat] == 0) { return nullptr; }
	}
	if (ps.pIMD != nullptr) { return ps.pIMD; }
	static std::vector<const iIMDBaseShape *> s_twin;   // je Antrieb: Modell des Originals (ohne "-Scav")
	static std::vector<int8_t> s_twinDone;
	if (s_twinDone.size() != asPropulsionStats.size()) { s_twinDone.assign(asPropulsionStats.size(), 0); s_twin.assign(asPropulsionStats.size(), nullptr); }
	if (!s_twinDone[propStat])
	{
		s_twinDone[propStat] = 1;
		const std::string id = ps.id.toStdString();
		if (id.size() > 5 && id.compare(id.size() - 5, 5, "-Scav") == 0)
		{
			const int t = getCompFromID(COMP_PROPULSION, WzString::fromUtf8(id.substr(0, id.size() - 5)));
			if (t >= 0 && static_cast<size_t>(t) < asPropulsionStats.size()) { s_twin[propStat] = asPropulsionStats[t].pIMD; }
		}
	}
	return s_twin[propStat];
}

static inline const iIMDBaseShape *getLeftPropulsionIMD(const DROID *psDroid)
{
	int bodyStat = psDroid->asBits[COMP_BODY];
	int propStat = psDroid->asBits[COMP_PROPULSION];
	const iIMDBaseShape *m = asBodyStats[bodyStat].ppIMDList[propStat * NUM_PROP_SIDES + LEFT_PROP];
	if (m == nullptr && asBodyStats[bodyStat].ppIMDList[propStat * NUM_PROP_SIDES + RIGHT_PROP] == nullptr) { m = modPropFallback(psDroid); }
	return m;
}

static inline const iIMDBaseShape *getRightPropulsionIMD(const DROID *psDroid)
{
	int bodyStat = psDroid->asBits[COMP_BODY];
	int propStat = psDroid->asBits[COMP_PROPULSION];
	return asBodyStats[bodyStat].ppIMDList[propStat * NUM_PROP_SIDES + RIGHT_PROP];
}

// MOD (18.11.): Lage der beiden Laufwerke quer zur Fahrtrichtung (Modell-x: Mitte und Breite links/rechts) fuer die Fahrspuren (modtracks)
// (19.11. 17:06 "Die Kettenspuren sind zu klein und passen nicht zu den Kettengroessen"): Die WZ-Daten haben fuer beide Seiten EIN
// gemeinsames Laufwerk-Modell (Schluessel "left", "right" leer) - bisher fiel deshalb jedes Fahrzeug auf eine Schaetzung aus dem Rumpf
// zurueck (schmale Spur weit innen; beim Fatboy mit vier Kettensystemen besonders falsch). Jetzt: wie viele Flaechen des Laufwerk-Modells
// (alle Ebenen) jeden halben x-Streifen bedecken; Streifen mit mindestens 20 % der staerksten Bedeckung bilden Gruppen, die aeusserste
// Gruppe links und rechts = Lage und Breite der Ketten/Raeder (durchlaufende Querstreben zaehlen kaum). Ohne eigenes Laufwerk
// (Scav-Fahrzeuge): dasselbe mit den bodennahen Flaechen des Rumpfs, erst danach die alte Schaetzung.
static bool modSplitDrives(const iIMDShape *sh, bool lowOnly, float &lc, float &lw, float &rc, float &rw)
{
	if (sh == nullptr) { return false; }
	float y0 = 1e9f, y1 = -1e9f;
	for (const iIMDShape *lv = sh; lv != nullptr; lv = lv->next.get())
	{
		for (const Vector3f &p : lv->points) { y0 = std::min(y0, p.y); y1 = std::max(y1, p.y); }
	}
	if (y1 < y0) { return false; }
	const float yCut = lowOnly ? y0 + 0.3f * (y1 - y0) : 1e9f;
	std::vector<std::pair<float, float>> iv;
	float xmin = 1e9f, xmax = -1e9f;
	for (const iIMDShape *lv = sh; lv != nullptr; lv = lv->next.get())
	{
		for (const iIMDPoly &poly : lv->polys)
		{
			float a = 1e9f, b = -1e9f, ylo = 1e9f;
			bool ok = true;
			for (uint32_t k : poly.pindex)
			{
				if (k >= lv->points.size()) { ok = false; break; }
				const Vector3f &p = lv->points[k];
				a = std::min(a, p.x); b = std::max(b, p.x); ylo = std::min(ylo, p.y);
			}
			if (!ok || ylo > yCut) { continue; }
			iv.emplace_back(a, b);
			xmin = std::min(xmin, a); xmax = std::max(xmax, b);
		}
	}
	const float span = xmax - xmin;
	if (iv.size() < 4 || span < 4.f || span > 2000.f) { return false; }
	constexpr float BIN = 0.5f;
	const int nb = static_cast<int>(std::ceil(span / BIN)) + 1;
	std::vector<int> cnt(static_cast<size_t>(nb), 0);
	for (const auto &ab : iv)
	{
		const int i0 = std::clamp(static_cast<int>(std::floor((ab.first - xmin) / BIN)), 0, nb - 1);
		const int i1 = std::clamp(static_cast<int>(std::ceil((ab.second - xmin) / BIN)), i0 + 1, nb);
		for (int i = i0; i < i1; ++i) { ++cnt[static_cast<size_t>(i)]; }
	}
	const int peak = *std::max_element(cnt.begin(), cnt.end());
	const int thr = std::max(1, (peak + 4) / 5);
	int la = -1, lb = -1, ra = -1, rb = -1, groups = 0;
	for (int i = 0; i < nb;)
	{
		if (cnt[static_cast<size_t>(i)] < thr) { ++i; continue; }
		int j = i;
		while (j + 1 < nb && cnt[static_cast<size_t>(j + 1)] >= thr) { ++j; }
		if (groups == 0) { la = i; lb = j; }
		ra = i; rb = j;
		++groups;
		i = j + 1;
	}
	if (groups < 2) { return false; }
	const float L0 = xmin + la * BIN, L1 = xmin + (lb + 1) * BIN, R0 = xmin + ra * BIN, R1 = xmin + (rb + 1) * BIN;
	// eine Gruppe breiter als 40 % des Ganzen ist kein Laufwerk mehr (Rumpfboden); beide Seiten etwa gleich weit von der Mitte
	if (L1 - L0 > 0.4f * span || R1 - R0 > 0.4f * span || L1 - L0 < 1.f || R1 - R0 < 1.f) { return false; }
	if (std::abs((L0 + L1) + (R0 + R1)) * 0.5f > 0.25f * span) { return false; }
	lc = 0.5f * (L0 + L1); lw = L1 - L0;
	rc = 0.5f * (R0 + R1); rw = R1 - R0;
	return true;
}

namespace
{
struct ModDriveSpan { bool ok; float lc, lw, rc, rw; };
}

bool modDroidPropulsionSpan(const DROID *psDroid, float &leftCenter, float &leftWidth, float &rightCenter, float &rightWidth)
{
	if (psDroid == nullptr || psDroid->asBits[COMP_BODY] >= asBodyStats.size()) { return false; }
	if (static_cast<size_t>(psDroid->asBits[COMP_PROPULSION]) * NUM_PROP_SIDES + RIGHT_PROP >= asBodyStats[psDroid->asBits[COMP_BODY]].ppIMDList.size()) { return false; }
	auto disp = [](const iIMDBaseShape *b) -> const iIMDShape * { return b != nullptr ? b->displayModel() : nullptr; };
	const iIMDShape *L = disp(getLeftPropulsionIMD(psDroid));
	const iIMDShape *R = disp(getRightPropulsionIMD(psDroid));
	const BODY_STATS *psBody = psDroid->getBodyStats();
	const iIMDShape *B = (psBody != nullptr && psBody->pIMD != nullptr) ? psBody->pIMD->displayModel() : nullptr;
	// Ergebnis je Modell-Kombination merken (die Flaechen-Auswertung laeuft so nur einmal je Fahrzeugtyp); neu, wenn Modelle neu geladen werden
	static std::map<std::tuple<const void *, const void *, const void *>, ModDriveSpan> s_cache;
	static unsigned s_gen = 0;
	if (modelCacheStale(s_gen)) { s_cache.clear(); }
	const auto key = std::make_tuple(static_cast<const void *>(L), static_cast<const void *>(R), static_cast<const void *>(B));
	auto it = s_cache.find(key);
	if (it == s_cache.end())
	{
		ModDriveSpan r{ false, 0.f, 0.f, 0.f, 0.f };
		auto span = [](const iIMDShape *sh, float &c, float &w) -> bool {
			if (sh == nullptr) { return false; }
			c = 0.5f * (static_cast<float>(sh->min.x) + static_cast<float>(sh->max.x));
			w = static_cast<float>(sh->max.x) - static_cast<float>(sh->min.x);
			return w > 0.5f;
		};
		if (L != nullptr && R != nullptr && L != R)
		{
			// aeltere Daten: je Seite ein eigenes Modell (keins reicht ueber die Mitte)
			const bool l = span(L, r.lc, r.lw), rr = span(R, r.rc, r.rw);
			r.ok = l && rr && !(L->min.x < 0 && L->max.x > 0) && !(R->min.x < 0 && R->max.x > 0);
		}
		// ein gemeinsames Modell fuer beide Seiten: Laufwerke aus den Flaechen heraussuchen
		if (!r.ok) { r.ok = modSplitDrives(L, false, r.lc, r.lw, r.rc, r.rw); }
		if (!r.ok) { r.ok = modSplitDrives(R, false, r.lc, r.lw, r.rc, r.rw); }
		// Scav-Fahrzeuge u. a.: Raeder/Ketten sind Teil des Rumpf-Modells - bodennahe Rumpfflaechen, sonst Schaetzung unter den Rumpfkanten
		if (!r.ok) { r.ok = modSplitDrives(B, true, r.lc, r.lw, r.rc, r.rw); }
		if (!r.ok && B != nullptr)
		{
			const float ex = std::max(std::abs(static_cast<float>(B->min.x)), std::abs(static_cast<float>(B->max.x)));
			if (ex >= 2.f)
			{
				r.lc = -0.74f * ex; r.rc = 0.74f * ex;
				r.lw = r.rw = 0.24f * ex;
				r.ok = true;
			}
		}
		it = s_cache.emplace(key, r).first;
	}
	if (!it->second.ok) { return false; }
	leftCenter = it->second.lc; leftWidth = it->second.lw;
	rightCenter = it->second.rc; rightWidth = it->second.rw;
	return true;
}

// MOD (19.11. "Die Walkeranimation von allen Mechs soll realistisch sein"): Laufzyklus nach der zurueckgelegten Strecke statt nach der Zeit.
// Rumpf mit "gaitStride" (body.json, Weg je Schrittzyklus): der Kilometerzaehler der Einheit bestimmt das Bild - die Fuesse stehen in
// der Standphase still auf dem Boden, egal wie schnell die Einheit gerade laeuft (Gelaende, Steigung, Anfahren). Nur Anzeige.
// (19.11. 22:33 "Animation viel fluessiger, Traegheit, Rennanimation mit weichem Uebergang"): die Lauf-Animation hat gaitBlends Stufen
// (Gehen ... Rennen) mit je gleich vielen Bildern hintereinander. Die Stufe folgt der gemessenen Geschwindigkeit im Verhaeltnis zur
// Hoechstgeschwindigkeit (geglaettet, mit Schaltschwelle); die Phase laeuft mit dem Weg der Einheit durch die Schrittlaenge der Stufe.
namespace
{
struct ModGait { int32_t x = 0, y = 0; double phase = 0.0; float spd = 0.f; float blend = 0.f; int level = 0; uint32_t seen = 0; uint32_t moved = 0; double acc = 0.0; };
std::unordered_map<uint32_t, ModGait> s_modGait;
uint32_t s_modGaitPrune = 0;
}
// MOD (23.11. 01:35): Gang-Werte kommen vom Rumpf (Mech-Rumpf mit Beinen) oder - bei Verbundrumpfen auf Lauf-Beinen - vom Laufwerk
struct ModGaitP { int stride = 0, runStride = 0, blends = 1; };
static ModGaitP modGaitOfBody(const BODY_STATS *body)
{
	ModGaitP p;
	if (body != nullptr)
	{
		// (03.12.) groesser gezeichneter Rumpf: groessere Schritte, sonst rutschen die Fuesse
		p.stride = static_cast<int>(std::lround(body->gaitStride * body->drawScale));
		p.runStride = static_cast<int>(std::lround(body->gaitRunStride * body->drawScale));
		p.blends = body->gaitBlends;
	}
	return p;
}
static ModGaitP modGaitOfProp(const PROPULSION_STATS *prop)
{
	ModGaitP p;
	if (prop != nullptr && prop->walkerIMD != nullptr) { p.stride = prop->gaitStride; p.runStride = prop->gaitRunStride; p.blends = prop->gaitBlends; }
	return p;
}
static double modGaitStrideOf(const ModGaitP &gp, int level)
{
	const int levels = std::max(1, gp.blends);
	if (levels <= 1 || gp.runStride <= gp.stride) { return gp.stride; }
	return gp.stride + (gp.runStride - gp.stride) * static_cast<double>(level) / (levels - 1);
}
static void modGaitUpdate(const DROID *psDroid, const ModGaitP &gp)
{
	ModGait &g = s_modGait[psDroid->id];
	if (g.seen == graphicsTime) { return; }
	// (01.12. 20:24 "reaktionsfreudige Animationen"): die Lage zwischen den Spielschritten weich interpoliert wie beim Zeichnen - sonst
	// springt der Laufzyklus 10-mal je Sekunde um mehrere Bilder (abgehackt)
	const Vector3i ipos = interpolateObjectSpacetime(psDroid, graphicsTime).pos;
	const int64_t dx = ipos.x - g.x, dy = ipos.y - g.y;
	const double step = std::sqrt(static_cast<double>(dx * dx + dy * dy));
	const int levels = std::max(1, gp.blends);
	if (g.seen != 0 && step < 3.0 * std::max(gp.stride, gp.runStride))   // Spruenge (Transport, Laden) zaehlen nicht
	{
		const float dt = static_cast<float>(std::max<uint32_t>(1, graphicsTime - g.seen));
		const float v = static_cast<float>(step) * 1000.f / dt;
		g.spd += (v - g.spd) * (1.f - std::exp(-dt / 250.f));
		// Hoechsttempo = was der Antrieb wirklich hergibt (baseSpeed ist bei leichten Einheiten weit ueber dem Antriebs-Hoechstwert)
		const PROPULSION_STATS *gaitProp = psDroid->getPropulsionStats();
		const uint32_t vcap = gaitProp != nullptr && gaitProp->maxSpeed > 0 ? std::min<uint32_t>(psDroid->baseSpeed, gaitProp->maxSpeed) : psDroid->baseSpeed;
		const float vmax = static_cast<float>(std::max<uint32_t>(1, vcap));
		float target = std::clamp((g.spd / vmax - 0.55f) / 0.30f, 0.f, 1.f);       // ab 55 % der Hoechstgeschwindigkeit -> rennen
		// (03.12. Cyborg-Beine ohne Gleiten): kurze Geh-Schritte bei schnellen Einheiten - spaetestens ab etwa 2,5 Geh-Zyklen je Sekunde rennen,
		// sonst trippeln die Beine (der Weg je Zyklus ist ja fest, die Beine laufen genau mit der Strecke)
		if (levels > 1 && gp.stride > 0)
		{
			const float vWalk = 2.5f * static_cast<float>(gp.stride);
			target = std::max(target, std::clamp((g.spd - 0.8f * vWalk) / (0.4f * vWalk), 0.f, 1.f));
		}
		g.blend += (target - g.blend) * (1.f - std::exp(-dt / 450.f));
		if (levels > 1)
		{
			const float want = g.blend * (levels - 1);
			if (std::abs(want - static_cast<float>(g.level)) > 0.6f) { g.level = std::clamp(static_cast<int>(std::lround(want)), 0, levels - 1); }
		}
		else
		{
			g.level = 0;
		}
		g.phase = std::fmod(g.phase + step / std::max(1.0, modGaitStrideOf(gp, g.level)), 1.0);
		// (Nutzer 11.12. 19:02 "Im Spiel sieht sie SEHR stockend aus"): "faehrt" nach der aufsummierten Strecke - vorher zaehlte nur ein
		// Schritt ueber 0,5 je Bild. Bei hoher Bildrate (z. B. 144 Bilder/s) legt ein langsamer Mech je Bild weniger zurueck: er galt immer
		// wieder als stehend und sprang zwischen Stand-Modell und Laufzyklus hin und her
		g.acc += step;
		if (g.acc >= 1.0) { g.moved = graphicsTime; g.acc = 0.0; }
	}
	g.x = ipos.x; g.y = ipos.y; g.seen = graphicsTime;
}
static UDWORD modGaitAnimStartP(const DROID *psDroid, const ModGaitP &gp, const iIMDShape *animShape, UDWORD fallback)
{
	if (gp.stride <= 0 || animShape == nullptr || animShape->objanimframes <= 0 || animShape->objanimtime <= 0)
	{
		return fallback;
	}
	modGaitUpdate(psDroid, gp);
	if (graphicsTime - s_modGaitPrune > 10000)
	{
		s_modGaitPrune = graphicsTime;
		for (auto it = s_modGait.begin(); it != s_modGait.end();) { if (graphicsTime - it->second.seen > 10000) { it = s_modGait.erase(it); } else { ++it; } }
	}
	const ModGait &g = s_modGait[psDroid->id];
	const int levels = std::max(1, gp.blends);
	const int perLevel = animShape->objanimframes / levels;
	if (perLevel <= 0) { return fallback; }
	const int level = std::clamp(g.level, 0, levels - 1);
	// (11.12.) Zwischenstellung zwischen zwei Bildern (Skelett-Animationen mit INTERPOLATE blenden weich; Blaetter-Animationen zeigen
	// ohnehin ein ganzes Bild) - vorher stand der Bruchteil fest auf der Mitte, die Beine sprangen von Bild zu Bild
	const double fpos = std::clamp(g.phase, 0.0, 0.999999) * perLevel;
	const int frame = std::clamp(static_cast<int>(fpos), 0, perLevel - 1);
	const int frac = std::clamp(static_cast<int>((fpos - frame) * animShape->objanimtime), 0, static_cast<int>(animShape->objanimtime) - 1);
	const int idx = level * perLevel + frame;
	return graphicsTime - static_cast<UDWORD>(idx * animShape->objanimtime + frac);
}
static UDWORD modGaitAnimStart(const DROID *psDroid, const iIMDShape *animShape, UDWORD fallback)
{
	return modGaitAnimStartP(psDroid, modGaitOfBody(psDroid->getBodyStats()), animShape, fallback);
}

// MOD (Wunsch 19.11. 21:25 "der Oberkoerper dreht sich ganz leicht auf der Mittelachse rechts/links pro links/rechts Schritt";
// 22:33 "dreht sich nicht sichtbar" -> 5 Grad, beim Rennen 8 Grad; "beim Rennen ... Oberkoerper geduckter, ganz leicht nach vorne gebeugt"):
// Gier-Winkel und Vorneigung (Bogenmass) des Oberkoerpers im Takt des Laufzyklus; steht die Einheit, laufen beide weich auf 0 aus.
// Nur Anzeige; nur Einheiten mit Gang (Mech-Rumpf oder Lauf-Beine). Muss nach modGaitAnimStart im selben Bild aufgerufen werden.
static void modGaitTorsoP(const DROID *psDroid, const ModGaitP &gp, float &yaw, float &lean)
{
	yaw = 0.f; lean = 0.f;
	if (gp.stride <= 0) { return; }
	const auto it = s_modGait.find(psDroid->id);
	if (it == s_modGait.end() || it->second.moved == 0) { return; }
	const float still = static_cast<float>(graphicsTime - it->second.moved);
	const float fade = std::max(0.f, 1.f - still / 400.f);
	if (fade <= 0.f) { return; }
	const float run = std::clamp(it->second.blend, 0.f, 1.f);
	if (psDroid->isCyborg())
	{
		// MOD (03.12. 20:57 "mit dem rechten Schritt soll sich der restliche Koerper ganz leicht nach links drehen, mit dem linken ..."):
		// Gegendrehung im Takt der Cyborg-Beine - rechter Fuss (-x) ganz vorn bei Phase 0,175 (Gehen) bzw. 0,92 (Rennen).
		// (Nutzer 04.12. 00:36 "einen Schritt im falschen Rhythmus, muss entgegengesetzt sein"): Vorzeichen umgedreht
		const double off = 0.175 + (-0.08 - 0.175) * static_cast<double>(run);
		yaw = fade * (0.122f + 0.035f * run) * static_cast<float>(std::cos((it->second.phase - off) * 6.283185307179586));   // 7 Grad gehend, 9 rennend
		lean = -fade * 0.10f * run;
		return;
	}
	yaw = fade * (0.087f + 0.053f * run) * static_cast<float>(std::sin(it->second.phase * 6.283185307179586));
	lean = -fade * 0.14f * run;   // rund 8 Grad nach vorn beim Rennen
}
static void modGaitTorso(const DROID *psDroid, float &yaw, float &lean)
{
	modGaitTorsoP(psDroid, modGaitOfBody(psDroid->getBodyStats()), yaw, lean);
}
// MOD (Nutzer 12.12. 14:08 "Die gehanimation soll ein bisschen auf und abwippen nicht nur nach vorne bewegen. Und auch leicht seitlich
// schwingen. Es soll natuerlich aussehen."): Cyborgs mit Armen - der Oberkoerper (samt Armen und Waffe) sinkt bei jedem Auftreten leicht ein
// und steigt ueber dem Standbein wieder (zweimal je Zyklus), das Gewicht verlagert sich seitlich auf das Standbein (einmal je Zyklus) und
// neigt sich ein wenig mit; beim Rennen staerkeres Wippen, weniger Seitschwung. bob/sway in Modell-Einheiten, roll im Bogenmass.
static void modGaitBob(const DROID *psDroid, float &bob, float &sway, float &roll)
{
	bob = 0.f; sway = 0.f; roll = 0.f;
	if (!psDroid->isCyborg() || modGaitOfBody(psDroid->getBodyStats()).stride <= 0) { return; }
	const auto it = s_modGait.find(psDroid->id);
	if (it == s_modGait.end() || it->second.moved == 0) { return; }
	const float still = static_cast<float>(graphicsTime - it->second.moved);
	const float fade = std::max(0.f, 1.f - still / 400.f);
	if (fade <= 0.f) { return; }
	const float run = std::clamp(it->second.blend, 0.f, 1.f);
	// Auftreten des rechten Fusses (wie die Gegendrehung in modGaitTorsoP): 0,175 gehend, -0,08 rennend
	const double off = 0.175 + (-0.08 - 0.175) * static_cast<double>(run);
	const double ph = (it->second.phase - off) * 6.283185307179586;
	bob = -fade * (0.75f + 0.55f * run) * static_cast<float>(std::cos(2.0 * ph));    // tiefster Punkt beim Auftreten, hoechster ueber dem Standbein
	sway = -fade * (0.65f - 0.3f * run) * static_cast<float>(std::sin(ph));         // rechter Fuss steht auf -x: Gewicht dorthin
	roll = -fade * (0.035f - 0.015f * run) * static_cast<float>(std::sin(ph));     // Schultern kippen leicht zum Standbein (gut 2 Grad)
}
/// MOD (23.11.): bewegt sich die Einheit gerade (laut Gang-Messung)?
static bool modGaitMoving(const DROID *psDroid)
{
	const auto it = s_modGait.find(psDroid->id);
	return it != s_modGait.end() && it->second.moved != 0 && graphicsTime - it->second.moved < 300;
}

// MOD (Wunsch 27.11. 20:56 "A+B"): Animation der Verbundrumpfe aus der Hull Forge (Bewegungs-Bausteine und Posen) - nur Anzeige.
// Zustand je Einheit: faehrt sie (aus der gemessenen Bewegung), gefahrener Weg, Zeit im Stand, Feuern.
struct ModCompAnim
{
	int32_t x = 0, y = 0;
	uint32_t seen = 0;
	float spd = 0.f, moveW = 0.f, moveClock = 0.f, standClock = 0.f, fireW = 0.f, fireClock = 0.f, fireAge = 1e9f;
};
static std::unordered_map<uint32_t, ModCompAnim> s_modCompAnim;
static uint32_t s_modCompAnimPrune = 0;
// MOD (10.12., Wunsch 07.12. 17:47 "Den Langen transportwagen mit mehreren anhaengern auch machen"): Anhaenger-Teile (Bewegung "Trail")
// folgen der gefahrenen Spur: je Fahrzeug die letzten Wegpunkte, der Anhaenger steht auf der Spur im Abstand seiner Ruhelage hinter dem
// Fahrgestell und zeigt entlang der Spur. Nur Anzeige.
struct ModTrail
{
	std::deque<Vector2i> pts;   // Spielkoordinaten, neuester vorn
	uint32_t seen = 0;
};
static std::unordered_map<uint32_t, ModTrail> s_modTrail;
static uint32_t s_modTrailPrune = 0;

static Vector2f modTrailPoint(const ModTrail &t, const Vector2i &now, float dist, const Vector2f &back)
{
	Vector2f prev(static_cast<float>(now.x), static_cast<float>(now.y));
	float acc = 0.f;
	for (const Vector2i &q : t.pts)
	{
		const Vector2f cur(static_cast<float>(q.x), static_cast<float>(q.y));
		const float seg = glm::length(cur - prev);
		if (seg > 1e-3f && acc + seg >= dist) { return prev + (cur - prev) * ((dist - acc) / seg); }
		acc += seg;
		prev = cur;
	}
	return prev + back * (dist - acc);   // Spur zu kurz: gerade weiter nach hinten
}

static void modTrailers(const DROID *psDroid, size_t bodyIdx, std::vector<glm::mat4> &partW)
{
	std::vector<std::pair<int, glm::vec3>> tr;
	modcompbody::trailerParts(bodyIdx, tr);
	if (tr.empty()) { return; }
	float maxZ = 0.f;
	for (const auto &e : tr) { maxZ = std::max(maxZ, e.second.z); }
	const float dirRad = UNDEG(-psDroid->rot.direction);
	// Rueckwaerts in Spielkoordinaten (Modell-Vorn ist -z, Spiel-y = -Render-z)
	const Vector2f back(std::sin(dirRad), -std::cos(dirRad));
	const Vector2i now(psDroid->pos.x, psDroid->pos.y);
	ModTrail &t = s_modTrail[psDroid->id];
	if (t.pts.empty() || graphicsTime - t.seen > 3000)   // neu (oder lange nicht gesehen): gerade Spur hinter dem Fahrzeug
	{
		t.pts.clear();
		for (float dd = 16.f; dd <= maxZ + 160.f; dd += 16.f)
		{
			t.pts.push_back(Vector2i(now.x + static_cast<int>(back.x * dd), now.y + static_cast<int>(back.y * dd)));
		}
	}
	t.seen = graphicsTime;
	const Vector2i &last = t.pts.front();
	if (std::abs(now.x - last.x) + std::abs(now.y - last.y) > 8) { t.pts.push_front(now); }
	// Laenge begrenzen
	float acc = 0.f;
	for (size_t i = 1; i < t.pts.size(); ++i)
	{
		acc += glm::length(Vector2f(t.pts[i] - t.pts[i - 1]));
		if (acc > maxZ + 200.f) { t.pts.resize(i + 1); break; }
	}
	if (graphicsTime - s_modTrailPrune > 15000)
	{
		s_modTrailPrune = graphicsTime;
		for (auto it = s_modTrail.begin(); it != s_modTrail.end();) { it = graphicsTime - it->second.seen > 15000 ? s_modTrail.erase(it) : std::next(it); }
	}
	const float cs = std::cos(-dirRad), sn = std::sin(-dirRad);
	for (const auto &e : tr)
	{
		if (e.first < 0 || static_cast<size_t>(e.first) >= partW.size()) { continue; }
		const float rz = e.second.z;
		const Vector2f q = modTrailPoint(t, now, rz, back);
		const Vector2f qf = modTrailPoint(t, now, std::max(0.f, rz - 36.f), back);
		const Vector2f qb = modTrailPoint(t, now, rz + 36.f, back);
		// Render-Raum relativ zum Fahrzeug (x, Hoehe, -y), dann in den Fahrzeugraum (Gieren zurueckdrehen)
		const glm::vec3 dW(q.x - static_cast<float>(now.x), 0.f, -(q.y - static_cast<float>(now.y)));
		const glm::vec3 dL(cs * dW.x + sn * dW.z, 0.f, -sn * dW.x + cs * dW.z);
		const glm::vec3 fW((qf - qb).x, 0.f, -(qf - qb).y);
		const glm::vec3 fL(cs * fW.x + sn * fW.z, 0.f, -sn * fW.x + cs * fW.z);
		const float yaw = (glm::length(fL) > 1e-3f) ? std::atan2(-fL.x, -fL.z) : 0.f;
		const int qx = std::clamp(static_cast<int>(q.x), 0, world_coord(gameWorld.map.width) - 1), qy = std::clamp(static_cast<int>(q.y), 0, world_coord(gameWorld.map.height) - 1);
		const float dh = static_cast<float>(map_Height(gameWorld.map, qx, qy) - psDroid->pos.z);
		partW[static_cast<size_t>(e.first)] = glm::translate(glm::vec3(dL.x + e.second.x, dh, dL.z)) * glm::rotate(yaw, glm::vec3(0.f, 1.f, 0.f))
		                                      * glm::translate(glm::vec3(-e.second.x, 0.f, -e.second.z));
	}
}

static modcompbody::AnimCtx modCompAnimCtx(const DROID *psDroid, bool bButton)
{
	modcompbody::AnimCtx c;
	c.time = static_cast<float>(graphicsTime % 3600000u) / 1000.f;
	if (bButton) { c.standClock = c.time; return c; }   // Design-Bildschirm: steht
	ModCompAnim &a = s_modCompAnim[psDroid->id];
	if (a.seen != graphicsTime)
	{
		const float dt = a.seen == 0 ? 0.f : std::min(0.25f, static_cast<float>(graphicsTime - a.seen) / 1000.f);
		if (a.seen != 0 && dt > 0.f)
		{
			// (29.11. 21:10 "auf der Map viel weniger smooth (wie abgehackt) und nicht annaehernd so schnell und grazioes wie in der Hull Forge
			// Preview - exakt die gleiche Geschwindigkeit und Pace"): die Uhr laeuft nur nach Bildzeit, genau wie in der Hull Forge (1 Durchlauf
			// je eingestellter Dauer). Faehrt/steht kommt aus der Fahrgeschwindigkeit des Spiels - vorher aus den Lagespruengen je Spielschritt
			// (10 je Sekunde): die Uhr sprang im Takt der Spiellogik, darum abgehackt.
			a.spd = static_cast<float>(std::abs(psDroid->sMove.speed));
			const bool moving = psDroid->sMove.Status != MOVEINACTIVE && psDroid->sMove.Status != MOVEHOVER && a.spd > 12.f;
			a.moveW += ((moving ? 1.f : 0.f) - a.moveW) * (1.f - std::exp(-dt / 0.12f));
			a.moveClock += dt * a.moveW;
			a.standClock += dt * (1.f - a.moveW);
		}
		uint32_t last = 0;
		for (unsigned w = 0; w < psDroid->numWeaps; ++w) { last = std::max<uint32_t>(last, psDroid->asWeaps[w].lastFired); }
		a.fireAge = (last != 0 && graphicsTime >= last) ? static_cast<float>(graphicsTime - last) / 1000.f : 1e9f;
		a.fireW = a.fireAge < 0.15f ? 1.f : std::max(0.f, 1.f - (a.fireAge - 0.15f) / 0.5f);
		if (a.fireW > 0.f) { a.fireClock += dt; }
		a.x = psDroid->pos.x; a.y = psDroid->pos.y; a.seen = graphicsTime;
		if (graphicsTime - s_modCompAnimPrune > 10000)
		{
			s_modCompAnimPrune = graphicsTime;
			for (auto it = s_modCompAnim.begin(); it != s_modCompAnim.end();) { if (graphicsTime - it->second.seen > 10000) { it = s_modCompAnim.erase(it); } else { ++it; } }
		}
	}
	const ModCompAnim &b = s_modCompAnim[psDroid->id];
	c.moveW = b.moveW; c.moveClock = b.moveClock; c.standClock = b.standClock;
	c.fireW = b.fireW; c.fireClock = b.fireClock; c.fireAge = b.fireAge;
	// (12.12.) Drehscheibe (MOT_TURRET): dreht wie der erste Turm (Teile drehen mit +Grad um y, die Waffe mit -Richtung - Test 12.12.)
	if (psDroid->numWeaps > 0)
	{
		c.turretYaw = static_cast<float>(getInterpolatedWeaponRotation(psDroid, 0, graphicsTime).direction) * 360.f / 65536.f;
	}
	return c;
}

// MOD (Wunsch 22.11. 18:36 "deutlich geringere Low-Poly-Variante unserer neuen Infanteristen" + "alles so effizient wie moeglich"):
// Infanteristen, die klein im Bild sind, zeichnen die Low-Poly-Fassung <modell>_lp.pie (rodinscav.py --lp: rund 1/4 der Dreiecke, gleiche
// Ebenen und Animationen). Nah bleibt das volle Modell. Die Fassung wird beim ersten Bedarf geladen und je Modell gemerkt.
static constexpr unsigned MOD_LOWPOLY_PX = 26;   // Bildradius, unter dem die Low-Poly-Fassung gilt
static const iIMDShape *modLowPolyShape(const iIMDShape *shape, unsigned screenR)
{
	if (shape == nullptr || screenR == 0 || screenR >= MOD_LOWPOLY_PX) { return shape; }
	static std::unordered_map<const iIMDShape *, const iIMDShape *> s_lp;
	static unsigned s_gen = 0;
	if (modelCacheStale(s_gen)) { s_lp.clear(); }
	const auto it = s_lp.find(shape);
	if (it != s_lp.end()) { return it->second != nullptr ? it->second : shape; }
	const iIMDShape *lp = nullptr;
	const std::string n = shape->modelName.toStdString();
	if (n.size() > 4 && n.compare(n.size() - 4, 4, ".pie") == 0)
	{
		const std::string lpName = n.substr(0, n.size() - 4) + "_lp.pie";
		if (PHYSFS_exists(("components/bodies/" + lpName).c_str()))
		{
			const iIMDBaseShape *b = modelGet(WzString::fromUtf8(lpName));
			lp = b != nullptr ? b->displayModel() : nullptr;
		}
	}
	s_lp[shape] = lp;
	return lp != nullptr ? lp : shape;
}

// MOD (19.11. "Die Walkeranimation von allen Mechs soll realistisch sein"): Blaetter-Animation (je Bild eine Ebene, ANIMOBJECT blendet die
// Ebenen der Reihe nach ein): die gerade sichtbare Ebene. Hat sie eigene Anschlusspunkte, sitzen Torso/Waffen daran - so wippt der
// Oberkoerper eines Mechs mit jedem Schritt mit (Becken senkt sich beim Auftreten, hebt sich in der Standphase).
static const iIMDShape *modVisibleFlipLevel(const iIMDShape *shape, UDWORD timeAnimationStarted)
{
	for (const iIMDShape *lvl = shape; lvl != nullptr; lvl = lvl->next.get())
	{
		if (lvl->objanimframes <= 0 || lvl->objanimtime <= 0 || lvl->objanimdata.empty()) { return nullptr; }
		int elapsed = static_cast<int>(graphicsTime - timeAnimationStarted);
		if (elapsed < 0) { elapsed = 0; }
		const size_t frame = static_cast<size_t>((elapsed / lvl->objanimtime) % lvl->objanimframes);
		if (frame < lvl->objanimdata.size() && lvl->objanimdata[frame].scale.x != -1.0f) { return lvl; }
	}
	return nullptr;
}

int modDroidFootprintRadius(const DROID *psDroid)
{
	if (psDroid == nullptr) { return 0; }
	float ex = 0.f, ez = 0.f;
	auto take = [&](const iIMDBaseShape *b) {
		if (b == nullptr) { return; }
		const iIMDShape *sh = b->displayModel();
		if (sh == nullptr) { return; }
		ex = std::max({ex, std::abs(static_cast<float>(sh->min.x)), std::abs(static_cast<float>(sh->max.x))});
		ez = std::max({ez, std::abs(static_cast<float>(sh->min.z)), std::abs(static_cast<float>(sh->max.z))});
	};
	const BODY_STATS *psBody = psDroid->getBodyStats();
	if (psBody != nullptr) { take(psBody->pIMD); }
	if (psDroid->asBits[COMP_BODY] < asBodyStats.size()
	    && static_cast<size_t>(psDroid->asBits[COMP_PROPULSION]) * NUM_PROP_SIDES + RIGHT_PROP < asBodyStats[psDroid->asBits[COMP_BODY]].ppIMDList.size())
	{
		take(getLeftPropulsionIMD(psDroid));
		take(getRightPropulsionIMD(psDroid));
	}
	if (psDroid->droidType == DROID_CONSTRUCT || psDroid->droidType == DROID_CYBORG_CONSTRUCT)
	{
		const CONSTRUCT_STATS *cs = psDroid->getConstructStats();
		if (cs != nullptr) { take(cs->pIMD); }
	}
	return static_cast<int>(std::hypot(ex, ez));
}

//! Whether a weapon's muzzle graphic stands for a single shot, which is what the light below
//! reads as. The commander and NEXUS link turrets aim a continuous beam and fire again every
//! few frames, so a light for each shot would sit there flickering rather than punch out once.
//! Their graphic stays, as it always has, since only the light is distracting at that rate.
static bool muzzleFlashIsAnImpulse(WEAPON_SUBCLASS weaponSubClass)
{
	return weaponSubClass != WSC_COMMAND && weaponSubClass != WSC_ELECTRONIC;
}

//! A muzzle flash throws light forward down the barrel.
//! Requires directional point lights (the lightmap has no notion of a cone, and would just do an even spread).
static void addMuzzleFlashLight(const glm::mat4& muzzleModelMatrix, const iIMDShape *flashImd, WEAPON_SUBCLASS weaponSubClass, float heightAboveTerrain, float age)
{
	if (!war_getMuzzleFlashLighting() || !war_getPointLightPerPixelLighting() || getTerrainShaderQuality() != TerrainShaderQuality::NORMAL_MAPPING)
	{
		return;
	}

	if (!muzzleFlashIsAnImpulse(weaponSubClass))
	{
		return;
	}

	// A flash is an impulse, brightest at ignition and gone almost at once, so it finishes well before the graphic does.
	constexpr float lightLifeFraction = 0.4f;
	const float lightAge = age / lightLifeFraction;
	if (lightAge >= 1.f)
	{
		return;
	}

	// The matrix places the barrel in render space, where z runs opposite to the game's y, so both
	// the position and the direction go back through that flip.
	const glm::vec3 renderPosition = glm::vec3(muzzleModelMatrix * glm::vec4(0.f, 0.f, 0.f, 1.f));
	// Recoil translates along +z to rock the weapon backwards, so the barrel points down -z
	const glm::vec3 renderDirection = glm::normalize(glm::mat3(muzzleModelMatrix) * glm::vec3(0.f, 0.f, -1.f));

	LIGHT light;
	light.position = Vector3i(static_cast<int>(renderPosition.x), static_cast<int>(renderPosition.y), static_cast<int>(-renderPosition.z));
	light.direction = Vector3f(renderDirection.x, renderDirection.y, -renderDirection.z);
	// The gases expand as they cool, so the cone opens out while it dies.
	// Only the last, much darker frames are wide - which resembles a burst spreading (instead of a wide beam).
	light.cosOuter = glm::mix(0.58f, 0.32f, lightAge); // approx 55 degrees opening to 71
	// The flash graphic already says how big the flash is, so take the light's reach and brightness from it.
	// A light machinegun's flash model is about a quarter the size of a cannon's and should light about that much less.
	// (Clamped so an unusual model cannot produce something too absurd, hopefully.)
	constexpr float referenceFlashRadius = 32.f; // a cannon, where the values here were set
	const float rawScale = glm::clamp(static_cast<float>(flashImd->radius) / referenceFlashRadius, 0.25f, 2.5f);
	// Above the reference the flash models grow far faster than the light they should throw, so
	// only a fraction of the excess counts
	const float flashScale = std::min(rawScale, 1.f + (rawScale - 1.f) * 0.35f);
	// The cone points down the barrel, so from a tower it passes over the ground while from a cyborg's shoulder it rakes along the ground it is standing on.
	// The same flash graphic serves both, so the height is the only thing that tells them apart.
	constexpr float shoulderHeight = 32.f;
	constexpr float clearOfTheGround = 64.f;
	const float mountHeight = glm::clamp((heightAboveTerrain - shoulderHeight) / (clearOfTheGround - shoulderHeight), 0.f, 1.f);
	const float heightTaper = glm::mix(0.6f, 1.f, mountHeight);
	light.range = static_cast<UDWORD>(440.f * flashScale * heightTaper);
	// Burning gas cools as it expands, so the flash runs from a warm white at ignition down through orange as it dies.
	// The cooling finishes at four tenths of the light's life because brightness falls as the fourth power of what
	// remains, which leaves the tail too dark to carry a color.
	constexpr float coolingFraction = 0.4f;
	const float cooling = glm::min(lightAge / coolingFraction, 1.f);
	const glm::vec3 flashColor = glm::mix(glm::vec3(255.f, 224.f, 176.f), glm::vec3(255.f, 150.f, 64.f), cooling);
	light.colour = pal_Colour(static_cast<UBYTE>(flashColor.r), static_cast<UBYTE>(flashColor.g), static_cast<UBYTE>(flashColor.b));
	const float remaining = 1.f - lightAge;
	const float remainingSq = remaining * remaining;
	light.intensity = 3.2f * flashScale * heightTaper * remainingSq * remainingSq;
	getCurrentLightingData().lights.push_back(light);
}

void drawMuzzleFlash(WEAPON sWeap, const iIMDShape *weaponImd, const iIMDShape *flashImd, PIELIGHT buildingBrightness, int pieFlag, int iPieData, glm::mat4 modelMatrix, const glm::mat4 &viewMatrix, float heightAboveTerrain, UBYTE colour)
{
	// MOD (26.11.): weaponImd == nullptr = eingebaute Waffe ohne Modell, das Feuer sitzt direkt am Anschluss (modelMatrix)
	if (!flashImd || (weaponImd != nullptr && weaponImd->connectors.empty()) || sWeap.lastFired == 0 || graphicsTime < sWeap.lastFired)
	{
		return;
	}

	if (weaponImd != nullptr)
	{
		int connector_num = 0;

		// which barrel is firing if model have multiple muzzle connectors?
		if (sWeap.shotsFired && (weaponImd->connectors.size() > 1))
		{
			// shoot first, draw later - substract one shot to get correct results
			connector_num = (sWeap.shotsFired - 1) % (static_cast<uint32_t>(weaponImd->connectors.size()));
		}

		/* Now we need to move to the end of the firing barrel */
		modelMatrix *= glm::translate(glm::vec3(weaponImd->connectors[connector_num].xzy()));
		heightAboveTerrain += weaponImd->connectors[connector_num].z;
	}

	// assume no clan colours for muzzle effects
	if (flashImd->numFrames == 0 || flashImd->animInterval <= 0)
	{
		// no anim so display one frame for a fixed time
		if (graphicsTime >= sWeap.lastFired && graphicsTime < sWeap.lastFired + BASE_MUZZLE_FLASH_DURATION)
		{
			pie_Draw3DShape(flashImd, 0, colour, buildingBrightness, pieFlag | pie_ADDITIVE, EFFECT_MUZZLE_ADDITIVE, modelMatrix, viewMatrix, -heightAboveTerrain);
			addMuzzleFlashLight(modelMatrix, flashImd, asWeaponStats[sWeap.nStat].weaponSubClass, heightAboveTerrain, static_cast<float>(graphicsTime - sWeap.lastFired) / static_cast<float>(BASE_MUZZLE_FLASH_DURATION));
		}
	}
	else if (graphicsTime >= sWeap.lastFired)
	{
		// animated muzzle
		const int DEFAULT_ANIM_INTERVAL = 17; // A lot of PIE files specify 1, which is too small, so set something bigger as a fallback
		int animRate = MAX(flashImd->animInterval, DEFAULT_ANIM_INTERVAL);
		int frame = (graphicsTime - sWeap.lastFired) / animRate;
		if (frame < flashImd->numFrames)
		{
			pie_Draw3DShape(flashImd, frame, colour, buildingBrightness, pieFlag | pie_ADDITIVE, EFFECT_MUZZLE_ADDITIVE, modelMatrix, viewMatrix, -heightAboveTerrain);
			addMuzzleFlashLight(modelMatrix, flashImd, asWeaponStats[sWeap.nStat].weaponSubClass, heightAboveTerrain, static_cast<float>(graphicsTime - sWeap.lastFired) / static_cast<float>(flashImd->numFrames * animRate));
		}
	}
}

/* Assumes matrix context is already set */
// this is able to handle multiple weapon graphics now
// removed mountRotation,they get such stuff from psObj directly now
// MOD (Wunsch 14.11. Punkt 4): Scav-MG-Schuetzen zielen beim Feuern ueber Kimme und Korn (Animation "<Name>-aim.pie" neben der
// Schuss-Animation, vom Mod erzeugt). Das schwere MG (BabaHeavyMG) und alle anderen Waffen behalten die Animation aus der Huefte.
// MOD (Wunsch 21.11. 12:44): dazu die kniende Schuss-Animation nach den Scav-Sprites ("<Name>-kneel.pie", infkneel.py) im Wechsel mit
// der bisherigen - je Einheit und Gefecht (Beginn der Schuss-Animation) gewaehlt. "Solange sie in Graeben und Stellungen sind
// (Sandsaecke), bitte NUR die bereits bestehende 'ueber Kopf'-Schussanimation verwenden" - dort immer die Ziel-Animation (Gewehr in
// Kopfhoehe ueber der Deckung), fuer alle Waffen. Nur Anzeige.
static const iIMDBaseShape *modShapeVariant(const iIMDBaseShape *fireShape, const char *suffix)
{
	// (21.11., Log "Could not find: fireknee-kneel.pie"): nicht jedes Modell hat jede Variante - nachgeschlagen wird nur einmal je Name
	// und ohne Fehlermeldung (Ergebnis gemerkt, auch "gibt es nicht"; neu nach dem Neuladen der Modelle)
	static std::unordered_map<std::string, const iIMDBaseShape *> cache;
	static unsigned gen = 0;
	if (modelCacheStale(gen)) { cache.clear(); }
	std::string name = fireShape->filename.toLower().toStdString();
	const size_t dot = name.rfind(".pie");
	if (dot == std::string::npos) { return nullptr; }
	name.insert(dot, suffix);
	const auto it = cache.find(name);
	if (it != cache.end()) { return it->second; }
	const iIMDBaseShape *s = nullptr;
	if (PHYSFS_exists(("components/bodies/" + name).c_str()) || PHYSFS_exists(("components/prop/" + name).c_str()))
	{
		s = modelGet(WzString::fromUtf8(name));
	}
	cache.emplace(name, s);
	return s;
}

static bool modInfantryCovered(const DROID *psDroid)
{
	if (modoil::droidInTrench(psDroid) || modterrain::droidInCover(psDroid)) { return true; }
	const int tx = map_coord(psDroid->pos.x), ty = map_coord(psDroid->pos.y);
	if (modfort::fortTile(tx, ty)) { return true; }
	// an einer Sandsackwand (Nachbarfeld, nah an der Wand)
	for (int dy = -1; dy <= 1; ++dy)
	{
		for (int dx = -1; dx <= 1; ++dx)
		{
			if ((dx == 0 && dy == 0) || !tileOnMap(gameWorld.map, tx + dx, ty + dy)) { continue; }
			const MAPTILE *t = mapTile(gameWorld.map, tx + dx, ty + dy);
			if (t->psObject == nullptr || t->psObject->type != OBJ_STRUCTURE) { continue; }
			const STRUCTURE *s = static_cast<const STRUCTURE *>(t->psObject);
			if (s->pStructureType == nullptr || s->status != SS_BUILT) { continue; }
			const std::string id = s->pStructureType->id.toStdString();
			if (id.find("andbag") == std::string::npos && id.find("Trench") == std::string::npos) { continue; }
			const Vector2i c = world_coord(Vector2i(tx + dx, ty + dy)) + Vector2i(TILE_UNITS / 2, TILE_UNITS / 2);
			if (std::max(std::abs(c.x - psDroid->pos.x), std::abs(c.y - psDroid->pos.y)) < TILE_UNITS * 9 / 8) { return true; }
		}
	}
	return false;
}

// MOD (Wunsch 21.11. 23:56): neue Modelle (rodinscav.py) haben zusaetzlich "<Name>-shoulder.pie" (Gewehr in Kopfhoehe an der Schulter).
// Dann wechseln sich im Freien ALLE Schuss-Animationen ab (aus der Huefte / Schulter / kniend, je Einheit versetzt alle 4 s);
// "-aim" ist bei ihnen die Ueber-Kopf-Animation und kommt NUR hinter Deckung ("hinter der Deckung hervorschiessen").
static const iIMDBaseShape *modAimVariant(const DROID *psDroid, const iIMDBaseShape *fireShape)
{
	if (fireShape == nullptr || psDroid->numWeaps == 0) { return fireShape; }
	if (modInfantryCovered(psDroid))
	{
		const iIMDBaseShape *aim = modShapeVariant(fireShape, "-aim");
		return aim ? aim : fireShape;
	}
	if (const iIMDBaseShape *shoulder = modShapeVariant(fireShape, "-shoulder"))
	{
		const iIMDBaseShape *pick[3] = {fireShape, shoulder, modShapeVariant(fireShape, "-kneel")};
		const uint32_t n = pick[2] ? 3u : 2u;
		const uint32_t slot = (graphicsTime + psDroid->id * 1597u) / 4000u + psDroid->id * 7u;
		return pick[slot % n];
	}
	// im Freien: abwechselnd kniend und wie bisher (Ziel-Animation fuer das leichte MG, sonst aus der Huefte)
	const uint32_t h = (psDroid->id * 2654435761u) ^ (psDroid->timeAnimationStarted / 500u * 40503u);
	if (((h >> 7) & 1u) != 0)
	{
		if (const iIMDBaseShape *kneel = modShapeVariant(fireShape, "-kneel")) { return kneel; }
	}
	const WEAPON_STATS *w = psDroid->getWeaponStats(0);
	if (w == nullptr || w->weaponSubClass != WSC_MGUN || w->id.compare("BabaHeavyMG") == 0) { return fireShape; }
	const iIMDBaseShape *aim = modShapeVariant(fireShape, "-aim");
	return aim ? aim : fireShape;
}

// MOD (Frage 94, 17.11.): laufende Ketten - die Ketten-Modelle haben Textur-Animation (tracksanim.py, 16 Bilder je Glied); das Bild
// folgt der gefahrenen Strecke (vorwaerts/rueckwaerts), Stillstand = Glieder stehen. Nur Anzeige (Bildzeit, kein Spielzustand).
static int modTrackFrame(const DROID *psDroid, const iIMDShape *shape, bool bButton)
{
	if (bButton || shape == nullptr || shape->numFrames <= 1) { return 0; }
	struct Odo { Vector2i last; float acc; unsigned seen; };
	static std::unordered_map<uint32_t, Odo> s_odo;
	auto it = s_odo.find(psDroid->id);
	if (it == s_odo.end())
	{
		if (s_odo.size() > 4096) { s_odo.clear(); }
		it = s_odo.emplace(psDroid->id, Odo{psDroid->pos.xy(), 0.f, graphicsTime}).first;
	}
	Odo &o = it->second;
	if (o.seen != graphicsTime)
	{
		const Vector2i d = psDroid->pos.xy() - o.last;
		if (std::abs(d.x) + std::abs(d.y) < 384)   // Spruenge (Laden, Ebenenwechsel) zaehlen nicht
		{
			// Strecke in Fahrtrichtung (rueckwaerts laufen die Glieder andersherum)
			const float fx = static_cast<float>(iSin(psDroid->rot.direction)) / 65536.f;
			const float fy = static_cast<float>(iCos(psDroid->rot.direction)) / 65536.f;
			o.acc += static_cast<float>(d.x) * fx + static_cast<float>(d.y) * fy;
		}
		o.last = psDroid->pos.xy();
		o.seen = graphicsTime;
	}
	constexpr float STEP = 2.5f;   // Weltmass je Bild (1/16 Glied): ruhige, gut sichtbare Bewegung ohne Stroboskop-Effekt
	const int n = shape->numFrames;
	const int f = static_cast<int>(std::floor(o.acc / STEP));
	return ((f % n) + n) % n;
}

// MOD (Wunsch 23.11. 02:16): Systemtuerme neben Waffen (Sensoren, Schild-Tuerme, Stoersender) an ihren Anschluessen (modslots)
static bool modDrawSysTurrets(const DROID *psDroid, const iIMDShape *connBody, const glm::mat4 &bodyMatrix, const glm::mat4 &viewMatrix, float heightAboveMap,
                              UDWORD colour, PIELIGHT brightness, int pieFlag, int iPieData, int shieldPieFlag, int iShieldPieData, bool bButton)
{
	bool drew = false;
	const ModSlots &ms = psDroid->modSlots;
	for (unsigned k = 0; k < ms.numSys && k < MOD_MAX_SYS; ++k)
	{
		const iIMDBaseShape *mount = nullptr, *turret = nullptr;
		const bool sensor = ms.sysComp[k] == COMP_SENSOR;
		const unsigned st = ms.sysStat[k];
		switch (ms.sysComp[k])
		{
		case COMP_SENSOR: if (st < asSensorStats.size()) { mount = asSensorStats[st].pMountGraphic; turret = asSensorStats[st].pIMD; } break;
		case COMP_ECM: if (st < asECMStats.size()) { mount = asECMStats[st].pMountGraphic; turret = asECMStats[st].pIMD; } break;
		// (Wunsch 24.11. 01:26) Bau- und Reparaturturm neben Waffen
		case COMP_CONSTRUCT: if (st < asConstructStats.size()) { mount = asConstructStats[st].pMountGraphic; turret = asConstructStats[st].pIMD; } break;
		case COMP_REPAIRUNIT: if (st < asRepairStats.size()) { mount = asRepairStats[st].pMountGraphic; turret = asRepairStats[st].pIMD; } break;
		default: break;
		}
		glm::mat4 m = bodyMatrix;
		float h = heightAboveMap;
		const int c = ms.sysConn[k];
		if (connBody != nullptr && c >= 0 && static_cast<size_t>(c) < connBody->connectors.size())
		{
			m *= glm::translate(glm::vec3(connBody->connectors[c].xzy()));
			h += connBody->connectors[c].z;
		}
		// Sensoren schwenken langsam (wie ein Radar), jeder Platz versetzt; im Designer und auf Knoepfen ruhig nach vorn
		if (sensor && !bButton)
		{
			const float phase = static_cast<float>((graphicsTime + k * 1700u) % 9000u) / 9000.f;
			m *= glm::rotate(phase * 6.2831853f, glm::vec3(0.f, 1.f, 0.f));
		}
		for (const iIMDBaseShape *part : {mount, turret})
		{
			const iIMDShape *shape = part ? part->displayModel() : nullptr;
			if (shape == nullptr) { continue; }
			if (pie_Draw3DShape(shape, 0, colour, brightness, pieFlag, iPieData, m, viewMatrix, -h)) { drew = true; }
			if (!bButton && psDroid->shieldPoints > 0)
			{
				if (pie_Draw3DShape(shape, 0, colour, brightness, shieldPieFlag, iShieldPieData, m, viewMatrix, -h)) { drew = true; }
			}
			if (part == mount && !shape->connectors.empty())
			{
				m *= glm::translate(glm::vec3(shape->connectors[0].xzy()));
				h += shape->connectors[0].z;
			}
		}
	}
	return drew;
}

// MOD (Wunsch 12.12. 14:08 "Stossstangen schneeschieber / Panzerdeko, Spikes"): Lage eines Bug-Teils. Die Modelle sind fuer 64 Einheiten
// Breite gebaut (Anschlussflaeche z = 0, vorn = -z, Boden y = 0) und werden gleichmaessig auf die Breite von Rumpf und Laufwerk skaliert;
// sie sitzen an der vordersten Kante (Rumpf oder Ketten/Raeder, was weiter vorn ist).
static void modFrontMount(const DROID *psDroid, const iIMDShape *connBody, float &frontZ, float &scale)
{
	frontZ = static_cast<float>(connBody->min.z);
	float halfW = std::max(std::abs(static_cast<float>(connBody->min.x)), std::abs(static_cast<float>(connBody->max.x)));
	const unsigned bodyStat = psDroid->asBits[COMP_BODY], propStat = psDroid->asBits[COMP_PROPULSION];
	if (bodyStat < asBodyStats.size() && static_cast<size_t>(propStat) * NUM_PROP_SIDES + RIGHT_PROP < asBodyStats[bodyStat].ppIMDList.size())
	{
		for (const iIMDBaseShape *b : {getLeftPropulsionIMD(psDroid), getRightPropulsionIMD(psDroid)})
		{
			const iIMDShape *sh = b != nullptr ? b->displayModel() : nullptr;
			if (sh == nullptr || sh->min.y > 6) { continue; }   // nur bodennahe Laufwerke (keine VTOL-Duesen)
			frontZ = std::min(frontZ, static_cast<float>(sh->min.z));
			halfW = std::max(halfW, std::max(std::abs(static_cast<float>(sh->min.x)), std::abs(static_cast<float>(sh->max.x))));
		}
	}
	scale = std::clamp(2.f * halfW / 64.f, 0.5f, 2.4f);
	frontZ += 0.6f;   // die Halteplatte ein wenig in den Rumpf
}

// MOD (Wunsch 01.12. 19:08 E11): Anbauteile und Kosmetik (modextparts) an ihren Anschluessen - drehen nicht mit dem Turm
static bool modDrawExtParts(const DROID *psDroid, const iIMDShape *connBody, const glm::mat4 &bodyMatrix, const glm::mat4 &viewMatrix, float heightAboveMap,
                            UDWORD colour, PIELIGHT brightness, int pieFlag, int iPieData, int shieldPieFlag, int iShieldPieData, bool bButton)
{
	bool drew = false;
	const ModSlots &ms = psDroid->modSlots;
	for (unsigned k = 0; k < ms.numExt && k < MOD_MAX_EXT; ++k)
	{
		const iIMDShape *shape = modextparts::shape(ms.extPart[k]);
		const int c = ms.extConn[k];
		glm::mat4 m;
		float h = heightAboveMap;
		if (c == MOD_CONN_FRONT && shape != nullptr && connBody != nullptr)
		{
			// (Wunsch 12.12. 14:08) Bug-Teil: an die vorderste Kante von Rumpf und Laufwerk, auf die Fahrzeugbreite skaliert
			float frontZ, scale;
			modFrontMount(psDroid, connBody, frontZ, scale);
			m = bodyMatrix * glm::translate(glm::vec3(0.f, 0.f, frontZ)) * glm::scale(glm::vec3(scale));
		}
		else
		{
			if (shape == nullptr || connBody == nullptr || c < 0 || static_cast<size_t>(c) >= connBody->connectors.size()) { continue; }
			m = bodyMatrix * glm::translate(glm::vec3(connBody->connectors[c].xzy()));
			h += static_cast<float>(connBody->connectors[c].z);
		}
		if (pie_Draw3DShape(shape, 0, colour, brightness, pieFlag, iPieData, m, viewMatrix, -h)) { drew = true; }
		if (!bButton && psDroid->shieldPoints > 0)
		{
			if (pie_Draw3DShape(shape, 0, colour, brightness, shieldPieFlag, iShieldPieData, m, viewMatrix, -h)) { drew = true; }
		}
	}
	return drew;
}

/// MOD (07.12. E11): Anbauteil/Kosmetik als Knopf-Bild (Designer)
void displayExtPartButton(unsigned part, const Vector3i *Rotation, const Vector3i *Position, int scale)
{
	const iIMDShape *shape = modextparts::shape(part);
	if (shape == nullptr) { return; }
	glm::mat4 matrix = setMatrix(Position, Rotation, scale);
	matrix *= glm::translate(glm::vec3(0.f, -static_cast<float>(shape->min.y + shape->max.y) * 0.5f, 0.f));
	draw_player_3d_shape(selectedPlayer, shape, matrix);
}

// MOD (Wunsch 06.12. Hull-Forge-Effekte): Leuchten/Pulsieren/Glas eines Teils, Turms oder Laufwerks fuer die Dauer eines Blocks
// MOD (06.12.): Partikel der Hull-Forge-Effekte (Glimmen/Funken/Dampf) - nur in der Welt, nicht in Knoepfen/Vorschauen
static void modEmitFx(const modcompbody::Fx *fx, const DROID *psDroid, bool bButton, float radius, int zOff)
{
	if (bButton || fx == nullptr || fx->particles <= 0 || psDroid == nullptr) { return; }
	const float sc = psDroid->getBodyStats() != nullptr ? psDroid->getBodyStats()->drawScale : 1.f;
	modfxparticles::emitWorld(*fx, Vector3i(psDroid->pos.x, psDroid->pos.y, psDroid->pos.z + static_cast<int>(static_cast<float>(zOff) * sc)), radius * sc);
}

struct ModFxScope
{
	explicit ModFxScope(const modcompbody::Fx *fx) : active(modcompbody::fxBegin(fx, graphicsTime)) {}
	~ModFxScope() { if (active) { modcompbody::fxEnd(); } }
	ModFxScope(const ModFxScope &) = delete;
	ModFxScope &operator=(const ModFxScope &) = delete;
	bool active = false;
};

static bool displayCompObj(const DROID *psDroid, bool bButton, const glm::mat4& modelMatrix2, const glm::mat4 &viewMatrix)
{
	iIMDBaseShape *psMoveAnim, *psStillAnim;
	SDWORD				iConnector;
	PROPULSION_STATS	*psPropStats;
	SDWORD				pieFlag, iPieData;
	SDWORD				shieldPieFlag = 0, iShieldPieData = 0;
	PIELIGHT			brightness;
	UDWORD				colour;
	size_t	i = 0;
	bool				didDrawSomething = false;
	// MOD (27.11.): animierter Verbundrumpf - Lage je Teil (Ebenen und Waffenplaetze folgen ihrem Teil)
	std::vector<glm::mat4> modAnimW;
	const size_t modBodyIdx = psDroid->asBits[COMP_BODY];
	const bool modAnim = modcompbody::animated(modBodyIdx) && modcompbody::animate(modBodyIdx, modCompAnimCtx(psDroid, bButton), modAnimW);
	if (modAnim && !bButton) { modTrailers(psDroid, modBodyIdx, modAnimW); }   // MOD (10.12.): Anhaenger folgen der Spur
	auto modPartMatrix = [&](int part, const glm::mat4 &m) { return (modAnim && part >= 0 && part < static_cast<int>(modAnimW.size())) ? m * modAnimW[static_cast<size_t>(part)] : m; };

	if (!bButton && psDroid->shieldPoints > 0 && droidGetMaxShieldPoints(psDroid) > 0)
	{
		float factor = static_cast<float>(psDroid->shieldPoints) / droidGetMaxShieldPoints(psDroid);
		iShieldPieData = static_cast<SDWORD>(std::round(255.0f * factor));
		shieldPieFlag = pie_FORCELIGHT | pie_TRANSLUCENT | pie_SHIELD;
	}

	glm::mat4 modifiedModelMatrix = modelMatrix2;

	if (psDroid->timeLastHit - graphicsTime < ELEC_DAMAGE_DURATION && psDroid->lastHitWeapon == WSC_ELECTRONIC && !gamePaused())
	{
		colour = getPlayerColour(rand() % MAX_PLAYERS);
	}
	else
	{
		colour = getPlayerColour(psDroid->player);
	}

	/* get propulsion stats */
	psPropStats = psDroid->getPropulsionStats();
	ASSERT_OR_RETURN(didDrawSomething, psPropStats != nullptr, "invalid propulsion stats pointer");

	//set pieflag for button object or ingame object
	if (bButton)
	{
		pieFlag = pie_BUTTON;
		brightness = WZCOL_WHITE;
	}
	else
	{
		pieFlag = pie_SHADOW;
		brightness = pal_SetBrightness(psDroid->illumination);
		// NOTE: Beware of transporters that are offscreen, on a mission!  We should *not* be checking tiles at this point in time!
		if (!psDroid->isTransporter() && !missionIsOffworld())
		{
			MAPTILE *psTile = worldTile(gameWorld.map, psDroid->pos.x, psDroid->pos.y);
			if (psTile->jammerBits & alliancebits[psDroid->player])
			{
				pieFlag |= pie_ECM;
			}
		}
	}

	/* set default components transparent */
	if (psDroid->asBits[COMP_PROPULSION] == 0)
	{
		pieFlag  |= pie_TRANSLUCENT;
		iPieData  = DEFAULT_COMPONENT_TRANSLUCENCY;
	}
	else
	{
		iPieData = 0;
	}

	if (!bButton && psPropStats->propulsionType == PROPULSION_TYPE_PROPELLOR)
	{
		// MOD (17.11., NTW-Schiffe): Schiffe liegen mit wenig Tiefgang im Wasser (Original: 1/2,3 Feld tief = U-Boot)
		// MOD (05.12.): U-Boote getaucht tiefer (aufgetaucht nach dem Feuern wie ein Schiff)
		modifiedModelMatrix *= glm::translate(glm::vec3(0.f, modsub::submerged(psDroid) ? -static_cast<float>(modsub::DEPTH) : -9.f, 0.f));
	}

	// MOD: modulare Combots (Torso/Beine/Arme) werden Teil fuer Teil mit den Original-MF-Animationen zusammengesetzt
	if (modcombot::isModular(psDroid))
	{
		return modcombot::draw(const_cast<DROID *>(psDroid), bButton, modifiedModelMatrix, viewMatrix, static_cast<int>(colour), brightness, pieFlag, iPieData);
	}

	// MOD (Wunsch 17.11. 18:48): taktische Symbole eingeschaltet und weit genug herausgezoomt - statt des Modells zeichnet modtactical
	// das Symbol ueber das Bild
	if (!bButton && modtactical::active() && !pie_ModelFxIsBuildGhost())
	{
		return true;
	}
	// MOD (Wunsch 17.11. 18:02): weit herausgezoomt erscheinen alle Einheiten als Sprite (Detailstufe wie in Rome Total War)
	if (!bButton && !(pieFlag & pie_TRANSLUCENT) && !pie_ModelFxIsBuildGhost() && modimpostor::draw(psDroid, modifiedModelMatrix, viewMatrix, static_cast<int>(colour), brightness))
	{
		return true;
	}

	// MOD: Hover-Fahrzeuge schweben und wippen leicht (nur Anzeige)
	{
		glm::mat4 hoverMat(1.f);
		if (!bButton && modrecoil::hover(psDroid, graphicsTime, hoverMat)) { modifiedModelMatrix *= hoverMat; }
		if (!bButton && modparts::slump(psDroid, hoverMat)) { modifiedModelMatrix *= hoverMat; }   // MOD: Laufwerk zerstoert - Fahrzeug sackt ab
		if (!bButton && modburrow::sink(psDroid, hoverMat)) { modifiedModelMatrix *= hoverMat; }   // MOD (11.12.): Grabepanzer sinkt in den Boden
	}
	// MOD: Rueckstoss-Wackeln - Ketten/Beine und Rumpf (mit Turm und Waffen) schwingen nach jedem Schuss getrennt nach
	glm::mat4 propMatrix = modifiedModelMatrix;
	const bool modWalker = psPropStats != nullptr && psPropStats->walkerIMD != nullptr && psPropStats->walkerIMD->displayModel() != nullptr;   // MOD (23.11.): Lauf-Beine
	if (const glm::mat4 *compProp = modcompbody::propOffset(psDroid->asBits[COMP_BODY])) { if (!modWalker) { propMatrix = propMatrix * *compProp; } }   // MOD (23.11.): Verbundrumpf - Laufwerk folgt dem Fahrgestell
	glm::mat4 hullShake(1.f), propShake(1.f);
	const bool shaking = !bButton && modrecoil::shake(psDroid, graphicsTime, hullShake, propShake);
	if (shaking) { propMatrix = propMatrix * propShake; }
	// MOD (Wunsch 27.11. 19:16 "mehrere Propulsion-Slots ... gemischte Antriebe"): Verbundrumpf mit Antriebsplaetzen - je Platz ein Laufwerk
	// (beide Seiten) mit seinem Antrieb (modslots driveProp, sonst der Hauptantrieb) in der Groesse seines Rumpfes; Lauf-Beine stehen dort
	// als Stand-Modell. Das eine Laufwerk unter dem Fahrgestell entfaellt dann.
	// (29.11. 18:01 "obwohl Own Legs ausgewaehlt waren, noch immer Ketten zu sehen"): Own Legs hat kein sichtbares Laufwerk
	const bool modOwnLegs = psPropStats != nullptr && psPropStats->ownLegs;
	const size_t modDrives = (modWalker || modOwnLegs) ? 0 : modcompbody::driveCount(psDroid->asBits[COMP_BODY]);
	if (modDrives > 0)
	{
		const glm::mat4 driveBase = shaking ? modifiedModelMatrix * propShake : modifiedModelMatrix;
		const ModSlots &dms = psDroid->modSlots;
		for (size_t di = 0; di < modDrives && di < MOD_MAX_DRIVES; ++di)
		{
			glm::mat4 dm(1.f);
			size_t sizeBody = 0;
			if (!modcompbody::driveInfo(psDroid->asBits[COMP_BODY], di, dm, sizeBody) || sizeBody >= asBodyStats.size()) { continue; }
			size_t prop = psDroid->asBits[COMP_PROPULSION];
			const int fixedProp = modcompbody::driveFixedProp(psDroid->asBits[COMP_BODY], di);   // (30.11.) in der Hull Forge festgelegt
			if (fixedProp >= 0) { prop = static_cast<size_t>(fixedProp); }
			else if (di > 0 && di < dms.numDrive && dms.driveProp[di] > 0 && dms.driveProp[di] < asPropulsionStats.size()) { prop = dms.driveProp[di]; }
			if (prop >= asPropulsionStats.size()) { continue; }
			const PROPULSION_STATS &dps = asPropulsionStats[prop];
			const BODY_STATS &sb = asBodyStats[sizeBody];
			const glm::mat4 mm = driveBase * dm;
			const int dpaint = modcompbody::drivePaint(psDroid->asBits[COMP_BODY], di);   // MOD (05.12.): eigene Farbe des Laufwerks
			const ModFxScope driveFxScope(modcompbody::driveFx(psDroid->asBits[COMP_BODY], di));   // MOD (06.12.): Effekte des Laufwerks
			modEmitFx(modcompbody::driveFx(psDroid->asBits[COMP_BODY], di), psDroid, bButton, 18.f, 4);
			const UDWORD dcol = dpaint >= 0 ? static_cast<UDWORD>(dpaint) : colour;
			const iIMDBaseShape *models[2] = { nullptr, nullptr };
			if (dps.walkerIMD != nullptr) { models[0] = dps.walkerIMD; }
			else
			{
				for (int side = 0; side < 2; ++side)
				{
					const size_t k = prop * NUM_PROP_SIDES + static_cast<size_t>(side == 0 ? LEFT_PROP : RIGHT_PROP);
					models[side] = k < sb.ppIMDList.size() ? sb.ppIMDList[k] : nullptr;
				}
				if (models[0] == nullptr && models[1] == nullptr) { models[0] = dps.pIMD; }   // Rumpf ohne dieses Laufwerk: Modell des Antriebs
			}
			for (const iIMDBaseShape *dmodel : models)
			{
				const iIMDShape *dshape = dmodel != nullptr ? dmodel->displayModel() : nullptr;
				if (dshape == nullptr) { continue; }
				if (pie_Draw3DShape(dshape, modTrackFrame(psDroid, dshape, bButton), dcol, brightness, pieFlag, iPieData, mm, viewMatrix, -(psDroid->heightAboveMap)))
				{
					didDrawSomething = true;
				}
				if (!bButton && psDroid->shieldPoints > 0)
				{
					pie_Draw3DShape(dshape, modTrackFrame(psDroid, dshape, bButton), dcol, brightness, shieldPieFlag, iShieldPieData, mm, viewMatrix, -(psDroid->heightAboveMap));
				}
			}
		}
	}
	const iIMDBaseShape *psShapeProp = (modDrives > 0 || modOwnLegs) ? nullptr : (leftFirst ? getLeftPropulsionIMD(psDroid) : getRightPropulsionIMD(psDroid));
	if (psShapeProp)
	{
		if (pie_Draw3DShape(psShapeProp->displayModel(), modTrackFrame(psDroid, psShapeProp->displayModel(), bButton), colour, brightness, pieFlag, iPieData, propMatrix, viewMatrix, -(psDroid->heightAboveMap)))
		{
			didDrawSomething = true;
		}
		if (!bButton && psDroid->shieldPoints > 0)
		{
			if (pie_Draw3DShape(psShapeProp->displayModel(), modTrackFrame(psDroid, psShapeProp->displayModel(), bButton), colour, brightness, shieldPieFlag, iShieldPieData, propMatrix, viewMatrix, -(psDroid->heightAboveMap)))
			{
				didDrawSomething = true;
			}
		}
	}

	// MOD (23.11. 01:35, Wunsch "die Walkerbeine sind dann die Propulsion"): Lauf-Beine mit Huehnergang zeichnen (Stand-Modell bzw. beim
	// Gehen die Lauf-Animation im Takt der zurueckgelegten Strecke); Rumpf, Turm und Waffen sitzen auf der Huefte (Anschluss 1 der Beine,
	// bei der Lauf-Animation der des sichtbaren Bildes - der Rumpf wippt mit) und drehen sich je Schritt leicht mit.
	if (modWalker)
	{
		const ModGaitP gp = modGaitOfProp(psPropStats);
		const iIMDShape *legs = psPropStats->walkerIMD->displayModel();
		const iIMDBaseShape *runBase = legs->objanimpie[ANIM_EVENT_ACTIVE];
		const iIMDShape *legShape = legs;
		UDWORD legStart = psDroid->timeAnimationStarted;
		if (!bButton)
		{
			const iIMDShape *runShape = runBase != nullptr ? runBase->displayModel() : nullptr;
			const UDWORD runStart = runShape != nullptr ? modGaitAnimStartP(psDroid, gp, runShape, psDroid->timeAnimationStarted) : legStart;
			if (runShape != nullptr && modGaitMoving(psDroid)) { legShape = runShape; legStart = runStart; }
		}
		// (11.12.) amphibische Spinnenbeine: auf Wasser die Schwimm-Haltung (Beine hochgeklappt, Rumpf tief im Wasser), ohne Gang
		if (!bButton && psPropStats->walkerSwimIMD != nullptr && psPropStats->walkerSwimIMD->displayModel() != nullptr
		    && worldOnMap(gameWorld.map, psDroid->pos.x, psDroid->pos.y)
		    && terrainType(mapTile(gameWorld.map, map_coord(psDroid->pos.x), map_coord(psDroid->pos.y))) == TER_WATER)
		{
			legs = psPropStats->walkerSwimIMD->displayModel();
			legShape = legs;
			legStart = psDroid->timeAnimationStarted;
		}
		Vector3i hip = !legs->connectors.empty() ? legs->connectors[0] : Vector3i(0, 0, 0);
		if (legShape != legs)
		{
			const iIMDShape *vis = modVisibleFlipLevel(legShape, legStart);
			if (vis != nullptr && !vis->connectors.empty()) { hip = vis->connectors[0]; }
		}
		// (11.12.) Gang-Zyklus: weich zwischen den Bildern, am Ende des Zyklus zurueck zu seinem Anfang (nicht in die naechste Gangstufe)
		modAnimWrapBlock = (legShape != legs && legShape->objanimframes > 0) ? legShape->objanimframes / std::max(1, gp.blends) : 0;
		// (11.12.) Gang-Bloecke: die Zwischenstellung bleibt in der eigenen Stufe (Gehen/Rennen)
		const int gaitBlocks = std::max(1, gp.blends);
		modAnimWrapBlock = (legShape != legs && legShape->objanimframes > 0 && legShape->objanimframes % gaitBlocks == 0) ? legShape->objanimframes / gaitBlocks : 0;
		for (const iIMDShape *lv = legShape; lv != nullptr; lv = lv->next.get())
		{
			if (drawShape(lv, legStart, colour, brightness, pieFlag, iPieData, propMatrix, viewMatrix, -(psDroid->heightAboveMap)))
			{
				didDrawSomething = true;
			}
			if (lv->next && lv->next->objanimframes > 0) { break; }   // Blaetter-Animation: drawShape hat alle Ebenen gezeichnet
		}
		modAnimWrapBlock = 0;
		modAnimWrapBlock = 0;
		modifiedModelMatrix *= glm::translate(glm::vec3(static_cast<float>(hip.x), static_cast<float>(hip.z), static_cast<float>(hip.y)));
		if (!bButton)
		{
			float twist = 0.f, lean = 0.f;
			modGaitTorsoP(psDroid, gp, twist, lean);
			if (twist != 0.f || lean != 0.f) { modifiedModelMatrix *= glm::rotate(twist, glm::vec3(0.f, 1.f, 0.f)) * glm::rotate(lean, glm::vec3(1.f, 0.f, 0.f)); }
		}
	}

	// MOD (24.11.): Verbundrumpf mit Teilen unter dem Fahrgestell steht hoeher, damit das Laufwerk unter dem untersten Teil sichtbar ist
	if (!modWalker)
	{
		// (28.11.) Antrieb "Own Legs": der Rumpf steht mit seinem tiefsten Punkt (den Fuessen) auf dem Boden
		const float lift = (psPropStats != nullptr && psPropStats->ownLegs) ? modcompbody::legLift(psDroid->asBits[COMP_BODY]) : modcompbody::propLift(psDroid->asBits[COMP_BODY]);
		if (lift > 0.f) { modifiedModelMatrix *= glm::translate(glm::vec3(0.f, lift, 0.f)); }
	}
	if (shaking) { modifiedModelMatrix *= hullShake; }   // MOD: ab hier (Rumpf, Turm, Waffen) mit dem Rumpf-Wackeln

	/* set default components transparent */
	if (psDroid->asBits[COMP_BODY] == 0)
	{
		pieFlag  |= pie_TRANSLUCENT;
		iPieData  = DEFAULT_COMPONENT_TRANSLUCENCY;
	}
	else
	{
		pieFlag  &= ~pie_TRANSLUCENT;
		iPieData = 0;
	}

	/* Get the body graphic now*/
	const iIMDBaseShape *psBaseShapeBody = BODY_IMD(psDroid, psDroid->player);
	const iIMDShape *psShapeBody = (psBaseShapeBody) ? psBaseShapeBody->displayModel() : nullptr;
	if (psShapeBody)
	{
		const iIMDShape *strImd = psShapeBody;
		if (psDroid->droidType == DROID_PERSON)
		{
			// previously, used to scale the model by 0.75 - no longer needed with the fixed models though...
		}
		if (strImd->objanimpie[psDroid->animationEvent])
		{
			const iIMDBaseShape *evShape = strImd->objanimpie[psDroid->animationEvent];
			if (psDroid->animationEvent == ANIM_EVENT_FIRING && psDroid->droidType == DROID_PERSON)
			{
				evShape = modAimVariant(psDroid, evShape);
			}
			strImd = evShape->displayModel();
		}
		if (!bButton && psDroid->droidType == DROID_PERSON)
		{
			strImd = modLowPolyShape(strImd, psDroid->sDisplay.screenR);   // MOD (22.11.): klein im Bild -> Low-Poly
		}
		// MOD: Rumpf-Wackeln nach Combot-Nahkampftreffern - nur der Rumpf kippt, Turm und Waffen bleiben ruhig
		glm::mat4 bodyMatrix = modifiedModelMatrix;
		float wobblePitch = 0.f, wobbleRoll = 0.f;
		if (!bButton && modduel::hullWobble(psDroid, wobblePitch, wobbleRoll))
		{
			bodyMatrix = modifiedModelMatrix * glm::rotate(glm::radians(wobblePitch), glm::vec3(1.f, 0.f, 0.f)) * glm::rotate(glm::radians(wobbleRoll), glm::vec3(0.f, 0.f, 1.f));
		}
		// MOD (19.11.): Gang nach Strecke; (01.12. 20:24) Infanterie nur beim Laufen (Gehen/Rennen-Bloecke aus sprintlegs.py) - Schiessen,
		// Sterben usw. laufen weiter nach Zeit
		const bool modGaitBody = !bButton && (psDroid->droidType != DROID_PERSON || psDroid->animationEvent == ANIM_EVENT_ACTIVE);
		const UDWORD bodyAnimStart = modGaitBody ? modGaitAnimStart(psDroid, strImd, psDroid->timeAnimationStarted) : psDroid->timeAnimationStarted;
		const bool modAnimBody = modAnim && strImd == psShapeBody;   // MOD (27.11.): Ebenen des Verbundrumpfes = seine Teile
		size_t modLevel = 0;
		while (strImd)
		{
			const glm::mat4 lvlMatrix = modAnimBody ? modPartMatrix(modcompbody::levelPart(modBodyIdx, modLevel), bodyMatrix) : bodyMatrix;
			const int lvlPaint = modcompbody::levelPaint(modBodyIdx, modLevel);   // MOD (05.12.): eigene Farbe des Teils (Hull Forge; sonst -1)
			const ModFxScope lvlFx(modcompbody::levelFx(modBodyIdx, modLevel));   // MOD (06.12.): Leuchten/Pulsieren/Glas des Teils
			modEmitFx(modcompbody::levelFx(modBodyIdx, modLevel), psDroid, bButton, static_cast<float>(strImd->radius) * 0.8f, (strImd->min.y + strImd->max.y) / 2);
			const UDWORD lvlCol = lvlPaint >= 0 ? static_cast<UDWORD>(lvlPaint) : colour;
			if (drawShape(strImd, bodyAnimStart, lvlCol, brightness, pieFlag, iPieData, lvlMatrix, viewMatrix, -(psDroid->heightAboveMap)))
			{
				didDrawSomething = true;
			}
			if (!bButton && psDroid->shieldPoints > 0)
			{
				if (drawShape(strImd, psDroid->timeAnimationStarted, lvlCol, brightness, shieldPieFlag, iShieldPieData, lvlMatrix, viewMatrix, -(psDroid->heightAboveMap)))
				{
					didDrawSomething = true;
				}
			}
			// MOD (19.11.): mit Ebenen-Animation (Blaetter/Skelett) hat drawShape schon alle Ebenen gezeichnet - nicht jede Ebene erneut
			if (strImd->next && strImd->next->objanimframes > 0) { break; }
			strImd = strImd->next.get();
			++modLevel;
		}
		// MOD (18.11. 19:09): GDI-Artillerie - Hydraulikstuetzen an den Beinen (nur beim Verankern/verankert)
		if (!bButton && modgdiart::drawStruts(psDroid, bodyMatrix, viewMatrix, static_cast<int>(colour), brightness, pieFlag, psDroid->heightAboveMap))
		{
			didDrawSomething = true;
		}
		// MOD (Wunsch 29.11. 01:35): Uranfaesser-Korb hinten am Harvester (im Designer/Knopf leer)
		modlava::drawBasket(psDroid, bButton, bodyMatrix, viewMatrix, static_cast<int>(colour), brightness, pieFlag, iPieData, -(psDroid->heightAboveMap));
		if (!bButton && modicbm::drawTelJacks(psDroid, bodyMatrix, viewMatrix, static_cast<int>(colour), brightness, pieFlag, psDroid->heightAboveMap))
		{
			didDrawSomething = true;   // MOD (18.11. 20:46): Stuetzen des Atomraketen-Werfers
		}
		// MOD (Wunsch 23.11. 04:23): Fahrzeuge einer Kommandeurs-Gruppe tragen hinten eine Antenne mit blinkender roter Lampe
		if (!bButton && psShapeBody != nullptr && modcmdantenna::draw(psDroid, psShapeBody, bodyMatrix, viewMatrix, colour, brightness, pieFlag, iPieData, psDroid->heightAboveMap))
		{
			didDrawSomething = true;
		}
		// MOD (11.12.): Bohrkopf des Grabepanzers vorn am Rumpf
		if (psShapeBody != nullptr && modburrow::drawDrill(psDroid, bButton, psShapeBody, bodyMatrix, viewMatrix, static_cast<int>(colour), brightness, pieFlag, iPieData, -(psDroid->heightAboveMap)))
		{
			didDrawSomething = true;
		}
		// MOD (17.11., Wunsch 25 "Bergen"): Abschlepp-Lkw mit geladenem Wrack - das Wrack liegt verkleinert auf der Ladeflaeche (nur Anzeige)
		if (!bButton)
		{
			const FEATURE_STATS *towed = static_cast<const FEATURE_STATS *>(modrecover::towedWreckStats(psDroid));
			if (towed != nullptr && towed->psImd != nullptr)
			{
				const float back = static_cast<float>(psShapeBody->max.z) * 0.35f;
				const glm::mat4 towMatrix = bodyMatrix * glm::translate(glm::vec3(0.f, static_cast<float>(psShapeBody->max.y) + 2.f, back)) * glm::scale(glm::vec3(0.62f));
				if (pie_Draw3DShape(towed->psImd->displayModel(), 0, 0, brightness, pieFlag, 0, towMatrix, viewMatrix, -(psDroid->heightAboveMap)))
				{
					didDrawSomething = true;
				}
			}
		}
	}

	/* Render animation effects based on movement or lack thereof, if any */
	const auto* bodyStats = psDroid->getBodyStats();
	psMoveAnim = bodyStats->ppMoveIMDList[psDroid->asBits[COMP_PROPULSION]];
	psStillAnim = bodyStats->ppStillIMDList[psDroid->asBits[COMP_PROPULSION]];
	if (!bButton && psMoveAnim && psDroid->sMove.Status != MOVEINACTIVE)
	{
		const iIMDShape *displayModel = psMoveAnim->displayModel();
		if (pie_Draw3DShape(displayModel, getModularScaledGraphicsTime(displayModel->animInterval, displayModel->numFrames), colour, brightness, pie_ADDITIVE, 200, propMatrix, viewMatrix, -(psDroid->heightAboveMap)))
		{
			didDrawSomething = true;
		}
	}
	else if (!bButton && psStillAnim) // standing still
	{
		const iIMDShape *displayModel = psStillAnim->displayModel();
		if (pie_Draw3DShape(displayModel, getModularScaledGraphicsTime(displayModel->animInterval, displayModel->numFrames), colour, brightness, pie_SHADOW, 0, propMatrix, viewMatrix, -(psDroid->heightAboveMap)))   // MOD (07.12.): stehende Beine werfen Schatten
		{
			didDrawSomething = true;
		}
	}

	/* set default components transparent */
	if (psDroid->asWeaps[0].nStat        == 0 &&
	    psDroid->asBits[COMP_SENSOR]     == 0 &&
	    psDroid->asBits[COMP_ECM]        == 0 &&
	    psDroid->asBits[COMP_BRAIN]      == 0 &&
	    psDroid->asBits[COMP_REPAIRUNIT] == 0 &&
	    psDroid->asBits[COMP_CONSTRUCT]  == 0)
	{
		pieFlag  |= pie_TRANSLUCENT;
		iPieData  = DEFAULT_COMPONENT_TRANSLUCENCY;
	}
	else
	{
		pieFlag  &= ~pie_TRANSLUCENT;
		iPieData = 0;
	}

	if (psShapeBody && !psShapeBody->connectors.empty())
	{
		/* vtol weapons attach to connector 2 (underneath);
		 * all others to connector 1 */
		/* VTOL's now skip the first 5 connectors(0 to 4),
		VTOL's use 5,6,7,8 etc now */
		if (psPropStats->propulsionType == PROPULSION_TYPE_LIFT && psDroid->droidType == DROID_WEAPON)
		{
			iConnector = VTOL_CONNECTOR_START;
		}
		else
		{
			iConnector = 0;
		}

		// MOD (19.11.): Laufende Mechs/Cyborgs mit Blaetter-Animation - Anschlusspunkte der gerade sichtbaren Ebene (Oberkoerper wippt mit)
		const iIMDShape *connBody = psShapeBody;
		if (!bButton && (psDroid->droidType == DROID_CYBORG_SUPER || psDroid->droidType == DROID_CYBORG))
		{
			const iIMDShape *animBody = psShapeBody->objanimpie[psDroid->animationEvent] ? psShapeBody->objanimpie[psDroid->animationEvent]->displayModel() : psShapeBody;
			const iIMDShape *vis = modVisibleFlipLevel(animBody, modGaitAnimStart(psDroid, animBody, psDroid->timeAnimationStarted));
			if (vis != nullptr && vis->connectors.size() >= psShapeBody->connectors.size()) { connBody = vis; }
		}
		// MOD (Wunsch 24.11. 01:26): Bau-/Reparaturfahrzeug mit Waffen (modslots) - Waffen wie ein Kampffahrzeug, die Systemtuerme (auch
		// der Bau-/Reparaturturm) an ihren Plaetzen
		const bool modMixedRole = psDroid->modSlots.numSys > 0 && psDroid->numWeaps > 0
		                          && (psDroid->droidType == DROID_CONSTRUCT || psDroid->droidType == DROID_REPAIR);
		switch (modMixedRole ? DROID_WEAPON : psDroid->droidType)
		{
		case DROID_DEFAULT:
		case DROID_TRANSPORTER:
		case DROID_SUPERTRANSPORTER:
		case DROID_CYBORG:
		case DROID_CYBORG_SUPER:
		case DROID_WEAPON:
		case DROID_COMMAND:		// command droids have a weapon to store all the graphics
			/*	Get the mounting graphic - we've already moved to the right position
			Allegedly - all droids will have a mount graphic so this shouldn't
			fall on it's arse......*/
			/* Double check that the weapon droid actually has any */
			for (i = 0; i < psDroid->numWeaps; i++)
			{
				if ((psDroid->asWeaps[i].nStat > 0 || psDroid->droidType == DROID_DEFAULT)
				    && !psShapeBody->connectors.empty())
				{
					Rotation rot = getInterpolatedWeaponRotation(psDroid, i, graphicsTime);
					if (!bButton) { rot.pitch = modgdiart::displayPitch(psDroid, rot.pitch, graphicsTime); }   // MOD (18.11.): Rohre erst verankert hoch
					rot.pitch = modicbm::telPitch(psDroid, rot.pitch, graphicsTime);   // MOD (18.11. 20:46): Aufrichter des Atomraketen-Werfers

					glm::mat4 localModelMatrix = modifiedModelMatrix;
					float localHeightAboveTerrain = psDroid->heightAboveMap;

					//to skip number of VTOL_CONNECTOR_START ground unit connectors
					size_t bodyConnectorIndex = (iConnector < VTOL_CONNECTOR_START) ? static_cast<size_t>(psDroid->modSlots.conn(i)) : iConnector + i;   // MOD (23.11. 02:16): frei belegte Plaetze
					if (iConnector < VTOL_CONNECTOR_START) { localModelMatrix = modPartMatrix(modcompbody::mountPart(modBodyIdx, bodyConnectorIndex), localModelMatrix); }   // MOD (27.11.)
					// MOD (12.12.): auf einer Drehscheibe dreht die Scheibe schon zum Ziel des ersten Turms - die Waffe schwenkt nur den Rest
					if (modAnim && !bButton && iConnector < VTOL_CONNECTOR_START && modcompbody::mountOnTurntable(modBodyIdx, bodyConnectorIndex))
					{
						rot.direction = static_cast<uint16_t>(rot.direction - getInterpolatedWeaponRotation(psDroid, 0, graphicsTime).direction);
					}
					const int wpaint = iConnector < VTOL_CONNECTOR_START ? modcompbody::mountPaint(modBodyIdx, bodyConnectorIndex) : -1;   // MOD (05.12.): eigene Farbe des Turms (Hull Forge)
					const ModFxScope mountFxScope(iConnector < VTOL_CONNECTOR_START ? modcompbody::mountFx(modBodyIdx, bodyConnectorIndex) : nullptr);   // MOD (06.12.)
					if (iConnector < VTOL_CONNECTOR_START && bodyConnectorIndex < connBody->connectors.size())
					{
						modEmitFx(modcompbody::mountFx(modBodyIdx, bodyConnectorIndex), psDroid, bButton, 10.f, connBody->connectors[bodyConnectorIndex].z + 8);
					}
					const UDWORD wcol = wpaint >= 0 ? static_cast<UDWORD>(wpaint) : colour;
					if (bodyConnectorIndex < connBody->connectors.size())
					{
						localModelMatrix *= glm::translate(glm::vec3(connBody->connectors[bodyConnectorIndex].xzy()));
						localHeightAboveTerrain += connBody->connectors[bodyConnectorIndex].z;
					}
					else
					{
						debug(LOG_INFO, "Model lacks sufficient connectors?: %s", psShapeBody->modelName.toUtf8().c_str());
					}
					// MOD (Wunsch 27.11. 18:48): geneigter Waffenplatz eines Verbundrumpfes (Nase/Rollen aus der Hull Forge) - die Waffe sitzt schraeg und
					// schwenkt um die geneigte Achse; ungeneigt bleibt alles wie bisher
					{
						float mYaw = 0.f, mPitch = 0.f, mRoll = 0.f;
						if (iConnector < VTOL_CONNECTOR_START && modcompbody::mountTilt(psDroid->asBits[COMP_BODY], static_cast<int>(bodyConnectorIndex), mYaw, mPitch, mRoll))
						{
							localModelMatrix *= modcompbody::tiltMatrix(mYaw, mPitch, mRoll);
							// Schwenk/Hoehe in die Achsen des geneigten Platzes umrechnen - das Rohr zeigt weiter genau aufs Ziel
							modcompbody::tiltedAim(psDroid->asBits[COMP_BODY], static_cast<int>(bodyConnectorIndex), rot.direction, rot.pitch);
						}
					}
					if (!bButton)
					{
						// MOD (12.12.): Cyborgs mit Armen wippen beim Gehen und schwingen seitlich (Oberkoerper, Arme und Waffe gemeinsam)
						if (!asWeaponStats[psDroid->asWeaps[i].nStat].armsRig.isEmpty())
						{
							float bob = 0.f, sway = 0.f, roll = 0.f;
							modGaitBob(psDroid, bob, sway, roll);
							if (bob != 0.f || sway != 0.f) { localModelMatrix *= glm::translate(glm::vec3(sway, bob, 0.f)); localHeightAboveTerrain += bob; }
							if (roll != 0.f) { localModelMatrix *= glm::rotate(roll, glm::vec3(0.f, 0.f, 1.f)); }
						}
						float twist = 0.f, lean = 0.f;
						modGaitTorso(psDroid, twist, lean);   // MOD (19.11. 21:25/22:33): Oberkoerper dreht sich je Schritt mit, beim Rennen vorgebeugt
						if (twist != 0.f) { localModelMatrix *= glm::rotate(twist, glm::vec3(0.f, 1.f, 0.f)); }
						if (lean != 0.f) { localModelMatrix *= glm::rotate(lean, glm::vec3(1.f, 0.f, 0.f)); }
					}
					if (!bButton)
					{
						const float lift = modgdiart::torsoLift(psDroid, graphicsTime);   // MOD (18.11.): Aufbau hebt sich beim Verankern
						if (lift != 0.f) { localModelMatrix *= glm::translate(glm::vec3(0.f, lift, 0.f)); localHeightAboveTerrain += lift; }
					}
					localModelMatrix *= glm::rotate(UNDEG(-rot.direction), glm::vec3(0.f, 1.f, 0.f));

					/* vtol weapons inverted */
					if (iConnector >= VTOL_CONNECTOR_START)
					{
						//this might affect gun rotation
						localModelMatrix *= glm::rotate(UNDEG(65536 / 2), glm::vec3(0.f, 0.f, 1.f));
					}
					// MOD (Wunsch 07.12. 17:47 "wie die Groesse des Rumpfes ... auch die Waffen so anpassen"): Groesse (gleichmaessig, ab dem
					// Waffenplatz) und Form (Breite/Hoehe/Laenge nur auf Halterung und Rohr - Schwenk und Neigung bleiben unverzerrt)
					const modweapvar::Shape wvShape = modweapvar::shape(psDroid, static_cast<int>(i));
					if (wvShape.size != 1.f) { localModelMatrix *= glm::scale(glm::vec3(wvShape.size)); }
					const glm::vec3 wvSt(wvShape.sx, wvShape.sy, wvShape.sz);
					const glm::mat4 wvStM = glm::scale(wvSt);

					// MOD (03.12. Cyborgs mit Armen): Arme halten die Waffe - Oberkoerper ohne Rueckstoss, Waffe nach Haltung, Arme per IK (modarms)
					{
						const WEAPON_STATS &armSt = asWeaponStats[psDroid->asWeaps[i].nStat];
						modarms::Pose armPose;
						if (!armSt.armsRig.isEmpty()
						    && modarms::solve(psDroid, static_cast<int>(i), armSt, static_cast<float>(static_cast<int16_t>(rot.pitch)) * 360.f / 65536.f,
						                      getRecoil(psDroid->asWeaps[i]), bButton, armPose))
						{
							const iIMDBaseShape *mountBase = WEAPON_MOUNT_IMD(psDroid, i);
							const iIMDShape *mountShape = mountBase ? mountBase->displayModel() : nullptr;
							if (mountShape && pie_Draw3DShape(mountShape, 0, wcol, brightness, pieFlag, iPieData, localModelMatrix, viewMatrix, -localHeightAboveTerrain))
							{
								didDrawSomething = true;
							}
							for (int a = 0; a < armPose.nArms; ++a)
							{
								if (armPose.arms[a].shape && pie_Draw3DShape(armPose.arms[a].shape, 0, wcol, brightness, pieFlag, iPieData,
								                                             localModelMatrix * armPose.arms[a].m, viewMatrix, -localHeightAboveTerrain))
								{
									didDrawSomething = true;
								}
							}
							const iIMDBaseShape *gunBase = WEAPON_IMD(psDroid, i);
							const iIMDShape *gunShape = gunBase ? gunBase->displayModel() : nullptr;
							if (gunShape)
							{
								const glm::mat4 gunMatrix = localModelMatrix * armPose.gun;
								if (pie_Draw3DShape(gunShape, 0, wcol, brightness, pieFlag, iPieData, gunMatrix, viewMatrix, -localHeightAboveTerrain))
								{
									didDrawSomething = true;
								}
								auto flashBaseModel = MUZZLE_FLASH_PIE(psDroid, i);
								const iIMDShape *pMuzzleFlash = (flashBaseModel) ? flashBaseModel->displayModel() : nullptr;
								drawMuzzleFlash(psDroid->asWeaps[i], gunShape, pMuzzleFlash, brightness, pieFlag, iPieData, gunMatrix, viewMatrix, localHeightAboveTerrain);
							}
							continue;
						}
					}

					/* Get the mount graphic */
					// MOD (Wunsch 27.11. "die Scav Fahrzeuge haben sichtbare MGs.... das war nie so"): Rumpfe mit eingebauter Waffe
					// (body.json "hiddenWeapons": Scav-Trike/-Buggy/-Jeep) zeigen weder Halterung noch Waffe - seit ihre Modelle fuer das
					// Muendungsfeuer einen Anschluss haben, wurde dort sonst z. B. das MG der Scav-Fassung des Viper gezeichnet
					const bool modHiddenWeapon = psDroid->getBodyStats()->hiddenWeapons;
					const iIMDBaseShape *psBaseShape = modHiddenWeapon ? nullptr : WEAPON_MOUNT_IMD(psDroid, i);
					const iIMDShape *psShape = (psBaseShape) ? psBaseShape->displayModel() : nullptr;

					int recoilValue = getRecoil(psDroid->asWeaps[i]);
					localModelMatrix *= glm::translate(glm::vec3(0.f, 0.f, recoilValue / 3.f));

					/* Draw it */
					if (psShape)
					{
						if (pie_Draw3DShape(psShape, 0, wcol, brightness, pieFlag, iPieData, localModelMatrix * wvStM, viewMatrix, -localHeightAboveTerrain))
						{
							didDrawSomething = true;
						}
						if (!bButton && psDroid->shieldPoints > 0)
						{
							if (pie_Draw3DShape(psShape, 0, wcol, brightness, shieldPieFlag, iShieldPieData, localModelMatrix * wvStM, viewMatrix, -localHeightAboveTerrain))
							{
								didDrawSomething = true;
							}
						}
					}
					localModelMatrix *= glm::translate(glm::vec3(0, 0, recoilValue));

					/* translate for weapon mount point */
					if (psShape && !psShape->connectors.empty())
					{
						localModelMatrix *= glm::translate(glm::vec3(psShape->connectors[0].xzy()) * wvSt);
						localHeightAboveTerrain += psShape->connectors[0].z;
					}
					// MOD (18.11.): GDI Juggernaut - Turm der mittleren Kanone am Drehpunkt der Rohre (dreht mit, neigt sich nicht)
					if (modgdiart::drawHousing(psDroid, localModelMatrix, viewMatrix, static_cast<int>(colour), brightness, pieFlag, iPieData, localHeightAboveTerrain))
					{
						didDrawSomething = true;
					}

					/* vtol weapons inverted */
					if (iConnector >= VTOL_CONNECTOR_START)
					{
						//pitch the barrel down
						localModelMatrix *= glm::rotate(UNDEG(-rot.pitch), glm::vec3(1.f, 0.f, 0.f));
					}
					else
					{
						//pitch the barrel up
						localModelMatrix *= glm::rotate(UNDEG(rot.pitch), glm::vec3(1.f, 0.f, 0.f));
					}

					/* Get the weapon (gun?) graphic */
					psBaseShape = modHiddenWeapon ? nullptr : WEAPON_IMD(psDroid, i);
					psShape = (psBaseShape) ? psBaseShape->displayModel() : nullptr;

					// We have a weapon so we draw it and a muzzle flash from weapon connector
					if (psShape)
					{
						const glm::mat4 gunMatrix = localModelMatrix * wvStM;   // MOD (10.12.): Form der Waffen-Variante
						if (pie_Draw3DShape(psShape, 0, wcol, brightness, pieFlag, iPieData, gunMatrix, viewMatrix, -localHeightAboveTerrain))
						{
							didDrawSomething = true;
						}
						// MOD (18.11. 20:46): Atomraketen-Werfer - die Rakete liegt auf dem Aufrichter, solange sie geladen ist
						if (modicbm::drawTelRocket(psDroid, localModelMatrix, viewMatrix, static_cast<int>(colour), brightness, pieFlag, iPieData, localHeightAboveTerrain))
						{
							didDrawSomething = true;
						}
						if (!bButton && psDroid->shieldPoints > 0)
						{
							if (pie_Draw3DShape(psShape, 0, wcol, brightness, shieldPieFlag, iShieldPieData, gunMatrix, viewMatrix, -localHeightAboveTerrain))
							{
								didDrawSomething = true;
							}
						}
						auto flashBaseModel = MUZZLE_FLASH_PIE(psDroid, i);
						const iIMDShape *pMuzzleFlash = (flashBaseModel) ? flashBaseModel->displayModel() : nullptr;
						drawMuzzleFlash(psDroid->asWeaps[i], psShape, pMuzzleFlash, brightness, pieFlag, iPieData, gunMatrix, viewMatrix, localHeightAboveTerrain);
					}
					else if (!bButton && psDroid->droidType == DROID_WEAPON && !psDroid->isVtol() && !modcombot::isModular(psDroid)
					         && asWeaponStats[psDroid->asWeaps[i].nStat].weaponSubClass != WSC_BOMB
					         && asWeaponStats[psDroid->asWeaps[i].nStat].weaponSubClass != WSC_EMP)
					{
						// MOD (Wunsch 26.11. "Es gibt bei manchen Scav-Einheiten - Trike zum Beispiel - kein sichtbares Muendungsfeuer"): eingebaute
						// Waffen ohne eigenes Modell (Trike, Buggy, Jeep, Van, Schienenbus ...) - das Muendungsfeuer sitzt am Anschluss des Rumpfes
						// (scavflash.py legt ihn an die Laufmuendung)
						auto flashBaseModel = MUZZLE_FLASH_PIE(psDroid, i);
						const iIMDShape *pMuzzleFlash = (flashBaseModel) ? flashBaseModel->displayModel() : nullptr;
						drawMuzzleFlash(psDroid->asWeaps[i], nullptr, pMuzzleFlash, brightness, pieFlag, iPieData, localModelMatrix, viewMatrix, localHeightAboveTerrain);
					}
				}
			}
			if (psDroid->modSlots.numSys > 0 && modDrawSysTurrets(psDroid, connBody, modifiedModelMatrix, viewMatrix, psDroid->heightAboveMap, colour, brightness,
			                                                      pieFlag, iPieData, shieldPieFlag, iShieldPieData, bButton))
			{
				didDrawSomething = true;
			}
			break;

		case DROID_SENSOR:
		case DROID_CONSTRUCT:
		case DROID_CYBORG_CONSTRUCT:
		case DROID_ECM:
		case DROID_REPAIR:
		case DROID_CYBORG_REPAIR:
			if (psDroid->modSlots.numSys > 0)   // MOD (23.11. 02:16): mehrere Systemtuerme ohne Waffen (modslots)
			{
				if (modDrawSysTurrets(psDroid, connBody, modifiedModelMatrix, viewMatrix, psDroid->heightAboveMap, colour, brightness,
				                      pieFlag, iPieData, shieldPieFlag, iShieldPieData, bButton))
				{
					didDrawSomething = true;
				}
				break;
			}
			{
				Rotation rot = getInterpolatedWeaponRotation(psDroid, 0, graphicsTime);
				iIMDBaseShape *psBaseShape = nullptr;
				iIMDBaseShape *psBaseMountShape = nullptr;

				switch (psDroid->droidType)
				{
				default:
					ASSERT(false, "Bad component type");
					break;
				case DROID_SENSOR:
					psBaseMountShape = SENSOR_MOUNT_IMD(psDroid, psDroid->player);
					/* Get the sensor graphic, assuming it's there */
					psBaseShape = SENSOR_IMD(psDroid, psDroid->player);
					break;
				case DROID_CONSTRUCT:
				case DROID_CYBORG_CONSTRUCT:
					psBaseMountShape = CONSTRUCT_MOUNT_IMD(psDroid, psDroid->player);
					/* Get the construct graphic assuming it's there */
					psBaseShape = CONSTRUCT_IMD(psDroid, psDroid->player);
					break;
				case DROID_ECM:
					psBaseMountShape = ECM_MOUNT_IMD(psDroid, psDroid->player);
					/* Get the ECM graphic assuming it's there.... */
					psBaseShape = ECM_IMD(psDroid, psDroid->player);
					break;
				case DROID_REPAIR:
				case DROID_CYBORG_REPAIR:
					psBaseMountShape = REPAIR_MOUNT_IMD(psDroid, psDroid->player);
					/* Get the Repair graphic assuming it's there.... */
					psBaseShape = REPAIR_IMD(psDroid, psDroid->player);
					break;
				}

				const iIMDShape *psShape = (psBaseShape) ? psBaseShape->displayModel() : nullptr;
				const iIMDShape *psMountShape = (psBaseMountShape) ? psBaseMountShape->displayModel() : nullptr;

				/*	Get the mounting graphic - we've already moved to the right position
				Allegedly - all droids will have a mount graphic so this shouldn't
				fall on it's arse......*/
				//sensor and cyborg and ecm uses connectors[0]

				// MOD (17.11. 20:06): Minenraeumer sitzt vor dem Bug jedes Rumpfes (nicht auf dem Turm-Anschluss); Walze dreht beim Minenraeumen
				if (psDroid->droidType == DROID_ECM
				    && modflail::draw(psDroid, psShapeBody, psShapeProp ? psShapeProp->displayModel() : nullptr, modifiedModelMatrix, viewMatrix,
				                      static_cast<int>(colour), brightness, pieFlag, iPieData, psDroid->heightAboveMap, bButton, didDrawSomething))
				{
					break;
				}

				glm::mat4 localModelMatrix = modifiedModelMatrix;
				float localHeightAboveTerrain = psDroid->heightAboveMap;
				/* vtol weapons inverted */
				if (iConnector >= VTOL_CONNECTOR_START)
				{
					//this might affect gun rotation
					localModelMatrix *= glm::rotate(UNDEG(65536 / 2), glm::vec3(0.f, 0.f, 1.f));
				}

				if (iConnector < VTOL_CONNECTOR_START) { localModelMatrix = modPartMatrix(modcompbody::mountPart(modBodyIdx, 0), localModelMatrix); }   // MOD (27.11.)
				localModelMatrix *= glm::translate(glm::vec3(psShapeBody->connectors[0].xzy()));
				localHeightAboveTerrain += psShapeBody->connectors[0].z;

				localModelMatrix *= glm::rotate(UNDEG(-rot.direction), glm::vec3(0.f, 1.f, 0.f));
				/* Draw it */
				if (psMountShape)
				{
					if (pie_Draw3DShape(psMountShape, 0, colour, brightness, pieFlag, iPieData, localModelMatrix, viewMatrix, -localHeightAboveTerrain))
					{
						didDrawSomething = true;
					}
				}

				/* translate for construct mount point if cyborg */
				if (psDroid->isCyborg() && psMountShape && !psMountShape->connectors.empty())
				{
					localModelMatrix *= glm::translate(glm::vec3(psMountShape->connectors[0].xzy()));
					localHeightAboveTerrain += psMountShape->connectors[0].z;
				}

				/* MOD: Arbeitsbewegung des Baggerarms / Abrissbirne (nur Anzeige) */
				if (psDroid->droidType == DROID_CONSTRUCT)
				{
					float awYaw = 0.f, awPitch = 0.f;
					if (modbuild::armWork(psDroid, graphicsTime, awYaw, awPitch))
					{
						localModelMatrix *= glm::rotate(awYaw * 0.01745329f, glm::vec3(0.f, 1.f, 0.f));
						localModelMatrix *= glm::rotate(awPitch * 0.01745329f, glm::vec3(1.f, 0.f, 0.f));
					}
				}

				/* Draw it */
				if (psShape)
				{
					if (pie_Draw3DShape(psShape, 0, colour, brightness, pieFlag, iPieData, localModelMatrix, viewMatrix, -localHeightAboveTerrain))
					{
						didDrawSomething = true;
					}
					if (psDroid->droidType == DROID_CONSTRUCT && !bButton)   // MOD (18.11.): geladene Faesser/Kisten auf der Ladeflaeche
					{
						modoil::drawCargo(psDroid, psShape, localModelMatrix, viewMatrix, colour, brightness, pieFlag, iPieData, -localHeightAboveTerrain);
					}
					// MOD (Wunsch 18.11. 12:22): Abrissbirne (Original-WZ-Modell, Kran + Pendel) - die Birne haengt am Anschluss 0 des Krans
					// und pendelt (beim Abreissen grosse Schwuenge); im Designer/auf Knoepfen haengt sie ruhig
					if (psDroid->droidType == DROID_CONSTRUCT && !psShape->connectors.empty())
					{
						const CONSTRUCT_STATS *wcs = psDroid->getConstructStats();
						if (wcs != nullptr && wcs->id.startsWith("WreckBall"))
						{
							static const iIMDBaseShape *s_pend = nullptr;
							static unsigned s_pendTried = 0;   // MOD (18.11.): Modell-Generation (Neuladen zwischen Spielen)
							if (modelCacheStale(s_pendTried)) { s_pend = modelGet("modwreckpend.pie"); }
							if (s_pend != nullptr)
							{
								const float sw = bButton ? 0.f : modbuild::ballSwing(psDroid, graphicsTime);
								const glm::mat4 pm = localModelMatrix * glm::translate(glm::vec3(psShape->connectors[0].xzy()))
								                   * glm::rotate(glm::radians(-sw), glm::vec3(1.f, 0.f, 0.f));
								if (pie_Draw3DShape(s_pend->displayModel(), 0, colour, brightness, pieFlag, iPieData, pm, viewMatrix, -localHeightAboveTerrain))
								{
									didDrawSomething = true;
								}
							}
						}
					}

					// In repair droid case only:
					if ((psDroid->droidType == DROID_REPAIR || psDroid->droidType == DROID_CYBORG_REPAIR) &&
					    !psShape->connectors.empty() && psDroid->action == DACTION_DROIDREPAIR)
					{
						Spacetime st = interpolateObjectSpacetime(psDroid, graphicsTime);
						localModelMatrix *= glm::translate(glm::vec3(psShape->connectors[0].xzy()));
						localHeightAboveTerrain += psShape->connectors[0].z;
						localModelMatrix *= glm::translate(glm::vec3(0.f, -20.f, 0.f));

						psShape = getImdFromIndex(MI_FLAME)->displayModel();

						/* Rotate for droid */
						localModelMatrix *= glm::rotate(UNDEG(st.rot.direction), glm::vec3(0.f, 1.f, 0.f));
						localModelMatrix *= glm::rotate(UNDEG(-st.rot.pitch), glm::vec3(1.f, 0.f, 0.f));
						localModelMatrix *= glm::rotate(UNDEG(-st.rot.roll), glm::vec3(0.f, 0.f, 1.f));
						//rotate Y
						localModelMatrix *= glm::rotate(UNDEG(rot.direction), glm::vec3(0.f, 1.f, 0.f));

						localModelMatrix *= glm::rotate(UNDEG(-playerPos.r.y), glm::vec3(0.f, 1.f, 0.f));
						localModelMatrix *= glm::rotate(UNDEG(-playerPos.r.x), glm::vec3(1.f, 0.f, 0.f));

						if (pie_Draw3DShape(psShape, getModularScaledGraphicsTime(psShape->animInterval, psShape->numFrames), 0, brightness, pie_ADDITIVE, 140, localModelMatrix, viewMatrix, -localHeightAboveTerrain))
						{
							didDrawSomething = true;
						}

//						localModelMatrix *= glm::rotate(UNDEG(playerPos.r.x), glm::vec3(1.f, 0.f, 0.f)); // Not used?
//						localModelMatrix *= glm::rotate(UNDEG(playerPos.r.y), glm::vec3(0.f, 1.f, 0.f)); // Not used?
					}
				}
				break;
			}
		case DROID_PERSON:
			// no extra mounts for people
			break;
		default:
			ASSERT(!"invalid droid type", "Whoa! Weirdy type of droid found in drawComponentObject!!!");
			break;
		}
		// MOD (07.12. E11): Anbauteile und Kosmetik an ihren Plaetzen (fest am Rumpf)
		if (psDroid->modSlots.numExt > 0 && modDrawExtParts(psDroid, connBody, modifiedModelMatrix, viewMatrix, psDroid->heightAboveMap, colour, brightness,
		                                                    pieFlag, iPieData, shieldPieFlag, iShieldPieData, bButton))
		{
			didDrawSomething = true;
		}
	}

	/* set default components transparent */
	if (psDroid->asBits[COMP_PROPULSION] == 0)
	{
		pieFlag  |= pie_TRANSLUCENT;
		iPieData  = DEFAULT_COMPONENT_TRANSLUCENCY;
	}
	else
	{
		pieFlag  &= ~pie_TRANSLUCENT;
		iPieData = 0;
	}

	// now render the other propulsion side
	psShapeProp = (modDrives > 0 || modOwnLegs) ? nullptr : (leftFirst ? getRightPropulsionIMD(psDroid) : getLeftPropulsionIMD(psDroid));   // MOD (27.11.): Antriebsplaetze schon gezeichnet
	if (psShapeProp)
	{
		if (pie_Draw3DShape(psShapeProp->displayModel(), modTrackFrame(psDroid, psShapeProp->displayModel(), bButton), colour, brightness, pieFlag, iPieData, modifiedModelMatrix, viewMatrix, -(psDroid->heightAboveMap)))
		{
			didDrawSomething = true;
		}
		if (!bButton && psDroid->shieldPoints > 0)
		{
			if (pie_Draw3DShape(psShapeProp->displayModel(), modTrackFrame(psDroid, psShapeProp->displayModel(), bButton), colour, brightness, shieldPieFlag, iShieldPieData, modifiedModelMatrix, viewMatrix, -(psDroid->heightAboveMap)))
			{
				didDrawSomething = true;
			}
		}
	}

	return didDrawSomething;
}


// Render a composite droid given a DROID_TEMPLATE structure.
//
void displayComponentButtonTemplate(const DROID_TEMPLATE *psTemplate, const Vector3i *Rotation, const Vector3i *Position, int scale)
{
	const glm::mat4 matrix = setMatrix(Position, Rotation, scale);

	// Decide how to sort it.
	leftFirst = angleDelta(DEG(Rotation->y)) < 0;

	DROID Droid(0, selectedPlayer);
	memset(Droid.asBits, 0, sizeof(Droid.asBits));
	droidSetBits(psTemplate, &Droid);

	Droid.pos = Vector3i(0, 0, 0);
	Droid.rot = Vector3i(0, 0, 0);

	//draw multi component object as a button object
	displayCompObj(&Droid, true, matrix, glm::mat4(1.f));
}


// Render a composite droid given a DROID structure.
//
void displayComponentButtonObject(const DROID *psDroid, const Vector3i *Rotation, const Vector3i *Position, int scale)
{
	SDWORD		difference;

	const glm::mat4 matrix = setMatrix(Position, Rotation, scale);

	// Decide how to sort it.
	difference = Rotation->y % 360;

	leftFirst = !((difference > 0 && difference < 180) || difference < -180);

	// And render the composite object.
	//draw multi component object as a button object
	displayCompObj(psDroid, true, matrix, glm::mat4(1.f));
}

/* Assumes matrix context is already set */
// multiple turrets display removed the pointless mountRotation
// MOD (03.12., SupCom-Lufttransport): geladene Einheit an einer vorgegebenen Lage zeichnen (haengt unter dem Transporter) - nur Anzeige
void displayCarriedDroid(const DROID *psDroid, const glm::mat4 &modelMatrix, const glm::mat4 &viewMatrix)
{
	if (psDroid == nullptr) { return; }
	glm::mat4 m = modelMatrix;
	if (const BODY_STATS *bs = psDroid->getBodyStats(); bs != nullptr && bs->drawScale != 1.f) { m *= glm::scale(glm::vec3(bs->drawScale)); }
	displayCompObj(psDroid, false, m, viewMatrix);
}

void displayComponentObject(DROID *psDroid, const glm::mat4 &viewMatrix, const glm::mat4 &perspectiveViewMatrix)
{
	Vector3i position, rotation;
	Spacetime st = interpolateObjectSpacetime(psDroid, graphicsTime);

	leftFirst = angleDelta(playerPos.r.y - st.rot.direction) <= 0;

	/* Get the real position */
	position.x = st.pos.x;
	position.z = -(st.pos.y);
	position.y = st.pos.z;

	// settle ground units onto the drawn terrain surface, which can deviate
	// slightly from the gameplay surface when terrain mesh smoothing is active
	position.y += static_cast<int>(getTerrainVisualObjectHeightDelta(gameWorld.map, st.pos.x, st.pos.y, st.pos.z));

	if (psDroid->isTransporter())
	{
		position.y += bobTransporterHeight();
	}
	position.y += static_cast<int>(modairlift::dropHeight(psDroid));   // MOD (03.12.): abgeladene Einheit sinkt noch am Traktorstrahl herab
	// MOD: fliessender Ebenenwechsel (Orbit) und Flughoehe der Sprungduesen-Combots - nur Anzeige
	// (18.11. 17:52) Ebenenwechsel als fast senkrechter Steigflug: Hoehe, Versatz in Flugrichtung und Nickwinkel
	const modlayer::FlightPose flightPose = modlayer::transitionPose(psDroid, graphicsTime);
	position.y += static_cast<int>(flightPose.up + modcombot::flightOffset(psDroid));
	if (flightPose.forward != 0.f)
	{
		const int fw = static_cast<int>(flightPose.forward);
		position.x += iSinR(st.rot.direction, fw);
		position.z -= iCosR(st.rot.direction, fw);
	}

	/* Get all the pitch,roll,yaw info */
	rotation.y = -st.rot.direction;
	rotation.x = st.rot.pitch + flightPose.pitch;
	rotation.z = st.rot.roll;

	/* Translate origin */
	/* Rotate for droid */
	glm::mat4 modelMatrix = glm::translate(glm::vec3(position)) *
		glm::rotate(UNDEG(rotation.y), glm::vec3(0.f, 1.f, 0.f)) *
		glm::rotate(UNDEG(rotation.x), glm::vec3(1.f, 0.f, 0.f)) *
		glm::rotate(UNDEG(rotation.z), glm::vec3(0.f, 0.f, 1.f));

	if (psDroid->timeLastHit - graphicsTime < ELEC_DAMAGE_DURATION && psDroid->lastHitWeapon == WSC_ELECTRONIC)
	{
		modelMatrix *= objectShimmy((BASE_OBJECT *) psDroid);
	}
	// MOD (03.12. "Den Madcat Mech um 50 % groesser machen"): Rumpf mit drawScale (body.json) - die ganze Einheit groesser zeichnen
	if (const BODY_STATS *bs = psDroid->getBodyStats(); bs != nullptr && bs->drawScale != 1.f)
	{
		modelMatrix *= glm::scale(glm::vec3(bs->drawScale));
	}

	// now check if the projected circle is within the screen boundaries
	if(!clipDroidOnScreen(psDroid, perspectiveViewMatrix * modelMatrix, (getIsCloseDistance()) ? 150 : 25))
	{
		return;
	}

	if (psDroid->lastHitWeapon == WSC_EMP && graphicsTime - psDroid->timeLastHit < EMP_DISABLE_TIME)
	{
		Vector3i effectPosition;

		//add an effect on the droid
		effectPosition.x = st.pos.x + DROID_EMP_SPREAD;
		effectPosition.y = st.pos.z + rand() % 8;
		effectPosition.z = st.pos.y + DROID_EMP_SPREAD;
		effectGiveAuxVar(90 + rand() % 20);
		addEffect(&effectPosition, EFFECT_EXPLOSION, EXPLOSION_TYPE_PLASMA, false, nullptr, 0);
	}

	if (psDroid->visibleForLocalDisplay() == UBYTE_MAX)
	{
		//ingame not button object
		//should render 3 mounted weapons now
		modpick::beginDroid(psDroid, perspectiveViewMatrix);   // MOD (20.11.): genaue Trefferflaeche - gezeichnete Modellteile merken
		const bool modDrawn = displayCompObj(psDroid, false, modelMatrix, viewMatrix);
		modpick::endDroid();
		if (psDroid->isTransporter())
		{
			modairlift::drawCarried(psDroid, modelMatrix, viewMatrix);   // MOD (03.12.): Fracht haengt sichtbar unter dem Rumpf (SupCom)
		}
		if (modDrawn)
		{
			// did draw something to the screen - update the framenumber
			psDroid->sDisplay.frameNumber = frameGetFrameNumber();
		}

		/* set up all the screen coords stuff */
		calcScreenCoords(psDroid, perspectiveViewMatrix * modelMatrix);
	}
	else
	{
		int frame = graphicsTime / BLIP_ANIM_DURATION + psDroid->id % 8192; // de-sync the blip effect, but don't overflow the int
		if (pie_Draw3DShape(getImdFromIndex(MI_BLIP)->displayModel(), frame, 0, WZCOL_WHITE, pie_ADDITIVE, psDroid->visibleForLocalDisplay() / 2, modelMatrix, viewMatrix))
		{
			psDroid->sDisplay.frameNumber = frameGetFrameNumber();
		}
	}
}


void destroyFXDroid(DROID *psDroid, unsigned impactTime, Vector3f &velocity)
{
	for (int i = 0; i < 5; ++i)
	{
		const iIMDBaseShape *psImd = nullptr;

		int maxHorizontalScatter = DIST_TILE / 4;
		int heightScatter = DIST_TILE / 5;
		Vector2i horizontalScatter = iSinCosR(rand(), rand() % maxHorizontalScatter);

		Vector3i pos = (psDroid->pos + Vector3i(horizontalScatter, 16 + heightScatter)).xzy();
		switch (i)
		{
		case 0:
			switch (psDroid->droidType)
			{
			case DROID_DEFAULT:
			case DROID_CYBORG:
			case DROID_CYBORG_SUPER:
			case DROID_CYBORG_CONSTRUCT:
			case DROID_CYBORG_REPAIR:
			case DROID_WEAPON:
			case DROID_COMMAND:
				if (psDroid->numWeaps > 0)
				{
					if (psDroid->asWeaps[0].nStat > 0)
					{
						psImd = WEAPON_MOUNT_IMD(psDroid, 0);
					}
				}
				break;
			default:
				break;
			}
			break;
		case 1:
			switch (psDroid->droidType)
			{
			case DROID_DEFAULT:
			case DROID_CYBORG:
			case DROID_CYBORG_SUPER:
			case DROID_CYBORG_CONSTRUCT:
			case DROID_CYBORG_REPAIR:
			case DROID_WEAPON:
			case DROID_COMMAND:
				if (psDroid->numWeaps)
				{
					// get main weapon
					psImd = WEAPON_IMD(psDroid, 0);
				}
				break;
			default:
				break;
			}
			break;
		}
		if (psImd == nullptr)
		{
			psImd = getRandomDebrisImd();
		}
		// Tell the effect system that it needs to use this player's color for the next effect
		SetEffectForPlayer(psDroid->player);
		addEffect(&pos, EFFECT_GRAVITON, GRAVITON_TYPE_EMITTING_DR, true, psImd->displayModel(), getPlayerColour(psDroid->player), impactTime, nullptr, &velocity);
	}
}


void	compPersonToBits(DROID *psDroid, Vector3f &velocity)
{
	Vector3i position;	//,rotation,velocity;
	iIMDBaseShape	*headImd, *legsImd, *armImd, *bodyImd;
	UDWORD		col;

	if (!psDroid->visibleForLocalDisplay()) // display only - should not affect game state
	{
		/* We can't see the person or cyborg - so get out */
		return;
	}
	/* get bits pointers according to whether baba or cyborg*/
	if (psDroid->isCyborg())
	{
		// This is probably unused now, since there's a more appropriate effect for cyborgs.
		headImd = getImdFromIndex(MI_CYBORG_HEAD);
		legsImd = getImdFromIndex(MI_CYBORG_LEGS);
		armImd  = getImdFromIndex(MI_CYBORG_ARM);
		bodyImd = getImdFromIndex(MI_CYBORG_BODY);
	}
	else
	{
		headImd = getImdFromIndex(MI_BABA_HEAD);
		legsImd = getImdFromIndex(MI_BABA_LEGS);
		armImd  = getImdFromIndex(MI_BABA_ARM);
		bodyImd = getImdFromIndex(MI_BABA_BODY);
	}

	/* Get where he's at */
	position.x = psDroid->pos.x;
	position.y = psDroid->pos.z + 1;
	position.z = psDroid->pos.y;

	/* Tell about player colour */
	col = getPlayerColour(psDroid->player);

	addEffect(&position, EFFECT_GRAVITON, GRAVITON_TYPE_GIBLET, true, headImd->displayModel(), col, gameTime - deltaGameTime + 1, nullptr, &velocity);
	addEffect(&position, EFFECT_GRAVITON, GRAVITON_TYPE_GIBLET, true, legsImd->displayModel(), col, gameTime - deltaGameTime + 1, nullptr, &velocity);
	addEffect(&position, EFFECT_GRAVITON, GRAVITON_TYPE_GIBLET, true, armImd->displayModel(), col, gameTime - deltaGameTime + 1, nullptr, &velocity);
	addEffect(&position, EFFECT_GRAVITON, GRAVITON_TYPE_GIBLET, true, bodyImd->displayModel(), col, gameTime - deltaGameTime + 1, nullptr, &velocity);
}


SDWORD	rescaleButtonObject(SDWORD radius, SDWORD baseScale, SDWORD baseRadius)
{
	// MOD (18.11. 19:55, Absturz "Integer Divide By Zero" im Konstruktions-/Forschungsknopf): ein Modell ohne Ausdehnung (Halbmesser 0)
	// darf den Knopf nicht teilen lassen - dann einfach in Grundgroesse zeigen
	if (radius <= 0)
	{
		return baseScale > 0 ? baseScale : 100;
	}
	SDWORD newScale;
	newScale = 100 * baseRadius;
	newScale /= radius;
	if (baseScale > 0)
	{
		newScale += baseScale;
		newScale /= 2;
	}
	return newScale;
}
