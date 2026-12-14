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
