#include <catch2/catch_test_macros.hpp>
#include "gameobjects/players/brains/Squads.hpp"

using brains::CellId;
using brains::SquadDestination;
using brains::SquadId;
using brains::UnitId;

TEST_CASE("Squads - units join a squad and leave it when they are removed", "[ai][squad]")
{
    brains::Squads squads;
    squads.add(SquadId{1}, UnitId{10});
    squads.add(SquadId{1}, UnitId{11});
    squads.add(SquadId{2}, UnitId{12});
    CHECK(squads.size(SquadId{1}) == 2);
    CHECK(squads.size(SquadId{2}) == 1);
    CHECK(squads.size(SquadId{3}) == 0);

    squads.remove(UnitId{10});
    CHECK(squads.members(SquadId{1}) == std::vector<UnitId>{UnitId{11}});
    squads.remove(UnitId{99});
    CHECK(squads.size(SquadId{1}) == 1);
}

TEST_CASE("Squads - an enemy that is gone is no longer the target of the squads that attacked it", "[ai][squad]")
{
    brains::Squads squads;
    squads.setTarget(SquadId{1}, UnitId{7});
    squads.setTarget(SquadId{2}, brains::StructureId{7});
    squads.setTarget(SquadId{3}, UnitId{7});

    CHECK(squads.squadsTargeting(UnitId{7}) == std::vector<SquadId>{SquadId{1}, SquadId{3}});
    for (SquadId squad : squads.squadsTargeting(UnitId{7})) {
        squads.clearTarget(squad);
    }
    CHECK_FALSE(squads.target(SquadId{1}));
    CHECK(squads.target(SquadId{2}) == SquadDestination{brains::StructureId{7}});
}

TEST_CASE("Squads - releasing a squad returns its units and forgets its target", "[ai][squad]")
{
    brains::Squads squads;
    squads.add(SquadId{1}, UnitId{10});
    CHECK_FALSE(squads.target(SquadId{1}));
    squads.setTarget(SquadId{1}, CellId{55});
    CHECK(squads.target(SquadId{1}) == SquadDestination{CellId{55}});

    CHECK(squads.release(SquadId{1}) == std::vector<UnitId>{UnitId{10}});
    CHECK(squads.size(SquadId{1}) == 0);
    CHECK_FALSE(squads.target(SquadId{1}));
    CHECK(squads.release(SquadId{1}).empty());
}
