/**
 * @file SandwormAIBlackboard.cpp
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

#include "SandwormAIBlackboard.hpp"

#include "context/cGameObjectContext.h"
#include "gameobjects/map/cMap.h"
#include "gameobjects/players/cPlayer.h"
#include "gameobjects/units/cUnit.h"
#include "gameobjects/units/UnitTypeID.hpp"
#include "gameobjects/map/MapGeometry.hpp"
#include "utils/RNG.hpp"

#include <utility>

namespace brains {

SandwormAIBlackboard::SandwormAIBlackboard(cPlayer *player, cGameObjectContext *objects) :
    m_player(player),
    m_objects(objects)
{
}

std::vector<UnitId> SandwormAIBlackboard::mySandworms() const
{
    std::vector<UnitId> worms;
    for (int id : m_player->getAllMyUnitsForType(unitTypeID::SANDWORM)) {
        worms.push_back(UnitId{id});
    }
    return worms;
}

bool SandwormAIBlackboard::isIdle(UnitId unit) const
{
    return m_objects->getUnit(std::to_underlying(unit))->isIdle();
}

bool SandwormAIBlackboard::isWaiting(UnitId unit) const
{
    return m_objects->getUnit(std::to_underlying(unit))->isWaiting();
}

std::optional<CellId> SandwormAIBlackboard::randomSandwormCell() const
{
    const int cell = m_objects->getMap()->findRandomCellToMoveToForSandworm();
    if (cell < 0) return std::nullopt;
    return CellId{cell};
}

bool SandwormAIBlackboard::isReadyToHunt(UnitId worm) const
{
    cUnit *unit = m_objects->getUnit(std::to_underlying(worm));
    return unit->isReadyToHunt() && unit->isIdle() && !unit->isWaiting() && !unit->isHidden();
}

std::optional<UnitId> SandwormAIBlackboard::nearestPreyWithin(UnitId worm, int cells) const
{
    const int wormId = std::to_underlying(worm);
    cUnit *unit = m_objects->getUnit(wormId);

    std::optional<UnitId> nearest;
    int nearestDistance = 9999;
    for (int i = 0; i < m_objects->getUnitsSize(); i++) {
        cUnit *prey = m_objects->getUnit(i);
        if (i == wormId) continue;
        if (!prey->isValid()) continue;
        if (prey->getPlayer()->isSameTeamAs(unit->getPlayer())) continue;
        if (prey->isAirbornUnit()) continue;
        if (prey->isSandworm()) continue; // don't eat other worms
        if (prey->isIgnoredBySandworms()) continue;
        if (!m_objects->getMap()->isCellPassableForWorm(prey->getCell())) continue;

        const double distance = m_objects->getMapGeometry()->distance(unit->getCell(), prey->getCell());
        if (distance <= cells && distance < nearestDistance) {
            nearestDistance = static_cast<int>(distance);
            nearest = UnitId{i};
        }
    }
    return nearest;
}

int SandwormAIBlackboard::sandwormCount() const
{
    return m_player->getAmountOfUnitsForType(unitTypeID::SANDWORM);
}

int SandwormAIBlackboard::desiredSandworms() const
{
    return m_objects->getMap()->getDesiredAmountOfWorms();
}

std::optional<CellId> SandwormAIBlackboard::randomSandwormSpawnCell() const
{
    constexpr int MAX_TRIES = 10;
    for (int tries = 0; tries < MAX_TRIES; tries++) {
        const int cell = m_objects->getMapGeometry()->getRandomCellWithinMapWithSafeDistanceFromBorder(2);
        if (m_objects->getMap()->isCellPassableForWorm(cell)) return CellId{cell};
    }
    return std::nullopt;
}

int SandwormAIBlackboard::randomNumberBelow(int number) const
{
    return RNG::rnd(number);
}

}
