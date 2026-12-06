/**
 * @file cReinforcements.cpp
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

#include "gameobjects/map/cMap.h"
#include "cReinforcements.h"
#include "gameobjects/units/cUnits.h"
#include "gameobjects/structures/cAbstractStructure.h"
#include "utils/common.h"
#include "utils/Log.h"
#include "gameobjects/players/cPlayer.h"
#include "gameobjects/players/cPlayers.h"
#include "utils/RNG.hpp"
#include "utils/d2tm_math.h"
#include "context/cGameObjectContext.h"
#include "context/cInfoContext.h"
#include "context/GameContext.hpp"
#include "game/cEventEmitter.h"
#include "include/sGameServices.h"
#include <algorithm>
#include <format>
#include "gameobjects/units/UnitTypeID.hpp"


/// Reinforcement class
cReinforcement::cReinforcement(int delayInSeconds, unitTypeID unitType, int playerId, int targetCell, bool repeat) :
    m_delayInSeconds(delayInSeconds),
    m_unitType(unitType),
    m_playerId(playerId),
    m_cell(targetCell),
    m_repeat(repeat),
    m_removeMe(false),
    m_originalDelay(delayInSeconds)
{

}

cReinforcement::cReinforcement() :
    m_delayInSeconds(-1),
    m_unitType(unitTypeID::INVALID),
    m_playerId(-1),
    m_cell(-1),
    m_removeMe(false)
{
    // default constructor creates invalid reinforcement
}

void cReinforcement::substractSecondIfApplicable()
{
    if (m_delayInSeconds > -1) {
        m_delayInSeconds--;
    }
}

bool cReinforcement::isValid() const
{
    return m_cell > 0;
}

bool cReinforcement::canBeRemoved() const
{
    return m_removeMe;
}

void cReinforcement::repeatOrMarkForDeletion()
{
    if (m_repeat) {
        m_delayInSeconds = m_originalDelay;
    }
    else {
        m_removeMe = true;
    }
}

bool cReinforcement::isReady() const
{
    return m_delayInSeconds < 0;
}

void cReinforcement::execute(cGameObjectContext* objects, cInfoContext* infos, cEventEmitter* eventEmitter) const
{
    int focusCell = objects->getPlayer(m_playerId)->getFocusCell();
    REINFORCE(objects, infos, eventEmitter, m_playerId, m_unitType, m_cell, focusCell, true);
}

/// Reinforcements container class


cReinforcements::cReinforcements()
{
    init();
}

void cReinforcements::init()
{
    reinforcements.clear();
}

void cReinforcements::serviceInit(sGameServices* services)
{
    m_objects = services->objects;
    m_infos = services->info;
    m_eventEmitter = services->eventEmitter;
}

void cReinforcements::addReinforcement(int playerId, unitTypeID unitType, int targetCell, int delayInSeconds, bool repeat)
{
    Logger::info(COMP_UNITS, "cReinforcements", "Add reinforcement: PlayerId = {}, DelayInSeconds {}, UnitType = {}, Repeat = {}", playerId, delayInSeconds, unitType, repeat);

    cReinforcement reinforcement(delayInSeconds, unitType, playerId, targetCell, repeat);
    reinforcements.push_back(reinforcement);
}

void cReinforcements::substractSecondFromValidReinforcements()
{
    for (auto &reinforcement : reinforcements) {
        reinforcement.substractSecondIfApplicable();
    }
}

void cReinforcements::thinkSlow()
{
    substractSecondFromValidReinforcements();
    for (auto &reinforcement : reinforcements) {
        if (reinforcement.isReady()) {
            reinforcement.repeatOrMarkForDeletion();
            REINFORCE(m_objects, m_infos, m_eventEmitter, reinforcement);
        }
    }

    // delete invalid reinforcements
    reinforcements.erase(
        std::remove_if(
            reinforcements.begin(),
            reinforcements.end(),
    [](cReinforcement r) {
        return r.canBeRemoved();
    }),
    reinforcements.end()
    );
}

/**
 * Reinforce:
 * Assumes this is a 'real' reinforcement. (ie triggered by map)
 * create a new unit by sending it.
 *
 * @param objects game object context
 * @param iPlr player index
 * @param iTpe unit type
 * @param iCll location where to bring it
 * @param iStart where to start from

 */
void REINFORCE(cGameObjectContext* objects, cInfoContext* infos, cEventEmitter* eventEmitter, int iPlr, unitTypeID iTpe, int iCll, int iStart)
{
    REINFORCE(objects, infos, eventEmitter, iPlr, iTpe, iCll, iStart, true);
}

/**
 * Same as above REINFORCE function, but takes sReinforcement. if iCell is < 0 then it will do nothing.
 */
void REINFORCE(cGameObjectContext* objects, cInfoContext* infos, cEventEmitter* eventEmitter, const cReinforcement &reinforcement)
{
    if (!reinforcement.isValid()) return; // bail, invalid reinforcement given
    reinforcement.execute(objects, infos, eventEmitter);
}

/**
 * Spawns a carryAll at the map border close to iStart (or iCll when iStart < 0), facing iCll.
 * Returns nullptr when no carryAll could be created.
 */
