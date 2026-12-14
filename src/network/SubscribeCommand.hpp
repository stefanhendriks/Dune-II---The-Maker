/**
 * @file SubscribeCommand.hpp
 *
 * Dune 2 - The Maker
 *
 * @author Stefan Hendriks & the D2TM Team
 * @www http://www.dune2themaker.com
 * @copyright Copyright (c) 2002 - 2026 Stefan Hendriks and contributors
 * @license This software is released under the MIT License. See LICENSE.md.
 *
 * Note: Dune 2 is a trademark of Westwood Studios/Electronic Arts.
 *
 * This is a non-commercial educational project.
 */

#pragma once

#include "network/CommandTable.hpp"
#include "network/LogStream.hpp"

#include <functional>
#include <memory>

// What SUBSCRIBE needs from the game. The functions run on the game thread.
struct SubscribeAccess {
    std::shared_ptr<LogBroadcaster> positions; // the lines of the POSITIONS topic are published here
    std::size_t maxQueuedLines = 20;           // per client, the oldest lines are dropped beyond this
    std::function<bool()> isPlaying;           // SUBSCRIBE only works while a game is being played
    std::function<int()> mapWidth;             // of the map with its border, so a client can turn a cell into x and y
    std::function<int()> mapHeight;
    // the broadcaster of the BRAIN topic of a player: null when there is no such player or its brain has no rules
    std::function<std::shared_ptr<LogBroadcaster>(int player)> brain;
};

// SUBSCRIBE POSITIONS: the connection stays open. The answer is the line
//   OK SUBSCRIBE POSITIONS version=1 width=<w> height=<h>
// and after it comes a "POS ..." line (see PositionsMessage.hpp: one frame per line) every 100 ms. The client's own lines are ignored from
// then on. SUBSCRIBE BRAIN <player> works the same way: the answer is
//   OK SUBSCRIBE BRAIN version=1
// and after it comes a JSON line about the rules of that player's brain every 100 ms (see BrainSnapshot.hpp). A client that is too slow gets "# N lines dropped, ..." in between. Without a topic, or with another one,
// the answer is one "ERROR ..." line and the connection closes.
void addSubscribeCommand(CommandTable &table, SubscribeAccess access);
