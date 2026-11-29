#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>
#include "gameobjects/units/FlyCapability.h"

#include <cmath>

using Catch::Matchers::WithinAbs;

TEST_CASE("FlyCapability - facing its goal, an aircraft flies straight at it", "[units][fly]")
{
    s_FlightStep step = FlyCapability::step(100.0f, 100.0f, 10, 10, Facing::RIGHT, 20, 10);

    REQUIRE(step.facingToGoal == Facing::RIGHT);
    REQUIRE_THAT(step.posX, WithinAbs(100.0 + FlyCapability::kPixelsPerStep, 0.001));
    REQUIRE_THAT(step.posY, WithinAbs(100.0, 0.001));
}

TEST_CASE("FlyCapability - not facing its goal, an aircraft flies straight ahead where it faces", "[units][fly]")
{
    s_FlightStep step = FlyCapability::step(100.0f, 100.0f, 10, 10, Facing::UP, 20, 10);

    REQUIRE(step.facingToGoal == Facing::RIGHT);
    REQUIRE_THAT(step.posX, WithinAbs(100.0, 0.001));
    REQUIRE_THAT(step.posY, WithinAbs(100.0 - FlyCapability::kPixelsPerStep, 0.001));
}

TEST_CASE("FlyCapability - flying diagonally covers the same distance per step", "[units][fly]")
{
    s_FlightStep step = FlyCapability::step(100.0f, 100.0f, 10, 10, Facing::DOWNLEFT, 10, 0);

    double diagonal = FlyCapability::kPixelsPerStep / std::sqrt(2.0);
    REQUIRE(step.facingToGoal == Facing::UP);
    REQUIRE_THAT(step.posX, WithinAbs(100.0 - diagonal, 0.001));
    REQUIRE_THAT(step.posY, WithinAbs(100.0 + diagonal, 0.001));
}

TEST_CASE("FlyCapability - an aircraft far from its goal and the map border turns at its own speed", "[units][fly]")
{
    REQUIRE_THAT(FlyCapability::turnSpeed(4.0f, 20.0, 32, 32, 64, 64), WithinAbs(4.0, 0.001));
}

TEST_CASE("FlyCapability - an aircraft turns faster the closer it is to its goal", "[units][fly]")
{
    REQUIRE_THAT(FlyCapability::turnSpeed(4.0f, 4.0, 32, 32, 64, 64), WithinAbs(2.0, 0.001));
    REQUIRE_THAT(FlyCapability::turnSpeed(4.0f, 0.0, 32, 32, 64, 64), WithinAbs(0.0, 0.001));
}

TEST_CASE("FlyCapability - an aircraft near the map border, away from its goal, does not wait to turn", "[units][fly]")
{
    REQUIRE_THAT(FlyCapability::turnSpeed(4.0f, 20.0, 3, 32, 64, 64), WithinAbs(0.0, 0.001));
    REQUIRE_THAT(FlyCapability::turnSpeed(4.0f, 20.0, 60, 32, 64, 64), WithinAbs(0.0, 0.001));
    REQUIRE_THAT(FlyCapability::turnSpeed(4.0f, 20.0, 32, 3, 64, 64), WithinAbs(0.0, 0.001));
    REQUIRE_THAT(FlyCapability::turnSpeed(4.0f, 20.0, 32, 60, 64, 64), WithinAbs(0.0, 0.001));
    REQUIRE_THAT(FlyCapability::turnSpeed(4.0f, 20.0, 4, 59, 64, 64), WithinAbs(4.0, 0.001));
}

TEST_CASE("FlyCapability - a new aircraft flies at full speed", "[units][fly]")
{
    FlyCapability fly;
    REQUIRE(fly.takeSlowDown() == 0);
}

TEST_CASE("FlyCapability - after a pickup or drop an aircraft speeds up slowly", "[units][fly]")
{
    FlyCapability fly;
    fly.speedUpSlowly();

    REQUIRE(fly.takeSlowDown() == 15);
    REQUIRE(fly.takeSlowDown() == 14);

    int steps = 2;
    while (fly.takeSlowDown() > 0) {
        steps++;
    }
    REQUIRE(steps == 281);
    REQUIRE(fly.takeSlowDown() == 0);
}

TEST_CASE("FlyCapability - nearing its goal, a carry-all slows down and blows up sand dust", "[units][fly]")
{
    FlyCapability fly;

    REQUIRE_FALSE(fly.approachGoal(4, false));
    REQUIRE(fly.takeSlowDown() == 0);

    REQUIRE(fly.approachGoal(2, false));
    REQUIRE(fly.takeSlowDown() == 72 / 20);
}

TEST_CASE("FlyCapability - nearing its goal, a frigate slows down earlier and blows up no dust", "[units][fly]")
{
    FlyCapability fly;

    REQUIRE_FALSE(fly.approachGoal(6, true));
    REQUIRE(fly.takeSlowDown() == 0);

    REQUIRE_FALSE(fly.approachGoal(3, true));
    REQUIRE(fly.takeSlowDown() == 108 / 20);
}
