#include <catch2/catch_test_macros.hpp>
#include "gameobjects/players/brains/EventSensors.hpp"

using brains::EventSensors;
using brains::ScriptMemory;
using brains::ScriptValue;

TEST_CASE("An alarm that is raised can be read, with the cell of the threat", "[ai][sensors]")
{
    ScriptMemory memory;
    EventSensors sensors;
    CHECK_FALSE(memory.getVar(EventSensors::BASE_ATTACKED).has_value());

    sensors.raise(memory, EventSensors::BASE_ATTACKED, 123);

    CHECK(memory.getVar(EventSensors::BASE_ATTACKED) == ScriptValue{1});
    CHECK(memory.getVar(EventSensors::THREAT_CELL) == ScriptValue{123});
    CHECK_FALSE(memory.getVar(EventSensors::HARVESTER_ATTACKED).has_value());
}

TEST_CASE("An alarm stays on until a rule sets it back to 0", "[ai][sensors]")
{
    ScriptMemory memory;
    EventSensors sensors;
    sensors.raise(memory, EventSensors::UNIT_ATTACKED, 5);

    sensors.think(memory);
    CHECK(memory.getVar(EventSensors::UNIT_ATTACKED) == ScriptValue{1});

    memory.setVar(EventSensors::UNIT_ATTACKED, ScriptValue{0}); // what a rule does
    sensors.think(memory);
    CHECK(memory.getVar(EventSensors::UNIT_ATTACKED) == ScriptValue{0});

    // the timeout of a handled alarm does not clear a later one early
    sensors.raise(memory, EventSensors::UNIT_ATTACKED, 6);
    for (int i = 0; i < EventSensors::ALARM_TIMEOUT_TICKS - 1; i++) {
        sensors.think(memory);
    }
    CHECK(memory.getVar(EventSensors::UNIT_ATTACKED) == ScriptValue{1});
}

TEST_CASE("An alarm nobody handled is cleared after the timeout", "[ai][sensors]")
{
    ScriptMemory memory;
    EventSensors sensors;
    sensors.raise(memory, EventSensors::BASE_ATTACKED, 77);

    for (int i = 0; i < EventSensors::ALARM_TIMEOUT_TICKS - 1; i++) {
        sensors.think(memory);
    }
    CHECK(memory.getVar(EventSensors::BASE_ATTACKED) == ScriptValue{1});

    sensors.think(memory);
    CHECK(memory.getVar(EventSensors::BASE_ATTACKED) == ScriptValue{0});
    CHECK(memory.getVar(EventSensors::THREAT_CELL) == ScriptValue{77});
}

TEST_CASE("Raising an alarm again starts its timeout over", "[ai][sensors]")
{
    ScriptMemory memory;
    EventSensors sensors;
    sensors.raise(memory, EventSensors::HARVESTER_ATTACKED, 1);
    for (int i = 0; i < EventSensors::ALARM_TIMEOUT_TICKS - 1; i++) {
        sensors.think(memory);
    }

    sensors.raise(memory, EventSensors::HARVESTER_ATTACKED, 2);
    sensors.think(memory);

    CHECK(memory.getVar(EventSensors::HARVESTER_ATTACKED) == ScriptValue{1});
    CHECK(memory.getVar(EventSensors::THREAT_CELL) == ScriptValue{2});
}

TEST_CASE("Alarms time out on their own", "[ai][sensors]")
{
    ScriptMemory memory;
    EventSensors sensors;
    sensors.raise(memory, EventSensors::BASE_ATTACKED, 1);
    for (int i = 0; i < 10; i++) {
        sensors.think(memory);
    }
    sensors.raise(memory, EventSensors::UNIT_ATTACKED, 1);

    for (int i = 0; i < EventSensors::ALARM_TIMEOUT_TICKS - 10; i++) {
        sensors.think(memory);
    }
    CHECK(memory.getVar(EventSensors::BASE_ATTACKED) == ScriptValue{0});
    CHECK(memory.getVar(EventSensors::UNIT_ATTACKED) == ScriptValue{1});
}

