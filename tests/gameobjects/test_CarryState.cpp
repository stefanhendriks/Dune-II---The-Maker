#include <catch2/catch_test_macros.hpp>
#include "gameobjects/units/CarryState.hpp"

TEST_CASE("CarryState - a unit starts with nothing to do with a carry-all", "[units][carry]")
{
    CarryState state;
    REQUIRE_FALSE(state.isAwaitingCarryAll());
    REQUIRE_FALSE(state.isCarried());
    REQUIRE_FALSE(state.isCarrying());
    REQUIRE(state.carryAllId() == -1);
    REQUIRE(state.carriedUnitId() == -1);
}

TEST_CASE("CarryState - a unit awaiting a carry-all knows which one", "[units][carry]")
{
    CarryState state;
    state.awaitCarryAll(7);
    REQUIRE(state.isAwaitingCarryAll());
    REQUIRE_FALSE(state.isCarried());
    REQUIRE(state.carryAllId() == 7);
}

TEST_CASE("CarryState - being picked up replaces awaiting, not adds to it", "[units][carry]")
{
    CarryState state;
    state.awaitCarryAll(7);
    state.beCarriedBy(7);
    REQUIRE_FALSE(state.isAwaitingCarryAll());
    REQUIRE(state.isCarried());
    REQUIRE(state.carryAllId() == 7);
    REQUIRE(state.isCarriedBy(7));
    REQUIRE_FALSE(state.isCarriedBy(8));
}

TEST_CASE("CarryState - a carry-all knows the unit it carries", "[units][carry]")
{
    CarryState state;
    state.carry(12);
    REQUIRE(state.isCarrying());
    REQUIRE(state.carriedUnitId() == 12);
    REQUIRE(state.carryAllId() == -1);
}

TEST_CASE("CarryState - stopAwaiting only lets go of the carry-all that was coming", "[units][carry]")
{
    CarryState state;
    state.awaitCarryAll(7);
    state.stopAwaiting(8);
    REQUIRE(state.isAwaitingCarryAll());
    state.stopAwaiting(7);
    REQUIRE_FALSE(state.isAwaitingCarryAll());

    state.beCarriedBy(7);
    state.stopAwaiting(7);
    REQUIRE(state.isCarried());
}

TEST_CASE("CarryState - clear returns to nothing", "[units][carry]")
{
    CarryState state;
    state.beCarriedBy(3);
    state.clear();
    REQUIRE_FALSE(state.isCarried());
    REQUIRE(state.carryAllId() == -1);
}
