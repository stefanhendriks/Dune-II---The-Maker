/**
 * @file PlayerAIBlackboard.cpp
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

#include "PlayerAIBlackboard.hpp"

#include "CellsNearby.hpp"
#include "SpiceStorage.hpp"
#include "context/cGameObjectContext.h"
#include "gameobjects/map/cMap.h"
#include "gameobjects/map/TerrainTypes.hpp"
#include "gameobjects/players/cPlayer.h"
#include "gameobjects/structures/cAbstractStructure.h"
#include "gameobjects/units/cUnit.h"
#include "gameobjects/units/UnitTypeID.hpp"
#include "utils/RNG.hpp"

namespace brains {

namespace {

bool isSpice(cMap &map, int cell)
{
    const int type = map.getCellType(cell);
    return type == TERRAIN_SPICE || type == TERRAIN_SPICEHILL;
}

}

PlayerAIBlackboard::PlayerAIBlackboard(cPlayer *player, cGameObjectContext *objects) :
    m_player(player),
    m_objects(objects)
{
}

int PlayerAIBlackboard::money() const
{
    return m_player->getCredits();
}

int PlayerAIBlackboard::powerBalance() const
{
    return m_player->getPowerProduced() - m_player->getPowerUsage();
}

int PlayerAIBlackboard::spiceCellsNearRefineries(int cells) const
{
    std::vector<int> refineries;
    for (int id : m_player->getAllMyStructuresAsIdForType(structureID::REFINERY)) {
        refineries.push_back(m_objects->getStructure(id)->getCell());
    }
    return countCellsNearby(*m_objects->getMapGeometry(), refineries, cells, [this](int cell) {
        return isSpice(*m_objects->getMap(), cell);
    });
}

int PlayerAIBlackboard::idleHarvesterCount() const
{
    int count = 0;
    for (int id : m_player->getAllMyUnitsForType(unitTypeID::HARVESTER)) {
        cUnit *harvester = m_objects->getUnit(id);
        // a harvester that is harvesting stands still too, on spice
        if (harvester->isAlive() && harvester->isIdle() && !isSpice(*m_objects->getMap(), harvester->getCell())) {
            count++;
        }
    }
    return count;
}

int PlayerAIBlackboard::spiceCapacityRatio() const
{
    return storagePercentage(m_player->getCredits(), static_cast<int>(m_player->getMaxCredits()));
}

int PlayerAIBlackboard::randomNumberBelow(int number) const
{
    return RNG::rnd(number);
}

}
