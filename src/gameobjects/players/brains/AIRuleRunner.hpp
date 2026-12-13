/**
 * @file AIRuleRunner.hpp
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

#include <set>

namespace brains {

// Runs the rules of a brain.
// A rule about a worm is checked once every COOLDOWN brain ticks, for all worms at once, highest PRIORITY first.
// A worm gets at most one order (ActionChannel::TACTICAL) per tick; SET rules do not count, all of them run.
// A game rule (create_worm(), train_unit(), build_structure(), place_structure(), or SET without functions about a
// worm) runs on its own: its COOLDOWN only counts while its conditions hold. The construction channel takes one
// action per tick: of the rules that are due, the one with the highest PRIORITY goes first. So does the starport
// channel (order_from_starport()). An action that does nothing does not take its channel.
// pause() stops the rules from the next tick on: none is checked, no cooldown counts, until the pause is over.
// Variables with a start value still get it during a pause.
class AIRuleRunner {
public:
    AIRuleRunner() = default;

    explicit AIRuleRunner(const AIRuleSet &ruleSet);

    // call once every brain tick. Without controlsWorms only the game rules run.
    void think(const AIBlackboard &blackboard, ScriptMemory &memory, AICommander &commander, bool controlsWorms);

private:
    struct ScheduledRule {
        AIRule rule;
        int ticksWaited = 0;
        std::optional<int> ticksLeft{}; // of a game rule
    };

    std::vector<ScheduledRule> m_rules; // highest priority first
    std::map<std::string, Operand> m_stateVariables; // start values

    bool m_constructionUsed = false; // this tick, the construction channel has one action at most
    bool m_starportUsed = false; // this tick, the starport channel has one order at most
    std::set<SquadId> m_squadsOrdered; // this tick, a squad gets one order at most
    int m_pausedTicks = 0; // the brain ticks in which no rule is checked, see pause()

    // the game rules in the order they are tried this tick: highest PRIORITY first. The rules of one PRIORITY are
    // put in a random order where the chance to go first is the WEIGHT out of the total (the first one of this
    // order that is due takes the channel, so among the rules that are due it is proportional too).
    std::vector<ScheduledRule *> gameRulesInOrder(const AIBlackboard &blackboard);

    void thinkGameRule(ScheduledRule &scheduled, const AIBlackboard &blackboard, ScriptMemory &memory,
                       AICommander &commander);

    void thinkWorms(const AIBlackboard &blackboard, ScriptMemory &memory, AICommander &commander);
};

}
