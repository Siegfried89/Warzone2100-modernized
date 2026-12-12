// SPDX-License-Identifier: GPL-2.0-or-later
// MOD: Drei Ebenen-Knoepfe (Orbit / Oberflaeche / Untergrund) mit weicher Ueberblendung, siehe modlayer.h

#include "modlayer.h"
#include "modrocket.h"
#include "modapc.h"
#include "lib/sound/tracklib.h"
#include "modlayermap.h"
#include "modrubble.h"
#include "modupgrade.h"
#include "modtrailer.h"
#include "modrrstyle.h"
#include "modspacemap.h"
#include "modui.h"
#include "modrosette.h"
#include "modcombot.h"
#include "modoil.h"

#include "lib/framework/frame.h"
#include "lib/framework/trig.h"
#include "lib/gamelib/gtime.h"
#include "lib/sound/audio.h"
#include "lib/sound/audio_id.h"
#include "lib/widget/widget.h"
#include "lib/widget/form.h"
#include "lib/widget/button.h"
#include "lib/ivis_opengl/pieblitfunc.h"
#include "lib/ivis_opengl/piepalette.h"
#include "lib/ivis_opengl/screen.h"
#include "lib/ivis_opengl/piestate.h"   // (30.11.) Nebel im Untergrund aus

#include "lib/netplay/sync_debug.h"

#include "ai.h"
#include "console.h"
#include "droid.h"
#include "featuredef.h"
#include "effects.h"
#include "game_world.h"
#include "hci.h"
#include "map.h"
#include "order.h"
#include "projectile.h"
#include "structure.h"
#include "visibility.h"

#include <algorithm>
#include <cmath>
#include <memory>
#include <string>
#include "modburrow.h"
#include "modlayerdig.h"
#include <unordered_map>
#include <unordered_set>
#include <vector>

