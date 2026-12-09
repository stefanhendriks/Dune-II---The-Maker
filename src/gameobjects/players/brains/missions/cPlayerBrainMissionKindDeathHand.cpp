/**
 * @file cPlayerBrainMissionKindDeathHand.cpp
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

#include "cPlayerBrainMission.h"
#include "cPlayerBrainMissionKindDeathHand.h"
//#include "gameobjects/particles/cParticles.h"
#include "gameobjects/structures/cStructures.h"
#include "gameobjects/units/cUnits.h"
#include "utils/cStructureUtils.h"
#include "context/cInfoContext.h"
#include "context/cGameObjectContext.h"
#include "include/sGameEvent.h"
#include "game/cEventEmitter.h"
#include "utils/Log.h"
#include "gameobjects/map/cMap.h"
#include "definitions.h"
#include "gameobjects/players/cPlayer.h"
#include "utils/RNG.hpp"
#include "gameobjects/players/brains/sAiParameters.h"
#include <format>
#include "include/cAssert.h"

namespace brains {

cPlayerBrainMissionKindDeathHand::cPlayerBrainMissionKindDeathHand(cPlayer *player, cPlayerBrainMission *mission) :  cPlayerBrainMissionKind(player, mission)
{
    d2tm_assert(player != nullptr);
    d2tm_assert(mission != nullptr);
    target = -1;
    itemToLaunch = nullptr;
    specificEventTypeToGoToSelectTargetState = eGameEventType::GAME_EVENT_SPECIAL_SELECT_TARGET; // ready for launch!
    specificBuildTypeToGoToSelectTargetState = eBuildType::SPECIAL;
    specificBuildIdToGoToSelectTargetState = SPECIAL_DEATHHAND;
    specificPlayerForEventToGoToSelectTargetState = player;
}

cPlayerBrainMissionKindDeathHand::~cPlayerBrainMissionKindDeathHand()
{

}

bool cPlayerBrainMissionKindDeathHand::think_SelectTarget()
{
    // and execute whatever?? (can merge with select target state?)
    for (int i = 0; i < MAX_STRUCTURES; i++) {
        cAbstractStructure *theStructure = player->getObjects()->getStructures()[i];
        if (!theStructure) continue;
        if (!theStructure->isValid()) continue;
        if (theStructure->getPlayer() == player) continue; // skip self
        if (theStructure->getPlayer()->isSameTeamAs(player)) continue; // skip allies
        if (!player->getObjects()->getMap()->isStructureVisible(theStructure, player)) continue; // skip non-visible targets

        // enemy structure
        target = theStructure->getCell();
        if (RNG::rnd(100) < mission->getAiParameters().missions.deathHandPickStructureChance) {
            break; // this way we kind of have randomly another target...
        }
    }

    if (target < 0) {
        // find any unit to attack instead
        for (int i = 0; i < player->getObjects()->getUnitsSize(); i++) {
            cUnit *pUnit = player->getObjects()->getUnit(i);
            if (!pUnit->isValid()) continue;
            if (pUnit->getPlayer() == player) continue; // skip self
            if (pUnit->getPlayer()->isSameTeamAs(player)) continue; // skip allies and self
            if (!player->getObjects()->getMap()->isVisible(pUnit->getCell(), player)) continue; // skip non visible targets
            // enemy unit
            target = pUnit->getCell();
            if (RNG::rnd(100) < mission->getAiParameters().missions.deathHandPickUnitChance) {
                break; // this way we kind of have randomly another target...
            }
        }
    }

    return target > -1;
}

void cPlayerBrainMissionKindDeathHand::think_Execute()
{
    // launch missile by sending event
    const s_GameEvent event {
        .eventType = eGameEventType::GAME_EVENT_SPECIAL_LAUNCH,
        .data = LaunchDeathHandEvent {
            .targetCell = target,
            .itemToLaunch = itemToLaunch,
            .player = player,
            .playerID = player->getId()
        }
    };
    player->getEventEmitter()->emit(event);

    // clear out item
    itemToLaunch = nullptr;

    // clear out target, figure next target later
    target = -1;

    // wait for the next missile to be ready!
    mission->changeState(ePlayerBrainMissionState::PLAYERBRAINMISSION_STATE_PREPARE_AWAIT_RESOURCES);
}

void cPlayerBrainMissionKindDeathHand::onNotifyGameEvent(const s_GameEvent &event)
{
    cPlayerBrainMissionKind::onNotifyGameEvent(event);

    log(std::format("cPlayerBrainMissionKindDeathHand::onNotifyGameEvent() -> {}", event.toString(event.eventType)).c_str());

    if (event.eventType == eGameEventType::GAME_EVENT_LIST_ITEM_CANCELLED) {
        if (const auto *buildingEvent = std::get_if<BuildingEvent>(&event.data)) {
            onBuildItemCancelled(*buildingEvent);
        } else {
            Logger::warn(COMP_AI, "cPlayerBrainMissionKindDeathHand::onNotifyGameEvent", "GAME_EVENT_LIST_ITEM_CANCELLED did not carry a BuildingEvent");
        }
    }
}

std::unique_ptr<cPlayerBrainMissionKind> cPlayerBrainMissionKindDeathHand::clone(cPlayer *player, cPlayerBrainMission *mission)
{
    auto copy = std::make_unique<cPlayerBrainMissionKindDeathHand>(player, mission);
    copy->target = target;
    copy->itemToLaunch = itemToLaunch;
    copy->specificEventTypeToGoToSelectTargetState = specificEventTypeToGoToSelectTargetState;
    copy->specificPlayerForEventToGoToSelectTargetState = specificPlayerForEventToGoToSelectTargetState;
    copy->specificBuildTypeToGoToSelectTargetState = specificBuildTypeToGoToSelectTargetState;
    copy->specificBuildIdToGoToSelectTargetState = specificBuildIdToGoToSelectTargetState;
    return copy;
}

void cPlayerBrainMissionKindDeathHand::onBuildItemCancelled(const BuildingEvent &event)
{
    if (event.player == player) {
        // looks like the thing we had stored is being cancelled, so forget about it
        // this is usually done by a human player interfering (ie, when debugging)
        if (event.buildingListItem == itemToLaunch) {
            itemToLaunch = nullptr;
            mission->changeState(ePlayerBrainMissionState::PLAYERBRAINMISSION_STATE_PREPARE_AWAIT_RESOURCES);
        }
    }
}

void cPlayerBrainMissionKindDeathHand::onNotify_SpecificStateSwitch(const BuildingEvent &event)
{
    // here we know it is the specific thing we are interested in (hence the "SpecificStateSwitch" name)
    if (event.player == player) {
        // it has a buildingListItem, so it is for us to command (launch!)
        if (event.buildingListItem) {
            itemToLaunch = event.buildingListItem;
        }
        else {
            d2tm_assert(false && "Expected to have a buildingListItem");
        }
    }
}

}