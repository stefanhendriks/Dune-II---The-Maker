/**
 * @file cPlayerBrainMission.cpp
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

// these are kinds of missions we can execute (has more elaborate logic here)
#include "cPlayerBrainMissionKindAttack.h"
#include "cPlayerBrainMissionKindExplore.h"
#include "cPlayerBrainMissionKindDeathHand.h"
#include "cPlayerBrainMissionKindSaboteur.h"
#include "cPlayerBrainMissionKindFremen.h"
#include "gameobjects/units/cUnits.h"
#include "sidebar/cSideBar.h"
#include "gameobjects/map/cMap.h"
#include "context/cInfoContext.h"
#include "context/cGameObjectContext.h"
#include "gameobjects/players/cPlayer.h"
#include "utils/common.h"
#include <format>
#include "include/cAssert.h"
#include "gameobjects/cSpecialInfos.h"
#include "gameobjects/players/brains/cPlayerBrainData.h"
#include "include/sGameEvent.h"
#include <algorithm>

namespace brains {

cPlayerBrainMission::cPlayerBrainMission(cPlayer *player, const ePlayerBrainMissionKind &kind,
        cPlayerBrain *brain, std::vector<s_groupKind> group,
        int initialDelay, int uniqueId)
    : TIMER_delay(initialDelay)
    , TIMER_awaitingGatheringResoures(-1)
    , uniqueIdentifier(uniqueId)
    , player(player)
    , kind(kind)
    , missionKind(nullptr)
    , brain(brain)
    , state(ePlayerBrainMissionState::PLAYERBRAINMISSION_STATE_INITIAL_DELAY)
    , specialEventMakesStateSwitchToSelectTarget(false)
    , missionWithUnits(true) // by default, the missions are executed with units
    , units()
    , group(group)
{
    d2tm_assert(player != nullptr);
    d2tm_assert(brain != nullptr);
    switch (kind) {
        case PLAYERBRAINMISSION_KIND_ATTACK:
            missionKind = std::make_unique<cPlayerBrainMissionKindAttack>(player, this);
            break;
        case PLAYERBRAINMISSION_KIND_SUPERWEAPON_SABOTEUR:
            missionKind = std::make_unique<cPlayerBrainMissionKindSaboteur>(player, this);
            specialEventMakesStateSwitchToSelectTarget = true;
            missionWithUnits = false; // saboteur is like fremen
            break;
        case PLAYERBRAINMISSION_KIND_SUPERWEAPON_DEATHHAND:
            missionKind = std::make_unique<cPlayerBrainMissionKindDeathHand>(player, this);
            specialEventMakesStateSwitchToSelectTarget = true;
            missionWithUnits = false; // this is a non-unit mission
            break;
        case PLAYERBRAINMISSION_KIND_SUPERWEAPON_FREMEN:
            missionKind = std::make_unique<cPlayerBrainMissionKindFremen>(player, this);
            specialEventMakesStateSwitchToSelectTarget = true;
            missionWithUnits = false; // this is a non-unit mission , Fremen units are not our own
            break;
        case PLAYERBRAINMISSION_KIND_DEFEND:
            //TODO: Defend mission...
//                missionKind = new cPlayerBrainMissionKindAttack(player, this);
            break;
        case PLAYERBRAINMISSION_KIND_EXPLORE:
            missionKind = std::make_unique<cPlayerBrainMissionKindExplore>(player, this);
            break;
        case PLAYERBRAINMISSION_IMPROVE_ECONOMY:
        case PLAYERBRAINMISSION_KIND_FIND_SPICE:
        case PLAYERBRAINMISSION_KIND_AIRSTRIKE:
        case PLAYERBRAINMISSION_KIND_HARASS:
            // TODO
            break;
    }

    log(std::format("Constructing cPlayerBrainMission of type {}", ePlayerBrainMissionKindString(kind)).c_str());

    log("Items to produce for mission:");
    for (auto &item : group) {
        log(std::format("Item buildType [{}], type/buildId[{}={}], amount required [{}]",
                        eBuildTypeString(item.buildType), item.type, toStringBuildTypeSpecificType(item.buildType, std::to_underlying(item.type), player->getInfos()), item.required).c_str());
        d2tm_assert(item.type != unitTypeID::INVALID && "type must be set!");
    }
}

cPlayerBrainMission::~cPlayerBrainMission()
{
    player = nullptr;
    brain = nullptr;
}

/**
 * Called every 5 ms.
 */
