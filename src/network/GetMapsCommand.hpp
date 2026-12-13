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
#include <optional>
#include <string>

// What GET_MAPS needs from the game. The functions run on the game thread.
struct MapsAccess {
    std::function<bool()> isPlaying;                          // the map is only sent while a game is being played
    std::function<std::optional<std::string>()> playedMapText; // the text preview the game built when it started; none: there is none
};

// GET_MAPS: sends the text preview of the map being played (skirmish .ini format: a [SKIRMISH] and a [MAP] section, in every game mode),
// then the connection closes. Outside the playing state, or without a preview, the answer is one "ERROR ..." line.
void addGetMapsCommand(CommandTable &table, MapsAccess access);
