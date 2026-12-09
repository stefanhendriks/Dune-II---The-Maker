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
#include "gameobjects/structures/StructureID.hpp"
#include "gameobjects/units/UnitTypeID.hpp"

#include <algorithm>
#include <map>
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
    PLACE_STRUCTURE // the structure that waits to be placed, on the cell of its destroyed predecessor
};

// what an action occupies; rules on different channels do not block each other
enum class ActionChannel {
    CONSTRUCTION, // the building queue
    PRODUCTION, // the factories
    TACTICAL, // one order at a time for the same unit or squad
    BLACKBOARD // script variables, no limit
};

// empty: not limited by a channel
constexpr std::optional<ActionChannel> channelOf(RuleAction action) {
    switch (action) {
        case RuleAction::MOVE_TO_RANDOM_CELL:
        case RuleAction::DIE:
        case RuleAction::ATTACK_UNIT:
            return ActionChannel::TACTICAL;
        case RuleAction::TRAIN_UNIT:
            return ActionChannel::PRODUCTION;
        case RuleAction::BUILD_STRUCTURE:
        case RuleAction::PLACE_STRUCTURE:
            return ActionChannel::CONSTRUCTION;
        case RuleAction::SET:
            return ActionChannel::BLACKBOARD;
        case RuleAction::CREATE_WORM:
            return std::nullopt;
    }
    return std::nullopt;
}

struct WormCount {};

// the amount of worms of the scenario or skirmish setup
struct DesiredWorms {};

struct VariableName {
    std::string name;
};

enum class Cells : int {};

enum class PlayerSensor {
    MONEY,
    POWER_BALANCE,
    SPICE_WITHIN_RADIUS,
    IDLE_HARVESTER_COUNT,
    SPICE_CAPACITY_RATIO,
    COUNT_BUILDING,
    COUNT_UNIT,
    IS_BUILDING_STRUCTURE,
    IS_TRAINING_UNIT,
    CONSTRUCTION_YARD_IDLE,
    FACTORY_IDLE,
    CAN_AFFORD_ENTITY,
    LOST_STRUCTURE_COUNT,
    STRUCTURE_AWAITING_PLACEMENT
};

// whether the function answers TRUE or FALSE, so it can be a condition on its own
inline bool isYesNo(PlayerSensor sensor) {
    return sensor == PlayerSensor::IS_BUILDING_STRUCTURE || sensor == PlayerSensor::IS_TRAINING_UNIT ||
           sensor == PlayerSensor::CONSTRUCTION_YARD_IDLE || sensor == PlayerSensor::FACTORY_IDLE ||
           sensor == PlayerSensor::CAN_AFFORD_ENTITY ||
           sensor == PlayerSensor::STRUCTURE_AWAITING_PLACEMENT;
}

// a function about the player of the brain: a number
struct PlayerValue {
    PlayerSensor sensor{};
    std::variant<std::monostate, Cells, structureID, unitTypeID> argument{};
};

// a RuleCondition is a function about a worm: TRUE or FALSE
using Operand = std::variant<WormCount, DesiredWorms, ScriptValue, VariableName, RuleCondition, PlayerValue>;

enum class CompareOp {
    LESS,
    EQUAL
};

struct Comparison {
    Operand left;
    CompareOp op{};
    Operand right;
};

// one part of WHEN: a function about a worm, a comparison, or a group in parentheses (all of it must hold)
struct Condition {
    std::variant<RuleCondition, Comparison, std::vector<Condition>> term;
    bool negated = false; // written as NOT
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

struct Assignment {
    std::string variable;
    Operand value; // not a VariableName
};

enum class RulePriority : int {};
enum class BrainTicks : int {};

struct AIRule {
    std::string name;
    std::vector<Condition> when; // all of them must hold
    RuleAction action{};
    RulePriority priority{};
    BrainTicks cooldown{};
    BrainTicks maxCooldown{}; // above cooldown: every wait is a random one in between
    std::optional<Cells> unitRange{};
    std::optional<Assignment> assignment{};
    std::optional<unitTypeID> unit{}; // of TRAIN_UNIT
    std::optional<structureID> structure{}; // of BUILD_STRUCTURE

    // a game rule runs once, not for every worm
    bool isGameRule() const {
        if (action == RuleAction::CREATE_WORM || action == RuleAction::TRAIN_UNIT ||
                action == RuleAction::BUILD_STRUCTURE || action == RuleAction::PLACE_STRUCTURE) return true;
        if (action != RuleAction::SET || hasWormCondition(when)) return false;
        return !assignment || !std::holds_alternative<RuleCondition>(assignment->value);
    }
};

// a whole rule file
struct AIRuleSet {
    std::string name; // [Meta]
    std::map<std::string, Operand> stateVariables{}; // [StateVariables], with their start values: no VariableName or RuleCondition
    std::vector<AIRule> rules{};
};

}
