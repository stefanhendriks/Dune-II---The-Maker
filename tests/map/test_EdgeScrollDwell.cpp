#include <catch2/catch_test_macros.hpp>
#include "gameobjects/map/EdgeScrollDwell.hpp"

TEST_CASE("EdgeScrollDwell - not on an edge never dwells", "[map][camera]")
{
    EdgeScrollDwell dwell;
    dwell.update(false, 0);
    dwell.update(false, EDGE_SCROLL_DWELL_MS * 10);
    REQUIRE_FALSE(dwell.isDwelling());
}

TEST_CASE("EdgeScrollDwell - passing over the edge does not dwell", "[map][camera]")
{
    EdgeScrollDwell dwell;
    dwell.update(true, 1000);
    REQUIRE_FALSE(dwell.isDwelling());
    dwell.update(true, 1000 + EDGE_SCROLL_DWELL_MS - 1);
    REQUIRE_FALSE(dwell.isDwelling());
    dwell.update(false, 1000 + EDGE_SCROLL_DWELL_MS);
    REQUIRE_FALSE(dwell.isDwelling());
}

TEST_CASE("EdgeScrollDwell - resting on the edge dwells after the delay", "[map][camera]")
{
    EdgeScrollDwell dwell;
    dwell.update(true, 1000);
    dwell.update(true, 1000 + EDGE_SCROLL_DWELL_MS);
    REQUIRE(dwell.isDwelling());
}

TEST_CASE("EdgeScrollDwell - leaving the edge restarts the delay", "[map][camera]")
{
    EdgeScrollDwell dwell;
    dwell.update(true, 0);
    dwell.update(true, EDGE_SCROLL_DWELL_MS);
    REQUIRE(dwell.isDwelling());
    dwell.update(false, EDGE_SCROLL_DWELL_MS + 10);
    REQUIRE_FALSE(dwell.isDwelling());
    dwell.update(true, EDGE_SCROLL_DWELL_MS + 20);
    REQUIRE_FALSE(dwell.isDwelling());
}
