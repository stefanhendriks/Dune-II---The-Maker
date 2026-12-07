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

#include <optional>
#include <string>
#include <vector>

namespace brains {

enum class RuleCondition {
    IDLE,
    NOT_WAITING,
    READY_TO_HUNT,
    UNIT_WITHIN, // takes a distance in cells, see AIRule::unitRange
    FEWER_WORMS_THAN_DESIRED // about the game, not about one worm
};

enum class RuleAction {
    MOVE_TO_RANDOM_CELL,
    DIE,
    ATTACK_UNIT, // the nearest unit within AIRule::unitRange
    CREATE_WORM // about the game, not about one worm
};

enum class RulePriority : int {};
enum class BrainTicks : int {};

enum class Cells : int {};

struct AIRule {
    std::string name;
    std::vector<RuleCondition> when; // all of them must hold
    RuleAction action{};
    std::optional<RuleAction> otherwise; // runs when the action can not be done
    RulePriority priority{};
    BrainTicks cooldown{};
    BrainTicks maxCooldown{}; // above cooldown: every wait is a random one in between
    std::optional<Cells> unitRange{};

    bool createsWorm() const {
        return action == RuleAction::CREATE_WORM;
    }
};

}
