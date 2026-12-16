/**
 * @file SpecialType.hpp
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

#include "Squad.hpp"

#include <variant>

namespace brains {

// a special weapon of a palace
enum class SpecialType {
    SABOTEUR,
    FREMEN,
    DEATHHAND
};

// what a special that waits for a target is fired at
enum class SpecialTarget {
    ENEMY,           // a visible enemy structure, else a visible enemy unit
    ENEMY_STRUCTURE, // a visible enemy structure
    ENEMY_UNIT       // a visible enemy unit
};

// where a special is fired at: an enemy the brain picks, or a cell
using SpecialDestination = std::variant<SpecialTarget, CellId>;

} // namespace brains