TEST_CASE("The timer of an alarm counts down, starts over with a new hit and is 0 when handled or cleared", "[ai][sensors]")
{
    ScriptMemory memory;
    EventSensors sensors;
    CHECK(sensors.ticksLeft(memory, EventSensors::BASE_ATTACKED) == 0);

    sensors.raise(memory, EventSensors::BASE_ATTACKED, 1);
    CHECK(sensors.ticksLeft(memory, EventSensors::BASE_ATTACKED) == EventSensors::ALARM_TIMEOUT_TICKS);
    CHECK(sensors.ticksLeft(memory, EventSensors::UNIT_ATTACKED) == 0);

    sensors.think(memory);
    sensors.think(memory);
    CHECK(sensors.ticksLeft(memory, EventSensors::BASE_ATTACKED) == EventSensors::ALARM_TIMEOUT_TICKS - 2);

    sensors.raise(memory, EventSensors::BASE_ATTACKED, 1);
    CHECK(sensors.ticksLeft(memory, EventSensors::BASE_ATTACKED) == EventSensors::ALARM_TIMEOUT_TICKS);

    memory.setVar(EventSensors::BASE_ATTACKED, ScriptValue{0});
    CHECK(sensors.ticksLeft(memory, EventSensors::BASE_ATTACKED) == 0); // at once, before the next think
    sensors.think(memory);
    CHECK(sensors.ticksLeft(memory, EventSensors::BASE_ATTACKED) == 0);

    sensors.raise(memory, EventSensors::HARVESTER_ATTACKED, 1);
    for (int i = 0; i < EventSensors::ALARM_TIMEOUT_TICKS; i++) {
        sensors.think(memory);
    }
    CHECK(sensors.ticksLeft(memory, EventSensors::HARVESTER_ATTACKED) == 0);
}

TEST_CASE("An alarm with its own timeout lasts that long, the others keep the default", "[ai][sensors]")
{
    ScriptMemory memory;
    EventSensors sensors;
    sensors.setTimeout(EventSensors::BASE_ATTACKED, 3);

    sensors.raise(memory, EventSensors::BASE_ATTACKED, 1);
    sensors.raise(memory, EventSensors::UNIT_ATTACKED, 1);
    CHECK(sensors.ticksLeft(memory, EventSensors::BASE_ATTACKED) == 3);
    CHECK(sensors.ticksLeft(memory, EventSensors::UNIT_ATTACKED) == EventSensors::ALARM_TIMEOUT_TICKS);

    sensors.think(memory);
    sensors.think(memory);
    CHECK(memory.getVar(EventSensors::BASE_ATTACKED) == ScriptValue{1});
    sensors.think(memory);
    CHECK(memory.getVar(EventSensors::BASE_ATTACKED) == ScriptValue{0});
    CHECK(memory.getVar(EventSensors::UNIT_ATTACKED) == ScriptValue{1});

    sensors.setTimeout(EventSensors::UNIT_ATTACKED, 0); // at least 1
    sensors.raise(memory, EventSensors::UNIT_ATTACKED, 1);
    CHECK(sensors.ticksLeft(memory, EventSensors::UNIT_ATTACKED) == 1);
}

TEST_CASE("Ticks since an alarm count from the last hit, whatever happens to the alarm", "[ai][sensors]")
{
    ScriptMemory memory;
    EventSensors sensors;
    CHECK(sensors.ticksSince(EventSensors::BASE_ATTACKED) == EventSensors::NEVER_RAISED);
    sensors.think(memory);
    CHECK(sensors.ticksSince(EventSensors::BASE_ATTACKED) == EventSensors::NEVER_RAISED);

    sensors.raise(memory, EventSensors::BASE_ATTACKED, 1);
    sensors.think(memory);
    sensors.think(memory);
    CHECK(sensors.ticksSince(EventSensors::BASE_ATTACKED) == 2);
    CHECK(sensors.ticksSince(EventSensors::UNIT_ATTACKED) == EventSensors::NEVER_RAISED);

    memory.setVar(EventSensors::BASE_ATTACKED, ScriptValue{0}); // handled
    sensors.think(memory);
    CHECK(sensors.ticksSince(EventSensors::BASE_ATTACKED) == 3);

    sensors.raise(memory, EventSensors::BASE_ATTACKED, 1); // a new hit starts over
    CHECK(sensors.ticksSince(EventSensors::BASE_ATTACKED) == 0);

    for (int i = 0; i < EventSensors::ALARM_TIMEOUT_TICKS + 10; i++) {
        sensors.think(memory);
    }
    CHECK(memory.getVar(EventSensors::BASE_ATTACKED) == ScriptValue{0}); // timed out
    CHECK(sensors.ticksSince(EventSensors::BASE_ATTACKED) == EventSensors::ALARM_TIMEOUT_TICKS + 10);
}

TEST_CASE("Every alarm is known as an alarm, the threat cell is not", "[ai][sensors]")
{
    for (const auto alarm : EventSensors::ALARMS) {
        CHECK(EventSensors::isAlarm(alarm));
    }
    CHECK_FALSE(EventSensors::isAlarm(EventSensors::THREAT_CELL));
    CHECK_FALSE(EventSensors::isAlarm("money"));
}

TEST_CASE("EventSensors - an alarm without an attacker keeps the threat cell", "[ai][sensors]")
{
    ScriptMemory memory;
    EventSensors sensors;
    sensors.raise(memory, EventSensors::BASE_ATTACKED, 123);

    sensors.raise(memory, EventSensors::STRUCTURE_DECAYED);

    REQUIRE(memory.getVar(EventSensors::STRUCTURE_DECAYED) == ScriptValue{1});
    REQUIRE(memory.getVar(EventSensors::THREAT_CELL) == ScriptValue{123});
}