void cPlayerBrainMission::thinkFast()
{
    switch (state) {
        case ePlayerBrainMissionState::PLAYERBRAINMISSION_STATE_INITIAL_DELAY:
            thinkState_InitialDelay();
            break;
        case ePlayerBrainMissionState::PLAYERBRAINMISSION_STATE_PREPARE_GATHER_RESOURCES:
            thinkState_PrepareGatherResources();
            break;
        case ePlayerBrainMissionState::PLAYERBRAINMISSION_STATE_PREPARE_AWAIT_RESOURCES:
            thinkState_PrepareAwaitResources();
            break;
        case ePlayerBrainMissionState::PLAYERBRAINMISSION_STATE_SELECT_TARGET:
            thinkState_SelectTarget();
            break;
        case ePlayerBrainMissionState::PLAYERBRAINMISSION_STATE_EXECUTE:
            thinkState_Execute();
            break;
        case ePlayerBrainMissionState::PLAYERBRAINMISSION_STATE_ENDED:
            // do nothing
            break;
    }
}

void cPlayerBrainMission::onNotifyGameEvent(const s_GameEvent &event)
{
    log(std::format("cPlayerBrainMission::onNotifyGameEvent() -> {}", event.toString(event.eventType)).c_str());

    if (const auto *commonEvent = std::get_if<CommonEvent>(&event.data)) {
        switch(event.eventType) {
            case GAME_EVENT_CANNOT_BUILD:
                onEventCannotBuild(*commonEvent);
                break;
            case GAME_EVENT_CANNOT_CREATE_PATH:
                onEventCannotCreatePath(*commonEvent);
                break;
            case GAME_EVENT_CREATED:
                onEventCreated(*commonEvent);
                break;
            case GAME_EVENT_DESTROYED:
                onEventDestroyed(*commonEvent);
                break;
            case GAME_EVENT_DEVIATED:
                onEventDeviated(*commonEvent);
                break;
            default:
                break;
        }
    }

    if (missionKind) {
        missionKind->onNotifyGameEvent(event);
    }
}

void cPlayerBrainMission::onEventDeviated(const CommonEvent &event)
{
    if (event.entityType == UNIT) {
        cUnit *entityUnit = player->getObjects()->getUnit(event.entityID);
        if (entityUnit->getPlayer() != player) {
            // not our unit, if it was in our units list, remove it.
            removeUnitIdFromListIfPresent(event.entityID);
        }
    }
}

void cPlayerBrainMission::onEventDestroyed(const CommonEvent &event)
{
    if (event.entityType == UNIT) {
        if (event.player == player) {
            removeUnitIdFromListIfPresent(event.entityID);

            // it is an event about my own stuff
            if (state == PLAYERBRAINMISSION_STATE_PREPARE_AWAIT_RESOURCES || state == PLAYERBRAINMISSION_STATE_PREPARE_GATHER_RESOURCES) {
                auto position = std::find(units.begin(), units.end(), event.entityID);
                if (position != units.end()) {
                    // found unit in our list, so a unit we produced before and assigned to our
                    // team got destroyed!

                    // update bookkeeping that we have to produce it again
                    for (auto &unitIWant : group) {
                        if (unitIWant.type == toUnitTypeID(event.entitySpecificType)) {
                            // in case we have multiple entries with same type we check if > 0
                            if (unitIWant.produced > 0) {
                                unitIWant.produced--; // decrease produced amount
                                break;
                            }
                        }
                    }
                }

                changeState(PLAYERBRAINMISSION_STATE_PREPARE_GATHER_RESOURCES);
            }
        }
    }
}

