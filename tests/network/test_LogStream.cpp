/**
 * @file test_LogStream.cpp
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

#include "network/LogStream.hpp"

TEST_CASE("a viewer queue hands out its lines oldest first, once", "[network]")
{
    LogViewerQueue queue;
    queue.push("a");
    queue.push("b");

    REQUIRE(queue.drain() == std::vector<std::string>{"a", "b"});
    REQUIRE(queue.drain().empty());
}

TEST_CASE("a viewer queue can be drained a few lines at a time", "[network]")
{
    LogViewerQueue queue;
    queue.push("a");
    queue.push("b");
    queue.push("c");

    REQUIRE(queue.drain(2) == std::vector<std::string>{"a", "b"});
    REQUIRE(queue.drain(2) == std::vector<std::string>{"c"});
}

TEST_CASE("a full viewer queue drops the oldest lines and says so", "[network]")
{
    LogViewerQueue queue(2);
    queue.push("a");
    queue.push("b");
    queue.push("c");
    queue.push("d");

    const std::vector<std::string> lines = queue.drain();

    REQUIRE(lines.size() == 3);
    REQUIRE(lines[0] == "# 2 lines dropped, the viewer was too slow");
    REQUIRE(lines[1] == "c");
    REQUIRE(lines[2] == "d");
    REQUIRE(queue.drain().empty());
}

TEST_CASE("the broadcaster gives every viewer the lines published after it subscribed", "[network]")
{
    LogBroadcaster broadcaster;
    broadcaster.publish("before");
    const auto first = broadcaster.subscribe();
    broadcaster.publish("one");
    const auto second = broadcaster.subscribe();
    broadcaster.publish("two");

    REQUIRE(first->drain() == std::vector<std::string>{"one", "two"});
    REQUIRE(second->drain() == std::vector<std::string>{"two"});
}

TEST_CASE("the broadcaster forgets a viewer nobody holds anymore", "[network]")
{
    LogBroadcaster broadcaster;
    auto gone = broadcaster.subscribe();
    const std::weak_ptr<LogViewerQueue> watcher = gone;
    gone.reset();

    broadcaster.publish("line");

    REQUIRE(watcher.expired());
}

TEST_CASE("a viewer can ask for its own queue size", "[network]")
{
    LogBroadcaster broadcaster;
    const auto small = broadcaster.subscribe(1);
    broadcaster.publish("a");
    broadcaster.publish("b");

    REQUIRE(small->drain() == std::vector<std::string>{"# 1 lines dropped, the viewer was too slow", "b"});
}

TEST_CASE("the broadcaster knows whether anybody is subscribed", "[network]")
{
    LogBroadcaster broadcaster;
    REQUIRE_FALSE(broadcaster.hasSubscribers());

    auto viewer = broadcaster.subscribe();
    REQUIRE(broadcaster.hasSubscribers());

    viewer.reset();
    REQUIRE_FALSE(broadcaster.hasSubscribers());
}
