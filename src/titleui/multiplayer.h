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
/** \file
 *  Multiplayer Options Title UI. Used for skirmish, challenge and online skirmish options UIs.
 */

#ifndef __INCLUDED_SRC_TITLEUI_MULTIPLAYER_H__
#define __INCLUDED_SRC_TITLEUI_MULTIPLAYER_H__

#include "../wrappers.h"
#include "titleui.h"

#include <nonstd/optional.hpp>
using nonstd::optional;
using nonstd::nullopt;

class WzMultiplayerOptionsTitleUI : public WzTitleUI
{
public:
	WzMultiplayerOptionsTitleUI(std::shared_ptr<WzTitleUI> parent);
	virtual ~WzMultiplayerOptionsTitleUI();
	virtual void start() override;
	virtual TITLECODE run() override;
	virtual void render() override;

	void openMapChooser();
	void modCancel();
	bool modStartHost() { return startHost(); }   ///< MOD (01.12.): Zurueck aus dem Gefechts-Menue im Flotten-Stil

	void screenSizeDidChange(unsigned int oldWidth, unsigned int oldHeight, unsigned int newWidth, unsigned int newHeight) override;

	void updateGameOptions();

	std::shared_ptr<WzTitleUI> getParentTitleUI();

private:
	/**
	 * Starts hosting. Used as an action for "Host Game" button. Another place where this is used is for
	 * activating the host immediately when entering the multiplayer menu with a challenge active.
	 */
	bool startHost();

	void processMultiopWidgets(UDWORD button);


	std::shared_ptr<WzTitleUI> parent;
	bool performedFirstStart = false;
};

#endif
