/*
	This file is part of Warzone 2100.
	Copyright (C) 2026  Warzone 2100 Project (https://github.com/Warzone2100)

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
/** @file
 *  Full screen host for the research tree canvas. See researchtreescreen.h.
 */

#include "researchtreescreen.h"

#include "lib/framework/frame.h"
#include "lib/framework/input.h"
#include "lib/widget/widgbase.h"
#include "lib/widget/form.h"
#include "lib/ivis_opengl/pieblitfunc.h"
#include "lib/ivis_opengl/piepalette.h"

#include "../researchtree/modresearchview.h"
#include "../hci.h"
#include "../intdisplay.h"
#include "../multiplay.h"
#include "../keybind.h"
#include "lib/netplay/netplay.h"
#include "lib/gamelib/gtime.h"
#include "../loop.h"
#include "../activity.h"
#include "../display.h"		// for gInputManager
#include "../input/context.h"
#include "../intimage.h"
#include "../spectatorwidgets.h"
#include "lib/widget/button.h"

#include <algorithm>

// Weak, so leaving a game tears the canvas down with the widget system rather than
// holding its cached label textures past graphics shutdown
static std::weak_ptr<W_SCREEN> researchTreeOverlay;
static std::weak_ptr<WzModResearchView> modResearchView;   // MOD: Forschungsbaum im Flotten-Stil

// Dims whatever is behind, swallows the click that lands on the backdrop, and
// watches for the key that closes the whole thing
class WzResearchTreeRootForm : public W_CLICKFORM
{
public:
	static std::shared_ptr<WzResearchTreeRootForm> make()
	{
		class make_shared_enabler : public WzResearchTreeRootForm {};
		auto form = std::make_shared<make_shared_enabler>();
		// Taken again whenever the screen changes size. A resize walks the tree calling
		// each widget's own callback, and one without a callback keeps the size it was made
		// at. Nothing looks wrong, a form not clipping what it holds, so the tree goes on
		// being drawn at the new size while a click on it is tested against this and misses.
		form->setCalcLayout([](WIDGET *widget) {
			widget->setGeometry(0, 0, screenWidth, screenHeight);
		});
		return form;
	}

	void display(int xOffset, int yOffset) override
	{
		const int x0 = xOffset + x();
		const int y0 = yOffset + y();
		pie_UniTransBoxFill(static_cast<float>(x0), static_cast<float>(y0),
		                    static_cast<float>(x0 + width()), static_cast<float>(y0 + height()),
		                    pal_RGBA(0, 0, 0, 170));
	}

	void setModView(const std::shared_ptr<WzModResearchView>& view) { m_modView = view; }

	void run(W_CONTEXT *) override
	{
		if (keyPressed(KEY_ESC))
		{
			// One press gives up one thing, so thinking better of a search or a traced path
			// does not also shut the view
			auto modView = m_modView.lock();
			const bool closing = modView == nullptr || !modView->backOut();
			if (closing)
			{
				closeResearchTreeScreen();
			}
			// Clear the input only once this key has been dealt with. Overlays run top-down,
			// so anything registered beneath would otherwise act on the same press, and
			// clearing unconditionally would take the other keys from the mappings, which
			// run later in the frame.
			inputLoseFocus();
			if (closing)
			{
				return;
			}
		}

	}

	void geometryChanged() override
	{
		for (auto& child : children())
		{
			child->callCalcLayout();
		}
	}

private:
	std::weak_ptr<WzModResearchView> m_modView;
};

bool researchTreeScreenIsUp()
{
	return researchTreeOverlay.lock() != nullptr;
}

// The campaign is one player's to take at their own pace, and the other screens it
// offers stop the clock while up. Skirmish and multiplayer carry on.
static bool researchTreePauses()
{
	return ActivityManager::instance().getCurrentGameMode() == ActivitySink::GameMode::CAMPAIGN
		&& !runningMultiplayer();
}

// Only ever undone by whoever did it. The in-game options screen may already have
// stopped the clock before this one opened, and restarting it on the way out would
// leave that screen up over a running game. Same two flags it keeps, for that reason.
static bool treeStoppedGameTime = false;
static bool treeSetPauseStates = false;

