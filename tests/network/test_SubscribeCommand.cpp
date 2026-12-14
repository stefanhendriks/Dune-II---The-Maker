/**
 * @file test_SubscribeCommand.cpp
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

#include "network/PositionsFeed.hpp"
#include "network/SubscribeCommand.hpp"

namespace {
struct FakeGame {
    bool playing = true;
    std::shared_ptr<LogBroadcaster> broadcaster = std::make_shared<LogBroadcaster>();
    std::shared_ptr<LogBroadcaster> brainBroadcaster = std::make_shared<LogBroadcaster>(); // of player 3
    CommandTable table;

    FakeGame()
    {
        addSubscribeCommand(table, {broadcaster, 3, [this] { return playing; }, [] { return 64; }, [] { return 48; },
                                    [this](int player) { return player == 3 ? brainBroadcaster : nullptr; }});
    }
};
}

TEST_CASE("SUBSCRIBE POSITIONS answers with the map size and keeps the connection open as a stream", "[network]")
{
    FakeGame game;

    const CommandReply reply = game.table.execute("SUBSCRIBE POSITIONS");

    REQUIRE(reply.text == "OK SUBSCRIBE POSITIONS version=1 width=64 height=48");
    REQUIRE_FALSE(reply.closeConnection);
    REQUIRE(reply.logStream.has_value());
    game.broadcaster->publish("POS 1");
    REQUIRE(reply.logStream->viewer->drain() == std::vector<std::string>{"POS 1"});
}

TEST_CASE("the topic is not case sensitive", "[network]")
{
    FakeGame game;

    REQUIRE(game.table.execute("subscribe positions").logStream.has_value());
}

TEST_CASE("SUBSCRIBE outside the playing state is refused with one line", "[network]")
{
    FakeGame game;
    game.playing = false;

    const CommandReply reply = game.table.execute("SUBSCRIBE POSITIONS");

    REQUIRE(reply.text == "ERROR SUBSCRIBE only works while a game is being played");
    REQUIRE(reply.closeConnection);
    REQUIRE_FALSE(reply.logStream.has_value());
}

TEST_CASE("SUBSCRIBE without a known topic is refused with one line", "[network]")
{
    FakeGame game;

    for (const char *line : {"SUBSCRIBE", "SUBSCRIBE LOG", "SUBSCRIBE POSITIONS EXTRA", "SUBSCRIBE BRAIN", "SUBSCRIBE BRAIN x",
                             "SUBSCRIBE BRAIN -3", "SUBSCRIBE BRAIN 3 4"}) {
        const CommandReply reply = game.table.execute(line);
        REQUIRE(reply.text == "ERROR SUBSCRIBE needs a topic: POSITIONS or BRAIN <player>");
        REQUIRE(reply.closeConnection);
        REQUIRE_FALSE(reply.logStream.has_value());
    }
}

TEST_CASE("a client that falls behind keeps the newest snapshots", "[network]")
{
    FakeGame game;
    const CommandReply reply = game.table.execute("SUBSCRIBE POSITIONS");
    for (int tick = 1; tick <= 5; tick++) {
        game.broadcaster->publish("POS " + std::to_string(tick));
    }

    const std::vector<std::string> lines = reply.logStream->viewer->drain();

    REQUIRE(lines.size() == 4);
    REQUIRE(lines[0] == "# 2 lines dropped, the viewer was too slow");
    REQUIRE(lines[3] == "POS 5");
}

TEST_CASE("the feed asks the source only while somebody is subscribed", "[network]")
{
    auto broadcaster = std::make_shared<LogBroadcaster>();
    int asked = 0;
    BroadcastPositionsFeed feed(broadcaster, [&asked] {
        PositionsSnapshot snapshot;
        snapshot.tick = static_cast<std::uint64_t>(++asked);
        return std::optional<PositionsSnapshot>(snapshot);
    });

    feed.tick();
    REQUIRE(asked == 0);

    const auto viewer = broadcaster->subscribe();
    feed.tick();
    feed.tick();

    REQUIRE(asked == 2);
    REQUIRE(viewer->drain() == std::vector<std::string>{"POS 1", "POS 2"});
}

TEST_CASE("the feed numbers the frames and starts again after a pause of the source", "[network]")
{
    auto broadcaster = std::make_shared<LogBroadcaster>();
    bool playing = true;
    BroadcastPositionsFeed feed(broadcaster, [&playing] {
        return playing ? std::optional<PositionsSnapshot>(PositionsSnapshot{}) : std::nullopt;
    });
    const auto viewer = broadcaster->subscribe();

    feed.tick();
    feed.tick();
    playing = false;
    feed.tick();
    playing = true;
    feed.tick();

    REQUIRE(viewer->drain() == std::vector<std::string>{"POS 1", "POS 2", "POS 1"});
}

TEST_CASE("the feed sends nothing when the source has no snapshot", "[network]")
{
    auto broadcaster = std::make_shared<LogBroadcaster>();
    BroadcastPositionsFeed feed(broadcaster, [] { return std::optional<PositionsSnapshot>(); });
    const auto viewer = broadcaster->subscribe();

    feed.tick();

    REQUIRE(viewer->drain().empty());
}

TEST_CASE("the null feed does nothing", "[network]")
{
    NullPositionsFeed feed;
    feed.tick();
    SUCCEED();
}

TEST_CASE("SUBSCRIBE BRAIN streams the lines of that player", "[network][brain]")
{
    FakeGame game;

    const CommandReply reply = game.table.execute("subscribe brain 3");

    REQUIRE(reply.text == "OK SUBSCRIBE BRAIN version=1");
    REQUIRE_FALSE(reply.closeConnection);
    REQUIRE(reply.logStream.has_value());
    game.brainBroadcaster->publish("{}");
    game.broadcaster->publish("POS 1");
    REQUIRE(reply.logStream->viewer->drain() == std::vector<std::string>{"{}"});
}

TEST_CASE("SUBSCRIBE BRAIN of an unknown player or outside the playing state is refused with one line", "[network][brain]")
{
    FakeGame game;

    const CommandReply unknown = game.table.execute("SUBSCRIBE BRAIN 4");
    REQUIRE(unknown.text == "ERROR SUBSCRIBE BRAIN: no player 4 with a brain that has rules");
    REQUIRE(unknown.closeConnection);
    REQUIRE_FALSE(unknown.logStream.has_value());

    game.playing = false;
    const CommandReply notPlaying = game.table.execute("SUBSCRIBE BRAIN 3");
    REQUIRE(notPlaying.text == "ERROR SUBSCRIBE only works while a game is being played");
    REQUIRE_FALSE(notPlaying.logStream.has_value());
}
