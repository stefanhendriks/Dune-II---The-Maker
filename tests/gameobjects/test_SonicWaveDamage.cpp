#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>
#include "gameobjects/projectiles/SonicWaveDamage.hpp"

using Catch::Approx;

TEST_CASE("SonicWaveDamage - full damage adjacent to the shooter, minimum at max range", "[bullet][sonic]")
{
    CHECK(sonicwave::distanceFactor(1.0, 9.0, 40) == Approx(1.0));
    CHECK(sonicwave::distanceFactor(9.0, 9.0, 40) == Approx(0.4));
    CHECK(sonicwave::distanceFactor(5.0, 9.0, 40) == Approx(0.7));
}

TEST_CASE("SonicWaveDamage - distance outside 1..range is clamped", "[bullet][sonic]")
{
    CHECK(sonicwave::distanceFactor(0.2, 9.0, 40) == Approx(1.0));
    CHECK(sonicwave::distanceFactor(20.0, 9.0, 40) == Approx(0.4));
    CHECK(sonicwave::distanceFactor(3.0, 1.0, 40) == Approx(1.0));
}

TEST_CASE("SonicWaveDamage - every unit hit weakens the wave", "[bullet][sonic]")
{
    CHECK(sonicwave::absorbFactor(0, 25) == Approx(1.0));
    CHECK(sonicwave::absorbFactor(1, 25) == Approx(0.75));
    CHECK(sonicwave::absorbFactor(3, 25) == Approx(0.421875));
    CHECK(sonicwave::absorbFactor(5, 0) == Approx(1.0));
}
