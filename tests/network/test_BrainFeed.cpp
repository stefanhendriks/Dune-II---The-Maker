/**
 * @file test_BrainFeed.cpp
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
#include "network/BrainFeed.hpp"

namespace {
BrainSnapshot snapshotOf(int player)
{
    BrainSnapshot snapshot;
    snapshot.player = player;
    snapshot.brain = "Test";
    return snapshot;
}

std::string line(int tick, int player)
{
    return R"({"v":1,"tick":)" + std::to_string(tick) + R"(,"player":)" + std::to_string(player) +
           R"(,"brain":"Test","paused":0,"vars":{},"rules":[],"reads":{},"squads":[]})";
}
}

TEST_CASE("the brain feed asks the source only for players with a subscriber and numbers their lines", "[network][brain]")
{
    std::vector<int> asked;
    BroadcastBrainFeed feed(4, [&asked](int player) {
        asked.push_back(player);
        return std::optional<BrainSnapshot>(snapshotOf(player));
    });

    feed.tick();
    REQUIRE(asked.empty());

    const auto viewer = feed.broadcasterFor(2)->subscribe();
    asked.clear();
    feed.tick();
    feed.tick();

    REQUIRE(asked == std::vector<int>{2, 2});
    REQUIRE(viewer->drain() == std::vector<std::string>{line(1, 2), line(2, 2)});
}

TEST_CASE("the brain feed has no broadcaster for an unknown player or a brain without rules", "[network][brain]")
{
    BroadcastBrainFeed feed(3, [](int player) {
        return player == 1 ? std::optional<BrainSnapshot>(snapshotOf(player)) : std::nullopt;
    });

    REQUIRE(feed.broadcasterFor(1) != nullptr);
    REQUIRE(feed.broadcasterFor(0) == nullptr);
    REQUIRE(feed.broadcasterFor(-1) == nullptr);
    REQUIRE(feed.broadcasterFor(3) == nullptr);
}

TEST_CASE("the brain feed starts counting again when the source has nothing", "[network][brain]")
{
    bool playing = true;
    BroadcastBrainFeed feed(2, [&playing](int player) {
        return playing ? std::optional<BrainSnapshot>(snapshotOf(player)) : std::nullopt;
    });
    const auto viewer = feed.broadcasterFor(0)->subscribe();

    feed.tick();
    playing = false;
    feed.tick();
    playing = true;
    feed.tick();

    REQUIRE(viewer->drain() == std::vector<std::string>{line(1, 0), line(1, 0)});
}

TEST_CASE("clients of different players get only their own lines", "[network][brain]")
{
    BroadcastBrainFeed feed(2, [](int player) { return std::optional<BrainSnapshot>(snapshotOf(player)); });
    const auto first = feed.broadcasterFor(0)->subscribe();
    const auto second = feed.broadcasterFor(1)->subscribe();

    feed.tick();

    REQUIRE(first->drain() == std::vector<std::string>{line(1, 0)});
    REQUIRE(second->drain() == std::vector<std::string>{line(1, 1)});
}
