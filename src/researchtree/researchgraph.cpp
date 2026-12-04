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
 *  Research graph model
 */

#include "researchgraph.h"
#include "../modcqunits.h"

#include "../activity.h"

#include "../research.h"
#include "../researchdef.h"
#include "../gamehistorylogger.h"
#include "../campaigninfo.h"
#include "../ai.h"
#include "../multiplay.h"
#include "../component.h"
#include "researchassign.h"
#include "../modinfo.h"

#include <algorithm>
#include <map>
#include <set>
#include <tuple>
#include <unordered_set>

// ---------------------------------------------------------------------------
// MARK: - State sourcing
// ---------------------------------------------------------------------------

static uint32_t g_displayedPlayers = 0;
static_assert(MAX_PLAYERS <= 32, "one bit per player");

static inline void noteResearchDisplayedPlayer(uint32_t player)
{
	if (player < MAX_PLAYERS)
	{
		g_displayedPlayers |= (static_cast<uint32_t>(1) << player);
	}
}

uint32_t researchDisplayedPlayersMask()
{
	return g_displayedPlayers;
}

void clearResearchDisplayedPlayers()
{
	g_displayedPlayers = 0;
}

static std::unordered_set<uint16_t> completedFromGameLog(uint32_t player)
{
	std::unordered_set<uint16_t> completed;
	for (const auto& event : GameStoryLogger::instance().getResearchLog())
	{
		if (event.player < 0 || static_cast<uint32_t>(event.player) != player)
		{
			continue;
		}
		const RESEARCH *psResearch = getResearch(event.researchId.toUtf8().c_str());
		if (psResearch != nullptr)
		{
			completed.insert(static_cast<uint16_t>(psResearch->index));
		}
	}
	return completed;
}

static std::vector<bool> researchDiscoveredBy(const ResearchTreeContext& context)
{
	if (context.source != ResearchTreeContext::Source::LivePlayerState
	    || ActivityManager::instance().getCurrentGameMode() != ActivitySink::GameMode::CAMPAIGN
	    || context.player >= MAX_PLAYERS)
	{
		return std::vector<bool>();
	}
	std::vector<bool> discovered(asResearch.size(), false);
	for (size_t i = 0; i < asResearch.size(); ++i)
	{
		discovered[i] = researchDiscovered(i, context.player);
	}
	return discovered;
}

std::vector<bool> researchVisibleTo(const ResearchTreeContext& context)
{
	// A campaign declaring "greyed" wants its shape to be part of the game,
	// so everything is placed (even if details are not shown).
	if (getCampaignResearchTreeVisibility() != WzResearchTreeVisibility::Hidden)
	{
		return std::vector<bool>();
	}
	return researchDiscoveredBy(context);
}

std::vector<bool> researchKnownTo(const ResearchTreeContext& context)
{
	return researchDiscoveredBy(context);
}

TeamViewScope teamViewScopeFor(uint32_t viewer, uint32_t target)
{
	if (target >= MAX_PLAYERS)
	{
		return TeamViewScope::None;
	}
	if (viewer >= MAX_PLAYERS || (bMultiPlayer && NetPlay.players[viewer].isSpectator))
	{
		return TeamViewScope::Full;
	}
	if (viewer == target)
	{
		return TeamViewScope::Full;
	}
	if (!bMultiPlayer || game.alliance == NO_ALLIANCES || !aiCheckAlliances(viewer, target))
	{
		return TeamViewScope::None;
	}
	return alliancesFixed(game.alliance) ? TeamViewScope::Full : TeamViewScope::CurrentSubjectOnly;
}

uint32_t researchDisplayAllowedMask(uint32_t viewer)
{
	uint32_t allowed = 0;
	for (uint32_t target = 0; target < MAX_PLAYERS; ++target)
	{
		if (teamViewScopeFor(viewer, target) == TeamViewScope::Full)
		{
			allowed |= (static_cast<uint32_t>(1) << target);
		}
	}
	return allowed;
}

struct VisibleSeat
{
	uint32_t player;
	int32_t team;
};

static std::vector<VisibleSeat> visibleSeatsFor(uint32_t viewer)
{
	std::vector<VisibleSeat> seats;
	for (uint32_t player = 0; player < MAX_PLAYERS; ++player)
	{
		if (player >= game.maxPlayers || (!isHumanPlayer(player) && NetPlay.players[player].ai < 0))
		{
			continue;
		}
		if (NetPlay.players[player].isSpectator || teamViewScopeFor(viewer, player) != TeamViewScope::Full)
		{
			continue;
		}
		seats.push_back({player, NetPlay.players[player].team});
	}
	return seats;
}

static ResearchPerspective seatPerspective(uint32_t player, uint8_t depth)
{
	ResearchPerspective seat;
	seat.player = player;
	seat.title = WzString::fromUtf8(getPlayerName(player));
	seat.color = pal_GetTeamColour(getPlayerColour(player));
	seat.depth = depth;
	return seat;
}

