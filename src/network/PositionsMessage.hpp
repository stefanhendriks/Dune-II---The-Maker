/**
 * @file PositionsMessage.hpp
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

#include <cstdint>
#include <string>
#include <vector>

// What the engine knows of its living units and structures at one moment, as plain data. The message is built from
// this and nothing else, so a recorded game that is played back later can fill the same struct.
// Cells are cell indexes of the map with its border: x = cell % width, y = cell / width.
struct PlayerPositions {
    int player = -1;           // index of the player
    int house = 0;             // houseID of that player
    std::uint32_t color = 0;   // house colour as 0xRRGGBB
    std::vector<int> infantry;
    std::vector<int> mechanical; // everything that drives or crawls: vehicles, but also the sandworm
    std::vector<int> flying;
    std::vector<int> buildings;  // one entry per cell a structure occupies
};

struct PositionsSnapshot {
    std::uint64_t tick = 0; // set by the feed: counts the frames since the game started streaming, from 1
    std::vector<PlayerPositions> players;
};

// One line (without line ending), a whole frame, so a client that misses a line still has complete frames:
//   POS <tick> <block> <block> ...
//   block = <player>/<house>/<rrggbb>/<infantry>/<mechanical>/<flying>/<buildings>
//   each of the four lists is cells separated by commas, empty when the player has none
std::string positionsToLine(const PositionsSnapshot &snapshot);
