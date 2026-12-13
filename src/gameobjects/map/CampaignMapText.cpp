/**
 * @file CampaignMapText.cpp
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

#include "gameobjects/map/CampaignMapText.hpp"

#include "gameobjects/map/PreviewMap.hpp"
#include "gameobjects/map/SkirmishMapText.hpp"
#include "gameobjects/map/TerrainTypes.hpp"

#include <format>

namespace {
// the skirmish format only knows the terrain a skirmish map starts with
int toSkirmishTerrain(int terrain)
{
    switch (terrain) {
        case TERRAIN_BLOOM:
            return TERRAIN_SAND;
        case TERRAIN_SLAB:
        case TERRAIN_WALL:
            return TERRAIN_ROCK;
        default:
            return terrain;
    }
}
}

std::optional<std::string> campaignMapToText(int width, int height, std::span<const int> terrain, int mission, std::string &error)
{
    if (width < 1 || height < 1 || terrain.size() < static_cast<size_t>(width) * static_cast<size_t>(height)) {
        error = "Map terrain data is incomplete";
        return std::nullopt;
    }

    // a skirmish map has a 1 cell border that is not written, a campaign map has none: add one
    s_PreviewMap map;
    map.width = width + 2;
    map.height = height + 2;
    map.iStartCell.fill(-1);
    map.terrainType.assign(static_cast<size_t>(map.width) * static_cast<size_t>(map.height), TERRAIN_SAND);
    for (int y = 0; y < height; y++) {
        for (int x = 0; x < width; x++) {
            map.terrainType[static_cast<size_t>(y + 1) * static_cast<size_t>(map.width) + static_cast<size_t>(x + 1)] =
                toSkirmishTerrain(terrain[static_cast<size_t>(y) * static_cast<size_t>(width) + static_cast<size_t>(x)]);
        }
    }
    map.name = "campaign";
    map.author = "D2TM";
    map.description = std::format("Mission {}", mission);
    return skirmishMapToText(map, error);
}
