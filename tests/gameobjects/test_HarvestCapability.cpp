#include <catch2/catch_test_macros.hpp>
#include "gameobjects/units/HarvestCapability.h"

TEST_CASE("HarvestCapability - a new harvester is empty and remembers no spice cell", "[units][harvest]")
{
    HarvestCapability harvest(700, 10);

    REQUIRE(harvest.credits() == 0);
    REQUIRE_FALSE(harvest.isFull());
    REQUIRE_FALSE(harvest.canUnload());
    REQUIRE(harvest.spiceCellMemory() == -1);
    REQUIRE_FALSE(harvest.staysAtGoalCell());
}

TEST_CASE("HarvestCapability - a harvester takes in its harvest amount once its harvest speed has passed", "[units][harvest]")
{
    HarvestCapability harvest(700, 10);

    REQUIRE_FALSE(harvest.harvest(2.0f));
    REQUIRE_FALSE(harvest.harvest(2.0f));
    REQUIRE(harvest.harvest(2.0f));
    REQUIRE(harvest.credits() == 10);

    // the timer restarts at 1, so the next harvest comes a tick sooner
    REQUIRE_FALSE(harvest.harvest(2.0f));
    REQUIRE(harvest.harvest(2.0f));
    REQUIRE(harvest.credits() == 20);
}

TEST_CASE("HarvestCapability - a full harvester takes in no more spice", "[units][harvest]")
{
    HarvestCapability harvest(20, 10);

    int ticks = 0;
    while (!harvest.isFull() && ticks < 100) {
        harvest.harvest(0.0f);
        ticks++;
    }

    REQUIRE(harvest.credits() == 20);
    REQUIRE(harvest.percentFull() == 100);
    REQUIRE_FALSE(harvest.harvest(0.0f));
    REQUIRE(harvest.credits() == 20);
}

TEST_CASE("HarvestCapability - a refinery takes out 5 credits each time its dump speed has passed", "[units][harvest]")
{
    HarvestCapability harvest(700, 12);
    harvest.harvest(0.0f);

    // harvesting and unloading share one timer: the harvest left it at 1
    REQUIRE_FALSE(harvest.isTimeToUnload(3.0f));
    REQUIRE(harvest.isTimeToUnload(3.0f));

    // after unloading the timer starts from 0
    REQUIRE_FALSE(harvest.isTimeToUnload(3.0f));
    REQUIRE_FALSE(harvest.isTimeToUnload(3.0f));
    REQUIRE(harvest.isTimeToUnload(3.0f));

    REQUIRE(harvest.unload() == 5);
    REQUIRE(harvest.unload() == 5);
    REQUIRE(harvest.unload() == 2);
    REQUIRE_FALSE(harvest.canUnload());
    REQUIRE(harvest.unload() == 0);
}

TEST_CASE("HarvestCapability - leaving a structure empties the harvester", "[units][harvest]")
{
    HarvestCapability harvest(700, 10);
    harvest.harvest(0.0f);

    harvest.empty();

    REQUIRE(harvest.credits() == 0);
    // the timer was reset as well: a full harvest speed passes before the next harvest
    REQUIRE_FALSE(harvest.harvest(1.0f));
    REQUIRE(harvest.harvest(1.0f));
}

TEST_CASE("HarvestCapability - a harvester remembers its spice cell and whether it stays at its goal", "[units][harvest]")
{
    HarvestCapability harvest(700, 10);

    harvest.rememberSpiceCell(1234);
    harvest.stayAtGoalCell(true);

    REQUIRE(harvest.spiceCellMemory() == 1234);
    REQUIRE(harvest.staysAtGoalCell());
}
