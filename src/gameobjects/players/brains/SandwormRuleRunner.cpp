/**
 * @file SandwormRuleRunner.cpp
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

#include "SandwormRuleRunner.hpp"

#include <algorithm>
#include <utility>

namespace brains {

namespace {

int unitRange(const AIRule &rule)
{
    return std::to_underlying(rule.unitRange.value_or(Cells{}));
}

bool holds(RuleCondition condition, const AIRule &rule, UnitId worm, const AIBlackboard &blackboard)
{
    switch (condition) {
        case RuleCondition::IDLE:
            return blackboard.isIdle(worm);
        case RuleCondition::NOT_WAITING:
            return !blackboard.isWaiting(worm);
        case RuleCondition::READY_TO_HUNT:
            return blackboard.isReadyToHunt(worm);
        case RuleCondition::UNIT_WITHIN:
            return blackboard.nearestPreyWithin(worm, unitRange(rule)).has_value();
        case RuleCondition::FEWER_WORMS_THAN_DESIRED:
            return blackboard.hasFewerSandwormsThanDesired();
    }
    std::unreachable();
}

// returns false when the action can not be done
bool perform(RuleAction action, const AIRule &rule, UnitId worm, const AIBlackboard &blackboard, AICommander &commander)
{
    switch (action) {
        case RuleAction::MOVE_TO_RANDOM_CELL: {
            const std::optional<CellId> cell = blackboard.randomSandwormCell();
            if (!cell) return false;
            commander.moveTo(worm, *cell);
            return true;
        }
        case RuleAction::DIE:
            commander.die(worm);
            return true;
        case RuleAction::ATTACK_UNIT: {
            const std::optional<UnitId> prey = blackboard.nearestPreyWithin(worm, unitRange(rule));
            if (!prey) return false;
            commander.attack(worm, *prey);
            return true;
        }
        case RuleAction::CREATE_WORM:
            break; // not an action of a worm, see thinkCreation
    }
    std::unreachable();
}

} // namespace

SandwormRuleRunner::SandwormRuleRunner(const std::vector<AIRule> &rules)
{
    for (const AIRule &rule : rules) {
        m_rules.push_back({rule});
    }
    // stable: rules with the same priority keep the order of the file
    std::ranges::stable_sort(m_rules, std::ranges::greater{}, [](const ScheduledRule &scheduled) {
        return scheduled.rule.priority;
    });
}

void SandwormRuleRunner::think(const AIBlackboard &blackboard, AICommander &commander, bool controlsWorms)
{
    for (ScheduledRule &scheduled : m_rules) {
        if (scheduled.rule.createsWorm()) {
            thinkCreation(scheduled, blackboard, commander);
        }
    }
    if (controlsWorms) {
        thinkWorms(blackboard, commander);
    }
}

void SandwormRuleRunner::thinkCreation(ScheduledRule &scheduled, const AIBlackboard &blackboard, AICommander &commander)
{
    if (!blackboard.hasFewerSandwormsThanDesired()) {
        scheduled.ticksLeft.reset();
        return;
    }

    if (!scheduled.ticksLeft) {
        const int least = std::to_underlying(scheduled.rule.cooldown);
        const int most = std::to_underlying(scheduled.rule.maxCooldown);
        scheduled.ticksLeft = most > least ? least + blackboard.randomNumberBelow(most - least + 1) : least;
    }
    if (--*scheduled.ticksLeft > 0) return;

    scheduled.ticksLeft.reset();
    // as the game always did: when the wait is over, up to two missing worms come back
    constexpr int MAX_WORMS_PER_WAIT = 2;
    for (int i = 0; i < MAX_WORMS_PER_WAIT && blackboard.hasFewerSandwormsThanDesired(); i++) {
        if (const std::optional<CellId> cell = blackboard.randomSandwormSpawnCell()) {
            commander.createSandworm(*cell);
        }
    }
}

void SandwormRuleRunner::thinkWorms(const AIBlackboard &blackboard, AICommander &commander)
{
    std::vector<const AIRule *> dueRules;
    for (ScheduledRule &scheduled : m_rules) {
        if (scheduled.rule.createsWorm()) continue;

        scheduled.ticksWaited++;
        if (scheduled.ticksWaited < std::to_underlying(scheduled.rule.cooldown)) continue;

        scheduled.ticksWaited = 0;
        dueRules.push_back(&scheduled.rule);
    }
    if (dueRules.empty()) return;

    // once a hunting rule has been checked, the worm waits for its next scan
    const bool hunts = std::ranges::any_of(dueRules, [](const AIRule *rule) {
        return std::ranges::contains(rule->when, RuleCondition::READY_TO_HUNT);
    });

    for (UnitId worm : blackboard.mySandworms()) {
        for (const AIRule *rule : dueRules) {
            const bool matches = std::ranges::all_of(rule->when, [&](RuleCondition condition) {
                return holds(condition, *rule, worm, blackboard);
            });
            if (!matches) continue;

            if (!perform(rule->action, *rule, worm, blackboard, commander) && rule->otherwise) {
                perform(*rule->otherwise, *rule, worm, blackboard, commander);
            }
            break;
        }
        if (hunts) {
            commander.endHunt(worm);
        }
    }
}

}
