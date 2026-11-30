#include <catch2/catch_test_macros.hpp>
#include "gameobjects/units/UnitOrderQueue.hpp"

static UnitOrder moveOrder(int goalCell)
{
    UnitOrder order;
    order.kind = eUnitOrderKind::MOVE;
    order.goalCell = goalCell;
    return order;
}

TEST_CASE("UnitOrderQueue - a new queue has no current order", "[units][orders]")
{
    UnitOrderQueue queue;
    REQUIRE(queue.empty());
    REQUIRE(queue.size() == 0);
    REQUIRE(queue.current() == nullptr);
    REQUIRE(queue.currentAs<UnitOrder>() == nullptr);
}

TEST_CASE("UnitOrderQueue - a given order becomes the current order", "[units][orders]")
{
    UnitOrderQueue queue;
    queue.replace(moveOrder(10));

    REQUIRE(queue.size() == 1);
    REQUIRE(queue.current() != nullptr);
    REQUIRE(queue.currentAs<UnitOrder>() != nullptr);
    REQUIRE(queue.currentAs<UnitOrder>()->kind == eUnitOrderKind::MOVE);
    REQUIRE(queue.currentAs<UnitOrder>()->goalCell == 10);
}

TEST_CASE("UnitOrderQueue - a new order replaces the current order", "[units][orders]")
{
    UnitOrderQueue queue;
    queue.replace(moveOrder(10));

    UnitOrder attack;
    attack.kind = eUnitOrderKind::ATTACK;
    attack.goalCell = 20;
    attack.attackUnit = 3;
    queue.replace(attack);

    REQUIRE(queue.size() == 1);
    REQUIRE(queue.currentAs<UnitOrder>()->kind == eUnitOrderKind::ATTACK);
    REQUIRE(queue.currentAs<UnitOrder>()->goalCell == 20);
    REQUIRE(queue.currentAs<UnitOrder>()->attackUnit == 3);
}

TEST_CASE("UnitOrderQueue - completing the current order empties a queue of one", "[units][orders]")
{
    UnitOrderQueue queue;
    queue.replace(moveOrder(10));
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
    queue.replace(moveOrder(10));
    queue.clear();
    REQUIRE(queue.empty());
}

TEST_CASE("UnitOrderQueue - a sequence of orders is carried out front first", "[units][orders]")
{
    UnitOrderQueue queue;
    queue.replace({PickupUnitOrder{.unitId = 4}, DropUnitOrder{.cell = 30}, LeaveMapOrder{}});

    REQUIRE(queue.size() == 3);
    REQUIRE(queue.currentAs<PickupUnitOrder>() != nullptr);
    REQUIRE(queue.currentAs<PickupUnitOrder>()->unitId == 4);
    REQUIRE(queue.currentAs<DropUnitOrder>() == nullptr);

    queue.completeCurrent();
    REQUIRE(queue.currentAs<DropUnitOrder>() != nullptr);
    REQUIRE(queue.currentAs<DropUnitOrder>()->cell == 30);
    REQUIRE(queue.currentAs<DropUnitOrder>()->unitMoveToCell == -1);

    queue.completeCurrent();
    REQUIRE(queue.currentAs<LeaveMapOrder>() != nullptr);

    queue.completeCurrent();
    REQUIRE(queue.empty());
}

TEST_CASE("UnitOrderQueue - a sequence of orders replaces the current order", "[units][orders]")
{
    UnitOrderQueue queue;
    queue.replace(moveOrder(10));
    queue.replace({DropUnitOrder{.cell = 30, .unitMoveToCell = 40}, LeaveMapOrder{}});

    REQUIRE(queue.size() == 2);
    REQUIRE(queue.currentAs<UnitOrder>() == nullptr);
    REQUIRE(queue.currentAs<DropUnitOrder>()->unitMoveToCell == 40);
}

TEST_CASE("UnitOrderQueue - contains finds an order of a type anywhere in the queue", "[units][orders]")
{
    UnitOrderQueue queue;
    REQUIRE_FALSE(queue.contains<LeaveMapOrder>());

    queue.replace({PickupUnitOrder{.unitId = 4}, DropUnitOrder{.cell = 30}, LeaveMapOrder{}});
    REQUIRE(queue.contains<PickupUnitOrder>());
    REQUIRE(queue.contains<LeaveMapOrder>());
    REQUIRE_FALSE(queue.contains<UnitOrder>());

    queue.completeCurrent();
    REQUIRE_FALSE(queue.contains<PickupUnitOrder>());
    REQUIRE(queue.contains<LeaveMapOrder>());
}

