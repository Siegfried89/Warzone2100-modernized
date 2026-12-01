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
 *  Research graph model (topics, prerequisites, states) for the research tree
 *
 *  Nothing here should depend on lib/widget - one model serves any number of views
 */

#ifndef __INCLUDED_SRC_RESEARCHTREE_RESEARCHGRAPH_H__
#define __INCLUDED_SRC_RESEARCHTREE_RESEARCHGRAPH_H__

#include "lib/framework/frame.h"
#include "lib/framework/vector.h"
#include "lib/framework/wzstring.h"
#include "lib/ivis_opengl/piepalette.h"

#include <cstdint>
#include <unordered_map>
#include <vector>

#include <nonstd/optional.hpp>
using nonstd::optional;
using nonstd::nullopt;

// Notes:
// - Node topology is identical under every source and only NodeState differs, so one model can serve a live game and a finished one.

struct ResearchTreeContext
{
	enum class Source : uint8_t
	{
		LivePlayerState,	// asPlayerResList (for a game in progress)
		GameLog,		// GameStoryLogger's research log (for a finished game)
	};

	Source source = Source::LivePlayerState;
	uint32_t player = 0;	// whose tree is drawn
	uint32_t viewer = 0;	// who is viewing it
	// Seats whose research is read together (as one set).
	// `player` is the seat the reading speaks for, which is the viewer's own where they hold
	// one, so a topic the team holds and the viewer does not can still be identified. For a
	// spectator, it is the first member instead.
	std::vector<uint32_t> aggregate;
	bool allowAssignment = false;	// starting research from the view needs a live game
};

// Which topics a context may show (campaign may lock / hide topics until discovered or revealed by script).
// Returns: Empty vector for no restrictions, otherwise a vector<bool> indexed by research index
std::vector<bool> researchVisibleTo(const ResearchTreeContext& context);

// Which topics a context may say anything about: their name, cost and effect.
// A campaign may show the *shape* of what the player has not found but may still not name it.
// Returns: Empty vector for no restrictions, otherwise a vector<bool> indexed by research index
std::vector<bool> researchKnownTo(const ResearchTreeContext& context);

enum class TeamViewScope : uint8_t
{
	None,				// nothing at all
	CurrentSubjectOnly,		// what they are researching right now
	Full				// the whole tree from their seat
};
TeamViewScope teamViewScopeFor(uint32_t viewer, uint32_t target);

struct ResearchPerspective
{
	// A seat reads one player's research. A team reads every team-member's at once, which only
	// says anything where the mode does not share research - where it does, a team's set is
	// any member's set.
	enum class Kind : uint8_t { Seat, Team };

	Kind kind = Kind::Seat;
	uint32_t player = 0; // the player, or the viewer when on the same team (used to identify what "you" have vs the rest of the team)
	std::vector<uint32_t> members; // team only
	WzString title;
	PIELIGHT color;
	uint8_t depth = 0; // a member of a team listed under it, for the switcher
};
std::vector<ResearchPerspective> researchPerspectivesFor(uint32_t viewer);

enum class NodeKind : uint8_t
{
	Topic,		// a single research topic
	Track,		// a collapsed progression of topics
};

// Color bands, one per tech category
static constexpr uint8_t LANE_COUNT = 9;
uint8_t laneOfResearchIcon(UDWORD iconID);

enum class NodeState : uint8_t
{
	Researched,
	InProgress,	// a facility is working on it (counting pending netcode state)
	Available,	// can be started right now
	Reachable,	// every prerequisite is itself researched or reachable
	Locked,		// prerequisites exist but the chain is blocked
	Disabled,	// switched off for this game (ex. VTOL topics in a no-VTOL match)
};

struct GraphNode
{
	NodeKind kind = NodeKind::Topic;
	uint16_t primaryResearchIndex = 0;	// index into asResearch
	std::vector<uint16_t> members;		// Track: the chain in progression order. Topic: {primary}
	uint16_t completedMembers = 0;		// how much of a Track is done, for the progress pips
	uint16_t iconID = 0;
	uint16_t subGroupIconID = 0;
	uint8_t laneIndex = 0;			// tech-category band, 0 .. LANE_COUNT - 1
	NodeState state = NodeState::Locked;
};

// One node per topic of asResearch, with its prerequisites
class ResearchGraph
{
public:
	static ResearchGraph build(const ResearchTreeContext& context);

	// Recompute node states without touching topology or layout
	void refreshState(const ResearchTreeContext& context);

	const std::vector<GraphNode>& nodes() const { return m_nodes; }

private:
	std::vector<GraphNode> m_nodes;
	std::vector<std::vector<uint32_t>> m_reverse;	// node -> nodes it depends on
	std::unordered_map<uint16_t, uint32_t> m_researchToNode;
};

#endif // __INCLUDED_SRC_RESEARCHTREE_RESEARCHGRAPH_H__