static cUnit *spawnCarryAllAtBorder(cGameObjectContext* objects, cInfoContext* infos, cEventEmitter* eventEmitter, int iPlr, int iCll, int iStart, bool isReinforcement)
{
    if (iStart < 0)
        iStart = iCll;

    int iStartCell = iFindCloseBorderCell(iStart, objects);

    if (iStartCell < 0) {
        iStart += RNG::rnd(64);
        if (iStart >= objects->getMap()->getMaxCells())
            iStart -= 64;

        iStartCell = iFindCloseBorderCell(iStart, objects);
    }

    if (iStartCell < 0) {
        Logger::error(COMP_UNITS, "cReinforcements", "Could not figure a startcell");
        return nullptr;
    }

    // STEP 2: create carryall
    int iUnit = cUnits::unitCreate(objects, infos, eventEmitter, iStartCell, unitTypeID::CARRYALL, iPlr, true, isReinforcement, 1.0f, true);
    if (iUnit < 0) {
        // cannot create carry-all!
        Logger::error(COMP_UNITS, "cReinforcements", "Cannot create CARRYALL unit");
        return nullptr;
    }

    // STEP 3: face the carryall towards its target
    int iCellX = objects->getMapGeometry()->getCellX(iStartCell);
    int iCellY = objects->getMapGeometry()->getCellY(iStartCell);
    int cx = objects->getMapGeometry()->getCellX(iCll);
    int cy = objects->getMapGeometry()->getCellY(iCll);

    int d = fDegrees(iCellX, iCellY, cx, cy);
    Facing f = facingFromInt(faceAngle(d)); // get the angle

    cUnit *carryall = objects->getUnit(iUnit);
    carryall->rendering.iBodyShouldFace = f;
    carryall->rendering.iBodyFacing = f;
    carryall->rendering.iHeadShouldFace = f;
    carryall->rendering.iHeadFacing = f;
    return carryall;
}

/**
 * Spawns a carryAll that brings a unit (part of a reinforcement) to the map.
 */
void REINFORCE(cGameObjectContext* objects, cInfoContext* infos, cEventEmitter* eventEmitter, int iPlr, unitTypeID iTpe, int iCll, int iStart, bool isReinforcement)
{
    // handle invalid arguments
    if (iPlr < 0 || iTpe == unitTypeID::INVALID)
        return;

    if (objects->getMapGeometry()->isValidCell(iCll) == false)
        return;

    cUnit *carryall = spawnCarryAllAtBorder(objects, infos, eventEmitter, iPlr, iCll, iStart, isReinforcement);
    if (!carryall) return;

    Logger::info(COMP_UNITS, "cReinforcements", "REINFORCE: Bringing unit type {} for player {}. Starting from cell {}, going to cell {}", iTpe, iPlr, carryall->getCell(), iCll);
    carryall->loadNewUnit(iTpe);
    carryall->giveOrders({n_Drop{.cell = iCll}, n_LeaveMap{}});
}

void rescueUnitWithCarryAll(cGameObjectContext* objects, cInfoContext* infos, cEventEmitter* eventEmitter, int unitId, int dropCell)
{
    cUnit *unit = objects->getUnit(unitId);
    cUnit *carryall = spawnCarryAllAtBorder(objects, infos, eventEmitter, unit->iPlayer, unit->getCell(), -1, true);
    if (!carryall) return;

    Logger::info(COMP_UNITS, "cReinforcements", "Rescue: carryall {} brings boxed in unit {} of player {} from cell {} to cell {}", carryall->iID, unitId, unit->iPlayer, unit->getCell(), dropCell);
    carryall->giveOrders({n_Pickup{.unitId = unitId}, n_Drop{.cell = dropCell}, n_LeaveMap{}});
}

void deliverNewUnitNearStructure(cGameObjectContext* objects, cInfoContext* infos, cEventEmitter* eventEmitter, cAbstractStructure *structure, unitTypeID unitType, bool isReinforcement)
{
    // set the unit down on a free cell near the structure, never at the rally point itself (else walling in a
    // factory would airlift its units anywhere); the unit drives to the rally point by itself
    int dropCell = cUnit::findFreeCellToSetDown(objects->getMap(), *objects->getMapGeometry(), structure->getCell(), unitType, infos->getUnitInfo(unitType).infantry);
    if (dropCell < 0) {
        dropCell = structure->getCell(); // the carry-all looks for a nearby drop cell itself
    }

    cUnit *carryall = spawnCarryAllAtBorder(objects, infos, eventEmitter, structure->getPlayer()->getId(), dropCell, -1, isReinforcement);
    if (!carryall) return;

    Logger::info(COMP_UNITS, "cReinforcements", "Bringing unit type {} of boxed in structure {} to cell {}, then to rally point {}", unitType, structure->getStructureId(), dropCell, structure->getRallyPoint());
    carryall->loadNewUnit(unitType);
    carryall->giveOrders({n_Drop{.cell = dropCell, .unitMoveToCell = structure->getRallyPoint()}, n_LeaveMap{}});
}
