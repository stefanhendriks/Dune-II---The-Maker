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

#include <optional>
#include <string>
#include <string_view>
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
    SET // see AIRule::assignment
};

// the variable that starts with the amount of worms of the scenario or skirmish setup
inline constexpr std::string_view DESIRED_WORMS = "desired_worms";

struct Condition {
    RuleCondition condition{};
    bool negated = false; // written as NOT
};

struct WormCount {};

struct VariableName {
    std::string name;
};

using Operand = std::variant<WormCount, ScriptValue, VariableName>;

enum class CompareOp {
    LESS,
    EQUAL
};

struct Comparison {
    Operand left;
    CompareOp op{};
    Operand right;
    bool negated = false;
};

struct Assignment {
    std::string variable;
    ScriptValue value{};
};

enum class RulePriority : int {};
enum class BrainTicks : int {};

enum class Cells : int {};

struct AIRule {
    std::string name;
    std::vector<Condition> when; // all of them must hold
    RuleAction action{};
    RulePriority priority{};
    BrainTicks cooldown{};
    BrainTicks maxCooldown{}; // above cooldown: every wait is a random one in between
    std::optional<Cells> unitRange{};
    std::vector<Comparison> comparisons{}; // must hold too
    std::optional<Assignment> assignment{};

    // a game rule runs once, not for every worm
    bool isGameRule() const {
        return action == RuleAction::CREATE_WORM || (action == RuleAction::SET && when.empty());
    }
};

}
