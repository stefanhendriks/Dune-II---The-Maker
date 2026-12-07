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

// the cell to wander to is searched once per worm per tick, so NO_FREE_CELL and MOVE_TO_RANDOM_CELL agree
class WormCell {
public:
    explicit WormCell(const AIBlackboard &blackboard) : m_blackboard(blackboard) {}

    std::optional<CellId> get()
    {
        if (!m_searched) {
            m_cell = m_blackboard.randomSandwormCell();
            m_searched = true;
        }
        return m_cell;
    }

private:
    const AIBlackboard &m_blackboard;
    std::optional<CellId> m_cell;
    bool m_searched = false;
};

std::optional<ScriptValue> valueOf(const Operand &operand, const AIBlackboard &blackboard, const ScriptMemory &memory)
{
    if (const auto *variable = std::get_if<VariableName>(&operand)) return memory.getVar(variable->name);
    if (const auto *value = std::get_if<ScriptValue>(&operand)) return *value;
    return ScriptValue{blackboard.sandwormCount()};
}

// a comparison with a variable that was never set does not hold
bool comparisonsHold(const AIRule &rule, const AIBlackboard &blackboard, const ScriptMemory &memory)
{
    return std::ranges::all_of(rule.comparisons, [&](const Comparison &comparison) {
        const std::optional<ScriptValue> left = valueOf(comparison.left, blackboard, memory);
        const std::optional<ScriptValue> right = valueOf(comparison.right, blackboard, memory);
        const bool result = left && right && (comparison.op == CompareOp::LESS ? *left < *right : *left == *right);
        return result != comparison.negated;
    });
}

void set(const AIRule &rule, ScriptMemory &memory)
{
    if (rule.assignment) {
        memory.setVar(rule.assignment->variable, rule.assignment->value);
    }
}

bool holds(RuleCondition condition, const AIRule &rule, UnitId worm, const AIBlackboard &blackboard, WormCell &cell)
{
    switch (condition) {
        case RuleCondition::IDLE:
            return blackboard.isIdle(worm);
        case RuleCondition::WAITING:
            return blackboard.isWaiting(worm);
        case RuleCondition::NO_FREE_CELL:
            return !cell.get();
        case RuleCondition::READY_TO_HUNT:
            return blackboard.isReadyToHunt(worm);
        case RuleCondition::UNIT_WITHIN:
            return blackboard.nearestPreyWithin(worm, unitRange(rule)).has_value();
    }
    std::unreachable();
}

void perform(const AIRule &rule, UnitId worm, const AIBlackboard &blackboard, ScriptMemory &memory,
             AICommander &commander, WormCell &cell)
{
    switch (rule.action) {
        case RuleAction::MOVE_TO_RANDOM_CELL:
            if (const std::optional<CellId> target = cell.get()) {
                commander.moveTo(worm, *target);
            }
            return;
        case RuleAction::DIE:
            commander.die(worm);
            return;
        case RuleAction::ATTACK_UNIT:
            if (const std::optional<UnitId> prey = blackboard.nearestPreyWithin(worm, unitRange(rule))) {
                commander.attack(worm, *prey);
            }
            return;
        case RuleAction::SET:
            set(rule, memory);
            return;
        case RuleAction::CREATE_WORM:
            break; // not an action of a worm, see thinkGameRule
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

void SandwormRuleRunner::think(const AIBlackboard &blackboard, ScriptMemory &memory, AICommander &commander,
                               bool controlsWorms)
{
    if (!memory.getVar(DESIRED_WORMS)) {
        memory.setVar(DESIRED_WORMS, ScriptValue{blackboard.desiredSandworms()});
    }
    for (ScheduledRule &scheduled : m_rules) {
        if (scheduled.rule.isGameRule()) {
            thinkGameRule(scheduled, blackboard, memory, commander);
        }
    }
    if (controlsWorms) {
        thinkWorms(blackboard, memory, commander);
    }
}

void SandwormRuleRunner::thinkGameRule(ScheduledRule &scheduled, const AIBlackboard &blackboard, ScriptMemory &memory,
                                       AICommander &commander)
{
    if (!comparisonsHold(scheduled.rule, blackboard, memory)) {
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
    if (scheduled.rule.action == RuleAction::SET) {
        set(scheduled.rule, memory);
        return;
    }
    // as the game always did: when the wait is over, up to two missing worms come back
    constexpr int MAX_WORMS_PER_WAIT = 2;
    for (int i = 0; i < MAX_WORMS_PER_WAIT && comparisonsHold(scheduled.rule, blackboard, memory); i++) {
        if (const std::optional<CellId> cell = blackboard.randomSandwormSpawnCell()) {
            commander.createSandworm(*cell);
        }
    }
}

void SandwormRuleRunner::thinkWorms(const AIBlackboard &blackboard, ScriptMemory &memory, AICommander &commander)
{
    std::vector<const AIRule *> dueRules;
    for (ScheduledRule &scheduled : m_rules) {
        if (scheduled.rule.isGameRule()) continue;

        scheduled.ticksWaited++;
        if (scheduled.ticksWaited < std::to_underlying(scheduled.rule.cooldown)) continue;

        scheduled.ticksWaited = 0;
        dueRules.push_back(&scheduled.rule);
    }
    if (dueRules.empty()) return;

    // once a hunting rule has been checked, the worm waits for its next scan
    const bool hunts = std::ranges::any_of(dueRules, [](const AIRule *rule) {
        return std::ranges::any_of(rule->when, [](const Condition &condition) {
            return condition.condition == RuleCondition::READY_TO_HUNT && !condition.negated;
        });
    });

    for (UnitId worm : blackboard.mySandworms()) {
        WormCell cell(blackboard);
        for (const AIRule *rule : dueRules) {
            const bool matches = comparisonsHold(*rule, blackboard, memory) && std::ranges::all_of(rule->when, [&](const Condition &condition) {
                return holds(condition.condition, *rule, worm, blackboard, cell) != condition.negated;
            });
            if (!matches) continue;

            perform(*rule, worm, blackboard, memory, commander, cell);
            break;
        }
        if (hunts) {
            commander.endHunt(worm);
        }
    }
}

}