void cPlayerBrainMission::onEventCreated(const CommonEvent &event)
{
    // since we are assembling resources, listen to these events.
    if (event.player == player) {
        // it is an event about my own stuff
        if (state == PLAYERBRAINMISSION_STATE_PREPARE_AWAIT_RESOURCES ||
                state == PLAYERBRAINMISSION_STATE_PREPARE_GATHER_RESOURCES) {
            // unit got created, not reinforced
            if (event.entityType == UNIT && !event.isReinforce) {
                cUnit *entityUnit = player->getObjects()->getUnit(event.entityID);

                // this unit has not been assigned to a mission yet
                if (!entityUnit->isAssignedAnyMission()) {
                    // update bookkeeping that we have produced something
                    for (auto &thingIWant : group) {
                        // straightforward type match
                        if (thingIWant.type == toUnitTypeID(event.entitySpecificType)) {
                            // in case we have multiple entries with same type we check for produced vs required
                            if (thingIWant.produced < thingIWant.required) {
                                // assign this unit to my team and my mission
                                units.push_back(entityUnit->iID);
                                entityUnit->assignMission(uniqueIdentifier);

                                thingIWant.produced++; // increase produced amount
                                break;
                            }
                        }
                        else if (thingIWant.buildType == eBuildType::SPECIAL) {
                            // or a special kind of thing I ordered should produce a unit
                            if (player->getInfos()->getSpecialInfo(std::to_underlying(thingIWant.type)).providesType == eBuildType::UNIT) {
                                // it provides a unit AND the kind of unit it provides matches that what
                                // has been created... then we *also* are interested.
                                if (player->getInfos()->getSpecialInfo(std::to_underlying(thingIWant.type)).providesTypeId == event.entitySpecificType) {
                                    // in case we have multiple entries with same type we check for produced vs required

                                    // do not look at produced property, because we should have only ONE SPECIAL KIND
                                    // of mission anyway. (ie one FREMEN or one SABOTEUR producing, etc)
                                    // meaning we assign any unit that derived from this to our group.

                                    // assign this unit to my team and my mission
                                    units.push_back(entityUnit->iID);
                                    entityUnit->assignMission(uniqueIdentifier);

                                    thingIWant.produced++; // increase produced amount
                                    break;
                                }
                            }
                        }

                    }

                    changeState(PLAYERBRAINMISSION_STATE_PREPARE_GATHER_RESOURCES);
                }
            }
        }
    }
}

/**
 * Scans our 'units' list for the unitIdToRemove, if present, remove it.
 * @param unitIdToRemove
 */
void cPlayerBrainMission::removeUnitIdFromListIfPresent(int unitIdToRemove)
{
    auto position = std::find(units.begin(), units.end(), unitIdToRemove);
    if (position != units.end()) {
        // found unit in our list, so someone of ours got destroyed!
        log(std::format("removeUnitIdFromListIfPresent [{}] has removed unit from the list!", unitIdToRemove).c_str());
        units.erase(position);
        player->getObjects()->getUnit(unitIdToRemove)->unAssignMission();
        log("These units are still available:");
        logUnits();
    }
}

void cPlayerBrainMission::releaseUnit(int unitId)
{
    removeUnitIdFromListIfPresent(unitId);
}

void cPlayerBrainMission::thinkState_InitialDelay()
{
    log(std::format("thinkState_InitialDelay(), delay = {}", TIMER_delay).c_str());
    if (TIMER_delay > 0) {
        TIMER_delay--;
    }

    if (TIMER_delay < 1) {
        changeState(ePlayerBrainMissionState::PLAYERBRAINMISSION_STATE_PREPARE_GATHER_RESOURCES);
    }

}

