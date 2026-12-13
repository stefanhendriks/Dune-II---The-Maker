/**
 * @file PlacementCheck.hpp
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

#include "gameobjects/structures/StructureID.hpp"

class cGameObjectContext;
class cPlayer;

namespace brains {

enum class PlacementState {
    FREE, // the structure can be placed here now
    OWN_UNITS_IN_THE_WAY, // only units of the player block it, and they can move away
    BLOCKED // terrain, a structure, a unit of someone else or a unit that can not move is in the way
};

PlacementState placementStateAt(cPlayer *player, cGameObjectContext *objects, int cell, structureID type);

}
