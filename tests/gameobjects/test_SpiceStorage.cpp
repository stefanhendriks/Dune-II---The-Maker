#include <catch2/catch_test_macros.hpp>
#include "gameobjects/players/brains/SpiceStorage.hpp"

TEST_CASE("storagePercentage - a whole percentage from 0 to 100", "[ai][player]")
{
    CHECK(brains::storagePercentage(0, 1000) == 0);
    CHECK(brains::storagePercentage(859, 1000) == 85);
    CHECK(brains::storagePercentage(1000, 1000) == 100);
    CHECK(brains::storagePercentage(2500, 1000) == 100); // starting credits above capacity
    CHECK(brains::storagePercentage(500, 0) == 0);
}
