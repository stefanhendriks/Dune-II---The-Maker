/**
 * @file SandwormAICommander.cpp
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

#include "SandwormAICommander.hpp"

#include "context/cGameObjectContext.h"
#include "gameobjects/units/cUnit.h"
#include "gameobjects/units/UnitTypeID.hpp"
#include "include/definitions.h"
#include "game/cEventEmitter.h"
#include "include/sGameEvent.h"
#include "utils/Log.h"

#include <utility>

namespace brains {

SandwormAICommander::SandwormAICommander(cGameObjectContext *objects, cEventEmitter *eventEmitter) :
    m_objects(objects),
    m_eventEmitter(eventEmitter)
{
}

void SandwormAICommander::moveTo(UnitId unit, CellId cell)
{
    m_objects->getUnit(std::to_underlying(unit))->move_to(std::to_underlying(cell));
}

void SandwormAICommander::die(UnitId unit)
{
    m_objects->getUnit(std::to_underlying(unit))->die(false, false);
}

void SandwormAICommander::attack(UnitId unit, UnitId target)
{
    m_objects->getUnit(std::to_underlying(unit))->attackUnit(std::to_underlying(target));
}

void SandwormAICommander::endHunt(UnitId worm)
{
    m_objects->getUnit(std::to_underlying(worm))->endHunt();
}

void SandwormAICommander::createSandworm(CellId cell)
{
    Logger::info(COMP_MAP, "SandwormAICommander::createSandworm", "Spawning sandworm at cell [{}]", std::to_underlying(cell));
    const s_GameEvent event {
        .eventType = eGameEventType::GAME_EVENT_CREATE_UNIT,
        .data = DeployUnitEvent {
            .iCell = std::to_underlying(cell),
            .unitType = unitTypeID::SANDWORM,
            .iPlayer = AI_WORM,
            .bOnStart = true
        }
    };
    m_eventEmitter->emit(event);
}

}
