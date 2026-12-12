/**
 * @file GetMapsCommand.hpp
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

#include <functional>
#include <vector>

struct s_PreviewMap;

// What GET_MAPS needs from the game. The functions run on the game thread.
struct MapsAccess {
    std::function<bool()> isPlaying;                       // maps are only sent while a game is being played
    std::function<std::vector<const s_PreviewMap *>()> maps; // the maps to send, in order; none: there is no map to send
};

// GET_MAPS: sends the maps of `access` (the game gives the map being played) as text in the skirmish .ini format (a [SKIRMISH] and a [MAP] section each, one map
// after the other), then the connection closes. A map that cannot be written is replaced by a line
// "# skipped map <name>: <reason>". Outside the playing state, or without a map, the answer is one "ERROR ..." line.
void addGetMapsCommand(CommandTable &table, MapsAccess access);
