/**
 * @file test_GetMapsCommand.cpp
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

#include "gameobjects/map/PreviewMap.hpp"
#include "gameobjects/map/TerrainTypes.hpp"
#include "network/GetMapsCommand.hpp"

namespace {
s_PreviewMap makeMap(const std::string &name)
{
    s_PreviewMap map;
    map.width = 3;
    map.height = 3;
    map.terrainType.assign(9, TERRAIN_SAND);
    map.iStartCell.fill(-1);
    map.name = name;
    return map;
}

struct FakeGame {
    bool playing = true;
    std::vector<s_PreviewMap> maps;
    CommandTable table;

    FakeGame()
    {
        addGetMapsCommand(table, {
            [this] { return playing; },
            [this] {
                std::vector<const s_PreviewMap *> all;
                for (const s_PreviewMap &map : maps) {
                    all.push_back(&map);
                }
                return all;
            }});
    }
};

std::size_t count(const std::string &text, const std::string &part)
{
    std::size_t found = 0;
    for (std::size_t at = text.find(part); at != std::string::npos; at = text.find(part, at + 1)) {
        ++found;
    }
    return found;
}
}

TEST_CASE("GET_MAPS while playing sends every map as text and then closes", "[network]")
{
    FakeGame game;
    game.maps = {makeMap("First"), makeMap("Second")};

    const CommandReply reply = game.table.execute("GET_MAPS");

    REQUIRE(reply.text.empty());
    REQUIRE(reply.closeConnection);
    REQUIRE_FALSE(reply.logStream.has_value());
    REQUIRE(count(reply.payload, "[SKIRMISH]\n") == 2);
    REQUIRE(reply.payload.find("Title = First\n") < reply.payload.find("Title = Second\n"));
}

TEST_CASE("GET_MAPS outside the playing state is refused with one line", "[network]")
{
    FakeGame game;
    game.playing = false;
    game.maps = {makeMap("First")};

    const CommandReply reply = game.table.execute("GET_MAPS");

    REQUIRE(reply.text == "ERROR GET_MAPS only works while a game is being played");
    REQUIRE(reply.closeConnection);
    REQUIRE(reply.payload.empty());
}

TEST_CASE("GET_MAPS without a map to send is refused with one line", "[network]")
{
    FakeGame game;

    const CommandReply reply = game.table.execute("GET_MAPS");

    REQUIRE(reply.text.starts_with("ERROR GET_MAPS has no map"));
    REQUIRE(reply.payload.empty());
}

TEST_CASE("GET_MAPS sends a map larger than 4 KB complete and once", "[network]")
{
    FakeGame game;
    s_PreviewMap big = makeMap("Big");
    big.width = 70;
    big.height = 70;
    big.terrainType.assign(70 * 70, TERRAIN_SAND);
    big.terrainType[68 * 70 + 68] = TERRAIN_HILL; // the last cell that is written (the outer ring is not)
    game.maps = {big};

    const CommandReply reply = game.table.execute("GET_MAPS");

    REQUIRE(reply.payload.size() > 4096);
    REQUIRE(count(reply.payload, "[SKIRMISH]\n") == 1);
    REQUIRE(count(reply.payload, "[MAP]\n") == 1);
    REQUIRE(reply.payload.ends_with("h\n"));
    REQUIRE(count(reply.payload, "\n") > 68);
}

TEST_CASE("GET_MAPS names a map it cannot write instead of dropping it silently", "[network]")
{
    FakeGame game;
    game.maps = {makeMap("Broken"), makeMap("Fine")};
    game.maps[0].terrainType.clear();

    const CommandReply reply = game.table.execute("GET_MAPS");

    REQUIRE(reply.payload.starts_with("# skipped map Broken: Map terrain data is incomplete\n[SKIRMISH]\n"));
    REQUIRE(count(reply.payload, "[SKIRMISH]\n") == 1);
}
