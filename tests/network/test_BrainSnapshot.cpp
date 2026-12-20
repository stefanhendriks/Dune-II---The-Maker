/**
 * @file test_BrainSnapshot.cpp
 *
 * Dune 2 - The Maker
 *
 * @author Stefan Hendriks & the D2TM Team
 * @www http://www.dune2themaker.com
 * @copyright Copyright (c) 2002 - 2026 Stefan Hendriks and contributors
 * @license This software is released under the MIT License. See LICENSE.md.
 *
 * Note: Dune 2 is a trademark of Westwood Studios/Electronic Arts.
 *
 * This is a non-commercial educational project.
 */


#include <catch2/catch_test_macros.hpp>
#include "network/BrainSnapshot.hpp"

TEST_CASE("brainToLine - a worm rule and a variable make the documented line", "[network][brain]")
{
    BrainSnapshot snapshot;
    snapshot.tick = 812;
    snapshot.player = 3;
    snapshot.brain = "Sandworm Classic";
    snapshot.vars = {{"eat_count", 2}};
    brains::RuleSnapshot hunt;
    hunt.name = "Hunt";
    hunt.priority = 5;
    hunt.action = brains::RuleAction::ATTACK_UNIT;
    hunt.cooldown = 10;
    hunt.cooldownMax = 10;
    hunt.left = 4;
    hunt.when = true;
    snapshot.rules = {hunt};

    REQUIRE(brainToLine(snapshot) ==
            R"({"v":1,"tick":812,"player":3,"brain":"Sandworm Classic","paused":0,"vars":{"eat_count":2},)"
            R"("rules":[{"name":"Hunt","prio":5,"action":"attack_unit","game_rule":false,"weight":1,"cooldown":10,)"
            R"("cooldown_max":10,"left":4,"when":true,"fired":false,"blocked":""}],"reads":{},"squads":[]})");
}

TEST_CASE("brainToLine - several rules, blocked reasons and text that needs escaping", "[network][brain]")
{
    BrainSnapshot snapshot;
    snapshot.brain = "a \"quoted\" \\ name\n";
    snapshot.paused = 3;
    snapshot.vars = {{"a", 1}, {"b", -2}};
    brains::RuleSnapshot build;
    build.name = "Build";
    build.action = brains::RuleAction::BUILD_STRUCTURE;
    build.gameRule = true;
    build.fired = true;
    brains::RuleSnapshot place = build;
    place.name = "Place";
    place.action = brains::RuleAction::PLACE_STRUCTURE;
    place.fired = false;
    place.blocked = brains::RuleBlock::CHANNEL;
    brains::RuleSnapshot train = place;
    train.name = "Train";
    train.blocked = brains::RuleBlock::COMMANDER;
    snapshot.rules = {build, place, train};

    const std::string line = brainToLine(snapshot);
    CHECK(line.find(R"("brain":"a \"quoted\" \\ name\n","paused":3,"vars":{"a":1,"b":-2})") != std::string::npos);
    CHECK(line.find(R"("action":"build_structure","game_rule":true)") != std::string::npos);
    CHECK(line.find(R"("fired":true,"blocked":"")") != std::string::npos);
    CHECK(line.find(R"("blocked":"channel")") != std::string::npos);
    CHECK(line.find(R"("blocked":"commander")") != std::string::npos);
    CHECK(line.find('\n') == std::string::npos);
}

TEST_CASE("brainToLine - no variables and no rules", "[network][brain]")
{
    BrainSnapshot snapshot;
    snapshot.brain = "Empty";
    REQUIRE(brainToLine(snapshot) == R"({"v":1,"tick":0,"player":-1,"brain":"Empty","paused":0,"vars":{},"rules":[],"reads":{},"squads":[]})");
}

TEST_CASE("brainToLine - the game values and the squads", "[network][brain]")
{
    BrainSnapshot snapshot;
    snapshot.reads = {{"money()", 900}, {"reserved_money()", 300}};
    snapshot.squads = {{1, "Trike x1, Quad x2", "cell 1204"}, {2, "", ""}};

    CHECK(brainToLine(snapshot).ends_with(
        R"x("rules":[],"reads":{"money()":900,"reserved_money()":300},)x"
        R"x("squads":[{"id":1,"units":"Trike x1, Quad x2","target":"cell 1204"},{"id":2,"units":"","target":""}]})x"));
}
