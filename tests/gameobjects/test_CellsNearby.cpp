#include <catch2/catch_test_macros.hpp>
#include "gameobjects/players/brains/CellsNearby.hpp"

TEST_CASE("countCellsNearby - counts the matching cells within the radius of any center, once", "[ai][player]")
{
    const MapGeometry geometry(16, 16);
    const auto all = [](int) { return true; };
    const int center = geometry.makeCell(5, 5);

    CHECK(brains::countCellsNearby(geometry, {}, 5, all) == 0);
    CHECK(brains::countCellsNearby(geometry, {center}, 0, all) == 0); // MapGeometry: a cell is 1 away from itself
    CHECK(brains::countCellsNearby(geometry, {center}, 1, all) == 5);
    CHECK(brains::countCellsNearby(geometry, {center, center}, 1, all) == 5);
    CHECK(brains::countCellsNearby(geometry, {center, geometry.makeCell(10, 10)}, 1, all) == 10);
    CHECK(brains::countCellsNearby(geometry, {center}, 1, [&](int cell) { return cell == center; }) == 1);
}
