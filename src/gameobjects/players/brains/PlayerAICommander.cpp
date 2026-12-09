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
#include "gameobjects/map/cMap.h"
#include "gameobjects/structures/cStructureFactory.h"
#include "gameobjects/units/cUnit.h"
#include "sAiParameters.h"

#include <utility>

namespace brains {

PlayerAICommander::PlayerAICommander(cPlayer *player, cGameObjectContext *objects, const BasePlan &basePlan, Squads &squads,
                                   const s_AiMissionParameters &missionParameters) :
    m_player(player),
    m_objects(objects),
    m_basePlan(basePlan),
    m_squads(squads),
    m_missionParameters(missionParameters)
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

bool PlayerAICommander::assignUnit(SquadId squad, unitTypeID type)
{
    for (int unitId : m_player->getAllMyUnitsForType(type)) {
        cUnit *unit = m_objects->getUnit(unitId);
        if (!unit->isValid() || !unit->isIdle() || unit->isUnableToMove() || unit->isAssignedAnyMission()) continue;

        unit->assignMission(std::to_underlying(squad));
        m_squads.add(squad, UnitId{unitId});
        return true;
    }
    return false;
}

bool PlayerAICommander::releaseSquad(SquadId squad)
{
    const std::vector<UnitId> units = m_squads.release(squad);
    for (UnitId unit : units) {
        m_objects->getUnit(std::to_underlying(unit))->unAssignMission();
    }
    return !units.empty();
}

bool PlayerAICommander::selectSquadTarget(SquadId squad, SquadTarget target)
{
    switch (target) {
        case SquadTarget::RANDOM_CELL:
            m_squads.setTarget(squad, CellId{m_objects->getMapGeometry()->getRandomCellWithinMapWithSafeDistanceFromBorder(
                                         m_missionParameters.exploreBorderDistance)});
            return true;
    }
    std::unreachable();
}

bool PlayerAICommander::moveSquad(SquadId squad)
{
    const std::optional<CellId> target = m_squads.target(squad);
    if (!target) return false;

    bool ordered = false;
    for (UnitId member : m_squads.members(squad)) {
        cUnit *unit = m_objects->getUnit(std::to_underlying(member));
        if (!unit->isValid() || !unit->isIdle()) continue;

        unit->move_to(std::to_underlying(*target));
        ordered = true;
    }
    return ordered;
}

}
