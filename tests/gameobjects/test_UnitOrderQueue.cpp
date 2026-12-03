#include <catch2/catch_test_macros.hpp>
#include "gameobjects/units/UnitOrderQueue.hpp"

TEST_CASE("UnitOrderQueue - a new queue has no current order", "[units][orders]")
{
    UnitOrderQueue queue;
    REQUIRE(queue.empty());
    REQUIRE(queue.size() == 0);
    REQUIRE(queue.current() == nullptr);
    REQUIRE(queue.currentAs<n_MoveTo>() == nullptr);
}

TEST_CASE("UnitOrderQueue - completing the current order empties a queue of one", "[units][orders]")
{
    UnitOrderQueue queue;
    queue.replace(n_MoveTo{.cell = 10});
    queue.completeCurrent();

    REQUIRE(queue.empty());
    REQUIRE(queue.current() == nullptr);
}

TEST_CASE("UnitOrderQueue - completing without an order does nothing", "[units][orders]")
{
    UnitOrderQueue queue;
    queue.completeCurrent();
    REQUIRE(queue.empty());
}

TEST_CASE("UnitOrderQueue - clear drops the current order", "[units][orders]")
{
    UnitOrderQueue queue;
    queue.replace(n_MoveTo{.cell = 10});
    queue.clear();
    REQUIRE(queue.empty());
}

TEST_CASE("UnitOrderQueue - a sequence of orders replaces the current order", "[units][orders]")
{
    UnitOrderQueue queue;
    queue.replace(n_MoveTo{.cell = 10});
    queue.replace({n_Drop{.cell = 30, .unitMoveToCell = 40}, n_LeaveMap{}});

    REQUIRE(queue.size() == 2);
    REQUIRE(queue.currentAs<n_MoveTo>() == nullptr);
    REQUIRE(queue.currentAs<n_Drop>()->unitMoveToCell == 40);
}

TEST_CASE("n_ orders - each n_ order has its own name", "[units][orders]")
{
    REQUIRE(orderName(n_MoveTo{}) == "n_MoveTo");
    REQUIRE(orderName(n_MoveToStructure{}) == "n_MoveToStructure");
    REQUIRE(orderName(n_Capture{}) == "n_Capture");
    REQUIRE(orderName(n_Repair{}) == "n_Repair");
    REQUIRE(orderName(n_ReturnToRefinery{}) == "n_ReturnToRefinery");
    REQUIRE(orderName(n_Attack{}) == "n_Attack");
    REQUIRE(orderName(n_Harvest{}) == "n_Harvest");
    REQUIRE(orderName(n_UnloadSpice{}) == "n_UnloadSpice");
    REQUIRE(orderName(n_Pickup{}) == "n_Pickup");
    REQUIRE(orderName(n_Drop{}) == "n_Drop");
    REQUIRE(orderName(n_LeaveMap{}) == "n_LeaveMap");
    REQUIRE(orderName(n_Wait{}) == "n_Wait");
}

TEST_CASE("n_ orders - a move order becomes the current order with its cell", "[units][orders]")
{
    UnitOrderQueue queue;
    queue.replace(n_MoveTo{.cell = 10});

    REQUIRE(queue.size() == 1);
    REQUIRE(queue.currentAs<n_MoveTo>()->cell == 10);
}

TEST_CASE("n_ orders - an order to enter a structure keeps its structure and cell, and says why", "[units][orders]")
{
    UnitOrderQueue queue;
    queue.replace(enterOrderFor(INTENT_REPAIR, 5, 12));

    REQUIRE(queue.currentAs<n_MoveTo>() == nullptr);
    REQUIRE(queue.currentAs<n_Repair>()->structure == 5);
    REQUIRE(queue.currentAs<n_Repair>()->cell == 12);
    REQUIRE(structureTargetOf(*queue.current())->structure == 5);
    REQUIRE(intentOf(*queue.current()) == INTENT_REPAIR);
}

TEST_CASE("n_ orders - each intent has its own order to enter a structure", "[units][orders]")
{
    REQUIRE(std::holds_alternative<n_Capture>(enterOrderFor(INTENT_CAPTURE, 1, 2)));
    REQUIRE(std::holds_alternative<n_Repair>(enterOrderFor(INTENT_REPAIR, 1, 2)));
    REQUIRE(std::holds_alternative<n_ReturnToRefinery>(enterOrderFor(INTENT_RETURN_TO_REFINERY, 1, 2)));
    REQUIRE(std::holds_alternative<n_MoveToStructure>(enterOrderFor(INTENT_MOVE, 1, 2)));
    REQUIRE(intentOf(n_MoveTo{.cell = 3}) == INTENT_NONE);
    REQUIRE_FALSE(structureTargetOf(n_MoveTo{.cell = 3}).has_value());
}

TEST_CASE("n_ orders - an attack order replaces a move order", "[units][orders]")
{
    UnitOrderQueue queue;
    queue.replace(n_MoveTo{.cell = 10});
    queue.replace(n_Attack{.goalCell = 20, .attackUnit = 3, .chaseWhenOutOfRange = false});

    REQUIRE(queue.size() == 1);
    REQUIRE_FALSE(queue.contains<n_MoveTo>());
    REQUIRE(queue.currentAs<n_Attack>()->goalCell == 20);
    REQUIRE(queue.currentAs<n_Attack>()->attackUnit == 3);
    REQUIRE(queue.currentAs<n_Attack>()->attackStructure == -1);
    REQUIRE(queue.currentAs<n_Attack>()->attackCell == -1);
    REQUIRE_FALSE(queue.currentAs<n_Attack>()->chaseWhenOutOfRange);
}

