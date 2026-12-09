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

namespace brains {

// the number a rule file gives a group of units: what the campaign brain calls the id of a mission
enum class SquadId : int {};

// where a squad goes
enum class SquadTarget {
    RANDOM_CELL // a cell of the map, not near its border
};

}
