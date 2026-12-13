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

#include "gameobjects/map/CampaignMapText.hpp"
#include "gameobjects/map/PreviewMap.hpp"
#include "gameobjects/map/SkirmishMapText.hpp"
#include "gameobjects/map/TerrainTypes.hpp"
#include "network/GetMapsCommand.hpp"

namespace {
s_PreviewMap makeMap(const std::string &name, int size = 3)
{
    s_PreviewMap map;
    map.width = size;
    map.height = size;
    map.terrainType.assign(static_cast<size_t>(size) * size, TERRAIN_SAND);
    map.iStartCell.fill(-1);
    map.name = name;
    return map;
}

std::string textOf(const s_PreviewMap &map)
{
    std::string error;
    return skirmishMapToText(map, error).value();
}

// the game: keeps the text it built when a game started, like cPreviewMaps does
struct FakeGame {
    bool playing = true;
    std::optional<std::string> playedMapText;
    CommandTable table;

    FakeGame()
    {
        addGetMapsCommand(table, {[this] { return playing; }, [this] { return playedMapText; }});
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

TEST_CASE("GET_MAPS sends the stored preview of a skirmish map and then closes", "[network]")
{
    FakeGame game;
    s_PreviewMap map = makeMap("Arrakeen", 5);
    map.author = "Someone";
    map.description = "A skirmish map";
    game.playedMapText = textOf(map);

    const CommandReply reply = game.table.execute("GET_MAPS");

    REQUIRE(reply.text.empty());
    REQUIRE(reply.closeConnection);
    REQUIRE_FALSE(reply.logStream.has_value());
    REQUIRE(reply.payload == textOf(map));
    REQUIRE(reply.payload.find("Title = Arrakeen\n") != std::string::npos);
    REQUIRE(reply.payload.find("Author = Someone\n") != std::string::npos);
    REQUIRE(reply.payload.find("Description = A skirmish map\n") != std::string::npos);
}

TEST_CASE("GET_MAPS sends the stored preview of a campaign mission", "[network]")
{
    FakeGame game;
    const std::vector<int> terrain(64 * 64, TERRAIN_SAND);
    std::string error;
    game.playedMapText = campaignMapToText(64, 64, terrain, 3, error);

    const CommandReply reply = game.table.execute("GET_MAPS");

    REQUIRE(reply.text.empty());
    REQUIRE(reply.payload.find("Title = campaign\n") != std::string::npos);
    REQUIRE(reply.payload.find("Author = D2TM\n") != std::string::npos);
    REQUIRE(reply.payload.find("Description = Mission 3\n") != std::string::npos);
    REQUIRE(count(reply.payload, "[SKIRMISH]\n") == 1);
}

TEST_CASE("GET_MAPS sends the stored preview of a custom map under its own title", "[network]")
{
    FakeGame game;
    s_PreviewMap map = makeMap("My own map");
    map.author = "A player";
    map.description = "Made in the editor";
    game.playedMapText = textOf(map);

    const CommandReply reply = game.table.execute("GET_MAPS");

    REQUIRE(reply.payload.find("Title = My own map\n") != std::string::npos);
    REQUIRE(reply.payload.find("Author = A player\n") != std::string::npos);
    REQUIRE(reply.payload.find("Description = Made in the editor\n") != std::string::npos);
}

TEST_CASE("GET_MAPS without a game running is refused with one line", "[network]")
{
    FakeGame game;
    game.playing = false;
    game.playedMapText = textOf(makeMap("First"));

    const CommandReply reply = game.table.execute("GET_MAPS");

    REQUIRE(reply.text == "ERROR GET_MAPS only works while a game is being played");
    REQUIRE(reply.closeConnection);
    REQUIRE(reply.payload.empty());
}

TEST_CASE("GET_MAPS without a stored preview is refused with one line", "[network]")
{
    FakeGame game;

    const CommandReply reply = game.table.execute("GET_MAPS");

    REQUIRE(reply.text.starts_with("ERROR GET_MAPS has no map preview"));
    REQUIRE(reply.payload.empty());
}

TEST_CASE("GET_MAPS sends a map larger than 4 KB complete and once", "[network]")
{
    FakeGame game;
    s_PreviewMap big = makeMap("Big", 70);
    big.terrainType[68 * 70 + 68] = TERRAIN_HILL; // the last cell that is written (the outer ring is not)
    game.playedMapText = textOf(big);

    const CommandReply reply = game.table.execute("GET_MAPS");

    REQUIRE(reply.payload.size() > 4096);
    REQUIRE(count(reply.payload, "[SKIRMISH]\n") == 1);
    REQUIRE(count(reply.payload, "[MAP]\n") == 1);
    REQUIRE(reply.payload.ends_with("h\n"));
    REQUIRE(count(reply.payload, "\n") > 68);
}
