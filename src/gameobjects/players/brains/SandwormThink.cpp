/**
 * @file SandwormThink.cpp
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

#include "SandwormThink.hpp"

namespace brains {

void moveIdleSandworms(const AIBlackboard &blackboard, AICommander &commander)
{
    for (UnitId worm : blackboard.mySandworms()) {
        if (blackboard.isWaiting(worm) || !blackboard.isIdle(worm)) continue;

        if (const std::optional<CellId> cell = blackboard.randomSandwormCell()) {
            commander.moveTo(worm, *cell);
        } else {
            commander.die(worm);
        }
    }
}

}
