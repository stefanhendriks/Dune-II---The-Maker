#include <catch2/catch_test_macros.hpp>
#include "gameobjects/map/ExitCell.hpp"
#include "gameobjects/map/MapGeometry.hpp"

static constexpr int MAP_W = 64;
static constexpr int MAP_H = 64;

TEST_CASE("ExitCell - no free cells gives -1", "[map][exitcell]")
{
    MapGeometry geo(MAP_W, MAP_H);
    REQUIRE(ExitCell::choose(geo, {}, geo.makeCell(32, 32)) == -1);
}

TEST_CASE("ExitCell - the free cell closest to the target is chosen, not the first one", "[map][exitcell]")
{
    MapGeometry geo(MAP_W, MAP_H);
    // free cells around a structure on the right map edge, listed from top left to bottom right
    std::vector<int> freeCells = {geo.makeCell(59, 10), geo.makeCell(59, 11), geo.makeCell(62, 10)};
    REQUIRE(ExitCell::choose(geo, freeCells, geo.makeCell(32, 32)) == geo.makeCell(59, 11));
}

TEST_CASE("ExitCell - the free cell closest to a rally point is chosen", "[map][exitcell]")
{
    MapGeometry geo(MAP_W, MAP_H);
    std::vector<int> freeCells = {geo.makeCell(9, 9), geo.makeCell(12, 9), geo.makeCell(12, 12)};
    REQUIRE(ExitCell::choose(geo, freeCells, geo.makeCell(20, 20)) == geo.makeCell(12, 12));
}

TEST_CASE("ExitCell - a tie goes to the cell that comes first", "[map][exitcell]")
{
    MapGeometry geo(MAP_W, MAP_H);
    // both 2 cells away from the target
    std::vector<int> freeCells = {geo.makeCell(30, 32), geo.makeCell(34, 32)};
    REQUIRE(ExitCell::choose(geo, freeCells, geo.makeCell(32, 32)) == geo.makeCell(30, 32));
}
