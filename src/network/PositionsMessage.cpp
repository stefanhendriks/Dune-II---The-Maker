/**
 * @file PositionsMessage.cpp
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

#include "network/PositionsMessage.hpp"

#include <format>

namespace {
void appendCells(std::string &line, const std::vector<int> &cells)
{
    for (std::size_t i = 0; i < cells.size(); i++) {
        if (i > 0) {
            line += ',';
        }
        line += std::to_string(cells[i]);
    }
}
}

std::string positionsToLine(const PositionsSnapshot &snapshot)
{
    std::string line = std::format("POS {}", snapshot.tick);
    for (const PlayerPositions &block : snapshot.players) {
        line += std::format(" {}/{}/{:06x}/", block.player, block.house, block.color & 0xFFFFFFu);
        appendCells(line, block.infantry);
        line += '/';
        appendCells(line, block.mechanical);
        line += '/';
        appendCells(line, block.flying);
        line += '/';
        appendCells(line, block.buildings);
    }
    return line;
}
