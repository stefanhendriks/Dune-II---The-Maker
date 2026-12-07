#include <catch2/catch_test_macros.hpp>
#include "gameobjects/players/brains/ScriptMemory.hpp"

using brains::ScriptValue;

TEST_CASE("ScriptMemory keeps the last value of a variable until cleared", "[ai][script]")
{
    brains::ScriptMemory memory;
    CHECK_FALSE(memory.getVar("panic_mode").has_value());

    memory.setVar("panic_mode", ScriptValue{1});
    memory.setVar("panic_mode", ScriptValue{0});
    CHECK(memory.getVar("panic_mode") == ScriptValue{0});

    memory.clearScriptVars();
    CHECK_FALSE(memory.getVar("panic_mode").has_value());
}
