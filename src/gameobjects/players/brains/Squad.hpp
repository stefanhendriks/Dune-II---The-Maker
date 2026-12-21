/**
 * @file Squad.hpp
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

#include <variant>

namespace brains {

enum class UnitId : int {};
enum class CellId : int {};
enum class StructureId : int {};

// the number a rule file gives a group of units: like the id of a mission
enum class SquadId : int {};

// where a squad goes
enum class SquadTarget {
    RANDOM_CELL,     // a cell of the map, not near its border
    ENEMY,           // a visible enemy unit or structure, picked as the attack mission picks it
    ENEMY_STRUCTURE, // a visible enemy structure only
    ANY_ENEMY        // as ENEMY, but also one that was never seen, for the end game
};

// what a squad has been sent to: a cell to go to, or an enemy to attack
using SquadDestination = std::variant<CellId, UnitId, StructureId>;

}
