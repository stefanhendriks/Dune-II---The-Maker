/**
 * @file AICommander.hpp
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

#include "AIBlackboard.hpp"

namespace brains {

// What an AI brain can do in the game.
// As it is, it does nothing; a brain overrides what its rules need.
class AICommander {
public:
    virtual ~AICommander() = default;

    virtual void moveTo(UnitId /*unit*/, CellId /*cell*/) {}

    // removes the unit without explosion or squish
    virtual void die(UnitId /*unit*/) {}

    virtual void attack(UnitId /*unit*/, UnitId /*target*/) {}

    // the worm has looked for food; it is ready again after its next wait
    virtual void endHunt(UnitId /*worm*/) {}

    virtual void createSandworm(CellId /*cell*/) {}

    // puts the unit in the building queue of its factory. Nothing happens when it can not be built.
    virtual void trainUnit(unitTypeID /*type*/) {}

    // puts the structure in the building queue of the construction yard. Nothing happens when it can not be built.
    virtual void buildStructure(structureID /*type*/) {}

    // places the structure that waits to be placed. Nothing happens when there is none, or no cell for it.
    virtual void placeStructure() {}
};

}
