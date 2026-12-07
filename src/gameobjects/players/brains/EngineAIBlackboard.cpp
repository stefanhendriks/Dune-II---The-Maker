/**
 * @file EngineAIBlackboard.cpp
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

#include "EngineAIBlackboard.hpp"

#include "context/cGameObjectContext.h"
#include "gameobjects/map/cMap.h"
#include "gameobjects/players/cPlayer.h"
#include "gameobjects/units/cUnit.h"
#include "gameobjects/units/UnitTypeID.hpp"
#include "gameobjects/map/MapGeometry.hpp"
#include "utils/RNG.hpp"

#include <utility>

namespace brains {

EngineAIBlackboard::EngineAIBlackboard(cPlayer *player, cGameObjectContext *objects) :
    m_player(player),
    m_objects(objects)
{
}

std::vector<UnitId> EngineAIBlackboard::mySandworms() const
{
    std::vector<UnitId> worms;
    for (int id : m_player->getAllMyUnitsForType(unitTypeID::SANDWORM)) {
        worms.push_back(UnitId{id});
    }
    return worms;
}

bool EngineAIBlackboard::isIdle(UnitId unit) const
{
    return m_objects->getUnit(std::to_underlying(unit))->isIdle();
}

bool EngineAIBlackboard::isWaiting(UnitId unit) const
{
    return m_objects->getUnit(std::to_underlying(unit))->isWaiting();
}

std::optional<CellId> EngineAIBlackboard::randomSandwormCell() const
{
    const int cell = m_objects->getMap()->findRandomCellToMoveToForSandworm();
    if (cell < 0) return std::nullopt;
    return CellId{cell};
}

bool EngineAIBlackboard::hasFewerSandwormsThanDesired() const
{
    return m_player->getAmountOfUnitsForType(unitTypeID::SANDWORM) < m_objects->getMap()->getDesiredAmountOfWorms();
}

std::optional<CellId> EngineAIBlackboard::randomSandwormSpawnCell() const
{
    constexpr int MAX_TRIES = 10;
    for (int tries = 0; tries < MAX_TRIES; tries++) {
        const int cell = m_objects->getMapGeometry()->getRandomCellWithinMapWithSafeDistanceFromBorder(2);
        if (m_objects->getMap()->isCellPassableForWorm(cell)) return CellId{cell};
    }
    return std::nullopt;
}

int EngineAIBlackboard::randomNumberBelow(int number) const
{
    return RNG::rnd(number);
}

}
