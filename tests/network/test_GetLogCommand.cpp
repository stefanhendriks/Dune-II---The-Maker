/**
 * @file test_GetLogCommand.cpp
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

#include "network/GetLogCommand.hpp"

namespace {
struct FakeGame {
    bool inMenu = false;
    int flushes = 0;
    CommandTable table;
    std::shared_ptr<LogBroadcaster> broadcaster = std::make_shared<LogBroadcaster>();

    FakeGame()
    {
        addGetLogCommand(table, {broadcaster, [this] { return inMenu; }, [this] { ++flushes; return std::uint64_t{1234}; }, "nlog.txt"});
    }
};
}

TEST_CASE("GET_LOG in the menu streams the log file so far and then the live lines", "[network]")
{
    FakeGame game;
    game.inMenu = true;

    const CommandReply reply = game.table.execute("GET_LOG");

    REQUIRE(reply.text.empty());
    REQUIRE_FALSE(reply.closeConnection);
    REQUIRE(reply.logStream.has_value());
    REQUIRE(reply.logStream->backlogPath == "nlog.txt");
    REQUIRE(reply.logStream->backlogBytes == 1234);
    REQUIRE(game.flushes == 1);

    game.broadcaster->publish("live");
    REQUIRE(reply.logStream->viewer->drain() == std::vector<std::string>{"live"});
}

TEST_CASE("GET_LOG outside the menu streams only the lines that come after it", "[network]")
{
    FakeGame game;
    game.inMenu = false;
    game.broadcaster->publish("past");

    const CommandReply reply = game.table.execute("get_log");

    REQUIRE(reply.logStream.has_value());
    REQUIRE(reply.logStream->backlogBytes == 0);
    REQUIRE(game.flushes == 0);

    game.broadcaster->publish("live");
    REQUIRE(reply.logStream->viewer->drain() == std::vector<std::string>{"live"});
}
