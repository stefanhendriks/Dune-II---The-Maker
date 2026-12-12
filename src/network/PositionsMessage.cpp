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

namespace {
// 6 hex digits, lower case
std::string colorToHex(std::uint32_t color)
{
    static constexpr char DIGITS[] = "0123456789abcdef";
    std::string hex(6, '0');
    for (int i = 5; i >= 0; i--) {
        hex[static_cast<std::size_t>(i)] = DIGITS[color & 0xFu];
        color >>= 4;
    }
    return hex;
}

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
    std::string line = "POS " + std::to_string(snapshot.tick);
    for (const PlayerPositions &block : snapshot.players) {
        line += " " + std::to_string(block.player) + "/" + std::to_string(block.house) + "/" + colorToHex(block.color & 0xFFFFFFu) + "/";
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