namespace modlayer
{

namespace
{

// MOD (Wunsch 21.11. 17:59/18:04): wie in Metal Fatigue drei quadratische Bild-Knoepfe untereinander (Orbit / Oberflaeche mit Gitter /
// Untergrund), die gewaehlte Ebene bernsteinfarben; ohne die Bilder (aelteres Mod-Paket) wie bisher Textknoepfe
constexpr int ICON = 40;
constexpr int BTN_W = ICON;
constexpr int BTN_H = ICON;
constexpr int BTN_GAP = 3;
constexpr int PAD = 3;
constexpr int TOTAL_W = BTN_W + 2 * PAD;
// (03.12.) vier Ebenen-Arten (Hochorbit, Orbit, Oberflaeche, Untergrund - nur die eingeschalteten) und darunter die Planeten-Knoepfe
constexpr int PLANET_BTN = 18;
int s_kindCount = 3;
int s_planetRows = 0;
int totalH() { return s_kindCount * BTN_H + std::max(0, s_kindCount - 1) * BTN_GAP + 2 * PAD + (s_planetRows > 0 ? s_planetRows * (PLANET_BTN + BTN_GAP) + BTN_GAP : 0); }
constexpr UDWORD FADE_TOTAL_MS = 160;   // erste Haelfte ausblenden, in der Mitte umschalten, zweite Haelfte einblenden (03.12.: "instant", vorher 700)
bool s_noVeil = false;                  // (11.12.) Umschalten ohne Blende (Durchbruch des Grabepanzers)

std::shared_ptr<W_SCREEN> s_screen;
std::shared_ptr<W_CLICKFORM> s_root;
std::vector<std::shared_ptr<W_BUTTON>> s_buttons;
std::vector<std::shared_ptr<W_BUTTON>> s_planetButtons;
bool s_suppressed = false;

Layer s_current = HOME;   // was gerade angezeigt wird
Layer s_target = HOME;    // wohin gewechselt wird

// (03.12.) Welt-Aufbau
WorldConfig s_chosen;            // Gefechtsmenue
WorldConfig s_config;            // laufende Partie
// (Nutzer 04.12. 20:40 "warum ist eigentlich der Hochorbit/Weltraum nicht mehr in der Ebenenliste oben rechts?"): Partien ohne das
// Gefechtsmenue (Schlachten der Eroberungskarte, Testkarte, Testgelaende, Herausforderungen) bekamen den Kampagnen-Aufbau ohne Hochorbit -
// jetzt alle Ebenen wie im Gefechtsmenue voreingestellt (ein Planet)
const WorldConfig kChallengeConfig = { 1, true, true, true };
bool s_extrasPlaced = true;
std::unordered_map<uint32_t, Layer> s_preload;   // (03.12.) aus dem Spielstand, schon vor dem Laden der Objekte
bool s_busy = false;
UDWORD s_start = 0;

const char *layerName(Kind k)
{
	switch (k)
	{
	case HIGHORBIT: return "HIGH ORBIT";
	case ORBIT: return "ORBIT";
	case SURFACE: return "SURFACE";
	case DEEP: return "DEEP";
	default: return "UNDERGROUND";
	}
}

const char *layerTip(Kind k)
{
	switch (k)
	{
	case HIGHORBIT: return "High orbit (space): asteroid platforms between the planets. Spaceships and air transports go here: select them and press this button; with spaceships selected, a planet button below jumps to that planet. With a rocket silo selected: its rockets fly here";
	case ORBIT: return "Orbit layer: floating asteroids and solar panels, only fliers go here: select Hoverjets (or VTOLs) and press this button to climb, press Surface to descend. With a rocket silo selected: its rockets fly here";
	case SURFACE: return "Surface layer: the battlefield. With a rocket silo selected: the rocket destination is chosen automatically again";
	case DEEP: return "Deep underground: below the underground, hot magma rock. Units get here through a Shaft built in the underground, or a Burrowing tank tunnels down";
	default: return "Underground layer: units that drive into a Shaft (build one with a truck) travel here unseen; right-click a Shaft to enter or leave";
	}
}

PIELIGHT veilColour(Layer l, unsigned char a)
{
	switch (l.kind())
	{
	case HIGHORBIT: return pal_RGBA(0, 0, 6, a);
	case ORBIT: return pal_RGBA(2, 8, 28, a);
	case UNDERGROUND: return pal_RGBA(24, 10, 2, a);
	case DEEP: return pal_RGBA(36, 6, 0, a);
	default: return pal_RGBA(0, 0, 0, a);
	}
}

// Fortschritt der Ueberblendung 0..1 (1 = fertig)
float progress()
{
	if (!s_busy) { return 1.f; }
	const UDWORD el = realTime - s_start;
	return std::min(1.f, static_cast<float>(el) / static_cast<float>(FADE_TOTAL_MS));
}

// Spielzustand: Ebene je Objekt-Kennung (nur Objekte ausserhalb der Oberflaeche), Abklingzeit nach einem Schachtwechsel
std::unordered_map<uint32_t, Layer> s_layerOf;
std::unordered_map<uint32_t, UDWORD> s_cool;
std::unordered_set<uint32_t> s_openedShafts;   // Schaechte, deren Untergrund-Kammer schon freigelegt ist
// (26.11.) Fahrbefehle zu einem Schacht: Einheit -> Schacht (Ort, Zeitpunkt). Bleibt eine Einheit vor dem Schacht stehen (andere stehen
// davor), wechselt sie trotzdem die Ebene; jeder neue Befehl ausser "angekommen" verwirft den Eintrag.
struct ShaftReq { Vector2i pos; UDWORD since; };
std::unordered_map<uint32_t, ShaftReq> s_shaftReq;
struct ShaftPos { Vector2i pos; int player; };
std::vector<ShaftPos> s_shaftPos;   // fertige Schaechte (jeden Spielschritt neu gesammelt)

constexpr int PORTAL_ORDER_RANGE = 192;   // Zielpunkt des Marschbefehls liegt am Schacht
constexpr int PORTAL_REACH = 240;         // so nah muss die Einheit am Schacht sein (Weg endet neben dem blockierten Feld)
constexpr UDWORD PORTAL_COOLDOWN = 4000;  // ms bis die Einheit wieder wechseln darf
constexpr int PORTAL_QUEUE_REACH = 448;   // (26.11.) zum Schacht geschickt und davor stehen geblieben: so weit darf sie entfernt sein
constexpr UDWORD SHAFT_REQ_MS = 60000;    // so lange gilt ein Fahrbefehl zum Schacht nach dem Anhalten

bool isShaft(const STRUCTURE_STATS *st)
{
	if (st == nullptr || st->type != REF_GENERIC) { return false; }
	// (30.11.) je Bauwerk-Typ einmal nachsehen (gameTick fragt jedes Bauwerk in jedem Spielschritt)
	static std::vector<uint8_t> s_isShaft;
	static const STRUCTURE_STATS *s_base = nullptr;
	if (s_base != asStructureStats || s_isShaft.size() != numStructureStats)
	{
		s_base = asStructureStats;
		s_isShaft.assign(numStructureStats, 0);
		for (size_t i = 0; i < numStructureStats; ++i) { s_isShaft[i] = asStructureStats[i].id.startsWith("A0LayerShaft") ? 1 : 0; }
	}
	const ptrdiff_t i = st - s_base;
	if (i >= 0 && static_cast<size_t>(i) < s_isShaft.size()) { return s_isShaft[static_cast<size_t>(i)] != 0; }
	return st->id.startsWith("A0LayerShaft");
}

Layer layerOfId(uint32_t id)
{
	const auto it = s_layerOf.find(id);
	return it == s_layerOf.end() ? HOME : it->second;
}

std::unordered_map<uint32_t, Layer> s_flyReq;   // Flieger -> Ebene, in die sie auf Knopfdruck wechseln sollen (wird im Spielschritt abgearbeitet)

// MOD (16.11. 19:34): fliessender Ebenenwechsel wie in MF. Phase A (in der alten Ebene): der Flieger steigt steil auf (Orbit) bzw. sinkt
// in die verschwommene Tiefe unter den Inseln (Oberflaeche). Danach wechselt er die Ebene; Phase B (in der neuen Ebene): er taucht aus der
// verschwommenen Untertextur auf und steigt auf Flughoehe (Orbit) bzw. kommt von hoch oben herab (Oberflaeche). Spielzustand: nur der
// Zeitpunkt des Wechsels (gameTime, deterministisch); Hoehe nur Anzeige.
constexpr UDWORD TRANS_A_MS = 900;
constexpr UDWORD TRANS_B_MS = 1600;
struct Transition { Layer to; UDWORD start; Layer from; };
std::unordered_map<uint32_t, Transition> s_trans;

// beim Umschalten der Anzeige: ausgewaehlte Einheiten, die in der neuen Ebene nicht sichtbar sind, abwaehlen
void deselectOtherLayers(Layer shown)
{
	if (selectedPlayer >= MAX_PLAYERS) { return; }   // auch ohne Objekte in anderen Ebenen: Oberflaechen-Einheiten duerfen im Untergrund nicht ausgewaehlt bleiben
	for (DROID *d : gameWorld.objects.droids[selectedPlayer])
	{
		if (!d->selected || layerOfId(d->id) == shown) { continue; }
		const auto rq = s_flyReq.find(d->id);
		if (rq != s_flyReq.end() && rq->second == shown) { continue; }   // Flieger, die gerade in die gezeigte Ebene steigen, bleiben ausgewaehlt
		const auto tr = s_trans.find(d->id);
		if (tr != s_trans.end() && tr->second.to == shown) { continue; }
		DeSelectDroid(d);
	}
}

/// Ebenenwechsel einer Einheit: Sicht in der alten Karte abmelden, in der neuen anmelden, Hoehe aus der neuen Karte
void applyLayer(DROID *d, Layer next)
{
	const Layer prev = layerOfId(d->id);
	if (prev == next) { return; }
	{
		modlayermap::Scope sc(prev);
		visRemoveVisibility(d, gameWorld.map);
	}
	if (next == HOME) { s_layerOf.erase(d->id); } else { s_layerOf[d->id] = next; }
	{
		modlayermap::Scope sc(next);
		d->pos.z = map_Height(gameWorld.map, d->pos.x, d->pos.y);
		visTilesUpdate(d, gameWorld.map);
	}
	syncDebug("modlayer: droid %u -> layer %d", d->id, next.index());
}

/// Flieger: Knopfdruck-Wuensche abarbeiten; im Orbit kehren Flieger mit Rueckkehrbefehl oder leere VTOLs zur Oberflaeche zurueck
void flierTick()
{
	if (!s_flyReq.empty())
	{
		if (selectedPlayer < MAX_PLAYERS)
		{
			for (DROID *d : gameWorld.objects.droids[selectedPlayer])
			{
				const auto rq = s_flyReq.find(d->id);
				if (rq == s_flyReq.end() || d->died != 0) { continue; }
				if (!canTransit(d, layerOfId(d->id), rq->second) || s_trans.count(d->id)) { continue; }
				s_trans[d->id] = Transition{rq->second, gameTime, layerOfId(d->id)};
				orderDroid(d, DORDER_STOP, ModeImmediate);
				const unsigned it = gameTime - deltaGameTime / 2 + 1;
				for (int i = 0; i < 3; i++)
				{
					Vector3i sp(d->pos.x + (i - 1) * 20, d->pos.z + 10 + i * 12, d->pos.y + (1 - i) * 14);
					addEffect(&sp, EFFECT_SMOKE, SMOKE_TYPE_DRIFTING_HIGH, false, nullptr, 0, it);
				}
			}
		}
		s_flyReq.clear();
	}
	// laufende Wechsel: nach Phase A die Ebene wechseln, nach Phase B fertig
	for (auto it = s_trans.begin(); it != s_trans.end();)
	{
		DROID *d = nullptr;
		for (int p = 0; p < MAX_PLAYERS && d == nullptr; p++)
		{
			for (DROID *c : gameWorld.objects.droids[p]) { if (c->id == it->first) { d = c; break; } }
		}
		if (d == nullptr || d->died != 0) { it = s_trans.erase(it); continue; }
		const UDWORD age = gameTime - it->second.start;
		if (layerOfId(d->id) != it->second.to && age >= TRANS_A_MS)
		{
			applyLayer(d, it->second.to);
			orderDroid(d, DORDER_STOP, ModeImmediate);
		}
		if (age >= TRANS_A_MS + TRANS_B_MS) { it = s_trans.erase(it); continue; }
		// (18.11.) Abgasfahne entlang der Flugbahn, nur in der angezeigten Ebene (reine Anzeige)
		if (layerOfId(d->id) == s_current && age >= 60)
		{
			const FlightPose fp = transitionPose(d, gameTime);
			const FlightPose back = transitionPose(d, gameTime - 60);   // etwas frueher = hinter dem Flieger auf der Bahn
			if (std::abs(fp.up) < 1800.f)
			{
				const int fw = static_cast<int>(back.forward);
				Vector3i sp(d->pos.x + iSinR(d->rot.direction, fw), d->pos.z + static_cast<int>(back.up) + 8, d->pos.y + iCosR(d->rot.direction, fw));
				addEffect(&sp, EFFECT_SMOKE, SMOKE_TYPE_TRAIL, false, nullptr, 0, gameTime - deltaGameTime / 2 + 1);
			}
		}
		++it;
	}
	if (s_layerOf.empty()) { return; }
	for (int p = 0; p < MAX_PLAYERS; p++)
	{
		for (DROID *d : gameWorld.objects.droids[p])
		{
			if (d->died != 0 || layerOfId(d->id) != ORBIT || d->getPropulsionStats()->spaceDrive) { continue; }   // Raumschiffe bleiben oben
			const auto ot = d->order.type;
			const bool homeward = ot == DORDER_RTR || ot == DORDER_RTB || ot == DORDER_RTR_SPECIFIED || ot == DORDER_REARM
			                      || d->action == DACTION_MOVETOREARM || d->action == DACTION_WAITFORREARM || d->action == DACTION_MOVETOREARMPOINT
			                      || d->action == DACTION_WAITDURINGREARM;
			if (homeward || (d->isVtol() && vtolEmpty(d)))
			{
				const Layer home = layerOfId(d->id).with(SURFACE);
				applyLayer(d, home);               // Heimat, Reparatur- und Landeplaetze liegen auf der Oberflaeche; der Befehl bleibt bestehen
				if (ot == DORDER_RTR || ot == DORDER_RTB || ot == DORDER_REARM) { orderDroid(d, ot, ModeImmediate); }
				if (static_cast<unsigned>(d->player) == selectedPlayer && d->selected) { request(home); }
			}
		}
	}
}

void update()
{
	if (!s_busy) { return; }
	const float p = progress();
	if (p >= 0.5f && s_current != s_target)
	{
		s_current = s_target;
		// (Wunsch 30.11.) im Untergrund grundsaetzlich kein Nebel; (Nutzer 06.12. 21:29 "Grafikfehler im Hochorbit bei eingeschaltetem Nebel")
		// auch im Orbit und Hochorbit nicht - der Bodennebel faerbte Inseln flach sandfarben und schnitt den Weltraum schwarz ab
		pie_SetFogSuppressed(s_current != SURFACE);
		modlayermap::setView(s_current);   // eigene Karte der Ebene anzeigen (Gelaende, Beleuchtung neu aufbauen)
		initEffectsSystem();               // (18.11. 12:51) Rauch/Feuer/Funken der alten Ebene nicht in der neuen zeigen
		deselectOtherLayers(s_current);
	}
	if (p >= 1.f) { s_busy = false; s_noVeil = false; }
}

// Schleier ueber das ganze Bild: Dauer-Farbton der Ebene + Ueberblendung beim Wechsel
void drawVeil()
{
	const int w = static_cast<int>(screenWidth), h = static_cast<int>(screenHeight);
	if (s_current == ORBIT) { pie_BoxFill_alpha(0, 0, w, h, pal_RGBA(10, 30, 90, 50)); }   // Hochorbit: kein Schleier (schwarzer Weltraum)
	else if (s_current == UNDERGROUND) { pie_BoxFill_alpha(0, 0, w, h, pal_RGBA(40, 16, 0, 55)); }
	if (s_busy && !s_noVeil)
	{
		const float p = progress();
		const float k = p < 0.5f ? p * 2.f : (1.f - p) * 2.f;
		const int a = static_cast<int>(k * 235.f);
		if (a > 0) { pie_BoxFill_alpha(0, 0, w, h, veilColour(s_target, static_cast<unsigned char>(a))); }
	}
}

void drawRoot(WIDGET *psWidget, UDWORD xOffset, UDWORD yOffset)
{
	drawVeil();
	const int x0 = static_cast<int>(xOffset) + psWidget->x();
	const int y0 = static_cast<int>(yOffset) + psWidget->y();
	const float s = modui::uiScale();
	modui::wzPanel(x0, y0, x0 + static_cast<int>(TOTAL_W * s), y0 + static_cast<int>(totalH() * s));   // MOD: WZ-Stil
}

void drawButton(WIDGET *psWidget, UDWORD xOffset, UDWORD yOffset)
{
	const float s = modui::uiScale();
	const Kind l = static_cast<Kind>(psWidget->UserData);
	const int x0 = static_cast<int>(xOffset) + psWidget->x();
	const int y0 = static_cast<int>(yOffset) + psWidget->y();
	const int w = static_cast<int>(BTN_W * s), h = static_cast<int>(BTN_H * s);
	const W_BUTTON *b = static_cast<const W_BUTTON *>(psWidget);
	const bool active = (s_busy ? s_target : s_current).kind() == l;   // (11.12.) genau die Art (Tief-Untergrund ist nicht "Untergrund")
	const bool down = (b->getState() & WBUT_DOWN) != 0;
	const bool hl = (b->getState() & WBUT_HIGHLIGHT) != 0;

	const modui::Img img = (l == ORBIT || l == HIGHORBIT) ? (active ? modui::L_ORBIT_ON : modui::L_ORBIT)
	                       : ((l == UNDERGROUND || l == DEEP) ? (active ? modui::L_UNDER_ON : modui::L_UNDER) : (active ? modui::L_SURFACE_ON : modui::L_SURFACE));
	if (!modui::has(img))
	{
		modui::wzButton(x0, y0, w, h, layerName(l), active, hl, down, modui::sizeClassFor(s));   // MOD (16.11. Punkt 1): WZ-Stil
		return;
	}
	const int o = down ? 1 : 0;
	if (l == HIGHORBIT)
	{
		// Hochorbit: das Orbit-Symbol abgedunkelt auf Schwarz mit ein paar farbigen Sternen (Weltraum)
		pie_BoxFill(x0 + o, y0 + o, x0 + o + w, y0 + o + h, pal_RGBA(0, 0, 0, 255));
		modui::drawSized(img, x0 + o, y0 + o, w, h, 110);
		static const int star[9][2] = { {5, 6}, {31, 4}, {18, 11}, {35, 20}, {8, 27}, {27, 33}, {14, 35}, {23, 22}, {3, 17} };
		static const uint8_t sc[9][3] = { {255, 255, 255}, {200, 220, 255}, {255, 255, 255}, {255, 200, 140}, {255, 255, 255}, {255, 140, 120}, {170, 190, 255}, {255, 255, 255}, {255, 240, 200} };
		for (int k = 0; k < 9; ++k)
		{
			const int sx = x0 + o + static_cast<int>(star[k][0] * w / 40), sy = y0 + o + static_cast<int>(star[k][1] * h / 40);
			const int sz = std::max(1, static_cast<int>(s + 0.5f)) + (k % 3 == 0 ? 1 : 0);
			pie_BoxFill(sx, sy, sx + sz, sy + sz, pal_RGBA(sc[k][0], sc[k][1], sc[k][2], 255));
		}
	}
	else if (l == DEEP)
	{
		// (11.12.) Tief-Untergrund: das Untergrund-Symbol, darueber ein Hauch Magma-Rot und eine Glutlinie unten
		modui::drawSized(img, x0 + o, y0 + o, w, h, 255);
		pie_UniTransBoxFill(static_cast<float>(x0 + o), static_cast<float>(y0 + o), static_cast<float>(x0 + o + w), static_cast<float>(y0 + o + h), pal_RGBA(150, 30, 0, 90));
		pie_BoxFill(x0 + o + 2, y0 + o + h - 4, x0 + o + w - 2, y0 + o + h - 2, pal_RGBA(255, 110, 20, 255));
	}
	else
	{
		modui::drawSized(img, x0 + o, y0 + o, w, h, 255);
	}
	if (hl) { iV_Box(x0, y0, x0 + w - 1, y0 + h - 1, pal_RGBA(255, 255, 255, 220)); }
	if (active) { iV_Box(x0 - 1, y0 - 1, x0 + w, y0 + h, pal_RGBA(255, 190, 70, 255)); }
}

void drawPlanetButton(WIDGET *psWidget, UDWORD xOffset, UDWORD yOffset)
{
	const float s = modui::uiScale();
	const int planet = static_cast<int>(psWidget->UserData);
	const int x0 = static_cast<int>(xOffset) + psWidget->x();
	const int y0 = static_cast<int>(yOffset) + psWidget->y();
	const W_BUTTON *b = static_cast<const W_BUTTON *>(psWidget);
	const bool active = (s_busy ? s_target : s_current).planet() == planet;
	const std::string label = std::to_string(planet + 1);
	modui::wzButton(x0, y0, psWidget->width(), psWidget->height(), label.c_str(), active, (b->getState() & WBUT_HIGHLIGHT) != 0,
	                (b->getState() & WBUT_DOWN) != 0, modui::sizeClassFor(s * 0.7f));
	// (03.12.) Farbpunkt der Planeten-Art: Heimat blau, Mars rostrot, Mond grau, Felswelt braun
	static const PIELIGHT dot[PK_COUNT] = { pal_RGBA(80, 150, 255, 255), pal_RGBA(210, 96, 52, 255), pal_RGBA(190, 190, 186, 255), pal_RGBA(150, 120, 80, 255) };
	const int r = std::max(2, psWidget->height() / 7);
	pie_UniTransBoxFill(static_cast<float>(x0 + 3), static_cast<float>(y0 + 3), static_cast<float>(x0 + 3 + 2 * r), static_cast<float>(y0 + 3 + 2 * r), dot[planetKind(planet)]);
}

/// Ebenen-Knopf (Art) bzw. Planeten-Knopf gedrueckt: ausgewaehlte Flieger/Raumschiffe dorthin schicken (wenn sie duerfen), Anzeige wechseln
void pressLayer(Layer target)
{
	if (!exists(target)) { return; }
	// ausgewaehltes Raketensilo: der Knopf waehlt das Ziel seiner Raketen (Orbit / Hochorbit, Oberflaeche = automatisch)
	if (modrocket::chooseDestForSelected(static_cast<int>(target.kind()))) { return; }
	sendSelectedFliers(target);
	request(target);
}

void ensureScreen()
{
	if (s_screen) { return; }
	auto screen = W_SCREEN::make();
	screen->psForm->hide();   // MOD-FIX: verborgene Wurzel = durchlaessig fuer Mausklicks (sonst schluckt sie JEDEN Klick im Spiel, siehe notifications.cpp)
	auto root = std::make_shared<W_CLICKFORM>();
	screen->psForm->attach(root);
	root->displayFunction = drawRoot;
	s_buttons.clear();
	s_planetButtons.clear();
	// von oben nach unten: Hochorbit, Orbit, Oberflaeche, Untergrund (nur die eingeschalteten Arten), darunter die Planeten
	const Kind order[5] = { HIGHORBIT, ORBIT, SURFACE, UNDERGROUND, DEEP };
	for (const Kind k : order)
	{
		if (!kindEnabled(k)) { continue; }
		auto b = std::make_shared<W_BUTTON>();
		root->attach(b);
		b->displayFunction = drawButton;
		b->UserData = static_cast<UDWORD>(k);
		b->setTip(layerTip(k));
		b->addOnClickHandler([k](W_BUTTON &) { widgScheduleTask([k]() { pressLayer(s_current.with(k)); }); });
		s_buttons.push_back(b);
	}
	s_kindCount = static_cast<int>(s_buttons.size());
	if (s_config.planets > 1)
	{
		for (int planet = 0; planet < s_config.planets; ++planet)
		{
			auto b = std::make_shared<W_BUTTON>();
			root->attach(b);
			b->displayFunction = drawPlanetButton;
			b->UserData = static_cast<UDWORD>(planet);
			b->setTip(planetName(planet) + ": show the same layer on this planet. Selected spaceships in high orbit jump there");
			b->addOnClickHandler([planet](W_BUTTON &) { widgScheduleTask([planet]() {
				Layer t = Layer::of(planet, s_current.kind());
				if (!exists(t)) { t = Layer::of(planet, SURFACE); }
				pressLayer(t);
			}); });
			s_planetButtons.push_back(b);
		}
	}
	s_planetRows = s_planetButtons.empty() ? 0 : static_cast<int>((s_planetButtons.size() + 1) / 2);
	widgRegisterOverlayScreenOnTopOfScreen(screen, psWScreen);
	s_screen = screen;
	s_root = root;
}

void layout()
{
	const float s = modui::uiScale();
	const int w = static_cast<int>(TOTAL_W * s), h = static_cast<int>(totalH() * s);
	// (18.11. 12:10 "die Menues ueberlappen sich immer noch extrem") unter dem Zahnrad (Spieloptionen) oben rechts, nicht darauf
	int y = 44;
	if (WIDGET *opt = widgGetFromID(psWScreen, IDRET_OPTIONS))
	{
		if (opt->visible()) { y = std::max(y, opt->screenPosY() + opt->height() + static_cast<int>(6 * s)); }
	}
	s_root->setGeometry(static_cast<int>(screenWidth) - w - 4, y, w, h);
	for (size_t i = 0; i < s_buttons.size(); ++i)
	{
		s_buttons[i]->setGeometry(static_cast<int>(PAD * s), static_cast<int>((PAD + static_cast<int>(i) * (BTN_H + BTN_GAP)) * s),
		                          static_cast<int>(BTN_W * s), static_cast<int>(BTN_H * s));
	}
	// Planeten: zwei Spalten unter den Ebenen-Knoepfen
	const int py0 = PAD + s_kindCount * (BTN_H + BTN_GAP) + BTN_GAP;
	const int pw = (BTN_W - BTN_GAP) / 2;
	for (size_t i = 0; i < s_planetButtons.size(); ++i)
	{
		const int col = static_cast<int>(i % 2), row = static_cast<int>(i / 2);
		s_planetButtons[i]->setGeometry(static_cast<int>((PAD + col * (pw + BTN_GAP)) * s), static_cast<int>((py0 + row * (PLANET_BTN + BTN_GAP)) * s),
		                                static_cast<int>(pw * s), static_cast<int>(PLANET_BTN * s));
	}
}

} // namespace

WorldConfig chosenConfig() { return s_chosen; }

void chooseConfig(const WorldConfig &c)
{
	s_chosen = c;
	s_chosen.planets = std::clamp(s_chosen.planets, 1, MAX_PLANETS);
}

void startGame(bool fromSkirmishMenu)
{
	setConfig(fromSkirmishMenu ? s_chosen : kChallengeConfig);
	s_extrasPlaced = false;
	s_preload.clear();   // neue Partie: Rohstoffe auf weiteren Planeten / im Hochorbit setzen (modlayermap::placeExtras)
}

const WorldConfig &config() { return s_config; }

void setConfig(const WorldConfig &c)
{
	s_config = c;
	s_config.planets = std::clamp(s_config.planets, 1, MAX_PLANETS);
	// Knoepfe passend zur neuen Welt neu anlegen
	if (s_screen)
	{
		widgRemoveOverlayScreen(s_screen);
		s_screen = nullptr;
		s_root = nullptr;
		s_buttons.clear();
		s_planetButtons.clear();
	}
}

bool extrasPlaced() { return s_extrasPlaced; }
void setExtrasPlaced(bool placed) { s_extrasPlaced = placed; }

bool kindEnabled(Kind k)
{
	switch (k)
	{
	case SURFACE: return true;
	case UNDERGROUND: return s_config.underground;
	case ORBIT: return s_config.orbit;
	case HIGHORBIT: return s_config.highOrbit;
	case DEEP: return s_config.underground && s_config.deep;
	}
	return false;
}

bool exists(Layer l)
{
	return l.planet() < s_config.planets && kindEnabled(l.kind());
}

int planetKind(int planet)
{
	switch (planet)
	{
	case 0: return PK_HOME;
	case 1: return PK_MARS;
	case 2: return PK_MOON;
	default: return PK_ROCK;
	}
}

std::string planetName(int planet)
{
	switch (planetKind(planet))
	{
	case PK_HOME: return "Home";
	case PK_MARS: return "Mars";
	case PK_MOON: return "Moon";
	default: return "Planet " + std::to_string(planet + 1);
	}
}

std::string displayName(Layer l)
{
	static const char *const names[KINDS] = { "Underground", "Surface", "Orbit", "High orbit", "Deep underground" };
	const std::string n = names[l.kind()];
	return s_config.planets > 1 ? planetName(l.planet()) + " " + n : n;
}

Layer current()
{
	return s_current;
}

int reservedRight()
{
	return (s_root && s_root->visible()) ? s_root->width() + 8 : 0;
}

bool screenRect(int &x0, int &y0, int &x1, int &y1)
{
	if (!s_root || !s_root->visible()) { return false; }
	x0 = s_root->x(); y0 = s_root->y(); x1 = s_root->x() + s_root->width(); y1 = s_root->y() + s_root->height();
	return true;
}

void request(Layer target)
{
	if (s_busy || target == s_current || !exists(target)) { return; }
	s_target = target;
	s_start = realTime;
	s_busy = true;
}

void requestInstant(Layer target)
{
	if (target == s_current || !exists(target)) { return; }
	s_target = target;
	s_start = realTime - FADE_TOTAL_MS;   // Ueberblendung gilt als abgelaufen: update() schaltet im naechsten Bild um
	s_busy = true;
	s_noVeil = true;
}

// MOD (Wunsch 14.11. Punkt 3): steht die Klangquelle (Infanterist) in einem besetzten Haus/Hochhaus? Nur Anzeige/Klang.
static int soundInBuilding(const SIMPLE_OBJECT *psObj)
{
	if (psObj == nullptr || psObj->type != OBJ_DROID) { return 0; }
	const DROID *d = static_cast<const DROID *>(psObj);
	if (!modoil::isHouseOccupant(d)) { return 0; }
	return modoil::tileHasHouse(gameWorld.map, map_coord(d->pos.x), map_coord(d->pos.y)) ? 1 : 0;
}

void setSuppressed(bool suppressed)
{
	s_suppressed = suppressed;
}

void tick()
{
	if (!modcombot::ready()) { return; }   // nur wenn die Combot-Mod geladen ist
	update();                              // vor dem Zeichnen: Ebene am Ueberblend-Mittelpunkt umschalten
	modlayermap::tick();                   // aufgeschobenes Neuaufbauen des Gelaendes (nach Grabungen)
	// MOD (Punkt 3): Umgebung - Untergrund = still und gedaempft (kein Hall), Stadt-Karten (Urban) an der Oberflaeche = Hall zwischen
	// den Haeusern; Infanterie in besetzten Gebaeuden = dumpf mit Treppenhaus-Hall (je Klangquelle, siehe soundInBuilding)
	sound_SetSampleEnvironmentHook(&soundInBuilding);
	sound_SetEnvironment(s_current == UNDERGROUND ? 2 : ((s_current == SURFACE && currentMapTileset == MAP_TILESET::URBAN) ? 1 : 0));
	// (17.11.) Ebenen-Knoepfe in der Mod-Rosette; (Wunsch 21.11. 17:59) ZUSAETZLICH wieder oben rechts (MF-Symbole)
	const bool want = !s_suppressed;
	if (!want && !s_screen) { return; }
	ensureScreen();
	if (!s_root) { return; }
	s_root->show(want);
	if (want) { layout(); }
}

// ---------------------------------------------------------------------------------------------------------------------
// Spielzustand
// ---------------------------------------------------------------------------------------------------------------------

Layer layerOf(const SIMPLE_OBJECT *obj)
{
	if (s_layerOf.empty() || obj == nullptr) { return HOME; }
	return layerOfId(obj->id);
}

void assignLayer(const SIMPLE_OBJECT *obj, Layer l)
{
	if (obj == nullptr) { return; }
	if (l == HOME) { s_layerOf.erase(obj->id); } else { s_layerOf[obj->id] = l; }
}

bool active()
{
	return !s_layerOf.empty();
}

bool canInteract(const SIMPLE_OBJECT *a, const SIMPLE_OBJECT *b)
{
	if (modapc::aboard(a) || modapc::aboard(b)) { return false; }   // (21:01) Insassen eines Schuetzenpanzers: kein Zusammenstoss, kein Beschuss
	if (s_layerOf.empty()) { return true; }
	return layerOf(a) == layerOf(b);
}

bool projectileCanHit(const PROJECTILE *proj, const SIMPLE_OBJECT *target)
{
	// Ebenen-Sonderwaffe: wirkt nur in ihrer Zielebene (auch wenn sonst nichts ausserhalb der Oberflaeche existiert)
	if (proj != nullptr && proj->psWStats != nullptr && proj->psWStats->crossLayer >= 0)
	{
		// Zielebene = diese Art auf dem Planeten der Quelle
		const int planet = proj->psSource != nullptr ? layerOf(proj->psSource).planet() : 0;
		return layerOf(target) == Layer::of(planet, static_cast<Kind>(proj->psWStats->crossLayer % KINDS));
	}
	if (modapc::aboard(target)) { return false; }
	if (s_layerOf.empty() || proj == nullptr) { return true; }
	const SIMPLE_OBJECT *ref = proj->psSource != nullptr ? static_cast<const SIMPLE_OBJECT *>(proj->psSource)
	                           : (proj->psDest != nullptr ? static_cast<const SIMPLE_OBJECT *>(proj->psDest) : nullptr);
	if (ref == nullptr) { return true; }
	return layerOf(ref) == layerOf(target);
}

Layer projectileLayer(const PROJECTILE *proj)
{
	if (proj != nullptr && proj->psWStats != nullptr && proj->psWStats->crossLayer >= 0)
	{
		const int planet = proj->psSource != nullptr ? layerOf(proj->psSource).planet() : 0;
		return Layer::of(planet, static_cast<Kind>(proj->psWStats->crossLayer % KINDS));
	}
	if (s_layerOf.empty() || proj == nullptr) { return HOME; }
	const SIMPLE_OBJECT *ref = proj->psSource != nullptr ? static_cast<const SIMPLE_OBJECT *>(proj->psSource)
	                           : (proj->psDest != nullptr ? static_cast<const SIMPLE_OBJECT *>(proj->psDest) : nullptr);
	return ref != nullptr ? layerOf(ref) : HOME;
}

bool hiddenInView(const BASE_OBJECT *obj)
{
	// Ohne Zusatzkarten (Mod nicht geladen / Erzeugen fehlgeschlagen) bleibt alles sichtbar und waehlbar.
	if (obj == nullptr || !modlayermap::worldsExist()) { return false; }
	if (obj->type == OBJ_DROID && modrocket::aboard(static_cast<const DROID *>(obj))) { return true; }   // (17.11. 20:56) sitzt in der Rakete
	// Oberflaechen-Ansicht und nichts ausserhalb der Oberflaeche: nichts zu verbergen
	if (s_current == HOME && s_layerOf.empty()) { return false; }
	// (Wunsch 30.11. "man kann im Untergrund zwar bauen, aber man sieht beim Platzieren keine gruene Vorschau"): Bauvorschauen sind
	// Schein-Bauwerke ohne eigene Ebene - sie gehoeren immer zur angezeigten Ebene (die Plaene anderer Baufahrzeuge filtert display3d)
	if (obj->type == OBJ_STRUCTURE && static_cast<const STRUCTURE *>(obj)->status >= SS_BLUEPRINT_VALID) { return false; }
	// Schaechte verbinden Oberflaeche und Untergrund: in beiden sichtbar, im Orbit nicht (30.11.: vorher auch dort)
	if (obj->type == OBJ_STRUCTURE && isShaft(static_cast<const STRUCTURE *>(obj)->pStructureType))
	{
		// (11.12.) sichtbar in seiner Ebene und in der darunter (Oberflaeche/Untergrund bzw. Untergrund/Tief-Untergrund)
		const Layer sl = layerOf(obj);
		const Layer below = sl.kind() == UNDERGROUND ? sl.with(DEEP) : sl.with(UNDERGROUND);
		return !(s_current == sl || s_current == below);
	}
	return layerOf(obj) != s_current;
}

PROPULSION_TYPE effectivePropulsion(const DROID *psDroid, PROPULSION_TYPE realType)
{
	// Jede Ebene hat jetzt ihre eigene Karte: Einheiten bewegen sich dort mit ihrem echten Antrieb (Fels blockiert wirklich).
	// Kampfroboter (Combots) haben auch "Beine", duerfen aber nicht durch Haeuser/Graeben laufen: sie bewegen sich wie Radfahrzeuge
	// (gleiche Sperrbits, andere Pfad-Domaene), nur echte Infanterie behaelt Legged
	// (16.11. 19:34) Combots mit Sprungduesen / Jetpack fliegen ueber Hindernisse und die Orbit-Leere hinweg
	if (psDroid != nullptr && realType == PROPULSION_TYPE_LEGGED && modcombot::canFly(psDroid))
	{
		return PROPULSION_TYPE_LIFT;
	}
	if (realType == PROPULSION_TYPE_LEGGED && psDroid != nullptr && !modoil::isInfantry(psDroid))
	{
		return PROPULSION_TYPE_WHEELED;
	}
	// Schwebe-Antrieb (MF-Hoverjet) fliegt ueber alles hinweg: Wegfindung und Blockierung wie ein Flieger
	if (psDroid != nullptr && psDroid->getPropulsionStats()->alwaysFlying)
	{
		return PROPULSION_TYPE_LIFT;
	}
	return realType;
}

bool isPortalTile(int player, int tileX, int tileY)
{
	if (tileX < 0 || tileY < 0 || tileX >= gameWorld.map.width || tileY >= gameWorld.map.height) { return false; }
	const MAPTILE *tile = mapTile(gameWorld.map, tileX, tileY);
	if (tile == nullptr || tile->psObject == nullptr || tile->psObject->type != OBJ_STRUCTURE) { return false; }
	const STRUCTURE *s = static_cast<const STRUCTURE *>(tile->psObject);
	return s->status == SS_BUILT && isShaft(s->pStructureType) && aiCheckAlliances(s->player, player);
}

bool isShaftStats(const STRUCTURE_STATS *st)
{
	return isShaft(st);
}

bool isUsableShaft(const BASE_OBJECT *obj, int player)
{
	if (obj == nullptr || obj->type != OBJ_STRUCTURE || obj->died != 0 || player < 0 || player >= MAX_PLAYERS) { return false; }
	const STRUCTURE *s = static_cast<const STRUCTURE *>(obj);
	return s->status == SS_BUILT && isShaft(s->pStructureType) && aiCheckAlliances(s->player, player);
}

STRUCTURE *shaftAtTile(int tileX, int tileY)
{
	if (s_current != UNDERGROUND) { return nullptr; }
	for (unsigned p = 0; p < MAX_PLAYERS; ++p)
	{
		for (STRUCTURE *s : gameWorld.objects.structures[p])
		{
			if (s->died != 0 || s->status != SS_BUILT || !isShaft(s->pStructureType) || layerOf(s).planet() != s_current.planet()) { continue; }
			// (11.12.) nur Schaechte, die von oben in die angezeigte Ebene fuehren
			const Layer sl = layerOf(s);
			if (!((sl.kind() == SURFACE && s_current.kind() == UNDERGROUND) || (sl.kind() == UNDERGROUND && s_current.kind() == DEEP))) { continue; }
			const StructureBounds b = getStructureBounds(s);
			if (tileX >= b.map.x && tileX < b.map.x + std::max(1, b.size.x) && tileY >= b.map.y && tileY < b.map.y + std::max(1, b.size.y)) { return s; }
		}
	}
	return nullptr;
}

bool canUseShaft(const DROID *d)
{
	const Layer l = d != nullptr ? layerOfId(d->id) : HOME;
	return d != nullptr && !d->isVtol() && !d->isTransporter() && !modoil::isCargo(d->id) && (l == SURFACE || l == UNDERGROUND);
}

void noteOrder(const DROID *d, int orderType, const Vector2i &pos)
{
	if (d == nullptr) { return; }
	if (orderType == static_cast<int>(DORDER_MOVE) && canUseShaft(d))
	{
		for (const ShaftPos &sp : s_shaftPos)
		{
			if (aiCheckAlliances(sp.player, d->player) && iHypot(pos - sp.pos) <= PORTAL_ORDER_RANGE)
			{
				s_shaftReq[d->id] = ShaftReq{sp.pos, gameTime};
				return;
			}
		}
	}
	if (!s_shaftReq.empty()) { s_shaftReq.erase(d->id); }
}

void gameTick()
{
	modrrstyle::ensureLampAvailable();   // (10.12.) Minenlampe baubar (Untergrund, nachts auch oben)
	modtrailer::tick(gameWorld);         // (10.12.) Anhaenger: unter Beschuss abgeschossen (auch ohne Untergrund)
	modburrow::tick(gameWorld);          // (11.12.) Grabepanzer: eingraben (auch ohne Untergrund), Tunnel nach unten/oben
	if (!modlayermap::worldsExist()) { return; }
	modrubble::tick(gameWorld);     // (10.12.) Abbau-Brocken: Radlader raeumen weg
	modupgrade::tick();             // (12.12.) Umbau per Klick: Bauwerke bauen sich selbst um
	modlayerdig::tick(gameWorld);   // Bohrfahrzeuge   // ohne Zusatzkarten gibt es keinen Schacht-Verkehr
	flierTick();                    // Flieger: Orbit <-> Oberflaeche

	// Schaechte einsammeln (ohne Schacht passiert nichts und nichts kostet Zeit)
	std::vector<const STRUCTURE *> shafts;
	for (int p = 0; p < MAX_PLAYERS; p++)
	{
		for (const STRUCTURE *s : gameWorld.objects.structures[p])
		{
			if (s->died == 0 && s->status == SS_BUILT && isShaft(s->pStructureType)) { shafts.push_back(s); }
		}
	}
	s_shaftPos.clear();
	for (const STRUCTURE *s : shafts) { s_shaftPos.push_back(ShaftPos{s->pos.xy(), s->player}); }
	if (shafts.empty()) { s_shaftReq.clear(); return; }

	// fertiger Schacht: im Untergrund eine kleine Kammer freilegen (MF: Aufzugskammer 10x10 Whixel, ohne Gangnetz-Anbindung; weiter nur durch Bohren)
	for (const STRUCTURE *s : shafts)
	{
		if (s_openedShafts.insert(s->id).second)
		{
			// (11.12.) ein Schacht im Untergrund fuehrt in den Tief-Untergrund; (Kachel-Viertelung: in Feinfeldern)
			const Layer sl = layerOf(s);
			const Layer below = sl.kind() == UNDERGROUND ? sl.with(DEEP) : sl.with(UNDERGROUND);
			if (sl.kind() == SURFACE || sl.kind() == UNDERGROUND) { modlayermap::openSite(below, map_coord(s->pos.x), map_coord(s->pos.y), s->player, 1 * TILE_SPLIT, 3 * TILE_SPLIT); }
		}
	}

	for (int p = 0; p < MAX_PLAYERS; p++)
	{
		for (DROID *d : gameWorld.objects.droids[p])
		{
			if (d->died != 0) { continue; }
			// Fahrbefehl zum Schacht: unterwegs (order = MOVE) oder (26.11.) schon angehalten, aber mit gemerktem Schacht-Befehl
			Vector2i target = d->order.pos;
			int reach = PORTAL_REACH;
			if (d->order.type == DORDER_MOVE)
			{
				const auto rq = s_shaftReq.find(d->id);
				if (rq != s_shaftReq.end()) { rq->second.since = gameTime; }   // unterwegs: die Frist laeuft erst ab dem Anhalten
			}
			else
			{
				const auto rq = s_shaftReq.find(d->id);
				if (rq == s_shaftReq.end() || d->order.type != DORDER_NONE) { continue; }
				if (gameTime - rq->second.since > SHAFT_REQ_MS) { s_shaftReq.erase(rq); continue; }
				target = rq->second.pos;
				reach = layerOfId(d->id) == SURFACE ? PORTAL_QUEUE_REACH : PORTAL_REACH;   // unten ist die Kammer klein - dort ohnehin nah dran
			}
			if (d->isVtol() || d->isTransporter() || modoil::isCargo(d->id) || layerOfId(d->id) == ORBIT || layerOfId(d->id) == HIGHORBIT) { continue; }   // Schaechte sind nur Oberflaeche <-> Untergrund
			const auto cool = s_cool.find(d->id);
			if (cool != s_cool.end())
			{
				if (gameTime < cool->second) { continue; }
				s_cool.erase(cool);
			}
			const Layer dl = layerOfId(d->id);
			for (const STRUCTURE *s : shafts)
			{
				if (!aiCheckAlliances(s->player, d->player) || layerOf(s).planet() != dl.planet()) { continue; }
				if (iHypot(target - s->pos.xy()) > PORTAL_ORDER_RANGE) { continue; }
				const int dist = iHypot(d->pos.xy() - s->pos.xy());
				if (dist > reach) { continue; }
				// Schacht: verbindet seine Ebene mit der darunter - an der Oberflaeche Oberflaeche <-> Untergrund, (11.12.) im Untergrund
				// Untergrund <-> Tief-Untergrund desselben Planeten
				const Layer sl = layerOf(s);
				if (sl.kind() != SURFACE && sl.kind() != UNDERGROUND) { continue; }
				const Layer below = sl.kind() == SURFACE ? sl.with(UNDERGROUND) : sl.with(DEEP);
				if (!(dl == sl) && !(dl == below)) { continue; }
				const Layer next = dl == sl ? below : sl;
				if (!exists(next)) { continue; }
				// (26.11.) aus der Warteschlange vor dem Schacht: unten erst in der Aufzugskammer am Schacht wieder auftauchen
				if (next == below && dist > 160)
				{
					const Vector2i off = d->pos.xy() - s->pos.xy();
					d->pos.x = s->pos.x + off.x * 150 / dist;
					d->pos.y = s->pos.y + off.y * 150 / dist;
				}
				s_shaftReq.erase(d->id);
				applyLayer(d, next);
				s_cool[d->id] = gameTime + PORTAL_COOLDOWN;
				orderDroid(d, DORDER_STOP, ModeImmediate);
				// Staubwolke am Schacht
				const unsigned it = gameTime - deltaGameTime / 2 + 1;
				for (int i = 0; i < 3; i++)
				{
					Vector3i sp(s->pos.x + (i - 1) * 24, s->pos.z + 40 + i * 18, s->pos.y + (1 - i) * 16);
					addEffect(&sp, EFFECT_SMOKE, SMOKE_TYPE_DRIFTING_HIGH, false, nullptr, 0, it);
				}
				// die Anzeige folgt der gewaehlten Einheit
				if (static_cast<unsigned>(d->player) == selectedPlayer && d->selected) { request(next); }
				break;
			}
		}
	}
}

void moveToLayer(DROID *d, Layer next)
{
	if (d != nullptr && exists(next)) { applyLayer(d, next); }
}

void moveToLayer(DROID *d, Kind next)
{
	if (d != nullptr) { moveToLayer(d, layerOfId(d->id).with(next)); }
}

bool canTransit(const DROID *d, Layer from, Layer to)
{
	if (d == nullptr || from == to || !exists(to) || !isFlier(d) || from == UNDERGROUND || to == UNDERGROUND) { return false; }
	const bool ship = d->getPropulsionStats()->spaceDrive;
	const bool transport = d->isFlightBasedTransporter();
	if (from.planet() != to.planet())
	{
		// (Nutzer 03.12.) zwischen den Planeten nur ueber den Hochorbit - Raumschiffe und Transporter (die ihre Fracht mitnehmen)
		return (ship || transport) && from == HIGHORBIT && to == HIGHORBIT;
	}
	if (ship) { return (from == HIGHORBIT && to == ORBIT) || (from == ORBIT && to == HIGHORBIT); }   // Raumschiffe nur im Weltraum (und zum Angriff im Orbit)
	if (to == HIGHORBIT || from == HIGHORBIT) { return transport; }   // (02.12.) der Transporter fliegt in den Hochorbit und entlaedt dort
	if (to == ORBIT && d->droidType == DROID_CYBORG_CONSTRUCT) { return false; }   // (20:59) Cyborg-Pioniere kommen nur mit der Rakete hinauf
	return true;   // Oberflaeche <-> Orbit
}

bool isFlier(const DROID *psDroid)
{
	// (18.11. 17:52) auch Transporter mit Luftantrieb steigen in den Orbit (mit ihrer Fracht)
	return psDroid != nullptr && (psDroid->getPropulsionStats()->alwaysFlying || psDroid->isVtol() || psDroid->isFlightBasedTransporter()
	                              || modcombot::canFly(psDroid));
}

void onUnloaded(const DROID *psTransporter, const DROID *psCargo)
{
	if (psTransporter != nullptr && psCargo != nullptr) { assignLayer(psCargo, layerOfId(psTransporter->id)); }
}

namespace
{
float smoothStep(float a, float b, float x)
{
	const float t = std::clamp((x - a) / (b - a), 0.f, 1.f);
	return t * t * (3.f - 2.f * t);
}
}

FlightPose transitionPose(const DROID *d, UDWORD time)
{
	FlightPose fp;
	if (d == nullptr || s_trans.empty()) { return fp; }
	const auto it = s_trans.find(d->id);
	if (it == s_trans.end()) { return fp; }
	// hinauf: in eine hoehere Art (Oberflaeche -> Orbit -> Hochorbit) oder (Hochorbit) zu einem anderen Planeten
	const bool up = it->second.to.kind() > it->second.from.kind() || it->second.to.planet() != it->second.from.planet();
	const int age = static_cast<int>(time - it->second.start);
	constexpr float HIGH = 2200.f;   // so hoch steigt er aus dem Bild (bzw. kommt von dort)
	constexpr float DEEP = 700.f;    // so tief liegt die verschwommene Untertextur unter den Inseln
	// (Antwort 18.11. 17:52 "das fast senkrechte Aufsteigen in den Orbit"): Steigflug mit ca. 75 Grad - je Hoehe ein Viertel nach vorn,
	// die Nase richtet sich gleich zu Beginn steil auf; abwaerts mit der Nase nach unten, unten wird abgefangen
	constexpr float SLOPE = 0.27f;
	constexpr float PITCH = static_cast<float>(DEG(70));
	const float sign = up ? 1.f : -1.f;
	if (layerOfId(d->id) != it->second.to)
	{
		// Phase A (alte Ebene): beschleunigt hinauf aus dem Bild bzw. hinab in die verschwommene Tiefe
		const float t = std::clamp(static_cast<float>(age) / TRANS_A_MS, 0.f, 1.f);
		const float h = (up ? HIGH : DEEP) * t * t;
		fp.up = sign * h;
		fp.forward = SLOPE * h;
		fp.pitch = static_cast<int>(sign * PITCH * smoothStep(0.f, 0.3f, t));
		return fp;
	}
	// Phase B (neue Ebene): kommt von unten (Orbit) bzw. von oben (Oberflaeche) schraeg hinter der Zielstelle heran und fliegt sich gerade
	const float t = std::clamp(static_cast<float>(age - static_cast<int>(TRANS_A_MS)) / TRANS_B_MS, 0.f, 1.f);
	const float r = (1.f - t) * (1.f - t);
	const float h = (up ? DEEP : HIGH) * r;
	fp.up = -sign * h;
	fp.forward = -SLOPE * h;
	fp.pitch = static_cast<int>(sign * PITCH * (1.f - smoothStep(0.4f, 1.f, t)));
	return fp;
}

float transitionOffset(const DROID *d, UDWORD time)
{
	return transitionPose(d, time).up;
}

void requestLayer(DROID *d, Layer target)
{
	if (d == nullptr || d->died || !modlayermap::worldsExist() || s_trans.count(d->id)) { return; }
	if (!canTransit(d, layerOfId(d->id), target)) { return; }
	s_trans[d->id] = Transition{target, gameTime, layerOfId(d->id)};
	orderDroid(d, DORDER_STOP, ModeImmediate);
}

void requestLayer(DROID *d, Kind target)
{
	if (d != nullptr) { requestLayer(d, layerOfId(d->id).with(target)); }
}

bool inTransition(const DROID *d)
{
	return d != nullptr && !s_trans.empty() && s_trans.count(d->id) != 0;
}

void sendSelectedFliers(Layer target)
{
	if (target == UNDERGROUND || selectedPlayer >= MAX_PLAYERS || !modlayermap::worldsExist()) { return; }
	for (DROID *d : gameWorld.objects.droids[selectedPlayer])
	{
		if (d->died != 0 || !d->selected || !canTransit(d, layerOfId(d->id), target)) { continue; }
		s_flyReq[d->id] = target;
	}
}

void inheritFromBuilder(const STRUCTURE *psStruct, const DROID *psBuilder)
{
	// Die Ebene des Bauwerks steht schon fest: buildStructureDir() legt es in der Karte an, die gerade aktiv ist (= die des Baumeisters,
	// weil der Bauauftrag im Schritt des Baumeisters ausgefuehrt wird) und merkt sich die Ebene; hier ist nichts mehr zu tun.
	(void)psStruct;
	(void)psBuilder;
}

void forget(uint32_t id)
{
	s_trans.erase(id);
	s_shaftReq.erase(id);
	if (s_layerOf.empty() && s_cool.empty()) { return; }
	s_layerOf.erase(id);
	s_cool.erase(id);
}

void onUnderAttack(const BASE_OBJECT *victim)
{
	// reine Anzeige (Meldung + Ton), veraendert den Spielablauf nicht: nur fuer eigene Objekte, die gerade in einer anderen Ebene als der angezeigten liegen
	if (victim == nullptr || s_layerOf.empty() || victim->player != static_cast<int>(selectedPlayer)) { return; }
	const Layer l = layerOf(victim);
	if (l == s_current) { return; }
	static unsigned s_lastWarn[MAX_LAYERS] = {};
	const unsigned now = realTime;
	unsigned &last = s_lastWarn[l.index()];
	if (last != 0 && now >= last && now - last < 8000) { return; }
	last = now;
	addConsoleMessage((std::string("Under attack: ") + displayName(l)).c_str(), DEFAULT_JUSTIFY, SYSTEM_MESSAGE);
	audio_QueueTrack(victim->type == OBJ_STRUCTURE ? ID_SOUND_STRUCTURE_UNDER_ATTACK : ID_SOUND_UNIT_UNDER_ATTACK);
}

namespace
{
std::vector<int64_t> s_loadObjs;   // (17.11.) aus dem Spielstand: id, Ebene, id, Ebene, ...
std::vector<int> s_loadDrills;
bool s_loadPending = false;
}

void saveState(std::vector<int64_t> &objs, std::vector<int> &drills)
{
	objs.clear();
	std::vector<std::pair<uint32_t, Layer>> v(s_layerOf.begin(), s_layerOf.end());
	std::sort(v.begin(), v.end(), [](const std::pair<uint32_t, Layer> &a, const std::pair<uint32_t, Layer> &b) { return a.first < b.first; });
	objs.push_back(-1); objs.push_back(KINDS);   // (11.12.) Kennung: Ebenen-Nummern mit KINDS Arten je Planet (aeltere Spielstaende: 4)
	for (const auto &e : v) { objs.push_back(e.first); objs.push_back(static_cast<int64_t>(e.second.index())); }
	drills = modlayermap::drillLog();
}

/// (11.12.) Ebenen-Nummer aus dem Spielstand: aeltere Staende zaehlten 4 Arten je Planet
int kindsOf(const std::vector<int64_t> &objs)
{
	return (objs.size() >= 2 && objs[0] == -1) ? static_cast<int>(objs[1]) : OLD_KINDS;
}
Layer decodeLayer(int64_t v, int kinds)
{
	if (kinds == KINDS || kinds <= 0) { return Layer::fromIndex(static_cast<int>(v)); }
	const int iv = static_cast<int>(std::max<int64_t>(0, v));
	return Layer::of(std::clamp(iv / kinds, 0, MAX_PLANETS - 1), static_cast<Kind>(iv % kinds));
}

void preloadObjectLayers(const std::vector<int64_t> &objs)
{
	s_preload.clear();
	const int kinds = kindsOf(objs);
	for (size_t i = 0; i + 1 < objs.size(); i += 2)
	{
		if (objs[i] == -1) { continue; }
		const Layer l = decodeLayer(objs[i + 1], kinds);
		if (l != HOME) { s_preload[static_cast<uint32_t>(objs[i])] = l; }
	}
}

bool loadElsewhere(uint32_t id)
{
	return !s_preload.empty() && s_preload.count(id) != 0;
}

void loadState(const std::vector<int64_t> &objs, const std::vector<int> &drills)
{
	s_loadObjs = objs;
	s_loadDrills = drills;
	s_loadPending = !objs.empty() || !drills.empty();
}

void applyLoadedState()
{
	if (!s_loadPending || !modlayermap::worldsExist()) { return; }
	s_loadPending = false;
	for (size_t i = 0; i + 3 < s_loadDrills.size(); i += 4)
	{
		const int code = s_loadDrills[i + 2];   // (03.12.) Spieler + 1000 x Planet, (11.12.) + 100000 im Tief-Untergrund
		const int planet = (code % 100000) / 1000;
		const Kind k = (code / 100000) % 10 == 1 ? DEEP : UNDERGROUND;
		modlayermap::drillTile(Layer::of(std::clamp(planet, 0, MAX_PLANETS - 1), k), s_loadDrills[i], s_loadDrills[i + 1], code % 1000, s_loadDrills[i + 3]);
	}
	size_t moved = 0;
	const int kinds = kindsOf(s_loadObjs);
	for (size_t i = 0; i + 1 < s_loadObjs.size(); i += 2)
	{
		if (s_loadObjs[i] == -1) { continue; }
		const uint32_t id = static_cast<uint32_t>(s_loadObjs[i]);
		const Layer ll = decodeLayer(s_loadObjs[i + 1], kinds);
		const int l = ll.index();
		if (ll == HOME || !exists(ll)) { continue; }
		bool done = false;
		for (int p = 0; p < MAX_PLAYERS && !done; p++)
		{
			for (DROID *d : gameWorld.objects.droids[p])
			{
				if (d->id == id && !d->died) { applyLayer(d, ll); done = true; break; }
			}
			if (done) { break; }
			for (STRUCTURE *s : gameWorld.objects.structures[p])
			{
				if (s->id == id && !s->died) { modMoveStructureToLayerMap(s, l); done = true; break; }
			}
		}
		if (!done)
		{
			for (FEATURE *f : gameWorld.objects.features[0])
			{
				if (f->id == id && !f->died) { modMoveFeatureToLayerMap(f, ll); done = true; break; }
			}
		}
		moved += done ? 1 : 0;
	}
	debug(LOG_INFO, "MOD Ebenen aus dem Spielstand: %zu Objekte, %zu gebohrte Felder", moved, s_loadDrills.size() / 4);
	s_preload.clear();
	s_loadObjs.clear();
	s_loadDrills.clear();
}

void resetState()
{
	modlayerdig::reset();
	modburrow::reset();   // (11.12.)
	s_layerOf.clear();
	s_cool.clear();
	s_flyReq.clear();
	s_trans.clear();
	s_openedShafts.clear();
	s_shaftReq.clear();
	s_shaftPos.clear();
	s_loadObjs.clear(); s_loadDrills.clear(); s_loadPending = false;   // (17.11.) Spielstand
	modlayermap::reset();
	modspacemap::reset();   // MOD: Hochorbit (Erkennung, Asteroiden)
	s_current = s_target = HOME;
	s_busy = false;
	pie_SetFogSuppressed(false);
}

void shutdown()
{
	resetState();
	if (s_screen)
	{
		widgRemoveOverlayScreen(s_screen);
		s_screen = nullptr;
	}
	s_root = nullptr;
	s_buttons.clear();
	s_planetButtons.clear();
	s_current = s_target = HOME;
	s_busy = false;
}

}
