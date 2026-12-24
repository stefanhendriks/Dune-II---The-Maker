#include <catch2/catch_test_macros.hpp>
#include "gameobjects/projectiles/WaveHitLog.hpp"

TEST_CASE("WaveHitLog - an enemy is damaged once per wave", "[bullet][sonic]")
{
    WaveHitLog log;
    CHECK(log.shouldDamage(5, false));
    CHECK_FALSE(log.shouldDamage(5, false));
    CHECK(log.shouldDamage(6, false));
}

TEST_CASE("WaveHitLog - friendly objects are never damaged", "[bullet][sonic]")
{
    WaveHitLog log;
    CHECK_FALSE(log.shouldDamage(5, true));
    CHECK_FALSE(log.shouldDamage(5, true));
}

TEST_CASE("WaveHitLog - clear forgets what was hit", "[bullet][sonic]")
{
    WaveHitLog log;
    CHECK(log.shouldDamage(5, false));
    log.clear();
    CHECK(log.shouldDamage(5, false));
}