TEST_CASE("UnitOrderQueue - a full harvester's unload order replaces its harvest order", "[units][orders]")
{
    UnitOrderQueue queue;
    queue.replace(HarvestOrder{});
    REQUIRE(queue.currentAs<HarvestOrder>() != nullptr);

    queue.replace(UnloadSpiceOrder{.retreatToBaseWhenNoRefinery = true});

    REQUIRE(queue.size() == 1);
    REQUIRE_FALSE(queue.contains<HarvestOrder>());
    REQUIRE(queue.currentAs<UnloadSpiceOrder>() != nullptr);
    REQUIRE(queue.currentAs<UnloadSpiceOrder>()->retreatToBaseWhenNoRefinery);
}

TEST_CASE("orderName - each kind of order has its own name", "[units][orders]")
{
    UnitOrder attack;
    attack.kind = eUnitOrderKind::ATTACK;

    REQUIRE(orderName(moveOrder(10)) == "MoveOrder");
    REQUIRE(orderName(attack) == "AttackOrder");
    REQUIRE(orderName(PickupUnitOrder{}) == "PickupUnitOrder");
    REQUIRE(orderName(DropUnitOrder{}) == "DropUnitOrder");
    REQUIRE(orderName(LeaveMapOrder{}) == "LeaveMapOrder");
    REQUIRE(orderName(HarvestOrder{}) == "HarvestOrder");
    REQUIRE(orderName(UnloadSpiceOrder{}) == "UnloadSpiceOrder");
    REQUIRE(orderName(WaitOrder{}) == "WaitOrder");
}

TEST_CASE("UnitOrderQueue - a wait order is over after exactly its number of thinkFast cycles", "[units][orders]")
{
    WaitOrder wait{.thinkFastCycles = 5};

    for (int cycle = 1; cycle < 5; cycle++) {
        REQUIRE_FALSE(wait.countDown());
    }
    REQUIRE(wait.countDown());
}

TEST_CASE("UnitOrderQueue - a wait order of no cycles is over at the first cycle", "[units][orders]")
{
    WaitOrder wait{.thinkFastCycles = 0};
    REQUIRE(wait.countDown());
}

TEST_CASE("UnitOrderQueue - a current wait order counts down in the queue, then the next order is carried out", "[units][orders]")
{
    UnitOrderQueue queue;
    queue.replace({WaitOrder{.thinkFastCycles = 2}, moveOrder(10)});

    REQUIRE_FALSE(queue.currentAs<WaitOrder>()->countDown());
    REQUIRE(queue.currentAs<WaitOrder>()->thinkFastCycles == 1);
    REQUIRE(queue.currentAs<WaitOrder>()->countDown());

    queue.completeCurrent();
    REQUIRE(queue.currentAs<UnitOrder>()->goalCell == 10);
}

TEST_CASE("n_ orders - each n_ order has its own name", "[units][orders]")
{
    REQUIRE(orderName(n_MoveTo{}) == "n_MoveTo");
    REQUIRE(orderName(n_EnterStructure{}) == "n_EnterStructure");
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
    queue.replace(n_MoveTo{.cell = 10, .unitToPickup = 2});

    REQUIRE(queue.size() == 1);
    REQUIRE(queue.currentAs<n_MoveTo>()->cell == 10);
    REQUIRE(queue.currentAs<n_MoveTo>()->unitToPickup == 2);
}

TEST_CASE("n_ orders - an enter structure order keeps its structure, cell and intent", "[units][orders]")
{
    UnitOrderQueue queue;
    queue.replace(n_EnterStructure{.structure = 5, .cell = 12, .intent = INTENT_REPAIR});

    REQUIRE(queue.currentAs<n_MoveTo>() == nullptr);
    REQUIRE(queue.currentAs<n_EnterStructure>()->structure == 5);
    REQUIRE(queue.currentAs<n_EnterStructure>()->cell == 12);
    REQUIRE(queue.currentAs<n_EnterStructure>()->intent == INTENT_REPAIR);
    REQUIRE(queue.currentAs<n_EnterStructure>()->unitToPickup == -1);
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

TEST_CASE("n_ orders - a current wait counts down in the queue, then the next order is current", "[units][orders]")
{
    UnitOrderQueue queue;
    queue.replace({n_Wait{.thinkFastCycles = 2}, n_MoveTo{.cell = 10}});

    REQUIRE_FALSE(queue.currentAs<n_Wait>()->countDown());
    REQUIRE(queue.currentAs<n_Wait>()->thinkFastCycles == 1);
    REQUIRE(queue.currentAs<n_Wait>()->countDown());

    queue.completeCurrent();
    REQUIRE(queue.currentAs<n_MoveTo>()->cell == 10);
}
