/**
 * @file AIRule.hpp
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

#include "ScriptMemory.hpp"
#include "SpecialType.hpp"
#include "Squad.hpp"
#include "SquadTemplate.hpp"
#include "gameobjects/UpgradeTypeID.hpp"
#include "gameobjects/structures/StructureID.hpp"
#include "gameobjects/units/UnitTypeID.hpp"

#include <algorithm>
#include <array>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <variant>
#include <vector>

namespace brains {

enum class RuleCondition {
    IDLE,
    WAITING,
    NO_FREE_CELL, // no cell found to move to
    READY_TO_HUNT,
    UNIT_WITHIN // takes a distance in cells, see AIRule::unitRange
};

enum class RuleAction {
    MOVE_TO_RANDOM_CELL,
    DIE,
    ATTACK_UNIT, // the nearest unit within AIRule::unitRange
    CREATE_WORM,
    SET, // see AIRule::assignment
    TRAIN_UNIT, // see AIRule::unit
    BUILD_STRUCTURE, // see AIRule::structure
    PLACE_STRUCTURE, // the structure that waits to be placed, on the cell of its destroyed predecessor
    ASSIGN_UNIT, // an idle unit of AIRule::unit joins AIRule::squad
    RELEASE_SQUAD, // the units of AIRule::squad are free again
    SELECT_SQUAD_TARGET, // see AIRule::squadTarget
    MOVE_SQUAD, // the idle units of AIRule::squad go to its target
    TRAIN_MISSING_UNIT, // the next unit that the template AIRule::composition lacks is trained
    ASSIGN_MISSING_UNIT, // an idle unit of the type that the template AIRule::composition lacks joins AIRule::squad
    ORDER_FROM_STARPORT, // see AIRule::unit
    PLACE_NEW_STRUCTURE, // see AIRule::structure: the structure that waits to be placed, if it is that type, on a new cell
    CANCEL_STRUCTURE, // the structure that waits to be placed is given up, its credits come back
    REBUILD_LOST, // see AIRule::structures: the first lost structure of the list that the player can afford is built
    START_UPGRADE, // see AIRule::upgrade
    LAUNCH_SPECIAL, // see AIRule::launch
    SCOUT, // a unit the engine picks (of the named type, if any) explores the dark part of the map, see AICommander::scout()
    RESERVE_MONEY, // see AIRule::reserve
    REPAIR_STRUCTURE, // see AIRule::belowPercent
    RECALL_DAMAGED_UNITS, // see AIRule::belowPercent; of AIRule::squad when there is one
    SEND_TO_THREAT, // see AIRule::threat; of AIRule::squad when there is one
    SET_REPAIR_RATE, // see AIRule::repairRate
    EJECT_REPAIRING_UNITS, // see AIRule::ejectCell
    PAUSE, // no rule is checked for AIRule::pauseTicks brain ticks
    LOAD_RULES // the rules of the file AIRule::rulesFile are added, see AIRuleRunner
};

// what an action occupies; rules on different channels do not block each other
enum class ActionChannel {
    CONSTRUCTION, // the building queue
    PRODUCTION, // the factories
    TACTICAL, // one order at a time for the same unit or squad
    STARPORT, // one order per tick
    BLACKBOARD // script variables, no limit
};

// empty: not limited by a channel
constexpr std::optional<ActionChannel> channelOf(RuleAction action) {
    switch (action) {
        case RuleAction::MOVE_TO_RANDOM_CELL:
        case RuleAction::DIE:
        case RuleAction::ATTACK_UNIT:
        case RuleAction::MOVE_SQUAD:
            return ActionChannel::TACTICAL;
        case RuleAction::TRAIN_UNIT:
        case RuleAction::TRAIN_MISSING_UNIT:
            return ActionChannel::PRODUCTION;
        case RuleAction::BUILD_STRUCTURE:
        case RuleAction::REBUILD_LOST:
        case RuleAction::PLACE_STRUCTURE:
        case RuleAction::PLACE_NEW_STRUCTURE:
        case RuleAction::CANCEL_STRUCTURE:
            return ActionChannel::CONSTRUCTION;
        case RuleAction::ORDER_FROM_STARPORT:
            return ActionChannel::STARPORT;
        case RuleAction::SET:
            return ActionChannel::BLACKBOARD;
        case RuleAction::CREATE_WORM:
        case RuleAction::ASSIGN_UNIT:
        case RuleAction::ASSIGN_MISSING_UNIT:
        case RuleAction::RELEASE_SQUAD:
        case RuleAction::SELECT_SQUAD_TARGET:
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
            return std::nullopt;
    }
    return std::nullopt;
}

// The building a rule waits for. Every rule gets one from its action; rules of one queue share the wait while its
// building is busy. The queues are walked in this order (most vital first), once per tick.
enum class BuildQueue {
    GENERAL, // everything that is not about a building, such as squads, SET and reserve_money()
    CONSTRUCTION_YARD, // build_structure(), rebuild_lost(), place_structure(), place_new_structure(), cancel_structure()
    HEAVY_FACTORY,
    LIGHT_FACTORY,
    WOR,
    BARRACKS,
    HIGHTECH,
    STARPORT // order_from_starport()
};

inline constexpr std::array<BuildQueue, 8> BUILD_QUEUES{
    BuildQueue::GENERAL, BuildQueue::CONSTRUCTION_YARD, BuildQueue::HEAVY_FACTORY, BuildQueue::LIGHT_FACTORY,
    BuildQueue::WOR, BuildQueue::BARRACKS, BuildQueue::HIGHTECH, BuildQueue::STARPORT};

// The actions that put something in the building list of a building. While that building is busy none of them can do
// anything, so a busy building stops every rule of its queue. The other actions of a queue (placing, cancelling) do not
// need a free building.
constexpr bool startsProduction(RuleAction action) {
    switch (action) {
        case RuleAction::TRAIN_UNIT:
        case RuleAction::TRAIN_MISSING_UNIT:
        case RuleAction::BUILD_STRUCTURE:
        case RuleAction::REBUILD_LOST:
            return true;
        default:
            return false;
    }
}

struct WormCount {};

// the amount of worms of the scenario or skirmish setup
struct DesiredWorms {};

struct VariableName {
    std::string name;
};

enum class Cells : int {};

// A new one whose answer draws a random number or changes anything must be added to drawsRandomNumber() in
// AIRuleRunner.cpp, or a debug viewer that reads it changes the game
enum class PlayerSensor {
    MONEY,
    RESERVED_MONEY, // credits kept aside by reserve_money()
    POWER_BALANCE,
    SPICE_WITHIN_RADIUS,
    IDLE_HARVESTER_COUNT,
    ARMY_SIZE, // living units of the player that can attack
    IDLE_ARMY_COUNT, // those that stand idle and are in no squad or mission
    GAME_TIME, // brain ticks since the brain started
    MISSION_LEVEL, // the campaign mission being played, 0 in skirmish
    SPICE_CAPACITY_RATIO,
    COUNT_BUILDING,
    COUNT_UNIT,
    IS_BUILDING_STRUCTURE,
    IS_TRAINING_UNIT,
    CONSTRUCTION_YARD_IDLE,
    FACTORY_IDLE,
    CAN_AFFORD_ENTITY,
    CAN_BUILD_ENTITY, // the tech tree offers a structure or unit now, credits aside
    UPGRADE_AVAILABLE, // an upgrade that grants a structure or unit, or the named upgrade, is on offer now
    UPGRADE_APPLIED, // the named upgrade is done
    IS_UPGRADING, // the named upgrade is in progress
    SPECIAL_AVAILABLE, // the palace offers a special
    SPECIAL_READY, // a special is made and waits for a target
    LOST_STRUCTURE_COUNT,
    POWER_DRAIN, // the power a structure type drains, as in structures.ini
    STRUCTURE_AWAITING_PLACEMENT,
    PLACEMENT_BLOCKED,
    HAS_LOST_STRUCTURE,
    SQUAD_SIZE,
    IDLE_UNIT_COUNT,
    UNASSIGNED_UNIT_COUNT,
    SQUAD_HAS_TARGET,
    SQUAD_ARRIVED,
    ENEMY_DETECTED,
    ENEMY_BASE_FOUND,
    SQUAD_COMPLETE, // the squad of a template has all its units
    SQUAD_MISSING_IDLE, // an idle unit of the next missing type of a template squad exists
    SQUAD_MISSING_TRAINING, // the next missing type of a template squad is in production
    CAN_ASSEMBLE_SQUAD, // the units that are in no squad cover the composition of a template
    CHANCE, // a random whole number in a NumberRange
    STARPORT_ACCEPTS_ORDERS,
    ALARM_TICKS_LEFT, // brain ticks an alarm variable stays on when nobody handles it
    ALARM_TICKS_SINCE, // brain ticks since an alarm was last raised
    SQUAD_UNIT_COUNT, // units of one type in a squad: squad_size() with a unit
    BUILD_TIME // a percentage of the time building a unit takes, in brain ticks
};

// whether the function answers TRUE or FALSE, so it can be a condition on its own
inline bool isYesNo(PlayerSensor sensor) {
    return sensor == PlayerSensor::IS_BUILDING_STRUCTURE || sensor == PlayerSensor::IS_TRAINING_UNIT ||
           sensor == PlayerSensor::CONSTRUCTION_YARD_IDLE || sensor == PlayerSensor::FACTORY_IDLE ||
           sensor == PlayerSensor::CAN_AFFORD_ENTITY || sensor == PlayerSensor::CAN_BUILD_ENTITY ||
           sensor == PlayerSensor::UPGRADE_AVAILABLE || sensor == PlayerSensor::SPECIAL_AVAILABLE ||
           sensor == PlayerSensor::UPGRADE_APPLIED || sensor == PlayerSensor::IS_UPGRADING ||
           sensor == PlayerSensor::SPECIAL_READY ||
           sensor == PlayerSensor::STRUCTURE_AWAITING_PLACEMENT || sensor == PlayerSensor::PLACEMENT_BLOCKED ||
           sensor == PlayerSensor::HAS_LOST_STRUCTURE ||
           sensor == PlayerSensor::SQUAD_HAS_TARGET || sensor == PlayerSensor::SQUAD_ARRIVED ||
           sensor == PlayerSensor::ENEMY_DETECTED || sensor == PlayerSensor::ENEMY_BASE_FOUND ||
           sensor == PlayerSensor::SQUAD_COMPLETE ||
           sensor == PlayerSensor::SQUAD_MISSING_IDLE || sensor == PlayerSensor::SQUAD_MISSING_TRAINING ||
           sensor == PlayerSensor::CAN_ASSEMBLE_SQUAD || sensor == PlayerSensor::STARPORT_ACCEPTS_ORDERS;
}

// from least up to and including most
struct NumberRange {
    int least = 0;
    int most = 0;
};

// the units of one type in a squad
struct SquadUnit {
    SquadId squad{};
    unitTypeID unit{};
};

// a unit type and a percentage of its build time
struct UnitPercent {
    unitTypeID unit{};
    int percent = 0;
};

// a function about the player of the brain: a number
struct PlayerValue {
    PlayerSensor sensor{};
    std::variant<std::monostate, Cells, structureID, unitTypeID, SpecialType, SquadId, SquadComposition, NumberRange, VariableName, upgradeTypeID, SquadUnit, UnitPercent> argument{};
    std::string text{}; // the call as the rule wrote it, such as "count_unit(TRIKE)", for a debug viewer
};

struct Arithmetic;

// a RuleCondition is a function about a worm: TRUE or FALSE
// An Arithmetic is two operands with + - or * between them (none of them a RuleCondition); the operands can be
// Arithmetic again, so an expression is a tree of them.
using Operand = std::variant<WormCount, DesiredWorms, ScriptValue, VariableName, RuleCondition, PlayerValue,
                             std::shared_ptr<const Arithmetic>>;

enum class ArithmeticOp {
    ADD,
    SUBTRACT,
    MULTIPLY
};

struct Arithmetic {
    Operand left;
    ArithmeticOp op{};
    Operand right;
};

enum class CompareOp {
    LESS,
    GREATER,
    EQUAL
};

struct Comparison {
    Operand left;
    CompareOp op{};
    Operand right;
};

// one part of WHEN: a function about a worm, a comparison, or a group of conditions. All of a group must hold, or
// with anyOf one of them: the sides of an OR
struct Condition {
    std::variant<RuleCondition, Comparison, std::vector<Condition>> term;
    bool negated = false; // written as NOT
    bool anyOf = false;
};

// whether a function about a worm is anywhere in these conditions
inline bool hasWormCondition(const std::vector<Condition> &conditions) {
    return std::ranges::any_of(conditions, [](const Condition &condition) {
        if (const auto *group = std::get_if<std::vector<Condition>>(&condition.term)) return hasWormCondition(*group);
        if (const auto *comparison = std::get_if<Comparison>(&condition.term)) {
            return std::holds_alternative<RuleCondition>(comparison->left) ||
                   std::holds_alternative<RuleCondition>(comparison->right);
        }
        return true;
    });
}

// of launch_special()
struct SpecialLaunch {
    SpecialType special{};
    // an enemy to look for, or the cell: a whole number or a variable
    std::variant<SpecialTarget, Operand> target{};
};

struct Assignment {
    std::string variable;
    Operand value;
};

// numbers and functions about the player, multiplied: 2 * count_unit(TRIKE)
struct WeightTerm {
    bool negative = false; // written after a '-'
    std::vector<Operand> factors; // ScriptValue or PlayerValue
};

// WEIGHT: the terms added up, then limited to 1 up to and including 100
struct Weight {
    std::vector<WeightTerm> terms;

    Weight(int constant = 1) : terms{WeightTerm{false, {ScriptValue{constant}}}} {}

    // the number when WEIGHT is one number
    std::optional<int> constant() const
    {
        if (terms.size() != 1 || terms[0].negative || terms[0].factors.size() != 1) return std::nullopt;
        const auto *value = std::get_if<ScriptValue>(&terms[0].factors[0]);
        if (!value) return std::nullopt;
        return static_cast<int>(*value);
    }
};

// of SEND_TO_THREAT: both a whole number or a variable
struct ThreatResponse {
    Operand cell;
    Operand count;
};

enum class RulePriority : int {};
enum class BrainTicks : int {};

struct AIRule {
    std::string name;
    std::vector<Condition> when; // all of them must hold, an OR is one group in it
    RuleAction action{};
    RulePriority priority{};
    Weight weight; // among due rules of the same priority, the chance to go first, in proportion to the weights
    BrainTicks cooldown{};
    BrainTicks maxCooldown{}; // above cooldown: every wait is a random one in between
    BrainTicks throttle{}; // of a game rule: the ticks it is not checked after its conditions did not hold or its action did nothing
    bool once = false; // removed from the running rules after it did its action one time, see AIRuleRunner
    std::optional<Cells> unitRange{};
    std::optional<Assignment> assignment{};
    std::optional<unitTypeID> unit{}; // of TRAIN_UNIT, ASSIGN_UNIT, ORDER_FROM_STARPORT and SCOUT
    std::optional<upgradeTypeID> upgrade{}; // of START_UPGRADE
    std::optional<SpecialLaunch> launch{}; // of LAUNCH_SPECIAL
    // of RESERVE_MONEY: an amount (a whole number or a variable), or what to reserve the cost of
    std::optional<std::variant<Operand, structureID, unitTypeID>> reserve{};
    std::optional<Operand> belowPercent{}; // of REPAIR_STRUCTURE and RECALL_DAMAGED_UNITS: a whole number or a variable
    std::optional<Operand> belowPercentNearFight{}; // of RECALL_DAMAGED_UNITS, for a unit that has a friendly fighting near
    std::optional<Operand> repairRate{}; // of SET_REPAIR_RATE: a percent, a whole number or a variable
    std::optional<ThreatResponse> threat{}; // of SEND_TO_THREAT
    std::optional<Operand> ejectCell{}; // of EJECT_REPAIRING_UNITS: where the attacker is
    std::optional<structureID> structure{}; // of BUILD_STRUCTURE and PLACE_NEW_STRUCTURE
    std::vector<structureID> structures{}; // of REBUILD_LOST, in the order of the rule file
    std::optional<SquadId> squad{}; // SQUAD of the rule, for the actions about a squad
    std::optional<SquadComposition> composition{}; // of the squad when it is a template
    std::optional<SquadTarget> squadTarget{}; // of SELECT_SQUAD_TARGET
    std::optional<Operand> pauseTicks{}; // of PAUSE: a whole number or chance()
    std::optional<std::string> rulesFile{}; // of LOAD_RULES

    // a game rule runs once, not for every worm
    bool isGameRule() const {
        if (action == RuleAction::CREATE_WORM || action == RuleAction::TRAIN_UNIT ||
                action == RuleAction::BUILD_STRUCTURE || action == RuleAction::REBUILD_LOST || action == RuleAction::PLACE_STRUCTURE ||
                action == RuleAction::PLACE_NEW_STRUCTURE || action == RuleAction::CANCEL_STRUCTURE ||
                action == RuleAction::ASSIGN_UNIT || action == RuleAction::RELEASE_SQUAD ||
                action == RuleAction::SELECT_SQUAD_TARGET || action == RuleAction::MOVE_SQUAD ||
                action == RuleAction::TRAIN_MISSING_UNIT || action == RuleAction::ASSIGN_MISSING_UNIT ||
                action == RuleAction::ORDER_FROM_STARPORT || action == RuleAction::START_UPGRADE ||
                action == RuleAction::LAUNCH_SPECIAL || action == RuleAction::SCOUT ||
                action == RuleAction::RESERVE_MONEY || action == RuleAction::REPAIR_STRUCTURE ||
                action == RuleAction::RECALL_DAMAGED_UNITS || action == RuleAction::SEND_TO_THREAT ||
                action == RuleAction::SET_REPAIR_RATE || action == RuleAction::EJECT_REPAIRING_UNITS ||
                action == RuleAction::PAUSE || action == RuleAction::LOAD_RULES) return true;
        if (action != RuleAction::SET || hasWormCondition(when)) return false;
        return !assignment || !std::holds_alternative<RuleCondition>(assignment->value);
    }
};

// a whole rule file
struct AIRuleSet {
    std::string name; // [Meta]
    std::map<std::string, Operand> stateVariables{}; // [StateVariables], with their start values: no VariableName or RuleCondition
    std::map<std::string, int> alarmTicks{}; // [Alarms]: brain ticks an alarm stays on, per alarm; none: the default
    std::vector<SquadTemplate> squadTemplates{}; // [SquadTemplate: <name>], in the order of the file
    std::vector<AIRule> rules{};
};

}
