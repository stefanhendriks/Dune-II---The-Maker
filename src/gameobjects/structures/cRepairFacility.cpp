/**
 * @file cRepairFacility.cpp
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

#include "cRepairFacility.h"

#include "definitions.h"
#include "gameobjects/structures/StructureID.hpp"
#include "gameobjects/units/cUnit.h"
#include "gameobjects/players/cPlayer.h"
#include "context/cGameObjectContext.h"
#include "include/sGameEvent.h"

cRepairFacility::cRepairFacility()
    : TIMER_repairunit(0)
    , animDir(ANIM_NONE)
{
}

structureID cRepairFacility::getType() const
{
    return structureID::REPAIR;
}

void cRepairFacility::thinkFast()
{

    // Repair unit here (if any)
    if (hasUnitWithin()) {
        think_repairUnit();
    }

    // think like base class
    cAbstractStructure::thinkFast();

}

void cRepairFacility::think_repairUnit()  // must repair...
{
    int iUnitID = getUnitIdWithin();
    cUnit *unitToRepair = m_objects->getUnit(iUnitID);
//    int maxHpForUnitType = game.m_infoContext->getUnitInfo(unitToRepair->iType).hp;

    if (unitToRepair->isDamaged()) {
        TIMER_repairunit++;

        // TODO: move to structure info? (or unit info?)
        int REPAIR_SPEED = 15;

        if (TIMER_repairunit < REPAIR_SPEED) return;

        TIMER_repairunit = 0;

        cPlayer *pPlayer = getPlayer();
        int REPAIR_COST_PER_TICK = 1;

        if (pPlayer->hasEnoughCreditsFor(REPAIR_COST_PER_TICK)) {
            // TODO: Move repair rate per tick (how much hp per tick will be increased?) into unit info?
            int REPAIR_RATE_HP_PER_TICK = 3; // ie, unit with 300 HP, costs 100 to repair

            unitToRepair->repair(REPAIR_RATE_HP_PER_TICK);

            // TODO: Move to unit info
            // Cost per tick to repair unit for REPAIR_RATE_HP_PER_TICK amount
            pPlayer->substractCredits(REPAIR_COST_PER_TICK);
        }

        return;
    }

    unitToRepair->setMaxHitPoints();

    // dump unit, get rid of it
    unitLeavesStructure();

    // show door open/close thing
    setAnimating(true);
}

void cRepairFacility::think_animation()
{
    cAbstractStructure::think_animation();
    cAbstractStructure::think_flag_new();
    think_animation_unitDeploy();
}

void cRepairFacility::think_animation_unitDeploy()
{
    // when animating was stopped halfway, still close the door (see startAnimating)
    if (!isAnimating() && animDir != eAnimationDirection::ANIM_CLOSE) return;
    TIMER_flag++;
    int waitLimit = animDir == eAnimationDirection::ANIM_SPAWN_UNIT ? 120 : 30;
    if (TIMER_flag > waitLimit) {

        switch (animDir) {
            case eAnimationDirection::ANIM_OPEN:
                iFrame++;
                if (iFrame > 6) {
                    animDir = eAnimationDirection::ANIM_SPAWN_UNIT;
                }
                break;
            case eAnimationDirection::ANIM_SPAWN_UNIT:
                animDir = eAnimationDirection::ANIM_CLOSE; // and close again
                break;
            case eAnimationDirection::ANIM_CLOSE:
                if (iFrame > 0) {
                    iFrame--;
                }
                if (iFrame < 1) {
                    // no longer animating
                    animDir = eAnimationDirection::ANIM_NONE;
                    setAnimating(false);
                }
                break;
            default:
                break;
        }

        TIMER_flag = 0;
    }

}

void cRepairFacility::think_guard()
{

}

void cRepairFacility::startAnimating()
{
    if (isAnimating()) {
        animDir = eAnimationDirection::ANIM_OPEN;
        return;
    }

    // stopped animating (ie a unit heads towards us) while the door is (half) open: close it instead of freezing
    animDir = iFrame > 0 ? eAnimationDirection::ANIM_CLOSE : eAnimationDirection::ANIM_NONE;
}

void cRepairFacility::onNotifyGameEvent(const s_GameEvent &event)
{
    if (event.eventType == GAME_EVENT_DEPLOY_UNIT) {
        ejectUnit();
    }
}

void cRepairFacility::ejectUnit()
{
    if (!hasUnitWithin()) return;

    // dump unit, get rid of it
    unitLeavesStructure();

    // show door open/close thing
    setAnimating(true);
}

/*  STRUCTURE SPECIFIC FUNCTIONS  */
