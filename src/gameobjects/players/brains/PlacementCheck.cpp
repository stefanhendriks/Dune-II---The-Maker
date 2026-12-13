/**
 * @file PlacementCheck.cpp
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

#include "PlacementCheck.hpp"

#include "context/cGameObjectContext.h"
#include "gameobjects/players/cPlayer.h"
#include "gameobjects/units/cUnit.h"

namespace brains {

PlacementState placementStateAt(cPlayer *player, cGameObjectContext *objects, int cell, structureID type)
{
    const s_PlaceResult result = player->canPlaceStructureAt(cell, type);
    if (result.success) return PlacementState::FREE;
    if (!result.onlyMyUnitsBlock) return PlacementState::BLOCKED;

    for (const int unitId : result.unitIds) {
        cUnit *unit = objects->getUnit(unitId);
        if (unit->isValid() && unit->getPlayer() == player && unit->isUnableToMove()) return PlacementState::BLOCKED;
    }
    return PlacementState::OWN_UNITS_IN_THE_WAY;
}

}
