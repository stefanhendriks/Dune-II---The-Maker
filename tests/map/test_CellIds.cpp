#include <catch2/catch_test_macros.hpp>
#include "gameobjects/map/cCell.h"

static tCell cellWithUnit(int unitId)
{
    tCell cell{};
    for (int &layerId : cell.id) {
        layerId = -1;
    }
    cell.id[MAPID_UNITS] = unitId;
    return cell;
}

TEST_CASE("tCell - a unit leaving its cell clears the cell", "[map][cell]")
{
    tCell cell = cellWithUnit(4);
    cell.releaseId(MAPID_UNITS, 4);
    REQUIRE(cell.id[MAPID_UNITS] == -1);
}

// #1860: a squishing tank claims the cell of an enemy infantry unit that is still walking onto it, the infantry claims
// it back with its last step, then the tank drives on. The tank leaving must not take the infantry off the map layer.
TEST_CASE("tCell - a unit leaving a cell another unit claimed since keeps that unit on the cell", "[map][cell]")
{
    const int tank = 4;
    const int trooper = 27;
    tCell cell = cellWithUnit(trooper);     // the trooper starts walking onto the cell
    cell.id[MAPID_UNITS] = tank;            // the tank drives onto it (an enemy infantry does not block a squisher)
    cell.id[MAPID_UNITS] = trooper;         // the trooper's last step onto the cell

    cell.releaseId(MAPID_UNITS, tank);      // the tank drives on

    REQUIRE(cell.id[MAPID_UNITS] == trooper);
}

TEST_CASE("tCell - releasing a unit leaves the other layers alone", "[map][cell]")
{
    tCell cell = cellWithUnit(4);
    cell.id[MAPID_AIR] = 4;
    cell.releaseId(MAPID_UNITS, 4);
    REQUIRE(cell.id[MAPID_AIR] == 4);
}