void cPlayerBrainMission::thinkState_PrepareGatherResources()
{
    log("thinkState_PrepareGatherResources()");

    log("thinkState_PrepareGatherResources() : this is the army I have so far...");
    logUnits();

    const std::vector<int> &allMyUnits = player->getAllMyUnits();

    // assumes group contains units, just create build orders from the desired group of units...?
    for (auto &thingIWant : group) {
        d2tm_assert(thingIWant.type != unitTypeID::INVALID && "cPlayerBrainMission - expected to have a type!");
        if (thingIWant.produced < thingIWant.required) {
            if (thingIWant.ordered <= thingIWant.produced) { // order one at a time only

                if (thingIWant.buildType == eBuildType::UNIT) {
                    for (auto &unitId : allMyUnits) {
                        cUnit *pUnit = player->getObjects()->getUnit(unitId);
                        if (!pUnit->isValid()) continue;
                        if (pUnit->getType() != thingIWant.type) continue;
                        if (!pUnit->isIdle()) continue;
                        if (pUnit->isUnableToMove()) continue; // don't assign units with missions that can't move
                        if (pUnit->isAssignedAnyMission()) continue; // already assigned to a mission

                        // claim it for this mission!
                        pUnit->assignMission(this->uniqueIdentifier);
                        units.push_back(pUnit->iID);
                        thingIWant.produced++; // update bookkeeping, no need to order it, we already have it
                        log(std::format("Found idle unit [{}] to assign to mission [{}]", unitId, this->uniqueIdentifier).c_str());

                        if (thingIWant.produced == thingIWant.required) break; // stop searching, we have everything
                    }

                    if (thingIWant.produced == thingIWant.required) {
                        // we could assemble all of them with idle units, so skip
                        continue; // notice, we continue in the 'group' for loop here!
                    }
                }
                else if (thingIWant.buildType == eBuildType::SPECIAL) {
                    if (player->isSpecialAwaitingPlacement()) {
                        thingIWant.produced = thingIWant.required;
                        continue;
                    }
                }

                // else, we order stuff, if we didn't already?
                while (thingIWant.ordered < thingIWant.required) {
                    brain->addBuildOrder(s_buildOrder{
                        .buildType = thingIWant.buildType,
                        .priority = 0,
                        .buildId = std::to_underlying(thingIWant.type),
                        .placeAt = -1,
                        .state = buildOrder::eBuildOrderState::PROCESSME,
                    });
//                        // amount of 'think' iterations to wait before we bail the mission
//                        // brains 'normal thinking' is 100ms every tick. The missions have much faster thinking (5ms).
//                        // hence, we should compensate for that to give the AI brain some time to deal with any changes
//                        // Especially because the brains use resttime, it reduces the speed at which the AI brains operate.
//                        // ie, this means, a mission runs 20x faster (5ms vs 100ms) + waits atleast a second (10*100ms), so
//                        // in order to give the brain enough time the additional ticks to add would be:
//                        // 1 brain tick = 20 mission ticks
//                        // 1 second of brain ticks (10/RestTime ticks) = 200 mission ticks
//                        int seconds = 2; // additional second to give brain some more time to determine what to do.
//                        int oneSecondInBrainTicks = cPlayerBrain::RestTime * 20;
//                        int additionalTicksToWaitForBrainThinking = oneSecondInBrainTicks * seconds;
//                        int timeToWait = cBuildingListItem::getTotalBuildTimeInTicks(thingIWant.buildType, thingIWant.type) + additionalTicksToWaitForBrainThinking; // plus extra ticks, for the AI brain thinking
//                        TIMER_awaitingGatheringResoures += timeToWait;
//                        char msg[255];
//                        sprintf(msg, "Added build order, will wait %d ms to complete build order(s).")

                    // just give it 5 minutes to build this item
                    // this mission thinks at fast rate, but the brain itself is running at a slow think rate.
                    // the normal brain will take some time to process the build orders.
                    // so wait just 5 minutes, that should be more then enough to process + wait for the build
                    // to be completed?
                    cSideBar *pSideBar = player->getSideBar();
                    const int defaultWaitTicks = brain->getAiParameters().missions.buildOrderDefaultWaitTicks;
                    int awaitingResourcesTimeToIncrease = defaultWaitTicks;
                    if (thingIWant.buildType == UNIT) {
                        cBuildingListItem *pItem = pSideBar->getBuildingListItem(player->getInfos()->getUnitInfo(thingIWant.type).listType,
                                                   std::to_underlying(thingIWant.type));

                        if (pItem) {
                            int msToWaitBeforeGivingUp = ((1+static_cast<float>(pItem->getTotalBuildTimeInMs())) * brain->getAiParameters().missions.buildOrderWaitBuildTimeFactor);
                            awaitingResourcesTimeToIncrease = fastThinkMsToTicks(msToWaitBeforeGivingUp);
                        }
                        else {
                            // this should not happen!?
                        }
                    }
                    else if (thingIWant.buildType == STRUCTURE) {
                        cBuildingListItem *pItem = pSideBar->getBuildingListItem(eListType::LIST_CONSTYARD,
                                                   std::to_underlying(thingIWant.type));
                        if (pItem) {
                            int msToWaitBeforeGivingUp = ((1+static_cast<float>(pItem->getTotalBuildTimeInMs())) * brain->getAiParameters().missions.buildOrderWaitBuildTimeFactor);
                            awaitingResourcesTimeToIncrease = fastThinkMsToTicks(msToWaitBeforeGivingUp);
                        }
                        else {
                            // this should not happen!?
                        }
                    }
                    else if (thingIWant.buildType == SPECIAL) {
                        // "sSpecialInfo" are from the "palace" list
                        cBuildingListItem *pItem = pSideBar->getBuildingListItem(eListType::LIST_PALACE,
                                                   std::to_underlying(thingIWant.type));
                        if (pItem) {
                            int msToWaitBeforeGivingUp = ((1+static_cast<float>(pItem->getTotalBuildTimeInMs()) * brain->getAiParameters().missions.buildOrderWaitBuildTimeFactor));
                            awaitingResourcesTimeToIncrease = fastThinkMsToTicks(msToWaitBeforeGivingUp);
                        }
                        else {
                            // this should not happen!?
                        }
                    }

                    // in case we have very low (or no build item was found, so the default wait is still set)
                    if (awaitingResourcesTimeToIncrease <= defaultWaitTicks) {
                        int msForFiveMinutes = brain->getAiParameters().missions.buildOrderFallbackWaitMs;
                        awaitingResourcesTimeToIncrease = fastThinkMsToTicks(msForFiveMinutes);
                    }

                    int msForOneMinute = brain->getAiParameters().missions.buildOrderExtraWaitMs; // for allowing the mission to process build orders
                    awaitingResourcesTimeToIncrease += fastThinkMsToTicks(msForOneMinute);

                    TIMER_awaitingGatheringResoures += awaitingResourcesTimeToIncrease;

                    // remember we placed a build order
                    thingIWant.ordered++;
                }
            }
        }
        else {
            log(std::format("Produced all required [{}] for type {}", thingIWant.produced,
                            toStringBuildTypeSpecificType(thingIWant.buildType, std::to_underlying(thingIWant.type), player->getInfos())).c_str());
        }
    }

    if (!missionWithUnits) {
        if (!player->isSpecialAwaitingPlacement()) {
            changeState(ePlayerBrainMissionState::PLAYERBRAINMISSION_STATE_PREPARE_AWAIT_RESOURCES);
        }
        else {
            // in reality this event already has been sent, but this mission did not exist yet
            cBuildingListItem *item = player->getSpecialAwaitingPlacement();
            const s_GameEvent event {
                .eventType = eGameEventType::GAME_EVENT_SPECIAL_SELECT_TARGET,
                .data = BuildingEvent {
                    .entityType = item->getBuildType(),
                    .player = player,
                    .entitySpecificType = item->getBuildId(),
                    .buildingListItem = item
                }
            };
            missionKind->onNotifyGameEvent(event);
        }
        return; // bail, mission without units will wait for events
    }

    // all other (normal) missions can go to select target state if we acquired all units
    if (producedAllRequiredUnits()) {
        log("thinkState_PrepareGatherResources() : nothing left to build");
        changeState(PLAYERBRAINMISSION_STATE_SELECT_TARGET);
        return;
    }

    // in all other cases, wait for resources
    changeState(ePlayerBrainMissionState::PLAYERBRAINMISSION_STATE_PREPARE_AWAIT_RESOURCES);
}

