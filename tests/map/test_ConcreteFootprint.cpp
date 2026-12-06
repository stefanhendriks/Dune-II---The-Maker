#include <catch2/catch_test_macros.hpp>
#include "gameobjects/map/ConcreteFootprint.hpp"
#include "gameobjects/map/MapGeometry.hpp"

#include <set>

static constexpr int MAP_W = 64;
static constexpr int MAP_H = 64;

// A slab (SLAB4) is 2x2 cells. Cells in rockCells stand for valid terrain (rock or slab), all others for sand/mountain/etc.
static bool canLaySlabAt(const MapGeometry &geo, int x, int y, const std::set<int> &rockCells)
{
    return ConcreteFootprint::hasValidTerrain(geo, geo.makeCell(x, y), 2, 2, [&rockCells](int c) { return rockCells.contains(c); });
}

TEST_CASE("ConcreteFootprint - a slab on sand or mountain is refused", "[map][concrete]")
{
    MapGeometry geo(MAP_W, MAP_H);
    REQUIRE_FALSE(canLaySlabAt(geo, 10, 10, {}));
}

TEST_CASE("ConcreteFootprint - a slab fully on rock is allowed", "[map][concrete]")
{
    MapGeometry geo(MAP_W, MAP_H);
    std::set<int> rock = {geo.makeCell(10, 10), geo.makeCell(11, 10), geo.makeCell(10, 11), geo.makeCell(11, 11)};
    REQUIRE(canLaySlabAt(geo, 10, 10, rock));
}

TEST_CASE("ConcreteFootprint - a slab half on rock is allowed", "[map][concrete]")
{
    MapGeometry geo(MAP_W, MAP_H);
    std::set<int> rock = {geo.makeCell(11, 11)};
    REQUIRE(canLaySlabAt(geo, 10, 10, rock));
}

TEST_CASE("ConcreteFootprint - rock next to the footprint does not count", "[map][concrete]")
{
    MapGeometry geo(MAP_W, MAP_H);
    std::set<int> rock = {geo.makeCell(12, 10), geo.makeCell(9, 10), geo.makeCell(10, 12)};
    REQUIRE_FALSE(canLaySlabAt(geo, 10, 10, rock));
}

// Never called: an invalid cell is refused before any terrain is looked at.
static bool isAlwaysValid(int)
{
    return true;
}

TEST_CASE("ConcreteFootprint - an invalid cell is refused", "[map][concrete]")
{
    MapGeometry geo(MAP_W, MAP_H);
    REQUIRE_FALSE(ConcreteFootprint::hasValidTerrain(geo, -1, 2, 2, isAlwaysValid));
}
