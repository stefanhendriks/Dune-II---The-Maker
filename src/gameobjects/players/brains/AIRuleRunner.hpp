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
#include "include/PerfLog.hpp"

#include <chrono>
#include <set>
#include <string>
#include <utility>
#include <vector>

namespace brains {

// why a rule that was due did not do its action
enum class RuleBlock {
    NONE,
    QUEUE, // the building of its queue is busy (it started something, or already was): the whole queue waits
    CHANNEL, // another rule took the channel (or, for a rule about worms, the worm had its order already)
    COMMANDER // the commander could not do it
};

// What one rule did in the last think(), for a debug viewer. Read only: nothing in here changes how rules run.
struct RuleSnapshot {
    std::string name;
    int priority = 0;
    RuleAction action{};
    bool gameRule = false;
    int weight = 1; // of a game rule: as it was when the rules were put in order
    int cooldown = 0;
    int cooldownMax = 0;
    int left = 0; // brain ticks until the rule is checked
    bool when = false; // of a rule about worms: for at least one worm, as of the last time the rule was checked
    bool fired = false; // did its action in the last think()
    RuleBlock blocked = RuleBlock::NONE; // was due in the last think(), but did not do its action
};

struct SquadSnapshot {
    int id = 0;
    std::string units; // such as "Trike x1, Quad x2"
    std::string target; // such as "cell 1204", empty without one
};

struct RunnerSnapshot {
    std::string brainName;
    int pausedTicks = 0;
    std::vector<std::pair<std::string, int>> vars; // of the brain, by name
    std::vector<RuleSnapshot> rules; // highest priority first
    std::vector<std::pair<std::string, int>> reads; // game values by call: money, reserved money and those the rules use
    std::vector<SquadSnapshot> squads; // filled by the brain that has them
};

// Runs the rules of a brain.
// A rule about a worm is checked once every COOLDOWN brain ticks, for all worms at once, highest PRIORITY first.
// A worm gets at most one order (ActionChannel::TACTICAL) per tick; SET rules do not count, all of them run.
// A game rule (create_worm(), train_unit(), build_structure(), place_structure(), or SET without functions about a
// worm) runs on its own and is not checked while it is inactive: after its action was done it is inactive for COOLDOWN
// ticks, after its conditions did not hold or its action did nothing for THROTTLE ticks. A rule starts with a different
// number of inactive ticks (its place in the rules modulo THROTTLE), so the checks do not all fall in the same tick.
// The construction channel takes one
// action per tick: of the rules that are due, the one with the highest PRIORITY goes first. So does the starport
// channel (order_from_starport()). An action that does nothing does not take its channel.
// A rule with ONCE is removed from the running rules at the end of the tick in which it did its action, so it is never
// checked again; load_rules() with the same file brings it back. A rule whose action was not done (the channel was taken,
// the commander could not do it) stays. A rule about worms does its action for every worm that matches in that tick, and
// is removed after it. Every copy of a FOR rule is a rule of its own: each is removed after its own action.
// pause() stops the rules from the next tick on: none is checked, no cooldown counts, until the pause is over.
// Variables with a start value still get it during a pause.
// load_rules() adds the rules of a file to the running ones, at the end of the tick that asked for it. A rule with the
// same name as a running one replaces it (and starts its COOLDOWN again); all other rules, and all variables, stay as
// they are. A file that can not be used changes nothing, and the rule that asked waits LOAD_RETRY_TICKS before it asks again.
class AIRuleRunner {
public:
    AIRuleRunner() = default;

    // missionLevel: the campaign mission, 0 in skirmish. It is put into the rules once, also into those that
    // load_rules() adds: rules that can never hold are left out, conditions that always hold are removed (rules with a
    // function about a worm keep their conditions). Without one, mission_level() is asked while the rules run.
    explicit AIRuleRunner(const AIRuleSet &ruleSet, std::optional<int> missionLevel = std::nullopt);

    // call once every brain tick. Without controlsWorms only the game rules run.
    void think(const AIBlackboard &blackboard, ScriptMemory &memory, AICommander &commander, bool controlsWorms);

    // Something happened that can make a rule of a building queue able to act: a structure or unit of the player is
    // finished, lost or hit. Every build queue that sleeps wakes at once and its rules that wait for their THROTTLE are
    // checked in the next think(). Rules that wait for a COOLDOWN keep waiting. A building that becomes idle wakes
    // its queue by itself.
    void wakeQueues();

    // brain ticks a rule with load_rules() waits after a file that could not be used
    static constexpr int LOAD_RETRY_TICKS = 100;

