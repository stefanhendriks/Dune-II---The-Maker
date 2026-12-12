/**
 * @file SkirmishMapText.cpp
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

#include "gameobjects/map/SkirmishMapText.hpp"

#include "gameobjects/map/TerrainTypes.hpp"

#include <format>

namespace {
std::optional<char> terrainToMapChar(int terrain)
{
    switch (terrain) {
        case TERRAIN_SAND:
            return ')';
        case TERRAIN_ROCK:
            return '^';
        case TERRAIN_MOUNTAIN:
            return 'R';
        case TERRAIN_SPICEHILL:
            return '+';
        case TERRAIN_SPICE:
            return '-';
        case TERRAIN_HILL:
            return 'h';
        default:
            return std::nullopt;
    }
}

void writeCells(std::string &text, const char *key, const std::vector<int> &cells)
{
    if (cells.empty()) return;
    text += key;
    text += '=';
    for (size_t i = 0; i < cells.size(); i++) {
        if (i > 0) {
            text += ',';
        }
        text += std::to_string(cells[i]);
    }
    text += '\n';
}
}

std::optional<std::string> skirmishMapToText(const s_PreviewMap &map, std::string &error)
{
    const size_t requiredTerrainCells = static_cast<size_t>(map.width) * static_cast<size_t>(map.height);
    if (map.width < 3 || map.height < 3 || map.terrainType.size() < requiredTerrainCells) {
        error = "Map terrain data is incomplete";
        return std::nullopt;
    }

    std::string mapRows;
    for (int y = 1; y < map.height - 1; y++) {
        for (int x = 1; x < map.width - 1; x++) {
            const size_t index = static_cast<size_t>(y) * static_cast<size_t>(map.width) + static_cast<size_t>(x);

            const auto terrainChar = terrainToMapChar(map.terrainType[index]);
            if (!terrainChar) {
                error = std::format("Unknown terrain value {}", map.terrainType[index]);
                return std::nullopt;
            }
            mapRows += *terrainChar;
        }
        mapRows += '\n';
    }

    std::string text;
    text += "[SKIRMISH]\n";
    text += "Title = " + map.name + "\n";
    text += "Author = " + map.author + "\n";
    text += "Description = " + map.description + "\n\n";
    text += std::format("Width = {}\nHeight = {}\n", map.width - 2, map.height - 2);
    text += "StartCell=";
    bool firstStartCell = true;
    for (size_t i = 0; i < map.iStartCell.size(); i++) {
        if (map.iStartCell[i] != -1) {
            if (!firstStartCell) {
                text += ',';
            }
            text += std::to_string(map.iStartCell[i]);
            firstStartCell = false;
        }
    }
    text += '\n';
    writeCells(text, "Bloom", map.blooms);
    writeCells(text, "Field", map.fields);
    text += "\n\n[MAP]\n" + mapRows;
    return text;
}
