#include <catch2/catch_test_macros.hpp>

#include "building/BuildQueueCount.hpp"

TEST_CASE("a forever queue never runs out", "[building]")
{
    BuildQueueCount queue;
    queue.add(7);
    queue.setForever();

    queue.takeOne();
    queue.takeOne();

    CHECK(queue.isForever());
    CHECK(queue.get() == 1);
}

TEST_CASE("adding to a forever queue does not pile up units", "[building]")
{
    BuildQueueCount queue;
    queue.setForever();

    queue.add(4);

    CHECK(queue.get() == 1);
}

TEST_CASE("a queue that stops being forever empties again", "[building]")
{
    BuildQueueCount queue;
    queue.setForever();

    queue.stopForever();
    queue.takeOne();

    CHECK_FALSE(queue.isForever());
    CHECK(queue.get() == 0);
}
