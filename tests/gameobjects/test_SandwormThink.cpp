#include <catch2/catch_test_macros.hpp>
#include "gameobjects/players/brains/SandwormThink.hpp"

#include <set>
#include <utility>

using brains::CellId;
using brains::UnitId;

namespace {

struct FakeBlackboard : brains::AIBlackboard {
    std::vector<UnitId> worms;
    std::set<UnitId> busy;
    std::set<UnitId> waiting;
    std::optional<CellId> cell;
    mutable int cellRequests = 0;

    std::vector<UnitId> mySandworms() const override { return worms; }
    bool isIdle(UnitId unit) const override { return !busy.contains(unit); }
    bool isWaiting(UnitId unit) const override { return waiting.contains(unit); }
    std::optional<CellId> randomSandwormCell() const override
    {
        cellRequests++;
        return cell;
    }
};

struct FakeCommander : brains::AICommander {
    std::vector<std::pair<UnitId, CellId>> moved;
    std::vector<UnitId> died;

    void moveTo(UnitId unit, CellId cell) override { moved.emplace_back(unit, cell); }
    void die(UnitId unit) override { died.push_back(unit); }
};

}

TEST_CASE("Sandworm think - only idle worms that are not waiting get a cell", "[ai][sandworm]")
{
    FakeBlackboard blackboard;
    blackboard.worms = {UnitId{1}, UnitId{2}, UnitId{3}};
    blackboard.busy = {UnitId{1}};
    blackboard.waiting = {UnitId{2}};
    blackboard.cell = CellId{42};
    FakeCommander commander;

    brains::moveIdleSandworms(blackboard, commander);

    REQUIRE(blackboard.cellRequests == 1);
    REQUIRE(commander.moved == std::vector<std::pair<UnitId, CellId>>{{UnitId{3}, CellId{42}}});
    REQUIRE(commander.died.empty());
}

TEST_CASE("Sandworm think - a worm dies when no cell is found", "[ai][sandworm]")
{
    FakeBlackboard blackboard;
    blackboard.worms = {UnitId{1}};
    FakeCommander commander;

    brains::moveIdleSandworms(blackboard, commander);

    REQUIRE(commander.moved.empty());
    REQUIRE(commander.died == std::vector<UnitId>{UnitId{1}});
}
