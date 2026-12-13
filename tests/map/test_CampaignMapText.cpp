/**
 * @file test_CampaignMapText.cpp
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

#include "gameobjects/map/CampaignMapText.hpp"
#include "gameobjects/map/TerrainTypes.hpp"

#include <vector>

TEST_CASE("A campaign map is written with the campaign title, author and mission description", "[map]")
{
    std::vector<int> terrain(4 * 3, TERRAIN_SAND);
    terrain[1 * 4 + 2] = TERRAIN_SPICE; // x 2, y 1
    std::string error;

    const auto text = campaignMapToText(4, 3, terrain, 7, error);

    REQUIRE(text.has_value());
    REQUIRE(text->find("Title = campaign\n") != std::string::npos);
    REQUIRE(text->find("Author = D2TM\n") != std::string::npos);
    REQUIRE(text->find("Description = Mission 7\n") != std::string::npos);
    REQUIRE(text->find("Width = 4\nHeight = 3\n") != std::string::npos);
    REQUIRE(text->ends_with("[MAP]\n))))\n))-)\n))))\n"));
}

TEST_CASE("A campaign map writes bloom as sand and slab and wall as rock", "[map]")
{
    const std::vector<int> terrain = {TERRAIN_BLOOM, TERRAIN_SLAB, TERRAIN_WALL};
    std::string error;

    const auto text = campaignMapToText(3, 1, terrain, 1, error);

    REQUIRE(text.has_value());
    REQUIRE(text->ends_with("[MAP]\n)^^\n"));
}

TEST_CASE("A campaign map with too little or unknown terrain gives an error instead of text", "[map]")
{
    std::string error;
    REQUIRE_FALSE(campaignMapToText(4, 4, std::vector<int>(5, TERRAIN_SAND), 1, error).has_value());
    REQUIRE_FALSE(error.empty());

    error.clear();
    REQUIRE_FALSE(campaignMapToText(1, 1, std::vector<int>{-1}, 1, error).has_value());
    REQUIRE(error == "Unknown terrain value -1");
}
