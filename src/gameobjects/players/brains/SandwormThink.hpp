/**
 * @file SandwormThink.hpp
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

#include "AICommander.hpp"

namespace brains {

// Sends every idle, not waiting sandworm to a random cell. A worm dies when no cell is found.
void moveIdleSandworms(const AIBlackboard &blackboard, AICommander &commander);

}