void cPlayerBrainMission::logUnits()
{
    for (auto &myUnitId : units) {
        cUnit *myUnit = player->getObjects()->getUnit(myUnitId);
        log(std::format("logUnits() : Unit {}, type {} ({})", myUnit->iID, myUnit->iType, myUnit->getUnitInfo().name).c_str());
    }
}

/**
 * Checks if all things this mission requires are produced.
 * @return
 */
bool cPlayerBrainMission::producedAllRequiredUnits()
{
    for (auto &unitIWant : group) {
        if (unitIWant.produced < unitIWant.required) {
            return false;
        }
    }
    return true;
}

void cPlayerBrainMission::thinkState_SelectTarget()
{
    log("thinkState_SelectTarget()");

    if (missionKind) {
        if (missionKind->think_SelectTarget()) {
            changeState(ePlayerBrainMissionState::PLAYERBRAINMISSION_STATE_EXECUTE);
        }
    }
    else {
        changeState(ePlayerBrainMissionState::PLAYERBRAINMISSION_STATE_EXECUTE);
    }
}

void cPlayerBrainMission::thinkState_Execute()
{
    log("thinkState_Execute()");

    if (missionKind) {
        missionKind->think_Execute();
    }

    if (!missionWithUnits) {
        return;
    }

    // From here on out, we assume the mission has units. And thus, it should change state whenever it has no more
    // units.

    if (units.empty()) {
        log("thinkState_Execute() : group of units is destroyed. Setting state to PLAYERBRAINMISSION_STATE_ENDED");

        changeState(PLAYERBRAINMISSION_STATE_ENDED);
        return;
    }

    bool teamIsStillAlive = false;
    for (auto &myUnit : units) {
        cUnit *aUnit = player->getObjects()->getUnit(myUnit);
        if (aUnit->isValid() &&
                aUnit->isAssignedMission(uniqueIdentifier)) { // in case this unit ID was re-spawned...
            teamIsStillAlive = true;
            break;
        }
    }

    if (!teamIsStillAlive) {
        // HACK HACK: somehow missed an event?
        log("thinkState_Execute(): team is no longer valid / alive. Going to PLAYERBRAINMISSION_STATE_ENDED state. (HACK)");
        changeState(PLAYERBRAINMISSION_STATE_ENDED);
        return;
    }
}

