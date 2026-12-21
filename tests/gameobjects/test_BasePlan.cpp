#include <catch2/catch_test_macros.hpp>
#include "gameobjects/players/brains/BasePlan.hpp"

TEST_CASE("BasePlan - a destroyed structure is lost until its cell is built on again", "[ai][build]")
{
    brains::BasePlan plan;
    plan.structureCreated(100, structureID::WINDTRAP, 1);
    plan.structureCreated(200, structureID::REFINERY, 2);
    CHECK(plan.lostCount(structureID::WINDTRAP) == 0);
    CHECK_FALSE(plan.cellToRebuild(structureID::WINDTRAP));

    plan.structureDestroyed(1);
    CHECK(plan.lostCount(structureID::WINDTRAP) == 1);
    CHECK(plan.lostCount(structureID::REFINERY) == 0);
    CHECK(plan.cellToRebuild(structureID::WINDTRAP) == 100);

    plan.structureCreated(100, structureID::WINDTRAP, 3);
    CHECK(plan.lostCount(structureID::WINDTRAP) == 0);

    plan.structureDestroyed(3);
    CHECK(plan.lostCount(structureID::WINDTRAP) == 1);
}

TEST_CASE("BasePlan - the structure destroyed first is rebuilt first", "[ai][build]")
{
    brains::BasePlan plan;
    plan.structureCreated(100, structureID::WINDTRAP, 1);
    plan.structureCreated(200, structureID::WINDTRAP, 2);

    plan.structureDestroyed(2);
    plan.structureDestroyed(1);

    CHECK(plan.lostCount(structureID::WINDTRAP) == 2);
    CHECK(plan.cellToRebuild(structureID::WINDTRAP) == 200);

    plan.structureCreated(200, structureID::WINDTRAP, 3);
    CHECK(plan.cellToRebuild(structureID::WINDTRAP) == 100);
}

TEST_CASE("BasePlan - a structure that was never part of the base is not remembered as lost", "[ai][build]")
{
    brains::BasePlan plan;
    plan.structureDestroyed(7);
    CHECK(plan.lostCount(structureID::WINDTRAP) == 0);
}

TEST_CASE("BasePlan - a rebuild can move to another cell and is then done when a structure stands there", "[ai][build]")
{
    brains::BasePlan plan;
    plan.structureCreated(100, structureID::WINDTRAP, 1);
    plan.structureCreated(200, structureID::WINDTRAP, 2);
    plan.structureDestroyed(1);
    plan.structureDestroyed(2);

    plan.relocateRebuild(structureID::WINDTRAP, 300); // the one destroyed first
    CHECK(plan.cellToRebuild(structureID::WINDTRAP) == 300);
    CHECK(plan.lostCount(structureID::WINDTRAP) == 2);

    plan.structureCreated(300, structureID::WINDTRAP, 3);
    CHECK(plan.lostCount(structureID::WINDTRAP) == 1);
    CHECK(plan.cellToRebuild(structureID::WINDTRAP) == 200);

    plan.relocateRebuild(structureID::SILO, 5); // nothing lost of that type: nothing changes
    CHECK(plan.lostCount(structureID::SILO) == 0);
}

TEST_CASE("BasePlan - another type of structure on the cell of a destroyed one does not rebuild it", "[ai][build]")
{
    brains::BasePlan plan;
    plan.structureCreated(100, structureID::WINDTRAP, 1);
    plan.structureDestroyed(1);

    plan.structureCreated(100, structureID::SILO, 2);
    CHECK(plan.lostCount(structureID::WINDTRAP) == 1);
    CHECK(plan.cellToRebuild(structureID::WINDTRAP) == 100);

    plan.structureDestroyed(2);
    CHECK(plan.lostCount(structureID::SILO) == 1);
}

TEST_CASE("BasePlan - an abandoned rebuild is forgotten, the next one of its type stays", "[ai][build]")
{
    brains::BasePlan plan;
    plan.structureCreated(100, structureID::WINDTRAP, 1);
    plan.structureCreated(200, structureID::WINDTRAP, 2);
    plan.structureDestroyed(1);
    plan.structureDestroyed(2);

    plan.abandonRebuild(structureID::WINDTRAP); // the one destroyed first
    CHECK(plan.lostCount(structureID::WINDTRAP) == 1);
    CHECK(plan.cellToRebuild(structureID::WINDTRAP) == 200);

    plan.abandonRebuild(structureID::SILO); // nothing lost of that type: nothing changes
    CHECK(plan.lostCount(structureID::WINDTRAP) == 1);
}