TEST_CASE("n_ orders - an attack order chases a target out of range unless told otherwise", "[units][orders]")
{
    REQUIRE(n_Attack{}.chaseWhenOutOfRange);
}

TEST_CASE("n_ orders - a full harvester's unload order replaces its harvest order", "[units][orders]")
{
    UnitOrderQueue queue;
    queue.replace(n_Harvest{});
    REQUIRE(queue.currentAs<n_Harvest>() != nullptr);

    queue.replace(n_UnloadSpice{.retreatToBaseWhenNoRefinery = true});

    REQUIRE(queue.size() == 1);
    REQUIRE_FALSE(queue.contains<n_Harvest>());
    REQUIRE(queue.currentAs<n_UnloadSpice>()->retreatToBaseWhenNoRefinery);
}

TEST_CASE("n_ orders - a carry-all's pickup, drop and leave map are carried out front first", "[units][orders]")
{
    UnitOrderQueue queue;
    queue.replace({n_Pickup{.unitId = 4}, n_Drop{.cell = 30, .unitMoveToCell = 40}, n_LeaveMap{}});

    REQUIRE(queue.size() == 3);
    REQUIRE(queue.contains<n_LeaveMap>());
    REQUIRE(queue.currentAs<n_Pickup>()->unitId == 4);

    queue.completeCurrent();
    REQUIRE_FALSE(queue.contains<n_Pickup>());
    REQUIRE(queue.currentAs<n_Drop>()->cell == 30);
    REQUIRE(queue.currentAs<n_Drop>()->unitMoveToCell == 40);

    queue.completeCurrent();
    REQUIRE(queue.currentAs<n_LeaveMap>() != nullptr);

    queue.completeCurrent();
    REQUIRE(queue.empty());
}

TEST_CASE("n_ orders - a drop order without a cell to move to leaves the new unit where it is set down", "[units][orders]")
{
    REQUIRE(n_Drop{.cell = 30}.unitMoveToCell == -1);
}

TEST_CASE("n_ orders - a wait is over after exactly its number of thinkFast cycles", "[units][orders]")
{
    n_Wait wait{.thinkFastCycles = 5};

    for (int cycle = 1; cycle < 5; cycle++) {
        REQUIRE_FALSE(wait.countDown());
    }
    REQUIRE(wait.countDown());
}

TEST_CASE("n_ orders - a wait of no cycles is over at the first cycle", "[units][orders]")
{
    n_Wait wait{.thinkFastCycles = 0};
    REQUIRE(wait.countDown());
}

TEST_CASE("n_ orders - a wait is not an order, the order behind it stays current", "[units][orders]")
{
    UnitOrderQueue queue;
    queue.replace(n_MoveTo{.cell = 10});
    queue.waitFirst(2);

    REQUIRE(queue.isWaiting());
    REQUIRE(queue.currentAs<n_MoveTo>()->cell == 10);
    REQUIRE(queue.size() == 1);
    REQUIRE_FALSE(queue.empty());

    queue.completeCurrent();
    REQUIRE(queue.empty());
    REQUIRE(queue.isWaiting());
}

TEST_CASE("n_ orders - a wait counts down per thinkFast cycle and then is over", "[units][orders]")
{
    UnitOrderQueue queue;
    queue.replace(n_MoveTo{.cell = 10});
    queue.waitFirst(2);

    queue.countDownWait();
    REQUIRE(queue.isWaiting());
    REQUIRE(queue.waitCycles() == 1);

    queue.countDownWait();
    REQUIRE_FALSE(queue.isWaiting());
    REQUIRE(queue.waitCycles() == 0);
    REQUIRE(queue.currentAs<n_MoveTo>()->cell == 10);
}

TEST_CASE("n_ orders - a new wait restarts the wait in progress, no cycles ends it", "[units][orders]")
{
    UnitOrderQueue queue;
    queue.waitFirst(5);
    queue.waitFirst(3);
    REQUIRE(queue.waitCycles() == 3);

    queue.waitFirst(0);
    REQUIRE_FALSE(queue.isWaiting());
    REQUIRE(queue.empty());
}

TEST_CASE("n_ orders - a new order does not end the wait in progress", "[units][orders]")
{
    UnitOrderQueue queue;
    queue.replace(n_MoveTo{.cell = 10});
    queue.waitFirst(4);

    queue.replace(n_Attack{.attackUnit = 3});
    REQUIRE(queue.waitCycles() == 4);
    REQUIRE(queue.currentAs<n_Attack>()->attackUnit == 3);
    REQUIRE(queue.size() == 1);

    queue.replace({n_Pickup{.unitId = 2}, n_Drop{.cell = 9}});
    REQUIRE(queue.waitCycles() == 4);
    REQUIRE(queue.size() == 2);
}

TEST_CASE("n_ orders - orders that start with a wait replace the wait in progress", "[units][orders]")
{
    UnitOrderQueue queue;
    queue.waitFirst(4);

    queue.replace({n_Wait{.thinkFastCycles = 2}, n_MoveTo{.cell = 10}});
    REQUIRE(queue.waitCycles() == 2);
    REQUIRE(queue.currentAs<n_MoveTo>()->cell == 10);
    REQUIRE(queue.size() == 1);
}

TEST_CASE("n_ orders - clearing the queue ends the wait too", "[units][orders]")
{
    UnitOrderQueue queue;
    queue.replace(n_MoveTo{.cell = 10});
    queue.waitFirst(4);

    queue.clear();
    REQUIRE_FALSE(queue.isWaiting());
    REQUIRE(queue.empty());
}