static ResearchPerspective teamPerspective(const std::vector<uint32_t>& members, uint32_t anchor,
                                           optional<size_t> letterIndex)
{
	ResearchPerspective team;
	team.kind = ResearchPerspective::Kind::Team;
	team.player = anchor;
	team.members = members;
	if (letterIndex.has_value())
	{
		const std::string letter(1, static_cast<char>('A' + (*letterIndex % 26)));
		team.title = WzString::fromUtf8(astringf(_("Team %s"), letter.c_str()));
	}
	else
	{
		team.title = WzString::fromUtf8(_("Team"));
	}
	team.color = WZCOL_TEXT_BRIGHT;
	return team;
}

std::vector<ResearchPerspective> researchPerspectivesFor(uint32_t viewer)
{
	const bool watching = viewer >= MAX_PLAYERS || (bMultiPlayer && NetPlay.players[viewer].isSpectator);
	const bool shared = bMultiPlayer && alliancesSharedResearch(game.alliance);
	const bool teamsAreFixed = bMultiPlayer && game.alliance != NO_ALLIANCES && alliancesFixed(game.alliance);

	const std::vector<VisibleSeat> visible = visibleSeatsFor(viewer);
	std::map<int32_t, std::vector<uint32_t>> byTeam;
	for (const auto& seat : visible)
	{
		byTeam[seat.team].push_back(seat.player);
	}

	std::vector<ResearchPerspective> offered;
	if (watching)
	{
		const bool offerTeams = teamsAreFixed && byTeam.size() > 1;
		const bool offerSeats = !teamsAreFixed || !shared;
		size_t letter = 0;
		for (const auto& team : byTeam)
		{
			if (offerTeams)
			{
				offered.push_back(teamPerspective(team.second, team.second.front(), letter));
			}
			if (offerSeats)
			{
				for (const auto player : team.second)
				{
					offered.push_back(seatPerspective(player, offerTeams ? 1 : 0));
				}
			}
			++letter;
		}
		return (offered.size() < 2) ? std::vector<ResearchPerspective>() : offered;
	}

	// A player reads their own team (where research is shared, there's only one perspective)
	std::vector<uint32_t> own;
	for (const auto& seat : visible)
	{
		if (seat.player == viewer || !shared)
		{
			own.push_back(seat.player);
		}
	}
	if (own.size() < 2)
	{
		return std::vector<ResearchPerspective>();
	}
	// The viewer leads their teammates
	const auto self = std::find(own.begin(), own.end(), viewer);
	if (self != own.end())
	{
		std::rotate(own.begin(), self, self + 1);
	}
	offered.push_back(teamPerspective(own, viewer, nullopt));
	for (const auto player : own)
	{
		offered.push_back(seatPerspective(player, 1));
	}
	return offered;
}

// The state of one topic over a whole team: held by somebody, held by nobody (but reachable), or not in this match at all
static NodeState aggregateStateOf(uint16_t researchIndex, const ResearchTreeContext& context)
{
	bool anyEnabled = false;
	size_t counted = 0;
	for (const auto member : context.aggregate)
	{
		if (member >= MAX_PLAYERS || researchIndex >= asPlayerResList[member].size())
		{
			continue;
		}
		noteResearchDisplayedPlayer(member);
		++counted;
		const PLAYER_RESEARCH *psPlayerRes = &asPlayerResList[member][researchIndex];
		if (IsResearchCompleted(psPlayerRes))
		{
			return NodeState::Researched;
		}
		anyEnabled = anyEnabled || !IsResearchDisabled(psPlayerRes);
	}
	if (counted > 0 && !anyEnabled)
	{
		return NodeState::Disabled;
	}
	// Nobody holds it - reachable rather than locked, so the topic still shows its category
	return NodeState::Reachable;
}

// The state of one topic, before Reachable is propagated over the graph
static NodeState directStateOf(uint16_t researchIndex, const ResearchTreeContext& context, const std::unordered_set<uint16_t>& logCompleted)
{
	if (context.source == ResearchTreeContext::Source::GameLog)
	{
		if (logCompleted.count(researchIndex) > 0)
		{
			return NodeState::Researched;
		}
		// Start-of-game research isn't in the log, so check the live list as well
		if (context.player < MAX_PLAYERS && researchIndex < asPlayerResList[context.player].size()
		    && IsResearchCompleted(&asPlayerResList[context.player][researchIndex]))
		{
			return NodeState::Researched;
		}
		// Nothing is in flight and nothing is left to start, so the rest is simply not researched
		return NodeState::Locked;
	}

	if (!context.aggregate.empty())
	{
		return aggregateStateOf(researchIndex, context);
	}

	ASSERT_OR_RETURN(NodeState::Locked, context.player < MAX_PLAYERS, "Invalid player %" PRIu32, context.player);
	noteResearchDisplayedPlayer(context.player);
	const auto& playerList = asPlayerResList[context.player];
	ASSERT_OR_RETURN(NodeState::Locked, researchIndex < playerList.size(), "Research index %u out of range", researchIndex);
	const PLAYER_RESEARCH *psPlayerRes = &playerList[researchIndex];

	if (IsResearchCompleted(psPlayerRes))
	{
		return NodeState::Researched;
	}
	if (IsResearchDisabled(psPlayerRes))
	{
		return NodeState::Disabled;
	}
	// Pending states - so the view reacts to a click before the netcode round-trip
	if (IsResearchStartedPending(psPlayerRes) && !IsResearchCancelledPending(psPlayerRes))
	{
		return NodeState::InProgress;
	}
	// MOD (04.12.): im Feldzug sind die Themen auf den Forschungsplaetzen der Karte "in Arbeit"
	if (modcqunits::researchMode() && modcqunits::inSlot(asResearch[researchIndex].id.toUtf8()))
	{
		return NodeState::InProgress;
	}
	if (researchAvailable(researchIndex, context.player, ModeQueue))
	{
		return NodeState::Available;
	}
	return NodeState::Locked;
}

