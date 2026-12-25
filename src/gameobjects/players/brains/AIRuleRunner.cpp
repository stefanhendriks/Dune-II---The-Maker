/**
 * @file AIRuleRunner.cpp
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

#include "include/PerfLog.hpp"
#include "AIRuleRunner.hpp"

#include <algorithm>
#include <array>
#include <limits>
#include <numeric>
#include <utility>

namespace brains {

namespace {

int unitRange(const AIRule &rule)
{
    return std::to_underlying(rule.unitRange.value_or(Cells{}));
}

// the cell to wander to is searched once per worm per tick, so no_free_cell() and move_to_random_sandworm_cell() agree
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

std::optional<unitTypeID> nextMissingUnit(const SquadComposition &composition, const AIBlackboard &blackboard)
{
    return composition.nextMissing([&](unitTypeID type) { return blackboard.squadUnitCount(composition.squad, type); });
}

ScriptValue playerValue(const PlayerValue &value, const AIBlackboard &blackboard)
{
    switch (value.sensor) {
        case PlayerSensor::MONEY:
            return ScriptValue{blackboard.money()};
        case PlayerSensor::POWER_BALANCE:
            return ScriptValue{blackboard.powerBalance()};
        case PlayerSensor::SPICE_WITHIN_RADIUS:
            return ScriptValue{blackboard.spiceCellsNearRefineries(std::to_underlying(std::get<Cells>(value.argument)))};
        case PlayerSensor::ARMY_SIZE:
            return ScriptValue{blackboard.armySize()};
        case PlayerSensor::IDLE_ARMY_COUNT:
            return ScriptValue{blackboard.idleArmyCount()};
        case PlayerSensor::GAME_TIME:
            return ScriptValue{blackboard.gameTime()};
        case PlayerSensor::RESERVED_MONEY:
            return ScriptValue{blackboard.reservedMoney()};
        case PlayerSensor::MISSION_LEVEL:
            return ScriptValue{blackboard.missionLevel()};
        case PlayerSensor::IDLE_HARVESTER_COUNT:
            return ScriptValue{blackboard.idleHarvesterCount()};
        case PlayerSensor::SPICE_CAPACITY_RATIO:
            return ScriptValue{blackboard.spiceCapacityRatio()};
        case PlayerSensor::COUNT_BUILDING:
            return ScriptValue{blackboard.structureCount(std::get<structureID>(value.argument))};
        case PlayerSensor::COUNT_UNIT:
            return ScriptValue{blackboard.unitCount(std::get<unitTypeID>(value.argument))};
        case PlayerSensor::IS_BUILDING_STRUCTURE:
            return ScriptValue{blackboard.isBuildingStructure(std::get<structureID>(value.argument))};
        case PlayerSensor::IS_TRAINING_UNIT:
            return ScriptValue{blackboard.isTrainingUnit(std::get<unitTypeID>(value.argument))};
        case PlayerSensor::CONSTRUCTION_YARD_IDLE:
            return ScriptValue{blackboard.isConstructionYardIdle()};
        case PlayerSensor::FACTORY_IDLE:
            return ScriptValue{blackboard.isFactoryIdle(std::get<structureID>(value.argument))};
        case PlayerSensor::POWER_DRAIN:
            return ScriptValue{blackboard.powerDrain(std::get<structureID>(value.argument))};
        case PlayerSensor::LOST_STRUCTURE_COUNT:
            return ScriptValue{blackboard.lostStructureCount(std::get<structureID>(value.argument))};
        case PlayerSensor::HAS_LOST_STRUCTURE:
            return ScriptValue{blackboard.hasLostStructure()};
        case PlayerSensor::STRUCTURE_AWAITING_PLACEMENT:
            return ScriptValue{blackboard.isStructureAwaitingPlacement(std::get<structureID>(value.argument))};
        case PlayerSensor::PLACEMENT_BLOCKED:
            return ScriptValue{blackboard.isPlacementBlocked()};
        case PlayerSensor::SQUAD_SIZE:
            return ScriptValue{blackboard.squadSize(std::get<SquadId>(value.argument))};
        case PlayerSensor::SQUAD_UNIT_COUNT: {
            const auto [squad, unit] = std::get<SquadUnit>(value.argument);
            return ScriptValue{blackboard.squadUnitCount(squad, unit)};
        }
        case PlayerSensor::IDLE_UNIT_COUNT:
            return ScriptValue{blackboard.idleUnitCount(std::get<unitTypeID>(value.argument))};
        case PlayerSensor::UNASSIGNED_UNIT_COUNT:
            return ScriptValue{blackboard.unassignedUnitCount(std::get<unitTypeID>(value.argument))};
        case PlayerSensor::CAN_ASSEMBLE_SQUAD:
            return ScriptValue{std::get<SquadComposition>(value.argument).isCoveredBy([&](unitTypeID type) {
                return blackboard.unassignedUnitCount(type);
            })};
        case PlayerSensor::SQUAD_HAS_TARGET:
            return ScriptValue{blackboard.squadHasTarget(std::get<SquadId>(value.argument))};
        case PlayerSensor::ENEMY_DETECTED:
            return ScriptValue{blackboard.isEnemyDetected()};
        case PlayerSensor::ENEMY_BASE_FOUND:
            return ScriptValue{blackboard.isEnemyBaseFound()};
        case PlayerSensor::SQUAD_ARRIVED:
            return ScriptValue{blackboard.squadArrived(std::get<SquadId>(value.argument))};
        case PlayerSensor::SQUAD_COMPLETE:
            return ScriptValue{!nextMissingUnit(std::get<SquadComposition>(value.argument), blackboard)};
        case PlayerSensor::SQUAD_MISSING_IDLE:
            if (const auto missing = nextMissingUnit(std::get<SquadComposition>(value.argument), blackboard)) {
                return ScriptValue{blackboard.idleUnitCount(*missing) > 0};
            }
            return ScriptValue{false};
        case PlayerSensor::SQUAD_MISSING_TRAINING:
            if (const auto missing = nextMissingUnit(std::get<SquadComposition>(value.argument), blackboard)) {
                return ScriptValue{blackboard.isTrainingUnit(*missing)};
            }
            return ScriptValue{false};
        case PlayerSensor::STARPORT_ACCEPTS_ORDERS:
            return ScriptValue{blackboard.starportAcceptsOrders()};
        case PlayerSensor::ALARM_TICKS_LEFT:
            return ScriptValue{blackboard.alarmTicksLeft(std::get<VariableName>(value.argument).name)};
        case PlayerSensor::ALARM_TICKS_SINCE:
            return ScriptValue{blackboard.alarmTicksSince(std::get<VariableName>(value.argument).name)};
        case PlayerSensor::CHANCE: {
            const auto [least, most] = std::get<NumberRange>(value.argument);
            return ScriptValue{least + blackboard.randomNumberBelow(most - least + 1)};
        }
        case PlayerSensor::CAN_BUILD_ENTITY:
            if (const auto *structure = std::get_if<structureID>(&value.argument)) {
                return ScriptValue{blackboard.canBuild(*structure)};
            }
            return ScriptValue{blackboard.canBuild(std::get<unitTypeID>(value.argument))};
        case PlayerSensor::BUILD_TIME: {
            const auto [unit, percent] = std::get<UnitPercent>(value.argument);
            return ScriptValue{blackboard.buildTimeTicks(unit) * percent / 100};
        }
        case PlayerSensor::SPECIAL_AVAILABLE:
            return ScriptValue{blackboard.isSpecialAvailable(std::get<SpecialType>(value.argument))};
        case PlayerSensor::SPECIAL_READY:
            return ScriptValue{blackboard.isSpecialReady(std::get<SpecialType>(value.argument))};
        case PlayerSensor::UPGRADE_AVAILABLE:
            if (const auto *structure = std::get_if<structureID>(&value.argument)) {
                return ScriptValue{blackboard.isUpgradeAvailable(*structure)};
            }
            if (const auto *upgrade = std::get_if<upgradeTypeID>(&value.argument)) {
                return ScriptValue{blackboard.isUpgradeAvailable(*upgrade)};
            }
            return ScriptValue{blackboard.isUpgradeAvailable(std::get<unitTypeID>(value.argument))};
        case PlayerSensor::UPGRADE_APPLIED:
            return ScriptValue{blackboard.isUpgradeApplied(std::get<upgradeTypeID>(value.argument))};
        case PlayerSensor::IS_UPGRADING:
            return ScriptValue{blackboard.isUpgrading(std::get<upgradeTypeID>(value.argument))};
        case PlayerSensor::CAN_AFFORD_ENTITY:
            if (const auto *structure = std::get_if<structureID>(&value.argument)) {
                return ScriptValue{blackboard.canAfford(*structure)};
            }
            return ScriptValue{blackboard.canAfford(std::get<unitTypeID>(value.argument))};
    }
    std::unreachable();
}

// the WEIGHT of a rule right now, from 1 up to and including 100
int weightOf(const Weight &weight, const AIBlackboard &blackboard)
{
    long long sum = 0;
    for (const WeightTerm &term : weight.terms) {
        long long product = 1;
        for (const Operand &factor : term.factors) {
            const ScriptValue value = std::holds_alternative<PlayerValue>(factor) ? playerValue(std::get<PlayerValue>(factor), blackboard)
                                                                                  : std::get<ScriptValue>(factor);
            product = std::clamp(product * static_cast<int>(value), -1000000LL, 1000000LL);
        }
        sum += term.negative ? -product : product;
    }
    return static_cast<int>(std::clamp(sum, 1LL, 100LL));
}

// whole numbers; a result outside the range of an int is cut off to it
ScriptValue calculate(ScriptValue left, ArithmeticOp op, ScriptValue right)
{
    const long long a = std::to_underlying(left);
    const long long b = std::to_underlying(right);
    long long result = 0;
    switch (op) {
        case ArithmeticOp::ADD:
            result = a + b;
            break;
        case ArithmeticOp::SUBTRACT:
            result = a - b;
            break;
        case ArithmeticOp::MULTIPLY:
            result = a * b;
            break;
    }
    return ScriptValue{static_cast<int>(std::clamp<long long>(result, std::numeric_limits<int>::min(), std::numeric_limits<int>::max()))};
}

// wormTest answers the functions about a worm
template <typename WormTest>
std::optional<ScriptValue> valueOf(const Operand &operand, const AIBlackboard &blackboard, const ScriptMemory &memory,
                                   const WormTest &wormTest)
{
    if (const auto *function = std::get_if<RuleCondition>(&operand)) return ScriptValue{wormTest(*function) ? 1 : 0};
    if (const auto *variable = std::get_if<VariableName>(&operand)) return memory.getVar(variable->name);
    if (const auto *value = std::get_if<ScriptValue>(&operand)) return *value;
    if (const auto *value = std::get_if<PlayerValue>(&operand)) return playerValue(*value, blackboard);
    if (std::holds_alternative<DesiredWorms>(operand)) return ScriptValue{blackboard.desiredSandworms()};
    if (const auto *arithmetic = std::get_if<std::shared_ptr<const Arithmetic>>(&operand)) {
        // empty when a variable in it was never set
        const std::optional<ScriptValue> left = valueOf((*arithmetic)->left, blackboard, memory, wormTest);
        const std::optional<ScriptValue> right = valueOf((*arithmetic)->right, blackboard, memory, wormTest);
        if (!left || !right) return std::nullopt;
        return calculate(*left, (*arithmetic)->op, *right);
    }
    return ScriptValue{blackboard.sandwormCount()};
}

bool holdsFor(ScriptValue left, CompareOp op, ScriptValue right)
{
    switch (op) {
        case CompareOp::LESS:
            return left < right;
        case CompareOp::GREATER:
            return right < left;
        case CompareOp::EQUAL:
            return left == right;
    }
    return false;
}

// a comparison with a variable that was never set does not hold
template <typename WormTest>
bool compare(const Comparison &comparison, const AIBlackboard &blackboard, const ScriptMemory &memory,
             const WormTest &wormTest)
{
    const std::optional<ScriptValue> left = valueOf(comparison.left, blackboard, memory, wormTest);
    const std::optional<ScriptValue> right = valueOf(comparison.right, blackboard, memory, wormTest);
    return left && right && holdsFor(*left, comparison.op, *right);
}

template <typename WormTest>
bool allHold(const std::vector<Condition> &conditions, const AIBlackboard &blackboard, const ScriptMemory &memory,
             const WormTest &wormTest)
{
    const auto holdsOne = [&](const Condition &condition) {
        bool result = false;
        if (const auto *group = std::get_if<std::vector<Condition>>(&condition.term)) {
            // every side of an OR is a group of its own
            result = condition.anyOf ? std::ranges::any_of(*group, [&](const Condition &side) {
                return allHold({side}, blackboard, memory, wormTest);
            }) : allHold(*group, blackboard, memory, wormTest);
        } else if (const auto *comparison = std::get_if<Comparison>(&condition.term)) {
            result = compare(*comparison, blackboard, memory, wormTest);
        } else {
            result = wormTest(std::get<RuleCondition>(condition.term));
        }
        return result != condition.negated;
    };
    return std::ranges::all_of(conditions, holdsOne);
}

// game rules and [StateVariables] have no functions about a worm
bool noWorm(RuleCondition)
{
    std::unreachable();
}

bool gameRuleHolds(const AIRule &rule, const AIBlackboard &blackboard, const ScriptMemory &memory)
{
    return allHold(rule.when, blackboard, memory, noWorm);
}

// whether the conditions ask for ready_to_hunt(), not for its opposite
bool asksReadyToHunt(const std::vector<Condition> &conditions, bool negated = false)
{
    return std::ranges::any_of(conditions, [&](const Condition &condition) {
        const bool isNegated = negated != condition.negated;
        if (const auto *group = std::get_if<std::vector<Condition>>(&condition.term)) {
            return asksReadyToHunt(*group, isNegated);
        }
        // compared with something that can change, so it may ask for either
        if (const auto *comparison = std::get_if<Comparison>(&condition.term)) {
            return std::ranges::any_of(std::array{&comparison->left, &comparison->right}, [](const Operand *operand) {
                const auto *function = std::get_if<RuleCondition>(operand);
                return function && *function == RuleCondition::READY_TO_HUNT;
            });
        }
        const auto *function = std::get_if<RuleCondition>(&condition.term);
        return function && *function == RuleCondition::READY_TO_HUNT && !isNegated;
    });
}

template <typename WormTest>
void set(const std::string &variable, const Operand &value, const AIBlackboard &blackboard, ScriptMemory &memory,
         const WormTest &wormTest)
{
    if (const std::optional<ScriptValue> result = valueOf(value, blackboard, memory, wormTest)) {
        memory.setVar(variable, *result);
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
            set(rule.assignment->variable, rule.assignment->value, blackboard, memory, [&](RuleCondition condition) {
                return holds(condition, rule, worm, blackboard, cell);
            });
            return;
        case RuleAction::CREATE_WORM:
        case RuleAction::TRAIN_UNIT:
        case RuleAction::BUILD_STRUCTURE:
        case RuleAction::PLACE_STRUCTURE:
        case RuleAction::PLACE_NEW_STRUCTURE:
        case RuleAction::CANCEL_STRUCTURE:
        case RuleAction::REBUILD_LOST:
        case RuleAction::ASSIGN_UNIT:
        case RuleAction::RELEASE_SQUAD:
        case RuleAction::SELECT_SQUAD_TARGET:
        case RuleAction::MOVE_SQUAD:
        case RuleAction::TRAIN_MISSING_UNIT:
        case RuleAction::ASSIGN_MISSING_UNIT:
        case RuleAction::ORDER_FROM_STARPORT:
        case RuleAction::START_UPGRADE:
        case RuleAction::LAUNCH_SPECIAL:
        case RuleAction::SCOUT:
        case RuleAction::RESERVE_MONEY:
        case RuleAction::REPAIR_STRUCTURE:
        case RuleAction::RECALL_DAMAGED_UNITS:
        case RuleAction::SEND_TO_THREAT:
        case RuleAction::SET_REPAIR_RATE:
        case RuleAction::EJECT_REPAIRING_UNITS:
        case RuleAction::PAUSE:
        case RuleAction::LOAD_RULES:
            break; // not an action of a worm, see thinkGameRule
    }
    std::unreachable();
}

// chance() draws a random number, and so does placement_blocked() when it looks for a free cell: asking for them
// would change what the game does next
bool drawsRandomNumber(PlayerSensor sensor)
{
    return sensor == PlayerSensor::CHANCE || sensor == PlayerSensor::PLACEMENT_BLOCKED;
}

using PlayerValues = std::map<std::string, const PlayerValue *>; // by the call

void collect(const Operand &operand, PlayerValues &values)
{
    if (const auto *value = std::get_if<PlayerValue>(&operand)) {
        if (!value->text.empty() && !drawsRandomNumber(value->sensor)) values.emplace(value->text, value);
    } else if (const auto *arithmetic = std::get_if<std::shared_ptr<const Arithmetic>>(&operand)) {
        collect((*arithmetic)->left, values);
        collect((*arithmetic)->right, values);
    }
}

// every operand in the conditions; Conditions and Visit are const or not, as the caller needs
template <typename Conditions, typename Visit>
void forEachOperand(Conditions &conditions, const Visit &visit)
{
    for (auto &condition : conditions) {
        if (auto *group = std::get_if<std::vector<Condition>>(&condition.term)) {
            forEachOperand(*group, visit);
        } else if (auto *comparison = std::get_if<Comparison>(&condition.term)) {
            visit(comparison->left);
            visit(comparison->right);
        }
    }
}

// every operand that is anywhere in the rule
template <typename Rule, typename Visit>
void forEachRuleOperand(Rule &rule, const Visit &visit)
{
    forEachOperand(rule.when, visit);
    for (auto &term : rule.weight.terms) {
        for (auto &factor : term.factors) {
            visit(factor);
        }
    }
    if (rule.assignment) visit(rule.assignment->value);
    if (rule.launch) {
        if (auto *cell = std::get_if<Operand>(&rule.launch->target)) visit(*cell);
    }
    if (rule.reserve) {
        if (auto *amount = std::get_if<Operand>(&*rule.reserve)) visit(*amount);
    }
    for (auto *operand : {&rule.belowPercent, &rule.belowPercentNearFight, &rule.repairRate, &rule.ejectCell, &rule.pauseTicks}) {
        if (*operand) visit(**operand);
    }
    if (rule.threat) {
        visit(rule.threat->cell);
        visit(rule.threat->count);
    }
}

// mission_level() does not change during a game: it becomes its number, and so does arithmetic on numbers only
void settle(Operand &operand, int missionLevel)
{
    if (const auto *value = std::get_if<PlayerValue>(&operand)) {
        if (value->sensor == PlayerSensor::MISSION_LEVEL) operand = ScriptValue{missionLevel};
    } else if (const auto *arithmetic = std::get_if<std::shared_ptr<const Arithmetic>>(&operand)) {
        Arithmetic settled = **arithmetic;
        settle(settled.left, missionLevel);
        settle(settled.right, missionLevel);
        const auto *left = std::get_if<ScriptValue>(&settled.left);
        const auto *right = std::get_if<ScriptValue>(&settled.right);
        if (left && right) {
            operand = calculate(*left, settled.op, *right);
        } else {
            operand = std::make_shared<const Arithmetic>(std::move(settled));
        }
    }
}

// The answer of a condition when it is the same for the whole game, else empty. A group loses the parts that can not
// change its answer.
std::optional<bool> fold(Condition &condition)
{
    std::optional<bool> answer;
    if (auto *group = std::get_if<std::vector<Condition>>(&condition.term)) {
        std::vector<Condition> open; // the parts that are not known
        bool decided = false; // by a false part of an AND, or a true side of an OR
        for (Condition &part : *group) {
            const std::optional<bool> known = fold(part);
            if (!known) {
                open.push_back(std::move(part));
            } else if (*known == condition.anyOf) {
                decided = true;
            }
        }
        if (decided) {
            answer = condition.anyOf;
        } else if (open.empty()) {
            answer = !condition.anyOf;
        } else {
            *group = std::move(open);
        }
    } else if (const auto *comparison = std::get_if<Comparison>(&condition.term)) {
        const auto *left = std::get_if<ScriptValue>(&comparison->left);
        const auto *right = std::get_if<ScriptValue>(&comparison->right);
        if (left && right) answer = holdsFor(*left, comparison->op, *right);
    }
    if (!answer) return std::nullopt;
    return *answer != condition.negated;
}

// Puts the mission level into the rule and removes the conditions that always hold. False: the rule can never hold.
// Functions about a worm are never folded, they stay in the rule.
bool settleRule(AIRule &rule, int missionLevel)
{
    forEachRuleOperand(rule, [&](Operand &operand) { settle(operand, missionLevel); });
    Condition all{rule.when};
    const std::optional<bool> answer = fold(all);
    if (!answer) {
        rule.when = std::move(std::get<std::vector<Condition>>(all.term));
        return true;
    }
    rule.when.clear();
    return *answer;
}

// every function about the player that is anywhere in the rule
void collect(const AIRule &rule, PlayerValues &values)
{
    forEachRuleOperand(rule, [&](const Operand &operand) { collect(operand, values); });
}

} // namespace

// A new rule with a THROTTLE starts with a random number of inactive ticks below its THROTTLE (set in the first think(), where
// the random numbers are): the checks of the rules then fall in different ticks instead of all in the same one.
AIRuleRunner::ScheduledRule AIRuleRunner::scheduledAt(AIRule rule)
{
    ScheduledRule scheduled{std::move(rule)};
    scheduled.fresh = scheduled.rule.isGameRule() && std::to_underlying(scheduled.rule.throttle) > 0;
    return scheduled;
}

AIRuleRunner::AIRuleRunner(const AIRuleSet &ruleSet, std::optional<int> missionLevel) :
    m_name(ruleSet.name),
    m_stateVariables(ruleSet.stateVariables),
    m_missionLevel(missionLevel)
{
    settleStartValues();
    for (AIRule rule : ruleSet.rules) {
        if (m_missionLevel && !settleRule(rule, *m_missionLevel)) continue;
        m_rules.push_back(scheduledAt(std::move(rule)));
    }
    // stable: rules with the same priority keep the order of the file
    std::ranges::stable_sort(m_rules, std::ranges::greater{}, [](const ScheduledRule &scheduled) {
        return scheduled.rule.priority;
    });
}

RunnerSnapshot AIRuleRunner::snapshot(const ScriptMemory &memory, const AIBlackboard *blackboard) const
{
    RunnerSnapshot result;
    result.brainName = m_name;
    result.pausedTicks = m_pausedTicks;
    for (const auto &[name, value] : memory.vars()) {
        result.vars.emplace_back(name, std::to_underlying(value));
    }
    for (const ScheduledRule &scheduled : m_rules) {
        const AIRule &rule = scheduled.rule;
        RuleSnapshot &out = result.rules.emplace_back();
        out.name = rule.name;
        out.priority = std::to_underlying(rule.priority);
        out.action = rule.action;
        out.gameRule = rule.isGameRule();
        out.weight = scheduled.weight;
        out.cooldown = std::to_underlying(rule.cooldown);
        out.cooldownMax = std::to_underlying(rule.maxCooldown);
        out.left = out.gameRule ? scheduled.inactive : out.cooldown - scheduled.ticksWaited;
        out.when = scheduled.when;
        out.fired = scheduled.fired;
        out.blocked = scheduled.blocked;
    }
    if (blackboard) {
        result.reads = {{"money()", blackboard->money()}, {"reserved_money()", blackboard->reservedMoney()}};
        PlayerValues values;
        for (const ScheduledRule &scheduled : m_rules) {
            collect(scheduled.rule, values);
        }
        values.erase("money()");
        values.erase("reserved_money()");
        for (const auto &[call, value] : values) {
            result.reads.emplace_back(call, std::to_underlying(playerValue(*value, *blackboard)));
        }
    }
    return result;
}

void AIRuleRunner::think(const AIBlackboard &blackboard, ScriptMemory &memory, AICommander &commander,
                               bool controlsWorms)
{
    for (ScheduledRule &scheduled : m_rules) {
        scheduled.fired = false;
        scheduled.blocked = RuleBlock::NONE;
    }
    for (const auto &[name, value] : m_stateVariables) {
        if (!memory.getVar(name)) {
            set(name, value, blackboard, memory, noWorm);
        }
    }
    if (m_pausedTicks > 0) {
        m_pausedTicks--;
        return;
    }
    for (ScheduledRule &scheduled : m_rules) {
        if (scheduled.fresh) {
            scheduled.fresh = false;
            const int throttle = std::to_underlying(scheduled.rule.throttle);
            scheduled.inactive = blackboard.randomNumberBelow(throttle) % throttle;
        }
        scheduled.skipped = scheduled.inactive > 0;
        if (scheduled.skipped) scheduled.inactive--;
    }
    m_constructionUsed = false;
    m_starportUsed = false;
    m_squadsOrdered.clear();
    for (ScheduledRule &scheduled : m_rules) {
        if (scheduled.rule.isGameRule()) scheduled.queue = queueOf(scheduled.rule, blackboard);
    }
    for (const BuildQueue queue : BUILD_QUEUES) {
        const std::size_t index = std::to_underlying(queue);
        const bool idle = blackboard.isQueueIdle(queue);
        if (idle && !m_queueWasIdle[index]) wakeQueue(queue);
        m_queueWasIdle[index] = idle;
        if (m_queueSleep[index] > 0) m_queueSleep[index]--;
    }
    std::vector<ScheduledRule *> gameRules;
    {
        const perf::PerfScope perfScope(perf::Part::BrainSense, perf::PLAYER_OF_PARENT);
        gameRules = gameRulesInOrder(blackboard);
    }
    thinkQueues(gameRules, blackboard, memory, commander);
    if (controlsWorms) {
        thinkWorms(blackboard, memory, commander);
    }
    removeFinishedOnceRules();
    addLoadedRules();
}

void AIRuleRunner::removeFinishedOnceRules()
{
    // a rule that is blocked or whose action did nothing has not fired: it stays. This runs before addLoadedRules(), so
    // a ONCE rule that loads a file with a rule of its own name is replaced by that rule.
    std::erase_if(m_rules, [](const ScheduledRule &scheduled) {
        return scheduled.rule.once && scheduled.fired;
    });
}

void AIRuleRunner::addLoadedRules()
{
    if (m_loaded.empty()) return;

    for (AIRuleSet &ruleSet : m_loaded) {
        // start values never overwrite: a variable that has a value (or a start value) keeps it
        m_stateVariables.insert(ruleSet.stateVariables.begin(), ruleSet.stateVariables.end());
        for (AIRule &rule : ruleSet.rules) {
            const bool canHold = !m_missionLevel || settleRule(rule, *m_missionLevel);
            const auto same = std::ranges::find(m_rules, rule.name, [](const ScheduledRule &scheduled) {
                return scheduled.rule.name;
            });
            if (!canHold) {
                if (same != m_rules.end()) m_rules.erase(same); // replaced by a rule that never runs
            } else if (same != m_rules.end()) {
                *same = scheduledAt(std::move(rule));
            } else {
                m_rules.push_back(scheduledAt(std::move(rule)));
            }
        }
    }
    m_loaded.clear();
    m_queueSleep.fill(0); // new rules are not late
    settleStartValues();
    std::ranges::stable_sort(m_rules, std::ranges::greater{}, [](const ScheduledRule &scheduled) {
        return scheduled.rule.priority;
    });
}

void AIRuleRunner::settleStartValues()
{
    if (!m_missionLevel) return;

    for (auto &[name, value] : m_stateVariables) {
        settle(value, *m_missionLevel);
    }
}

std::vector<AIRuleRunner::ScheduledRule *> AIRuleRunner::gameRulesInOrder(const AIBlackboard &blackboard)
{
    std::vector<ScheduledRule *> order;
    for (auto tier = m_rules.begin(); tier != m_rules.end();) {
        const auto tierEnd = std::find_if(tier, m_rules.end(), [&](const ScheduledRule &scheduled) {
            return scheduled.rule.priority != tier->rule.priority;
        });
        std::vector<ScheduledRule *> weighted;
        std::vector<int> weights; // of weighted, as they are right now
        for (auto it = tier; it != tierEnd; ++it) {
            if (!it->rule.isGameRule() || it->skipped) continue;
            weighted.push_back(&*it);
            weights.push_back(weightOf(it->rule.weight, blackboard));
            it->weight = weights.back();
        }
        if (weighted.size() == 1) {
            order.push_back(weighted.front()); // nothing to roll
            weighted.clear();
        }
        // roll without putting back: the first one of the order that is due has a chance of weight / total
        while (!weighted.empty()) {
            int roll = blackboard.randomNumberBelow(std::accumulate(weights.begin(), weights.end(), 0));
            std::size_t picked = 0;
            while (roll >= weights[picked]) {
                roll -= weights[picked];
                ++picked;
            }
            order.push_back(weighted[picked]);
            weighted.erase(weighted.begin() + picked);
            weights.erase(weights.begin() + picked);
        }
        tier = tierEnd;
    }
    return order;
}

BuildQueue AIRuleRunner::queueOf(const AIRule &rule, const AIBlackboard &blackboard)
{
    switch (rule.action) {
        case RuleAction::BUILD_STRUCTURE:
        case RuleAction::REBUILD_LOST:
        case RuleAction::PLACE_STRUCTURE:
        case RuleAction::PLACE_NEW_STRUCTURE:
        case RuleAction::CANCEL_STRUCTURE:
            return BuildQueue::CONSTRUCTION_YARD;
        case RuleAction::TRAIN_UNIT:
            return blackboard.queueOf(*rule.unit);
        case RuleAction::TRAIN_MISSING_UNIT:
            if (const std::optional<unitTypeID> missing = nextMissingUnit(*rule.composition, blackboard)) {
                return blackboard.queueOf(*missing);
            }
            return BuildQueue::GENERAL;
        case RuleAction::ORDER_FROM_STARPORT:
            return BuildQueue::STARPORT;
        default:
            return BuildQueue::GENERAL;
    }
}

void AIRuleRunner::wakeQueues()
{
    for (const BuildQueue queue : BUILD_QUEUES) wakeQueue(queue);
}

void AIRuleRunner::wakeQueue(BuildQueue queue)
{
    m_queueSleep[std::to_underlying(queue)] = 0;
    for (ScheduledRule &scheduled : m_rules) {
        if (scheduled.rule.isGameRule() && scheduled.queue == queue && startsProduction(scheduled.rule.action) &&
            scheduled.throttled) {
            scheduled.inactive = 0;
            scheduled.skipped = false; // also when it is called while the rules are tried
            scheduled.throttled = false;
        }
    }
}

void AIRuleRunner::startSleepOf(BuildQueue queue)
{
    // inactive is what the rules still wait after this tick, so the first rule that can be checked again is not late
    int sleep = std::numeric_limits<int>::max();
    for (const ScheduledRule &scheduled : m_rules) {
        if (scheduled.rule.isGameRule() && scheduled.queue == queue && startsProduction(scheduled.rule.action)) {
            sleep = std::min(sleep, scheduled.inactive);
        }
    }
    m_queueSleep[std::to_underlying(queue)] = sleep == std::numeric_limits<int>::max() ? 0 : sleep;
}

void AIRuleRunner::shareWait(BuildQueue queue, const ScheduledRule *except)
{
    int lowest = std::numeric_limits<int>::max();
    for (const ScheduledRule &scheduled : m_rules) {
        if (scheduled.rule.isGameRule() && scheduled.queue == queue && startsProduction(scheduled.rule.action)) {
            lowest = std::min(lowest, std::to_underlying(scheduled.rule.throttle));
        }
    }
    for (ScheduledRule &scheduled : m_rules) {
        if (&scheduled == except || !scheduled.rule.isGameRule() || scheduled.queue != queue ||
            !startsProduction(scheduled.rule.action)) continue;
        // the rule that found the building busy waited its own THROTTLE: now it is the lowest one
        scheduled.inactive = scheduled.blocked == RuleBlock::QUEUE ? lowest : std::max(scheduled.inactive, lowest);
        scheduled.throttled = true;
    }
}

// The queues go one after the other, most vital first; in a queue the rules go in the order of their PRIORITY. When a
// rule of a queue starts something, or finds its building busy, the other rules of the queue that start something
// would find it busy as well: they wait, and so does the rest of the walk through the queue. A rule that fails for its
// own reason (not enough credits, not available) lets the next rule of the queue try.
void AIRuleRunner::thinkQueues(const std::vector<ScheduledRule *> &order, const AIBlackboard &blackboard,
                               ScriptMemory &memory, AICommander &commander)
{
    for (const BuildQueue queue : BUILD_QUEUES) {
        bool busy = m_queueSleep[std::to_underlying(queue)] > 0; // asleep: as with a busy building
        bool checked = false; // a rule that starts something was checked in this pass
        bool started = false;
        for (ScheduledRule *scheduled : order) {
            if (scheduled->queue != queue) continue;
            if (busy && startsProduction(scheduled->rule.action)) { // busy is never set for GENERAL
                if (perf::RuleProfile *p = profileOf(scheduled->rule); p && !scheduled->skipped) p->blockedByQueue++;
                continue;
            }
            if (!scheduled->skipped && startsProduction(scheduled->rule.action)) checked = true;
            thinkGameRule(*scheduled, blackboard, memory, commander);
            if (scheduled->fired && startsProduction(scheduled->rule.action)) started = true;
            if (queue != BuildQueue::GENERAL && startsProduction(scheduled->rule.action) && (scheduled->fired || scheduled->blocked == RuleBlock::QUEUE)) {
                busy = true;
                shareWait(queue, scheduled->fired ? scheduled : nullptr);
            }
        }
        // inactive keeps counting down while the queue sleeps: the sleep adds no wait to the THROTTLE, it only lets the walk skip
        if (checked && !started && !busy && queue != BuildQueue::GENERAL && queue != BuildQueue::STARPORT) startSleepOf(queue);
    }
}

// the ticks a rule is inactive after its action: a random number when the COOLDOWN is a range
int AIRuleRunner::cooldownOf(const AIRule &rule, const AIBlackboard &blackboard)
{
    const int least = std::to_underlying(rule.cooldown);
    const int most = std::to_underlying(rule.maxCooldown);
    return most > least ? least + blackboard.randomNumberBelow(most - least + 1) : least;
}

void AIRuleRunner::thinkGameRule(ScheduledRule &scheduled, const AIBlackboard &blackboard, ScriptMemory &memory,
                                       AICommander &commander)
{
    if (scheduled.skipped) return;

    scheduled.didNothing = false;
    if (startsProduction(scheduled.rule.action) && !blackboard.isQueueIdle(scheduled.queue)) {
        // its building is busy or missing: nothing to check, and the same goes for every rule that waits for it
        scheduled.didNothing = true;
        scheduled.blocked = RuleBlock::QUEUE;
        scheduled.inactive = std::to_underlying(scheduled.rule.throttle);
        if (perf::RuleProfile *p = profileOf(scheduled.rule)) p->blockedByQueue++;
        scheduled.throttled = true;
        return;
    }
    {
        const perf::PerfScope perfScope(perf::Part::BrainSense, perf::PLAYER_OF_PARENT);
        scheduled.when = profiled(scheduled.rule, [&] {
            return gameRuleHolds(scheduled.rule, blackboard, memory);
        });
    }
    if (!scheduled.when) {
        scheduled.inactive = std::to_underlying(scheduled.rule.throttle);
        scheduled.throttled = true;
        return;
    }

    runGameRule(scheduled, blackboard, memory, commander);
    if (scheduled.didNothing) {
        // another rule took the channel, or the commander could not do it: no cooldown, but not checked every tick either
        if (scheduled.blocked == RuleBlock::NONE) scheduled.blocked = RuleBlock::COMMANDER;
        if (perf::RuleProfile *p = profileOf(scheduled.rule); p && scheduled.blocked == RuleBlock::CHANNEL) p->blockedByChannel++;
        scheduled.inactive = std::to_underlying(scheduled.rule.throttle);
        scheduled.throttled = true;
        if (scheduled.rule.action == RuleAction::LOAD_RULES) {
            scheduled.inactive = std::max(scheduled.inactive, LOAD_RETRY_TICKS - 1);
        }
        return;
    }
    scheduled.fired = true;
    if (perf::RuleProfile *p = profileOf(scheduled.rule)) p->fireCount++;
    scheduled.throttled = false;
    scheduled.inactive = cooldownOf(scheduled.rule, blackboard);
}

void AIRuleRunner::runGameRule(ScheduledRule &scheduled, const AIBlackboard &blackboard, ScriptMemory &memory,
                                       AICommander &commander)
{
    // the action is not done when another one took the channel, or when the commander could not do it: it takes
    // nothing from the others
    if (channelOf(scheduled.rule.action) == ActionChannel::CONSTRUCTION) {
        if (m_constructionUsed) {
            scheduled.didNothing = true;
            scheduled.blocked = RuleBlock::CHANNEL;
            return;
        }
    }
    if (channelOf(scheduled.rule.action) == ActionChannel::STARPORT && m_starportUsed) {
        scheduled.didNothing = true;
        scheduled.blocked = RuleBlock::CHANNEL;
        return;
    }

    if (scheduled.rule.action == RuleAction::MOVE_SQUAD && m_squadsOrdered.contains(*scheduled.rule.squad)) {
        scheduled.didNothing = true;
        scheduled.blocked = RuleBlock::CHANNEL;
        return;
    }

    switch (scheduled.rule.action) {
        case RuleAction::SET:
            set(scheduled.rule.assignment->variable, scheduled.rule.assignment->value, blackboard, memory, noWorm);
            return;
        case RuleAction::TRAIN_UNIT:
            if (!commander.trainUnit(*scheduled.rule.unit)) scheduled.didNothing = true;
            return;
        case RuleAction::BUILD_STRUCTURE:
            if (commander.buildStructure(*scheduled.rule.structure)) {
                m_constructionUsed = true;
            } else {
                scheduled.didNothing = true;
            }
            return;
        case RuleAction::PLACE_STRUCTURE:
            if (commander.placeStructure()) {
                m_constructionUsed = true;
            } else {
                scheduled.didNothing = true;
            }
            return;
        case RuleAction::PLACE_NEW_STRUCTURE:
            if (commander.placeNewStructure(*scheduled.rule.structure)) {
                m_constructionUsed = true;
            } else {
                scheduled.didNothing = true;
            }
            return;
        case RuleAction::REBUILD_LOST: {
            // the first of the list that is lost and affordable; one that the commander can not start (a structure it
            // needs is gone) is skipped, like a rule of its own that does nothing
            bool started = false;
            for (const structureID type : scheduled.rule.structures) {
                if (blackboard.lostStructureCount(type) < 1 || !blackboard.canAfford(type)) continue;
                if (commander.buildStructure(type)) {
                    started = true;
                    break;
                }
            }
            if (started) {
                m_constructionUsed = true;
            } else {
                scheduled.didNothing = true;
            }
            return;
        }
        case RuleAction::CANCEL_STRUCTURE:
            if (commander.cancelStructure()) {
                m_constructionUsed = true;
            } else {
                scheduled.didNothing = true;
            }
            return;
        case RuleAction::ORDER_FROM_STARPORT:
            if (commander.orderFromStarport(*scheduled.rule.unit)) {
                m_starportUsed = true;
            } else {
                scheduled.didNothing = true;
            }
            return;
        case RuleAction::START_UPGRADE:
            if (!commander.startUpgrade(*scheduled.rule.upgrade)) scheduled.didNothing = true;
            return;
        case RuleAction::LAUNCH_SPECIAL: {
            const SpecialLaunch &launch = *scheduled.rule.launch;
            std::optional<SpecialDestination> destination;
            if (const auto *enemy = std::get_if<SpecialTarget>(&launch.target)) {
                destination = *enemy;
            } else if (const std::optional<ScriptValue> cell = valueOf(std::get<Operand>(launch.target), blackboard, memory, noWorm)) {
                destination = CellId{std::to_underlying(*cell)};
            }
            if (!destination || !commander.launchSpecial(launch.special, *destination)) scheduled.didNothing = true;
            return;
        }
        case RuleAction::SCOUT:
            if (!commander.scout(scheduled.rule.unit)) scheduled.didNothing = true;
            return;
        case RuleAction::RESERVE_MONEY:
            if (const auto *structure = std::get_if<structureID>(&*scheduled.rule.reserve)) {
                commander.reserveMoney(BuildItem{*structure});
            } else if (const auto *unit = std::get_if<unitTypeID>(&*scheduled.rule.reserve)) {
                commander.reserveMoney(BuildItem{*unit});
            } else if (const std::optional<ScriptValue> amount = valueOf(std::get<Operand>(*scheduled.rule.reserve), blackboard, memory, noWorm)) {
                commander.reserveMoney(std::max(0, static_cast<int>(*amount)));
            } else {
                scheduled.didNothing = true;
            }
            return;
        case RuleAction::REPAIR_STRUCTURE:
        case RuleAction::RECALL_DAMAGED_UNITS: {
            const std::optional<ScriptValue> percent = valueOf(*scheduled.rule.belowPercent, blackboard, memory, noWorm);
            std::optional<int> nearFight;
            if (scheduled.rule.belowPercentNearFight) {
                const std::optional<ScriptValue> value = valueOf(*scheduled.rule.belowPercentNearFight, blackboard, memory, noWorm);
                if (value) nearFight = static_cast<int>(*value);
            }
            const bool done = percent && (scheduled.rule.action == RuleAction::REPAIR_STRUCTURE
                                              ? commander.repairStructures(static_cast<int>(*percent))
                                              : commander.recallDamagedUnits(static_cast<int>(*percent), scheduled.rule.squad, nearFight));
            if (!done) scheduled.didNothing = true;
            return;
        }
        case RuleAction::EJECT_REPAIRING_UNITS: {
            const std::optional<ScriptValue> cell = valueOf(*scheduled.rule.ejectCell, blackboard, memory, noWorm);
            if (!cell || !commander.ejectRepairingUnits(CellId{std::to_underlying(*cell)})) scheduled.didNothing = true;
            return;
        }
        case RuleAction::SEND_TO_THREAT: {
            const std::optional<ScriptValue> cell = valueOf(scheduled.rule.threat->cell, blackboard, memory, noWorm);
            const std::optional<ScriptValue> count = valueOf(scheduled.rule.threat->count, blackboard, memory, noWorm);
            const bool done = cell && count &&
                              commander.sendToThreat(CellId{std::to_underlying(*cell)}, static_cast<int>(*count), scheduled.rule.squad);
            if (!done) scheduled.didNothing = true;
            return;
        }
        case RuleAction::SET_REPAIR_RATE:
            if (const std::optional<ScriptValue> percent = valueOf(*scheduled.rule.repairRate, blackboard, memory, noWorm)) {
                commander.setRepairRate(static_cast<int>(*percent));
            } else {
                scheduled.didNothing = true;
            }
            return;
        case RuleAction::PAUSE:
            // the loader allows a whole number of at least 0 or chance() from at least 0, which is never empty
            m_pausedTicks = std::to_underlying(*valueOf(*scheduled.rule.pauseTicks, blackboard, memory, noWorm));
            return;
        case RuleAction::LOAD_RULES:
            if (std::optional<AIRuleSet> loaded = commander.loadRules(*scheduled.rule.rulesFile)) {
                m_loaded.push_back(std::move(*loaded));
            } else {
                scheduled.didNothing = true;
            }
            return;
        case RuleAction::ASSIGN_UNIT:
            if (!commander.assignUnit(*scheduled.rule.squad, *scheduled.rule.unit)) scheduled.didNothing = true;
            return;
        case RuleAction::TRAIN_MISSING_UNIT:
        case RuleAction::ASSIGN_MISSING_UNIT: {
            // the composition is there: the loader demands a template for these actions
            const std::optional<unitTypeID> missing = nextMissingUnit(*scheduled.rule.composition, blackboard);
            const bool isTraining = scheduled.rule.action == RuleAction::TRAIN_MISSING_UNIT;
            const bool done = missing && (isTraining ? commander.trainUnit(*missing)
                                                     : commander.assignUnit(*scheduled.rule.squad, *missing));
            if (!done) scheduled.didNothing = true;
            return;
        }
        case RuleAction::RELEASE_SQUAD:
            if (!commander.releaseSquad(*scheduled.rule.squad)) scheduled.didNothing = true;
            return;
        case RuleAction::SELECT_SQUAD_TARGET:
            if (!commander.selectSquadTarget(*scheduled.rule.squad, *scheduled.rule.squadTarget)) scheduled.didNothing = true;
            return;
        case RuleAction::MOVE_SQUAD:
            if (commander.moveSquad(*scheduled.rule.squad)) {
                m_squadsOrdered.insert(*scheduled.rule.squad);
            } else {
                scheduled.didNothing = true;
            }
            return;
        default:
            break;
    }
    // as the game always did: when the wait is over, up to two missing worms come back
    constexpr int MAX_WORMS_PER_WAIT = 2;
    for (int i = 0; i < MAX_WORMS_PER_WAIT && gameRuleHolds(scheduled.rule, blackboard, memory); i++) {
        if (const std::optional<CellId> cell = blackboard.randomSandwormSpawnCell()) {
            commander.createSandworm(*cell);
        }
    }
}

void AIRuleRunner::thinkWorms(const AIBlackboard &blackboard, ScriptMemory &memory, AICommander &commander)
{
    std::vector<ScheduledRule *> dueRules;
    for (ScheduledRule &scheduled : m_rules) {
        if (scheduled.rule.isGameRule()) continue;

        scheduled.ticksWaited++;
        if (scheduled.ticksWaited < std::to_underlying(scheduled.rule.cooldown)) continue;

        scheduled.ticksWaited = 0;
        scheduled.when = false; // checked again below, for every worm
        dueRules.push_back(&scheduled);
    }
    if (dueRules.empty()) return;

    // once a hunting rule has been checked, the worm waits for its next scan
    const bool hunts = std::ranges::any_of(dueRules, [](const ScheduledRule *scheduled) {
        return asksReadyToHunt(scheduled->rule.when);
    });

    for (UnitId worm : blackboard.mySandworms()) {
        WormCell cell(blackboard);
        bool ordered = false;
        for (ScheduledRule *scheduled : dueRules) {
            const AIRule *rule = &scheduled->rule;
            const bool isOrder = channelOf(rule->action) == ActionChannel::TACTICAL;
            if (isOrder && ordered) {
                if (!scheduled->fired) scheduled->blocked = RuleBlock::CHANNEL; // not asked: the worm had its order
                if (perf::RuleProfile *p = profileOf(*rule)) p->blockedByChannel++;
                continue;
            }

            bool matches = false;
            {
                const perf::PerfScope perfScope(perf::Part::BrainSense, perf::PLAYER_OF_PARENT);
                matches = profiled(*rule, [&] {
                    return allHold(rule->when, blackboard, memory, [&](RuleCondition condition) {
                        return holds(condition, *rule, worm, blackboard, cell);
                    });
                });
            }
            scheduled->when = scheduled->when || matches;
            if (!matches) continue;

            scheduled->fired = true;
            scheduled->blocked = RuleBlock::NONE;
            perform(*rule, worm, blackboard, memory, commander, cell);
            if (perf::RuleProfile *p = profileOf(*rule)) p->fireCount++;
            if (rule->action == RuleAction::DIE) break; // nothing left to ask about this worm
            ordered = ordered || isOrder;
        }
        if (hunts) {
            commander.endHunt(worm);
        }
    }
}

}
