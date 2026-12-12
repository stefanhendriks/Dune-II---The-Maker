/**
 * @file test_PositionsMessage.cpp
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

#include "network/PositionsMessage.hpp"

TEST_CASE("a snapshot without players is a line with only the tick", "[network]")
{
    PositionsSnapshot snapshot;
    snapshot.tick = 7;

    REQUIRE(positionsToLine(snapshot) == "POS 7");
}

TEST_CASE("a player block has player, house, colour and the four cell lists in a fixed order", "[network]")
{
    PositionsSnapshot snapshot;
    snapshot.tick = 1;
    snapshot.players = {{0, 2, 0x054015, {154, 254}, {155}, {167}, {168, 169, 457, 458}}};

    REQUIRE(positionsToLine(snapshot) == "POS 1 0/2/054015/154,254/155/167/168,169,457,458");
}

TEST_CASE("an empty list stays an empty field so the block always has seven fields", "[network]")
{
    PositionsSnapshot snapshot;
    snapshot.tick = 2;
    snapshot.players = {{1, 1, 0xFF0000, {}, {900}, {}, {}}};

    REQUIRE(positionsToLine(snapshot) == "POS 2 1/1/ff0000//900//");
}

TEST_CASE("every player gets a block, separated by one space, all on one line", "[network]")
{
    PositionsSnapshot snapshot;
    snapshot.tick = 3;
    snapshot.players = {{0, 2, 0x0000FF, {1}, {}, {}, {}}, {1, 1, 0x00FF00, {}, {}, {2}, {3}}};

    const std::string line = positionsToLine(snapshot);

    REQUIRE(line == "POS 3 0/2/0000ff/1/// 1/1/00ff00///2/3");
    REQUIRE(line.find('\n') == std::string::npos);
}