    // what the rules did in the last think(), with the variables of the memory the runner was given
    // With a blackboard it also reads the game values. Values that draw a random number are left out.
    RunnerSnapshot snapshot(const ScriptMemory &memory, const AIBlackboard *blackboard = nullptr) const;

private:
    struct ScheduledRule {
        AIRule rule;
        int ticksWaited = 0; // of a rule about a worm: the ticks since it was checked
        int inactive = 0; // of a game rule: the ticks left in which it is not checked at all
        bool fresh = false; // a game rule with a THROTTLE that was not checked yet: its first inactive ticks are random
        bool skipped = false; // a game rule that was inactive in this think()
        bool didNothing = false; // a game rule whose action did nothing in this think()
        BuildQueue queue = BuildQueue::GENERAL; // of a game rule: the building it waits for, set at the start of think()
        bool throttled = false; // its inactive ticks are a THROTTLE wait (a COOLDOWN after its action is not)
        // for snapshot()
        int weight = 1;
        bool when = false;
        bool fired = false;
        RuleBlock blocked = RuleBlock::NONE;
    };

    // the measurements of the rule in the running game, nullptr without one
    perf::RuleProfile *profileOf(const AIRule &rule) const {
        return perf::PerfLog::instance().ruleProfile(m_name, rule.name);
    }

    // tests the WHEN of the rule and adds it to the measurements
    template<typename When>
    bool profiled(const AIRule &rule, When when) const {
        const auto start = std::chrono::steady_clock::now();
        const bool holds = when();
        const auto spent = std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::steady_clock::now() - start);
        if (perf::RuleProfile *profile = profileOf(rule)) {
            profile->addEval(static_cast<std::uint64_t>(spent.count()), holds);
        }
        return holds;
    }

    static ScheduledRule scheduledAt(AIRule rule);
    static int cooldownOf(const AIRule &rule, const AIBlackboard &blackboard);

    std::string m_name; // of the rule set
    std::vector<ScheduledRule> m_rules; // highest priority first
    std::map<std::string, Operand> m_stateVariables; // start values
    std::optional<int> m_missionLevel;

    bool m_constructionUsed = false; // this tick, the construction channel has one action at most
    bool m_starportUsed = false; // this tick, the starport channel has one order at most
    std::set<SquadId> m_squadsOrdered; // this tick, a squad gets one order at most
    int m_pausedTicks = 0; // the brain ticks in which no rule is checked, see pause()
    std::vector<AIRuleSet> m_loaded; // by load_rules() in this tick, put in order at the end of it: m_rules must not change while rules run

    // the game rules in the order they are tried this tick: highest PRIORITY first. The rules of one PRIORITY are
    // put in a random order where the chance to go first is the WEIGHT out of the total (the first one of this
    // order that is due takes the channel, so among the rules that are due it is proportional too).
    std::vector<ScheduledRule *> gameRulesInOrder(const AIBlackboard &blackboard);

    // the queue of a game rule, from its action; train_missing_unit() has the one of the unit it trains right now
    static BuildQueue queueOf(const AIRule &rule, const AIBlackboard &blackboard);

    // Every rule that starts something in the queue waits as long as the lowest THROTTLE of the queue, but not less than
    // it already did: its building is busy, so none of them could do anything. Not the rule that started something
    // (except), it has its COOLDOWN.
    void shareWait(BuildQueue queue, const ScheduledRule *except);

    // after a pass through a build queue in which its rules were checked and none started something, the queue sleeps
    // for as many ticks as its first rule needs to be checked again (the lowest THROTTLE of its rules, or less when one
    // rests for a COOLDOWN): the walk skips the rules that start something. wakeQueues() ends the sleep.
    static constexpr std::size_t QUEUE_COUNT = BUILD_QUEUES.size();
    std::array<int, QUEUE_COUNT> m_queueSleep{}; // ticks left per BuildQueue
    std::array<bool, QUEUE_COUNT> m_queueWasIdle{}; // per BuildQueue, to see a building become idle
    void wakeQueue(BuildQueue queue);
    void startSleepOf(BuildQueue queue);

    void thinkQueues(const std::vector<ScheduledRule *> &order, const AIBlackboard &blackboard, ScriptMemory &memory,
                     AICommander &commander);

    void thinkGameRule(ScheduledRule &scheduled, const AIBlackboard &blackboard, ScriptMemory &memory,
                       AICommander &commander);

    void runGameRule(ScheduledRule &scheduled, const AIBlackboard &blackboard, ScriptMemory &memory,
                     AICommander &commander);

    // puts the mission level into the start values
    void settleStartValues();

    // takes the ONCE rules that did their action in this think() out of the rules
    void removeFinishedOnceRules();

    // adds the rules of the files that load_rules() read in this tick
    void addLoadedRules();

    void thinkWorms(const AIBlackboard &blackboard, ScriptMemory &memory, AICommander &commander);
};

}