static void pauseForResearchTree()
{
	if (!researchTreePauses())
	{
		return;
	}
	if (!gameTimeIsStopped())
	{
		gameTimeStop();
		treeStoppedGameTime = true;
	}
	if (!gamePaused())
	{
		setGamePauseStatus(true);
		setConsolePause(true);
		setScriptPause(true);
		setAudioPause(true);
		setScrollPause(true);
		treeSetPauseStates = true;
	}
}

static void unpauseAfterResearchTree()
{
	if (treeStoppedGameTime)
	{
		if (gameTimeIsStopped())
		{
			gameTimeStart();
		}
		treeStoppedGameTime = false;
	}
	if (treeSetPauseStates)
	{
		setGamePauseStatus(false);
		setConsolePause(false);
		setScriptPause(false);
		setAudioPause(false);
		setScrollPause(false);
		treeSetPauseStates = false;
	}
}

void closeResearchTreeScreen()
{
	if (auto screen = researchTreeOverlay.lock())
	{
		widgRemoveOverlayScreen(screen);
		// The view is the only thing the tree's keys are for, and everything else was
		// switched off for it
		gInputManager.contexts().popState();
	}
	researchTreeOverlay.reset();
	modResearchView.reset();
	unpauseAfterResearchTree();
}

void researchTreeScreenBack()
{
	auto modView = modResearchView.lock();
	if (modView == nullptr || !modView->backOut())
	{
		closeResearchTreeScreen();
	}
}

void researchTreeScreenFocusSearch()
{
	if (auto modView = modResearchView.lock())
	{
		modView->focusSearch();
	}
}

bool toggleResearchTreeScreen()
{
	if (researchTreeScreenIsUp())
	{
		closeResearchTreeScreen();
		return false;
	}
	const bool watching = (selectedPlayer >= MAX_PLAYERS)
		|| (bMultiPlayer && selectedPlayer < NetPlay.players.size() && NetPlay.players[selectedPlayer].isSpectator);
	// The interface is switched off, so a screen opened here would take the keys without
	// ever being drawn, including the one that switches it back on
	if (!getWidgetsStatus())
	{
		return false;
	}

	ResearchTreeContext context;
	context.source = ResearchTreeContext::Source::LivePlayerState;
	context.viewer = selectedPlayer;
	context.player = selectedPlayer;
	if (selectedPlayer >= MAX_PLAYERS)
	{
		// Someone holding a spectator slot has no seat of their own, so the view opens
		// on the first seat they may read and the switcher offers the rest
		const auto seats = researchPerspectivesFor(selectedPlayer);
		const auto seat = std::find_if(seats.begin(), seats.end(), [](const ResearchPerspective& p) {
			return p.kind == ResearchPerspective::Kind::Seat && p.player < MAX_PLAYERS;
		});
		if (seat == seats.end())
		{
			return false;	// nothing to look at
		}
		context.player = seat->player;
	}
	// Only a seat still being played can be acted on.
	// A finished game, a teammate's view and an eliminated player's own tree are for reading.
	context.allowAssignment = !watching;
	// The spectator widgets are an overlay of their own, so this must be placed on top
	showResearchTreeScreen(context, watching ? specOverlayScreen() : nullptr);
	return true;
}

void showResearchTreeScreen(const ResearchTreeContext& context, const std::shared_ptr<W_SCREEN>& aboveScreen)
{
	closeResearchTreeScreen();

	auto screen = W_SCREEN::make();
	researchTreeOverlay = screen;
	auto root = WzResearchTreeRootForm::make();
	screen->psForm->attach(root);

	// MOD (01.12.): Forschungsbaum im Flotten-Stil (Entwurf "Forschung") statt der Punkt-Grafik
	auto view = WzModResearchView::make(context);
	root->attach(view);
	root->setModView(view);
	modResearchView = view;
	pauseForResearchTree();

	// A full screen view over the game has no business letting the game act on the same
	// keys, so nothing but the tree's own bindings stay live
	gInputManager.contexts().pushState();
	gInputManager.contexts().makeAllInactive();
	gInputManager.contexts().set(InputContext::RESEARCH_TREE, InputContext::State::PRIORITIZED);
	view->setCalcLayout([](WIDGET *widget) {
		const int inset = 12;
		widget->setGeometry(inset, inset, screenWidth - inset * 2, screenHeight - inset * 2);
	});

	widgRegisterOverlayScreenOnTopOfScreen(screen, aboveScreen ? aboveScreen : psWScreen);
}