void cPlayerBrainMission::thinkState_PrepareAwaitResources()
{
    if (TIMER_awaitingGatheringResoures % 10 == 0) {
        log(std::format("thinkState_PrepareAwaitResources() - TIMER_awaitingGatheringResoures = [{}]", TIMER_awaitingGatheringResoures).c_str());
    }

    if (specialEventMakesStateSwitchToSelectTarget) {
        // keep waiting, because we wait for a specific event to happen
        return;
    }

    // wait for things to be produced...
    if (TIMER_awaitingGatheringResoures > 0) {
        TIMER_awaitingGatheringResoures--;
    }
    else {
        log("Done with waiting for resources.");
        // we're done waiting...
        if (missionWithUnits) {
            if (units.empty()) {
                log("No units attached to mission, setting to ENDED state.");
                // end mission, when we have no units to work with
                changeState(ePlayerBrainMissionState::PLAYERBRAINMISSION_STATE_ENDED);
            }
            else {
                log("Units are attached to mission (see log lines after this), setting to PLAYERBRAINMISSION_STATE_SELECT_TARGET state.");
                logUnits();
                // execute missions with what we have, so just select a target and go!
                changeState(ePlayerBrainMissionState::PLAYERBRAINMISSION_STATE_SELECT_TARGET);
            }
        }
        else {
            // wait for 10 minutes again (arbitrary) - will proceed based on events anyway
            TIMER_awaitingGatheringResoures += fastThinkMsToTicks(brain->getAiParameters().missions.missionWithoutUnitsWaitMs);
        }
    }
}

const s_AiParameters &cPlayerBrainMission::getAiParameters() const
{
    return brain->getAiParameters();
}

bool cPlayerBrainMission::isEnded() const
{
    return state == PLAYERBRAINMISSION_STATE_ENDED;
}

void cPlayerBrainMission::changeState(ePlayerBrainMissionState newState)
{
    log(std::format("changeState() - from {} to {}", ePlayerBrainMissionStateString(state),
                    ePlayerBrainMissionStateString(newState)).c_str());
    state = newState;
}

std::vector<int> &cPlayerBrainMission::getUnits()
{
    return units;
}