// ---------------------------------------------------------------------------
// MARK: - Lanes
// ---------------------------------------------------------------------------

// Fixed band per tech category
uint8_t laneOfResearchIcon(UDWORD iconID)
{
	switch (mapIconToRID(iconID))
	{
	case RID_DROIDTECH:
	case RID_HOVERCRAFT:
	case RID_TRACKS:		return 0;
	case RID_WEAPONTECH:
	case RID_ROCKET:
	case RID_CANNON:		return 1;
	case RID_COMPUTERTECH:		return 2;
	case RID_POWERTECH:		return 3;
	case RID_SYSTEMTECH:
	case RID_ECM:			return 4;
	case RID_STRUCTURETECH:		return 5;
	case RID_CYBORGTECH:		return 6;
	case RID_DEFENCE:
	case RID_PLASCRETE:		return 7;
	default:			return 8;
	}
}

// ---------------------------------------------------------------------------
// MARK: - Build
// ---------------------------------------------------------------------------

ResearchGraph ResearchGraph::build(const ResearchTreeContext& context)
{
	ResearchGraph graph;
	const size_t topicCount = asResearch.size();

	graph.m_nodes.reserve(topicCount);
	graph.m_researchToNode.reserve(topicCount);

	// One node per topic.
	// The member list holds just that topic, a Track node covering a progression using the same field.
	for (size_t i = 0; i < topicCount; ++i)
	{
		const RESEARCH& research = asResearch[i];
		GraphNode node;
		node.kind = NodeKind::Topic;
		node.primaryResearchIndex = static_cast<uint16_t>(i);
		node.members.push_back(static_cast<uint16_t>(i));
		node.iconID = research.iconID;
		node.subGroupIconID = research.subGroup;
		node.laneIndex = laneOfResearchIcon(research.iconID);
		graph.m_researchToNode[static_cast<uint16_t>(i)] = static_cast<uint32_t>(graph.m_nodes.size());
		graph.m_nodes.push_back(std::move(node));
	}

	graph.m_reverse.resize(graph.m_nodes.size());

	// Prerequisites of each node, without self-edges or duplicates
	std::set<std::pair<uint32_t, uint32_t>> seen;
	for (size_t i = 0; i < topicCount; ++i)
	{
		const uint32_t to = graph.m_researchToNode[static_cast<uint16_t>(i)];
		for (const auto prereqIndex : asResearch[i].pPRList)
		{
			const auto it = graph.m_researchToNode.find(prereqIndex);
			if (it == graph.m_researchToNode.end())
			{
				continue;
			}
			const uint32_t from = it->second;
			if (from == to || !seen.insert({from, to}).second)
			{
				continue;
			}

			graph.m_reverse[to].push_back(from);
		}
	}

	graph.refreshState(context);
	return graph;
}

void ResearchGraph::refreshState(const ResearchTreeContext& context)
{
	std::unordered_set<uint16_t> logCompleted;
	if (context.source == ResearchTreeContext::Source::GameLog)
	{
		logCompleted = completedFromGameLog(context.player);
	}

	for (auto& node : m_nodes)
	{
		node.state = directStateOf(node.primaryResearchIndex, context, logCompleted);
		node.completedMembers = (node.state == NodeState::Researched) ? 1 : 0;
	}

	// Promote Locked to Reachable where every prerequisite is researched or reachable,
	// so the view separates "further along this line" from "dead end".
	// Iterated to a fixed point, since node order is not guaranteed to be topological.
	bool changed = true;
	while (changed)
	{
		changed = false;
		for (size_t n = 0; n < m_nodes.size(); ++n)
		{
			if (m_nodes[n].state != NodeState::Locked)
			{
				continue;
			}
			bool allSatisfied = true;
			for (const auto prereq : m_reverse[n])
			{
				const NodeState prereqState = m_nodes[prereq].state;
				if (prereqState != NodeState::Researched && prereqState != NodeState::Reachable
				    && prereqState != NodeState::Available && prereqState != NodeState::InProgress)
				{
					allSatisfied = false;
					break;
				}
			}
			if (allSatisfied)
			{
				m_nodes[n].state = NodeState::Reachable;
				changed = true;
			}
		}
	}
}

