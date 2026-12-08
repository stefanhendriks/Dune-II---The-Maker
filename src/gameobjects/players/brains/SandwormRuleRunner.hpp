/**
 * @file SandwormRuleRunner.hpp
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

#include "AICommander.hpp"
#include "AIRule.hpp"

namespace brains {

// Runs the sandworm rules.
// A rule about a worm is checked once every COOLDOWN brain ticks, for all worms at once. A worm gets at most
// one rule per tick: the one with the highest PRIORITY of which all conditions hold.
// A game rule (create_worm(), or SET without conditions about a worm) runs on its own: its COOLDOWN only counts
// while its conditions hold.
class SandwormRuleRunner {
public:
    SandwormRuleRunner() = default;

    explicit SandwormRuleRunner(const AIRuleSet &ruleSet);

    // call once every brain tick. Without controlsWorms only the game rules run.
    void think(const AIBlackboard &blackboard, ScriptMemory &memory, AICommander &commander, bool controlsWorms);

private:
    struct ScheduledRule {
        AIRule rule;
        int ticksWaited = 0;
        std::optional<int> ticksLeft{}; // of a game rule
    };

    std::vector<ScheduledRule> m_rules; // highest priority first
    std::map<std::string, ScriptValue> m_stateVariables; // start values

    static void thinkGameRule(ScheduledRule &scheduled, const AIBlackboard &blackboard, ScriptMemory &memory,
                              AICommander &commander);

    void thinkWorms(const AIBlackboard &blackboard, ScriptMemory &memory, AICommander &commander);
};

}