cPlayerBrainMission &cPlayerBrainMission::operator=(const cPlayerBrainMission &rhs)
{
    // Guard self assignment
    if (this == &rhs)
        return *this;

    this->player = rhs.player;
    this->state = rhs.state;
    if (rhs.missionKind) {
        this->missionKind = rhs.missionKind->clone(player, this);
    }
    else {
        this->missionKind = nullptr;
    }
    this->uniqueIdentifier = rhs.uniqueIdentifier;
    this->units = rhs.units;
    this->group = rhs.group;
    this->brain = rhs.brain;
    this->kind = rhs.kind;
    this->TIMER_delay = rhs.TIMER_delay;
    this->TIMER_awaitingGatheringResoures = rhs.TIMER_awaitingGatheringResoures;
    this->missionWithUnits = rhs.missionWithUnits;
    this->specialEventMakesStateSwitchToSelectTarget = rhs.specialEventMakesStateSwitchToSelectTarget;

    return *this;
}

cPlayerBrainMission::cPlayerBrainMission(const cPlayerBrainMission &src) :
    TIMER_delay(src.TIMER_delay),
    TIMER_awaitingGatheringResoures(src.TIMER_awaitingGatheringResoures),
    uniqueIdentifier(src.uniqueIdentifier),
    player(src.player),
    kind(src.kind),
    missionKind(nullptr),
    brain(src.brain),
    state(src.state),
    specialEventMakesStateSwitchToSelectTarget(src.specialEventMakesStateSwitchToSelectTarget),
    missionWithUnits(src.missionWithUnits),
    units(src.units),
    group(src.group)
{
    if (src.missionKind) {
        missionKind = src.missionKind->clone(src.player, this);
    }
}

/**
 * returns true, if the mission is no longer in 'gather resources' state(s)
 * @return
 */
bool cPlayerBrainMission::isDoneGatheringResources()
{
    if (kind == PLAYERBRAINMISSION_IMPROVE_ECONOMY ||
            kind == PLAYERBRAINMISSION_KIND_ATTACK ||
            kind == PLAYERBRAINMISSION_KIND_DEFEND ||
            kind == PLAYERBRAINMISSION_KIND_HARASS) {
        return state != ePlayerBrainMissionState::PLAYERBRAINMISSION_STATE_PREPARE_GATHER_RESOURCES &&
               state != ePlayerBrainMissionState::PLAYERBRAINMISSION_STATE_INITIAL_DELAY &&
               state != ePlayerBrainMissionState::PLAYERBRAINMISSION_STATE_PREPARE_AWAIT_RESOURCES;
    }
    // by default a missions is "done"
    return true;
}

void cPlayerBrainMission::log(const char *txt)
{
    player->log(std::format("cPlayerBrainMission [{}, {}, {}] | {}",
                            uniqueIdentifier, ePlayerBrainMissionKindString(kind), ePlayerBrainMissionStateString(state), txt).c_str());
}

void cPlayerBrainMission::onEventCannotBuild(const CommonEvent &event)
{
    // event is for us
    if (event.player != player) {
        return;
    }

    // it is an event about my own stuff
    if (state == PLAYERBRAINMISSION_STATE_PREPARE_AWAIT_RESOURCES || state == PLAYERBRAINMISSION_STATE_PREPARE_GATHER_RESOURCES) {
        if (event.entityType == UNIT) {
            // check if we wanted to build this thing, but it is impossible for now, so discard it.
            for (auto &thingIWant : group) {
                if (thingIWant.type == toUnitTypeID(event.entitySpecificType)) {
                    // set to same value, so we don't want to produce it anymore.
                    thingIWant.produced = thingIWant.required;
                    log(std::format("Cannot build [{}, {}], found a match and removed it from things I want.",
                                    event.entitySpecificType, toStringBuildTypeSpecificType(event.entityType, event.entitySpecificType, player->getInfos())).c_str());
                }
            }
        }
    }
}

void cPlayerBrainMission::onEventCannotCreatePath(const CommonEvent &event)
{
    // it is an event about my own stuff
    if (event.player == player) {
        if (isDoneGatheringResources()) {
            if (event.entityType == UNIT) {
                // check if this is about an id in our units group
                removeUnitIdFromListIfPresent(event.entityID);
            }
        }
    }
}

}