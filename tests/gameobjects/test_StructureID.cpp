#include <catch2/catch_test_macros.hpp>
#include "gameobjects/structures/StructureID.hpp"

TEST_CASE("isBaseStructure - walls and slabs do not show a base, real structures do", "[ai][structure]")
{
    CHECK_FALSE(isBaseStructure(structureID::WALL));
    CHECK_FALSE(isBaseStructure(structureID::SLAB1));
    CHECK_FALSE(isBaseStructure(structureID::SLAB4));
    CHECK(isBaseStructure(structureID::CONSTYARD));
    CHECK(isBaseStructure(structureID::TURRET));
}
