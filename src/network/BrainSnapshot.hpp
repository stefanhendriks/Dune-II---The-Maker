/**
 * @file BrainSnapshot.hpp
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


#pragma once

#include "gameobjects/players/brains/AIRuleRunner.hpp"

#include <cstdint>
#include <string>
#include <utility>
#include <vector>

// What a brain debug viewer gets of one player's brain at one moment, as plain data.
struct BrainSnapshot {
    std::uint64_t tick = 0; // set by the feed: counts the frames since the client subscribed, from 1
    int player = -1;
    std::string brain; // name of the rule set
    int paused = 0; // brain ticks that no rule is checked
    std::vector<std::pair<std::string, int>> vars;
    std::vector<brains::RuleSnapshot> rules; // highest priority first
    std::vector<std::pair<std::string, int>> reads; // game values by call, such as money()
    std::vector<brains::SquadSnapshot> squads;
};

// The name of an action as it is written in a rule file, so a viewer shows what the author wrote
const char *ruleActionName(brains::RuleAction action);

// One JSON line (without line ending), version 1:
// {"v":1,"tick":812,"player":3,"brain":"Sandworm Classic","paused":0,"vars":{"eat_count":2},"rules":[{"name":"Hunt",
//  "prio":5,"action":"attack_unit","game_rule":false,"weight":1,"cooldown":10,"cooldown_max":10,"left":4,"when":true,
//  "fired":false,"blocked":""}],"reads":{"money()":900},"squads":[{"id":1,"units":"Trike x1","target":"cell 1204"}]}
// blocked is "", "queue", "channel" or "commander".
std::string brainToLine(const BrainSnapshot &snapshot);
