/**
 * @file PlayerAICommander.cpp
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

#include "PlayerAICommander.hpp"

#include "context/cGameObjectContext.h"
#include "gameobjects/players/cPlayer.h"
#include "gameobjects/structures/cStructureFactory.h"

namespace brains {

PlayerAICommander::PlayerAICommander(cPlayer *player, cGameObjectContext *objects, const BasePlan &basePlan) :
    m_player(player),
    m_objects(objects),
    m_basePlan(basePlan)
{
}

bool PlayerAICommander::trainUnit(unitTypeID type)
{
    if (m_player->canBuildUnit(type) != eCantBuildReason::NONE) return false;

    m_player->startBuildingUnit(type);
    return true;
}

bool PlayerAICommander::buildStructure(structureID type)
{
    if (m_player->canBuildStructure(type) != eCantBuildReason::NONE) return false;

    m_player->startBuildingStructure(type);
    return true;
}

bool PlayerAICommander::placeStructure()
{
    if (!m_player->isBuildingStructureAwaitingPlacement()) return false;

    const structureID type = m_player->getStructureTypeBeingBuilt();
    const std::optional<int> cell = m_basePlan.cellToRebuild(type);
    if (!cell) return false;

    // no structure slot free: it keeps waiting, so placing is tried again once a slot frees up
    if (m_objects->getStructureFactory()->isStructureLimitReached() && !cStructureFactory::isModifyingTerrain(type)) return false;

    m_player->placeItem(*cell, m_player->getStructureBuildingListItemBeingBuilt());
    return true;
}

}
