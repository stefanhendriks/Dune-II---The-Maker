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
class AICommander {
public:
    virtual ~AICommander() = default;

    virtual void moveTo(UnitId unit, CellId cell) = 0;

    // removes the unit without explosion or squish
    virtual void die(UnitId unit) = 0;

    virtual void attack(UnitId unit, UnitId target) = 0;

    // the worm has looked for food; it is ready again after its next wait
    virtual void endHunt(UnitId worm) = 0;

    virtual void createSandworm(CellId cell) = 0;
};

}
