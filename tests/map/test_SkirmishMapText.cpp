/**
 * @file test_SkirmishMapText.cpp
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

#include <catch2/catch_test_macros.hpp>

#include "gameobjects/map/SkirmishMapText.hpp"
#include "gameobjects/map/TerrainTypes.hpp"

namespace {
s_PreviewMap makeMap()
{
    s_PreviewMap map;
    map.width = 4;
    map.height = 4;
    map.terrainType.assign(16, TERRAIN_SAND);
    map.terrainType[5] = TERRAIN_ROCK;
    map.terrainType[6] = TERRAIN_SPICE;
    map.terrainType[9] = TERRAIN_MOUNTAIN;
    map.terrainType[10] = TERRAIN_HILL;
    map.iStartCell.fill(-1);
    map.iStartCell[0] = 3;
    map.iStartCell[2] = 7;
    map.blooms = {5, RANDOM_CELL};
    map.name = "Test map";
    map.author = "Someone";
    map.description = "Two by two";
    return map;
}
}

TEST_CASE("A skirmish map is written as the skirmish .ini text without its border cells", "[map]")
{
    std::string error;
    const auto text = skirmishMapToText(makeMap(), error);

    REQUIRE(text.has_value());
    REQUIRE(*text ==
        "[SKIRMISH]\n"
        "Title = Test map\n"
        "Author = Someone\n"
        "Description = Two by two\n\n"
        "Width = 2\nHeight = 2\n"
        "StartCell=3,7\n"
        "Bloom=5,-1\n"
        "\n\n[MAP]\n"
        "^-\n"
        "Rh\n");
}

TEST_CASE("A skirmish map without terrain data gives an error instead of text", "[map]")
{
    s_PreviewMap map = makeMap();
    map.terrainType.resize(5);
    std::string error;

    REQUIRE_FALSE(skirmishMapToText(map, error).has_value());
    REQUIRE(error == "Map terrain data is incomplete");
}

TEST_CASE("A skirmish map with an unknown terrain gives an error naming the value", "[map]")
{
    s_PreviewMap map = makeMap();
    map.terrainType[5] = 4242;
    std::string error;

    REQUIRE_FALSE(skirmishMapToText(map, error).has_value());
    REQUIRE(error == "Unknown terrain value 4242");
}
