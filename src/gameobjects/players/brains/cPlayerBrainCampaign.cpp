/**
 * @file cPlayerBrainCampaign.cpp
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

#include "cPlayerBrainCampaign.h"
#include "gameobjects/players/HouseID.hpp"
#include "gameobjects/structures/StructureID.hpp"

#include "actions/cRespondToThreatAction.h"
#include "gameobjects/particles/cParticles.h"
#include "gameobjects/structures/cStructures.h"
#include "game/cGameSettings.h"
#include "include/sGameServices.h"
#include "include/enums/BuildEnums.h"
#include "gameobjects/map/cMap.h"
#include "gameobjects/players/cPlayer.h"
#include "gameobjects/players/cPlayers.h"
#include <format>
#include "utils/RNG.hpp"
#include <algorithm>
#include "include/cAssert.h"
#include "include/sDataCampaign.h"
#include "context/cInfoContext.h"
#include "context/cGameObjectContext.h"
#include "gameobjects/structures/cStructureFactory.h"
#include "utils/Log.h"
#include "gameobjects/cSpecialInfos.h"
#include "include/sGameEvent.h"
#include "gameobjects/units/UnitTypeID.hpp"

namespace brains {

cPlayerBrainCampaign::cPlayerBrainCampaign(cPlayer *player, s_DataCampaign* dataCampaign) :
    cPlayerBrain(player),
    m_state(ePlayerBrainState::PLAYERBRAIN_PEACEFUL),
    m_thinkState(ePlayerBrainCampaignThinkState::PLAYERBRAIN_CAMPAIGN_STATE_REST),
    m_dataCampaign(dataCampaign)
{
    d2tm_assert(player != nullptr);
    d2tm_assert(dataCampaign != nullptr);
    // timer is subtracted every 100 ms with 1 (ie, 10 == 10*100 = 1000ms == 1 second)
    // 10*60 -> 1 minute. * 4 -> 4 minutes
    m_TIMER_rest = m_aiParameters.campaign.initialRestTime;
    m_myBase = std::vector<s_structurePosition>();
    m_buildOrders = std::vector<s_buildOrder>();
    m_discoveredEnemyAtCell = std::set<int>();
    m_centerOfBaseCell = 0;
}

void cPlayerBrainCampaign::serviceInit(sGameServices* services)
{
    cPlayerBrain::serviceInit(services);
    if (m_settings->isNoAiRest()) {
        m_TIMER_rest = m_aiParameters.shared.restTimeWhenNoAiRest;
    }
}

cPlayerBrainCampaign::~cPlayerBrainCampaign()
{
    m_discoveredEnemyAtCell.clear();
    m_buildOrders.clear();
    m_myBase.clear();
    m_missions.clear();
}

void cPlayerBrainCampaign::think()
{
    thinkUnitsEjectedFromRepair();
    // for now use a switch statement for this state machine. If we need anything
    // more sophisticated we can always use the State Pattern.
    switch (m_thinkState) {
        case ePlayerBrainCampaignThinkState::PLAYERBRAIN_CAMPAIGN_STATE_REST:
            thinkState_Rest();
            return;
        case ePlayerBrainCampaignThinkState::PLAYERBRAIN_CAMPAIGN_STATE_SCAN_BASE:
            thinkState_ScanBase();
            return;
        case ePlayerBrainCampaignThinkState::PLAYERBRAIN_CAMPAIGN_STATE_MISSIONS:
            thinkState_Missions();
            return;
        case ePlayerBrainCampaignThinkState::PLAYERBRAIN_CAMPAIGN_STATE_PROCESS_BUILDORDERS:
            thinkState_ProcessBuildOrders();
            return;
        case ePlayerBrainCampaignThinkState::PLAYERBRAIN_CAMPAIGN_STATE_EVALUATE:
            thinkState_Evaluate();
            return;
        case ePlayerBrainCampaignThinkState::PLAYERBRAIN_CAMPAIGN_STATE_ENDGAME:
            thinkState_EndGame();
            return;
    }

    // now do some real stuff
    log("think() - FINISHED");
}

void cPlayerBrainCampaign::addBuildOrder(s_buildOrder order)
{
//    // check if we can find a similar build order
//    for (auto & buildOrder : m_buildOrders) {
//        if (buildOrder.buildType != order.buildType) continue;
//        if (buildOrder.buildId != order.buildId) continue;
//
//        if (order.buildType == eBuildType::STRUCTURE) {
//            if (buildOrder.placeAt != order.placeAt) continue;
//        }
//
//        // found same, if so, then simply increase priority?
////        buildOrder.priority++;
//        return; // stop
//    }
    m_buildOrders.push_back(order);

    // re-order based on priority
    std::sort(m_buildOrders.begin(), m_buildOrders.end(), [](const s_buildOrder &lhs, const s_buildOrder &rhs) {
        return lhs.priority > rhs.priority;
    });

    log("addBuildOrder() - results into the following build orders:");

    int id = 0;
    for (auto &buildOrder : m_buildOrders) {
        std::string msg;
        if (buildOrder.buildType == eBuildType::UNIT) {
            msg = std::format("[{}] - type = UNIT, buildId = {} (={}), priority = {}, state = {}", id, buildOrder.buildId,
                              m_info->getUnitInfo(toUnitTypeID(buildOrder.buildId)).name, buildOrder.priority, eBuildOrderStateString(buildOrder.state));
        }
        else if (buildOrder.buildType == eBuildType::STRUCTURE) {
            msg = std::format("[{}] - type = STRUCTURE, buildId = {} (={}), priority = {}, place at {}, state = {}", id,
                              buildOrder.buildId, m_info->getStructureInfo(toStructureID(buildOrder.buildId)).name, buildOrder.priority,
                              buildOrder.placeAt, eBuildOrderStateString(buildOrder.state));
        }
        else if (buildOrder.buildType == eBuildType::SPECIAL) {
            msg = std::format("[{}] - type = SPECIAL, buildId = {} (={}), priority = {}, state = {}", id, buildOrder.buildId,
                              m_info->getSpecialInfo(buildOrder.buildId).description, buildOrder.priority, eBuildOrderStateString(buildOrder.state));
        }
        else if (buildOrder.buildType == eBuildType::BULLET) {
            msg = std::format("[{}] - type = SPECIAL, buildId = {} (=NOT YET IMPLEMENTED), priority = {}, state = {}", id,
                              buildOrder.buildId, buildOrder.priority, eBuildOrderStateString(buildOrder.state));
        }
        log(msg);
        id++;
    }
}

void cPlayerBrainCampaign::onNotifyGameEvent(const s_GameEvent &event)
{
    switch (event.eventType) {
        case eGameEventType::GAME_EVENT_DESTROYED:
            if (const auto *commonEvent = std::get_if<CommonEvent>(&event.data)) {
                if ((commonEvent->player == player) && (commonEvent->entityType == eBuildType::STRUCTURE)) {
                    onMyStructureDestroyed(*commonEvent);
                }
            } else {
                Logger::warn(COMP_AI, "cPlayerBrainCampaign::onNotifyGameEvent", "GAME_EVENT_DESTROYED did not carry a CommonEvent");
            }
            break;
        case eGameEventType::GAME_EVENT_CREATED:
            if (const auto *commonEvent = std::get_if<CommonEvent>(&event.data)) {
                if ((commonEvent->player == player) && (commonEvent->entityType == eBuildType::STRUCTURE)) {
                    onMyStructureCreated(*commonEvent);
                }
            } else {
                Logger::warn(COMP_AI, "cPlayerBrainCampaign::onNotifyGameEvent", "GAME_EVENT_CREATED did not carry a CommonEvent");
            }
            break;
        case eGameEventType::GAME_EVENT_DAMAGED:
            if (const auto *damagedEvent = std::get_if<DamagedEvent>(&event.data)) {
                if (damagedEvent->player == player) {
                    if (damagedEvent->entityType == eBuildType::STRUCTURE) {
                        onMyStructureAttacked(*damagedEvent);
                    } else if (damagedEvent->entityType == eBuildType::UNIT) {
                        onMyUnitAttacked(*damagedEvent);
                    }
                }
            } else {
                Logger::warn(COMP_AI, "cPlayerBrainCampaign::onNotifyGameEvent", "GAME_EVENT_DAMAGED did not carry a DamagedEvent");
            }
            break;
        case eGameEventType::GAME_EVENT_DECAY:
            if (const auto *commonEvent = std::get_if<CommonEvent>(&event.data)) {
                if ((commonEvent->player == player) && (commonEvent->entityType == eBuildType::STRUCTURE)) {
                    onMyStructureDecayed(*commonEvent);
                }
            } else {
                Logger::warn(COMP_AI, "cPlayerBrainCampaign::onNotifyGameEvent", "GAME_EVENT_DECAY did not carry a CommonEvent");
            }
            break;
        case eGameEventType::GAME_EVENT_DISCOVERED:
            if (const auto *commonEvent = std::get_if<CommonEvent>(&event.data)) {
                onEntityDiscoveredEvent(*commonEvent);
            } else {
                Logger::warn(COMP_AI, "cPlayerBrainCampaign::onNotifyGameEvent", "GAME_EVENT_DISCOVERED did not carry a CommonEvent");
            }
            break;
        default:
            break;
    }

    // notify mission about any kind of event
    for (auto &mission : m_missions) {
        mission.onNotifyGameEvent(event);
    }
}

void cPlayerBrainCampaign::onMyStructureCreated(const CommonEvent &event)
{
    // a structure was created, update our baseplan
    cAbstractStructure *pStructure = m_objects->getStructures()[event.entityID];
    int placedAtCell = pStructure->getCell();
    bool foundExistingStructureInBase = false;
    for (auto &structurePosition : m_myBase) {
        if (!structurePosition.isDestroyed) continue; // not destroyed, hence cannot be rebuilt

        if (structurePosition.cell == placedAtCell) {
            d2tm_assert(structurePosition.type == toStructureID(event.entitySpecificType)); // should be same structure type...
            // seems my structure, same location.
            structurePosition.structureId = event.entityID;
            structurePosition.isDestroyed = false; // no longer destroyed!
            foundExistingStructureInBase = true;
        }
    }

    if (!foundExistingStructureInBase) {
        log(std::format("onNotifyGameEvent() - concluded to add structure {} to base register",
                        pStructure->getStructureInfo().name));

        // new structure placed, update base register
        s_structurePosition position = {
            .cell = pStructure->getCell(),
            .type = pStructure->getType(),
            .structureId = pStructure->getStructureId(),
            .isDestroyed = pStructure->isDead()
        };

        if (pStructure->getType() == structureID::CONSTYARD) {
            m_centerOfBaseCell = pStructure->getCell();
        }

        m_myBase.push_back(position);
    }
}

void cPlayerBrainCampaign::onMyStructureDestroyed(const CommonEvent &event)
{
    // a structure got destroyed, figure out which one it is in my base plan, and update its state
    for (auto &structurePosition : m_myBase) {
        if (structurePosition.structureId == event.entityID) {
            // this structure got destroyed, so mark it as destroyed in my base plan
            structurePosition.isDestroyed = true;
            // and add order to rebuild it
            addBuildOrder(s_buildOrder{
                .buildType = STRUCTURE,
                .priority = 1,
                .buildId = std::to_underlying(structurePosition.type),
                .placeAt = structurePosition.cell,
                .state = buildOrder::PROCESSME,
            });
        }
    }
}

void cPlayerBrainCampaign::onMyUnitAttacked(const DamagedEvent &event)
{
    if (recallForRepairWhenBadlyDamaged(m_objects->getUnit(event.entityID))) {
        // the unit leaves its mission, else the mission orders it back into the fight once it is idle
        for (auto &mission : m_missions) {
            mission.releaseUnit(event.entityID);
        }
    }

    if (event.originType == eBuildType::UNKNOWN) {
        // don't know who attacked us; ignore
        return;
    }

    cUnit *threat = nullptr;
    if (event.originType == eBuildType::UNIT) {
        d2tm_assert(event.originId > -1);
        threat = m_objects->getUnit(event.originId);
    }

    cUnit *victim = m_objects->getUnit(event.entityID);
    if (victim->isHarvester()) {
        respondToThreat(threat, victim, event.atCell, m_aiParameters.shared.respondersWhenHarvesterAttacked.roll());
    }
}

void cPlayerBrainCampaign::onMyStructureAttacked(const DamagedEvent &event)
{
    if (player->hasEnoughCreditsFor(m_aiParameters.shared.repairStructureMinCredits)) {
        cAbstractStructure *pStructure = m_objects->getStructures()[event.entityID];
        if (!pStructure->isRepairing()) {
            s_StructureInfo &sStructures = m_info->getStructureInfo(toStructureID(event.entitySpecificType));
            if (pStructure->getHitPoints() < sStructures.hp * m_aiParameters.shared.repairStructureBelowHpFraction) {
                pStructure->startRepairing();
            }
        }
    }

    // originId is only a unit id when the attacker is a unit (it is a structure id for turrets)
    int unitIdThatAttacks = event.originType == eBuildType::UNIT ? event.originId : -1;
    if (unitIdThatAttacks > -1) {
        // respond to something that attacks us
        cUnit *originUnit = m_objects->getUnit(unitIdThatAttacks);
        if (!originUnit->isValid()) return; // attacker died while its bullet was in flight
        if (originUnit->getPlayer()->isSameTeamAs(player)) {
            // friendly fire, ignore
            log(std::format("Unit {} who damaged my structure is from friendly player, ignoring.", unitIdThatAttacks).c_str());
            return;
        }

        ejectRepairingUnitsToFight(toStructureID(event.entitySpecificType), originUnit);

        int cell = originUnit->getCell();
        respondToThreat(originUnit, nullptr, cell, m_aiParameters.shared.respondersWhenStructureAttacked.roll());
    }
}

void cPlayerBrainCampaign::onMyStructureDecayed(const CommonEvent &event)
{
    if (player->hasEnoughCreditsFor(m_aiParameters.shared.repairStructureMinCredits)) {
        cAbstractStructure *pStructure = m_objects->getStructures()[event.entityID];
        if (!pStructure->isRepairing()) {
            s_StructureInfo &sStructures = m_info->getStructureInfo(toStructureID(event.entitySpecificType));
            if (pStructure->getHitPoints() < sStructures.hp * m_aiParameters.shared.repairStructureBelowHpFraction) {
                pStructure->startRepairing();
            }
        }
    }
}

void cPlayerBrainCampaign::thinkState_ScanBase()
{
    log("thinkState_ScanBase()");

    // reset timer (for the next time we end up here)
    changeThinkStateTo(ePlayerBrainCampaignThinkState::PLAYERBRAIN_CAMPAIGN_STATE_MISSIONS);
}

void cPlayerBrainCampaign::thinkState_Missions()
{
    log("thinkState_Missions()");

    // delete any missions which are ended
    m_missions.erase(
        std::remove_if(
            m_missions.begin(),
            m_missions.end(),
    [](cPlayerBrainMission m) {
        return m.isEnded();
    }),
    m_missions.end()
    );

    if (m_state == ePlayerBrainState::PLAYERBRAIN_PEACEFUL) {
        // it might send out something to scout?
        if (!hasMission(99)) {
            // add scouting mission
            std::vector<s_groupKind> group = std::vector<s_groupKind>();
            group.push_back(s_groupKind{
                .buildType = eBuildType::UNIT,
                .type = player->getScoutingUnitType(),
                .required = m_aiParameters.campaign.scoutsPerScoutMission,
                .ordered = 0,
                .produced = 0,
            });

            cPlayerBrainMission someMission(player, ePlayerBrainMissionKind::PLAYERBRAINMISSION_KIND_EXPLORE, this, group, RNG::rnd(m_aiParameters.campaign.scoutMissionDelayRandom), 99);
            m_missions.push_back(someMission);
        }
    }
    else {
        // no longer peaceful
        if (m_state == ePlayerBrainState::PLAYERBRAIN_ENEMY_DETECTED) {
            produceMissions();
        }
    }

    changeThinkStateTo(ePlayerBrainCampaignThinkState::PLAYERBRAIN_CAMPAIGN_STATE_PROCESS_BUILDORDERS);
}

void cPlayerBrainCampaign::produceMissions()
{
    // TODO: we can also read 'TEAMS' from a Scenario and use that instead of hard-coding?
    unitTypeID trikeKind = unitTypeID::TRIKE;
    if (player->getHouse() == houseID::ORDOS) {
        trikeKind = unitTypeID::RAIDER;
    }
    else if (player->getHouse() == houseID::HARKONNEN) {
        trikeKind = unitTypeID::QUAD;
    }

    unitTypeID soldierKind = unitTypeID::SOLDIER;
    unitTypeID infantryKind = unitTypeID::INFANTRY;

    if (player->getHouse() == houseID::HARKONNEN || player->getHouse() == houseID::SARDAUKAR) {
        soldierKind = unitTypeID::TROOPER;
        infantryKind = unitTypeID::TROOPERS;
    }

    if (player->hasAtleastOneStructure(structureID::PALACE)) {
        if (player->couldBuildSpecial(SPECIAL_DEATHHAND) && !hasMission(SPECIAL_MISSION1)) {
            std::vector<s_groupKind> group = std::vector<s_groupKind>();
            // no need to add resources to mission, they are auto-produced.
            // TODO: Think of a way to make this script/configurable
            addMission(PLAYERBRAINMISSION_KIND_SUPERWEAPON_DEATHHAND, group, RNG::rnd(m_aiParameters.shared.superWeaponMissionDelayRandom), SPECIAL_MISSION1);
        }

        if (player->couldBuildSpecial(SPECIAL_SABOTEUR) && !hasMission(SPECIAL_MISSION2)) {
            std::vector<s_groupKind> group = std::vector<s_groupKind>();
            // no need to add resources to mission, they are auto-produced.
            // TODO: Think of a way to make this script/configurable
            addMission(PLAYERBRAINMISSION_KIND_SUPERWEAPON_SABOTEUR, group, RNG::rnd(m_aiParameters.shared.superWeaponMissionDelayRandom), SPECIAL_MISSION2);
        }

        if (player->couldBuildSpecial(SPECIAL_FREMEN) && !hasMission(SPECIAL_MISSION3)) {
            std::vector<s_groupKind> group = std::vector<s_groupKind>();
            // no need to add resources to mission, they are auto-produced.
            // TODO: Think of a way to make this script/configurable
            addMission(PLAYERBRAINMISSION_KIND_SUPERWEAPON_FREMEN, group, RNG::rnd(m_aiParameters.shared.superWeaponMissionDelayRandom), SPECIAL_MISSION3);
        }
    }

    if (m_dataCampaign->mission == 2) {
        produceLevel2Missions(soldierKind, infantryKind);
        return;
    }

    if (m_dataCampaign->mission == 3) {
        produceLevel3Missions(trikeKind, soldierKind, infantryKind);
        return;
    }

    if (m_dataCampaign->mission == 4) {
        produceLevel4Missions(trikeKind, infantryKind);
        return;
    }

    if (m_dataCampaign->mission == 5) {
        produceLevel5Missions(trikeKind, infantryKind);
        return;
    }

    if (m_dataCampaign->mission == 6) {
        produceLevel6Missions(trikeKind, infantryKind);
        return;
    }

    if (m_dataCampaign->mission == 7) {
        produceLevel7Missions(trikeKind, infantryKind);
        return;
    }

    if (m_dataCampaign->mission == 8) {
        produceLevel8Missions(trikeKind, infantryKind);
        return;
    }

    if (m_dataCampaign->mission == 9) {
        produceLevel9Missions(trikeKind, infantryKind);
        return;
    }
}

void cPlayerBrainCampaign::produceLevel5Missions(unitTypeID trikeKind, unitTypeID infantryKind)
{
    std::vector<s_groupKind> group = std::vector<s_groupKind>();
    if (!hasMission(0)) {
        if (player->getHouse() != houseID::HARKONNEN && player->getHouse() != houseID::SARDAUKAR) {
            group.push_back(s_groupKind{
                .buildType = eBuildType::UNIT,
                .type = trikeKind,
                .required = 1,
                .ordered = 0,
                .produced = 0,
            });
            group.push_back(s_groupKind{
                .buildType = eBuildType::UNIT,
                .type = unitTypeID::QUAD,
                .required = 1 + RNG::rnd(2),
                .ordered = 0,
                .produced = 0,
            });
        }
        else {
            group.push_back(s_groupKind{
                .buildType = eBuildType::UNIT,
                .type = unitTypeID::QUAD,
                .required = 1 + RNG::rnd(3),
                .ordered = 0,
                .produced = 0,
            });
        }
        addMission(PLAYERBRAINMISSION_KIND_ATTACK, group, RNG::rnd(15), 0);
    }

    if (!hasMission(1)) {
        group = std::vector<s_groupKind>();
        if (RNG::rnd(100) < 50) {
            group.push_back(s_groupKind{
                .buildType = eBuildType::UNIT,
                .type = unitTypeID::QUAD,
                .required = 1,
                .ordered = 0,
                .produced = 0,
            });
        }
        if (player->getHouse() != houseID::ORDOS) {
            if (RNG::rnd(100) < 75) {
                group.push_back(s_groupKind{
                    .buildType = eBuildType::UNIT,
                    .type = unitTypeID::LAUNCHER,
                    .required = 1 + RNG::rnd(2),
                    .ordered = 0,
                    .produced = 0,
                });
            }
            group.push_back(s_groupKind{
                .buildType = eBuildType::UNIT,
                .type = unitTypeID::TANK,
                .required = 1 + RNG::rnd(4),
                .ordered = 0,
                .produced = 0,
            });
        }
        else {
            group.push_back(s_groupKind{
                .buildType = eBuildType::UNIT,
                .type = unitTypeID::TANK,
                .required = 4 + RNG::rnd(2),
                .ordered = 0,
                .produced = 0,
            });
        }
        addMission(PLAYERBRAINMISSION_KIND_ATTACK, group, RNG::rnd(15), 1);
    }

    if (!hasMission(2)) {
        // 25% chance we want another different attack force
        if (RNG::rnd(100) < 25) {
            group = std::vector<s_groupKind>();
            group.push_back(s_groupKind{
                .buildType = eBuildType::UNIT,
                .type = unitTypeID::TANK,
                .required = 2,
                .ordered = 0,
                .produced = 0,
            });
            if (player->getHouse() != houseID::ORDOS) {
                if (RNG::rnd(100) < 75) {
                    group.push_back(s_groupKind{
                        .buildType = eBuildType::UNIT,
                        .type = unitTypeID::LAUNCHER,
                        .required = 1 + RNG::rnd(2),
                        .ordered = 0,
                        .produced = 0,
                    });
                }
            }
            addMission(PLAYERBRAINMISSION_KIND_ATTACK, group, 10 + RNG::rnd(10), 2);
        }
    }
    if (!hasMission(3)) {
        group = std::vector<s_groupKind>();
        if (RNG::rnd(100) < 50) {
            group.push_back(s_groupKind{
                .buildType = eBuildType::UNIT,
                .type = infantryKind,
                .required = 2 + RNG::rnd(4),
                .ordered = 0,
                .produced = 0,
            });
            addMission(PLAYERBRAINMISSION_KIND_ATTACK, group, RNG::rnd(10), 3);
        }
    }
    // build additional harvester (we want 2 harvesters in total)
    int harvesters = player->getAmountOfUnitsForType(unitTypeID::HARVESTER);
    if (harvesters < 2) {
        if (!hasMission(4)) {
            group = std::vector<s_groupKind>();
            group.push_back(s_groupKind{
                .buildType = eBuildType::UNIT,
                .type = unitTypeID::HARVESTER,
                .required = 1,
                .ordered = 0,
                .produced = 0,
            });
            addMission(PLAYERBRAINMISSION_IMPROVE_ECONOMY, group, RNG::rnd(25), 4);
        }
        else {
            // we already have mission 4, meaning we have the additional harvester.
            // If we have only 1 harvester than that means the harvester we got
            // from our refinery got destroyed. Rebuild that one; and assign that to mission "4".
            if (!hasMission(5)) {
                if (harvesters > 0) {
                    group = std::vector<s_groupKind>();
                    group.push_back(s_groupKind{
                        .buildType = eBuildType::UNIT,
                        .type = unitTypeID::HARVESTER,
                        .required = 1,
                        .ordered = 0,
                        .produced = 0,
                    });
                    // different mission ID
                    addMission(PLAYERBRAINMISSION_IMPROVE_ECONOMY, group, RNG::rnd(25), 5);
                }
            }
        }
    }
}

void cPlayerBrainCampaign::produceLevel6Missions(unitTypeID trikeKind, unitTypeID infantryKind)
{
    std::vector<s_groupKind> group = std::vector<s_groupKind>();
    if (!hasMission(0)) {
        if (player->getHouse() != houseID::HARKONNEN && player->getHouse() != houseID::SARDAUKAR) {
            group.push_back(s_groupKind{
                .buildType = eBuildType::UNIT,
                .type = trikeKind,
                .required = 1,
                .ordered = 0,
                .produced = 0,
            });
            group.push_back(s_groupKind{
                .buildType = eBuildType::UNIT,
                .type = unitTypeID::QUAD,
                .required = 1 + RNG::rnd(2),
                .ordered = 0,
                .produced = 0,
            });
        }
        else {
            group.push_back(s_groupKind{
                .buildType = eBuildType::UNIT,
                .type = unitTypeID::QUAD,
                .required = 1 + RNG::rnd(3),
                .ordered = 0,
                .produced = 0,
            });
        }
        addMission(PLAYERBRAINMISSION_KIND_ATTACK, group, RNG::rnd(15), 0);
    }

    if (!hasMission(1)) {
        group = std::vector<s_groupKind>();
        if (RNG::rnd(100) < 50) {
            group.push_back(s_groupKind{
                .buildType = eBuildType::UNIT,
                .type = unitTypeID::QUAD,
                .required = 1,
                .ordered = 0,
                .produced = 0,
            });
        }
        if (player->getHouse() != houseID::ORDOS) {
            if (RNG::rnd(100) < 75) {
                group.push_back(s_groupKind{
                    .buildType = eBuildType::UNIT,
                    .type = unitTypeID::LAUNCHER,
                    .required = 1 + RNG::rnd(3),
                    .ordered = 0,
                    .produced = 0,
                });
            }
            if (RNG::rnd(100) < 75) {
                group.push_back(s_groupKind{
                    .buildType = eBuildType::UNIT,
                    .type = unitTypeID::TANK,
                    .required = 2 + RNG::rnd(4),
                    .ordered = 0,
                    .produced = 0,
                });
            }
            if (RNG::rnd(100) < 75) {
                group.push_back(s_groupKind{
                    .buildType = eBuildType::UNIT,
                    .type = unitTypeID::SIEGETANK,
                    .required = 3 + RNG::rnd(4),
                    .ordered = 0,
                    .produced = 0,
                });
            }
        }
        else {
            group.push_back(s_groupKind{
                .buildType = eBuildType::UNIT,
                .type = unitTypeID::TANK,
                .required = 2 + RNG::rnd(4),
                .ordered = 0,
                .produced = 0,
            });
            group.push_back(s_groupKind{
                .buildType = eBuildType::UNIT,
                .type = unitTypeID::SIEGETANK,
                .required = 3 + RNG::rnd(3),
                .ordered = 0,
                .produced = 0,
            });
        }
        addMission(PLAYERBRAINMISSION_KIND_ATTACK, group, RNG::rnd(15), 1);
    }

    if (!hasMission(2)) {
        // 25% chance we want another different attack force
        if (RNG::rnd(100) < 25) {
            group = std::vector<s_groupKind>();
            group.push_back(s_groupKind{
                .buildType = eBuildType::UNIT,
                .type = unitTypeID::TANK,
                .required = 2,
                .ordered = 0,
                .produced = 0,
            });
            if (RNG::rnd(100) < 75) {
                group.push_back(s_groupKind{
                    .buildType = eBuildType::UNIT,
                    .type = unitTypeID::SIEGETANK,
                    .required = 1 + RNG::rnd(2),
                    .ordered = 0,
                    .produced = 0,
                });
            }
            if (player->getHouse() != houseID::ORDOS) {
                if (RNG::rnd(100) < 75) {
                    group.push_back(s_groupKind{
                        .buildType = eBuildType::UNIT,
                        .type = unitTypeID::LAUNCHER,
                        .required = 1 + RNG::rnd(2),
                        .ordered = 0,
                        .produced = 0,
                    });
                }
            }
            addMission(PLAYERBRAINMISSION_KIND_ATTACK, group, 10 + RNG::rnd(10), 2);
        }
    }
    if (!hasMission(3)) {
        group = std::vector<s_groupKind>();
        if (RNG::rnd(100) < 50) {
            group.push_back(s_groupKind{
                .buildType = eBuildType::UNIT,
                .type = infantryKind,
                .required = 1 + RNG::rnd(2),
                .ordered = 0,
                .produced = 0,
            });
            addMission(PLAYERBRAINMISSION_KIND_ATTACK, group, RNG::rnd(10), 3);
        }
    }
    // build additional harvester (we want 2 harvesters in total)
    int harvesters = player->getAmountOfUnitsForType(unitTypeID::HARVESTER);
    if (harvesters < 4) {
        if (!hasMission(4)) {
            group = std::vector<s_groupKind>();
            group.push_back(s_groupKind{
                .buildType = eBuildType::UNIT,
                .type = unitTypeID::HARVESTER,
                .required = 2,
                .ordered = 0,
                .produced = 0,
            });
            addMission(PLAYERBRAINMISSION_IMPROVE_ECONOMY, group, RNG::rnd(25), 4);
        }
        else {
            // we already have mission 4, meaning we have the additional harvester.
            // If we have only 1 harvester than that means the harvester we got
            // from our refinery got destroyed (2 refineries in this mission).
            // Rebuild that one; and assign that to mission "4".
            if (!hasMission(5)) {
                if (harvesters > 0) {
                    group = std::vector<s_groupKind>();
                    group.push_back(s_groupKind{
                        .buildType = eBuildType::UNIT,
                        .type = unitTypeID::HARVESTER,
                        .required = 2,
                        .ordered = 0,
                        .produced = 0,
                    });
                    // different mission ID
                    addMission(PLAYERBRAINMISSION_IMPROVE_ECONOMY, group, RNG::rnd(25), 5);
                }
            }
        }
    }
}

void cPlayerBrainCampaign::produceLevel7Missions(unitTypeID trikeKind, unitTypeID infantryKind)
{
    std::vector<s_groupKind> group = std::vector<s_groupKind>();
    if (!hasMission(0)) {
        if (player->getHouse() != houseID::HARKONNEN && player->getHouse() != houseID::SARDAUKAR) {
            group.push_back(s_groupKind{
                .buildType = eBuildType::UNIT,
                .type = trikeKind,
                .required = 1,
                .ordered = 0,
                .produced = 0,
            });
            group.push_back(s_groupKind{
                .buildType = eBuildType::UNIT,
                .type = unitTypeID::QUAD,
                .required = 1 + RNG::rnd(2),
                .ordered = 0,
                .produced = 0,
            });
        }
        else {
            group.push_back(s_groupKind{
                .buildType = eBuildType::UNIT,
                .type = unitTypeID::QUAD,
                .required = 1 + RNG::rnd(3),
                .ordered = 0,
                .produced = 0,
            });
        }
        addMission(PLAYERBRAINMISSION_KIND_ATTACK, group, RNG::rnd(15), 0);
    }

    if (!hasMission(1)) {
        group = std::vector<s_groupKind>();
        if (RNG::rnd(100) < 50) {
            group.push_back(s_groupKind{
                .buildType = eBuildType::UNIT,
                .type = unitTypeID::QUAD,
                .required = 1,
                .ordered = 0,
                .produced = 0,
            });
        }
        if (player->getHouse() != houseID::ORDOS) {
            if (RNG::rnd(100) < 75) {
                group.push_back(s_groupKind{
                    .buildType = eBuildType::UNIT,
                    .type = unitTypeID::LAUNCHER,
                    .required = 1 + RNG::rnd(3),
                    .ordered = 0,
                    .produced = 0,
                });
            }
            if (RNG::rnd(100) < 75) {
                group.push_back(s_groupKind{
                    .buildType = eBuildType::UNIT,
                    .type = unitTypeID::TANK,
                    .required = 2 + RNG::rnd(4),
                    .ordered = 0,
                    .produced = 0,
                });
            }
            if (RNG::rnd(100) < 75) {
                group.push_back(s_groupKind{
                    .buildType = eBuildType::UNIT,
                    .type = unitTypeID::SIEGETANK,
                    .required = 3 + RNG::rnd(4),
                    .ordered = 0,
                    .produced = 0,
                });
            }
        }
        else {
            group.push_back(s_groupKind{
                .buildType = eBuildType::UNIT,
                .type = unitTypeID::TANK,
                .required = 2 + RNG::rnd(4),
                .ordered = 0,
                .produced = 0,
            });
            group.push_back(s_groupKind{
                .buildType = eBuildType::UNIT,
                .type = unitTypeID::SIEGETANK,
                .required = 3 + RNG::rnd(3),
                .ordered = 0,
                .produced = 0,
            });
        }
        addMission(PLAYERBRAINMISSION_KIND_ATTACK, group, RNG::rnd(15), 1);
    }

    if (!hasMission(2)) {
        // 25% chance we want another different attack force
        if (RNG::rnd(100) < 25) {
            group = std::vector<s_groupKind>();
            group.push_back(s_groupKind{
                .buildType = eBuildType::UNIT,
                .type = unitTypeID::TANK,
                .required = 2,
                .ordered = 0,
                .produced = 0,
            });
            if (RNG::rnd(100) < 75) {
                group.push_back(s_groupKind{
                    .buildType = eBuildType::UNIT,
                    .type = unitTypeID::SIEGETANK,
                    .required = 1 + RNG::rnd(2),
                    .ordered = 0,
                    .produced = 0,
                });
            }
            if (player->getHouse() != houseID::ORDOS) {
                if (RNG::rnd(100) < 75) {
                    group.push_back(s_groupKind{
                        .buildType = eBuildType::UNIT,
                        .type = unitTypeID::LAUNCHER,
                        .required = 1 + RNG::rnd(2),
                        .ordered = 0,
                        .produced = 0,
                    });
                }
            }
            addMission(PLAYERBRAINMISSION_KIND_ATTACK, group, 10 + RNG::rnd(10), 2);
        }
    }
    if (!hasMission(3)) {
        group = std::vector<s_groupKind>();
        if (RNG::rnd(100) < 50) {
            group.push_back(s_groupKind{
                .buildType = eBuildType::UNIT,
                .type = infantryKind,
                .required = 1 + RNG::rnd(2),
                .ordered = 0,
                .produced = 0,
            });
            addMission(PLAYERBRAINMISSION_KIND_ATTACK, group, RNG::rnd(10), 3);
        }
    }
    // build additional harvester (we want 2 harvesters in total)
    int harvesters = player->getAmountOfUnitsForType(unitTypeID::HARVESTER);
    if (harvesters < 4) {
        if (!hasMission(4)) {
            group = std::vector<s_groupKind>();
            group.push_back(s_groupKind{
                .buildType = eBuildType::UNIT,
                .type = unitTypeID::HARVESTER,
                .required = 2,
                .ordered = 0,
                .produced = 0,
            });
            addMission(PLAYERBRAINMISSION_IMPROVE_ECONOMY, group, RNG::rnd(25), 4);
        }
        else {
            // we already have mission 4, meaning we have the additional harvester.
            // If we have only 1 harvester than that means the harvester we got
            // from our refinery got destroyed (2 refineries in this mission).
            // Rebuild that one; and assign that to mission "4".
            if (!hasMission(5)) {
                if (harvesters > 0) {
                    group = std::vector<s_groupKind>();
                    group.push_back(s_groupKind{
                        .buildType = eBuildType::UNIT,
                        .type = unitTypeID::HARVESTER,
                        .required = 2,
                        .ordered = 0,
                        .produced = 0,
                    });
                    // different mission ID
                    addMission(PLAYERBRAINMISSION_IMPROVE_ECONOMY, group, RNG::rnd(25), 5);
                }
            }
        }
    }
    // build ornithopters
    if (player->getHouse() == houseID::ATREIDES || player->getHouse() == houseID::ORDOS) {
        if (player->hasAtleastOneStructure(structureID::HIGHTECH)) {
            if (!hasMission(6)) {
                group = std::vector<s_groupKind>();
                if (RNG::rnd(100) < 10) {
                    group.push_back(s_groupKind{
                        .buildType = eBuildType::UNIT,
                        .type = unitTypeID::ORNITHOPTER,
                        .required = 1 + RNG::rnd(2),
                        .ordered = 0,
                        .produced = 0,
                    });
                    addMission(PLAYERBRAINMISSION_KIND_ATTACK, group, RNG::rnd(10), 6);
                }
            }
        }
    }
    // build carry-alls if required
    if (player->hasAtleastOneStructure(structureID::HIGHTECH)) {
        if (!hasMission(7)) {
            group = std::vector<s_groupKind>();
            if (RNG::rnd(100) < 10) {
                group.push_back(s_groupKind{
                    .buildType = eBuildType::UNIT,
                    .type = unitTypeID::CARRYALL,
                    .required = 2,
                    .ordered = 0,
                    .produced = 0,
                });
                addMission(PLAYERBRAINMISSION_IMPROVE_ECONOMY, group, RNG::rnd(10), 7);
            }
        }
    }
}

void cPlayerBrainCampaign::produceLevel8Missions(unitTypeID trikeKind, unitTypeID infantryKind)
{
    std::vector<s_groupKind> group = std::vector<s_groupKind>();
    if (!hasMission(0)) {
        if (player->getHouse() != houseID::HARKONNEN && player->getHouse() != houseID::SARDAUKAR) {
            group.push_back(s_groupKind{
                .buildType = eBuildType::UNIT,
                .type = trikeKind,
                .required = 1,
                .ordered = 0,
                .produced = 0,
            });
            group.push_back(s_groupKind{
                .buildType = eBuildType::UNIT,
                .type = unitTypeID::QUAD,
                .required = 1 + RNG::rnd(2),
                .ordered = 0,
                .produced = 0,
            });
        }
        else {
            group.push_back(s_groupKind{
                .buildType = eBuildType::UNIT,
                .type = unitTypeID::QUAD,
                .required = 1 + RNG::rnd(3),
                .ordered = 0,
                .produced = 0,
            });
        }
        addMission(PLAYERBRAINMISSION_KIND_ATTACK, group, RNG::rnd(15), 0);
    }

    if (!hasMission(1)) {
        group = std::vector<s_groupKind>();
        if (RNG::rnd(100) < 50) {
            group.push_back(s_groupKind{
                .buildType = eBuildType::UNIT,
                .type = unitTypeID::QUAD,
                .required = 1,
                .ordered = 0,
                .produced = 0,
            });
        }
        if (player->getHouse() != houseID::ORDOS) {
            if (RNG::rnd(100) < 75) {
                group.push_back(s_groupKind{
                    .buildType = eBuildType::UNIT,
                    .type = unitTypeID::LAUNCHER,
                    .required = 1 + RNG::rnd(3),
                    .ordered = 0,
                    .produced = 0,
                });
            }
            if (RNG::rnd(100) < 75) {
                group.push_back(s_groupKind{
                    .buildType = eBuildType::UNIT,
                    .type = unitTypeID::TANK,
                    .required = 2 + RNG::rnd(4),
                    .ordered = 0,
                    .produced = 0,
                });
            }
            if (RNG::rnd(100) < 75) {
                group.push_back(s_groupKind{
                    .buildType = eBuildType::UNIT,
                    .type = unitTypeID::SIEGETANK,
                    .required = 3 + RNG::rnd(4),
                    .ordered = 0,
                    .produced = 0,
                });
            }
        }
        else {
            group.push_back(s_groupKind{
                .buildType = eBuildType::UNIT,
                .type = unitTypeID::TANK,
                .required = 2 + RNG::rnd(4),
                .ordered = 0,
                .produced = 0,
            });
            group.push_back(s_groupKind{
                .buildType = eBuildType::UNIT,
                .type = unitTypeID::SIEGETANK,
                .required = 3 + RNG::rnd(3),
                .ordered = 0,
                .produced = 0,
            });
        }
        addMission(PLAYERBRAINMISSION_KIND_ATTACK, group, RNG::rnd(15), 1);
    }

    if (!hasMission(2)) {
        // 25% chance we want another different attack force
        if (RNG::rnd(100) < 25) {
            group = std::vector<s_groupKind>();
            group.push_back(s_groupKind{
                .buildType = eBuildType::UNIT,
                .type = unitTypeID::TANK,
                .required = 2,
                .ordered = 0,
                .produced = 0,
            });
            if (RNG::rnd(100) < 75) {
                group.push_back(s_groupKind{
                    .buildType = eBuildType::UNIT,
                    .type = unitTypeID::SIEGETANK,
                    .required = 1 + RNG::rnd(2),
                    .ordered = 0,
                    .produced = 0,
                });
            }
            if (player->getHouse() != houseID::ORDOS) {
                if (RNG::rnd(100) < 75) {
                    group.push_back(s_groupKind{
                        .buildType = eBuildType::UNIT,
                        .type = unitTypeID::LAUNCHER,
                        .required = 1 + RNG::rnd(2),
                        .ordered = 0,
                        .produced = 0,
                    });
                }
            }
            addMission(PLAYERBRAINMISSION_KIND_ATTACK, group, 10 + RNG::rnd(10), 2);
        }
    }
    if (!hasMission(3)) {
        group = std::vector<s_groupKind>();
        if (RNG::rnd(100) < 50) {
            group.push_back(s_groupKind{
                .buildType = eBuildType::UNIT,
                .type = infantryKind,
                .required = 1 + RNG::rnd(2),
                .ordered = 0,
                .produced = 0,
            });
            addMission(PLAYERBRAINMISSION_KIND_ATTACK, group, RNG::rnd(10), 3);
        }
    }
    // build additional harvester (we want 2 harvesters in total)
    int harvesters = player->getAmountOfUnitsForType(unitTypeID::HARVESTER);
    if (harvesters < 4) {
        if (!hasMission(4)) {
            group = std::vector<s_groupKind>();
            group.push_back(s_groupKind{
                .buildType = eBuildType::UNIT,
                .type = unitTypeID::HARVESTER,
                .required = 2,
                .ordered = 0,
                .produced = 0,
            });
            addMission(PLAYERBRAINMISSION_IMPROVE_ECONOMY, group, RNG::rnd(25), 4);
        }
        else {
            // we already have mission 4, meaning we have the additional harvester.
            // If we have only 1 harvester than that means the harvester we got
            // from our refinery got destroyed (2 refineries in this mission).
            // Rebuild that one; and assign that to mission "4".
            if (!hasMission(5)) {
                if (harvesters > 0) {
                    group = std::vector<s_groupKind>();
                    group.push_back(s_groupKind{
                        .buildType = eBuildType::UNIT,
                        .type = unitTypeID::HARVESTER,
                        .required = 2,
                        .ordered = 0,
                        .produced = 0,
                    });
                    // different mission ID
                    addMission(PLAYERBRAINMISSION_IMPROVE_ECONOMY, group, RNG::rnd(25), 5);
                }
            }
        }
    }
    // build ornithopters
    if (player->getHouse() == houseID::ATREIDES || player->getHouse() == houseID::ORDOS) {
        if (player->hasAtleastOneStructure(structureID::HIGHTECH)) {
            if (!hasMission(6)) {
                group = std::vector<s_groupKind>();
                if (RNG::rnd(100) < 10) {
                    group.push_back(s_groupKind{
                        .buildType = eBuildType::UNIT,
                        .type = unitTypeID::ORNITHOPTER,
                        .required = 1 + RNG::rnd(2),
                        .ordered = 0,
                        .produced = 0,
                    });
                    addMission(PLAYERBRAINMISSION_KIND_ATTACK, group, RNG::rnd(10), 6);
                }
            }
        }
    }
    // build carry-alls if required
    if (player->hasAtleastOneStructure(structureID::HIGHTECH)) {
        if (!hasMission(7)) {
            group = std::vector<s_groupKind>();
            if (RNG::rnd(100) < 10) {
                group.push_back(s_groupKind{
                    .buildType = eBuildType::UNIT,
                    .type = unitTypeID::CARRYALL,
                    .required = 2,
                    .ordered = 0,
                    .produced = 0,
                });
                addMission(PLAYERBRAINMISSION_IMPROVE_ECONOMY, group, RNG::rnd(10), 7);
            }
        }
    }
}

void cPlayerBrainCampaign::produceLevel9Missions(unitTypeID trikeKind, unitTypeID infantryKind)
{
    std::vector<s_groupKind> group = std::vector<s_groupKind>();
    if (!hasMission(0)) {
        if (player->getHouse() != houseID::HARKONNEN && player->getHouse() != houseID::SARDAUKAR) {
            group.push_back(s_groupKind{
                .buildType = eBuildType::UNIT,
                .type = trikeKind,
                .required = 2,
                .ordered = 0,
                .produced = 0,
            });
            group.push_back(s_groupKind{
                .buildType = eBuildType::UNIT,
                .type = unitTypeID::QUAD,
                .required = 2,
                .ordered = 0,
                .produced = 0,
            });
        }
        else {
            group.push_back(s_groupKind{
                .buildType = eBuildType::UNIT,
                .type = unitTypeID::QUAD,
                .required = 2,
                .ordered = 0,
                .produced = 0,
            });
        }
        addMission(PLAYERBRAINMISSION_KIND_ATTACK, group, RNG::rnd(15), 0);
    }

    if (!hasMission(1)) {
        group = std::vector<s_groupKind>();
        if (RNG::rnd(100) < 50) {
            group.push_back(s_groupKind{
                .buildType = eBuildType::UNIT,
                .type = unitTypeID::QUAD,
                .required = 1,
                .ordered = 0,
                .produced = 0,
            });
        }
        if (player->getHouse() != houseID::ORDOS) {
            group.push_back(s_groupKind{
                .buildType = eBuildType::UNIT,
                .type = unitTypeID::LAUNCHER,
                .required = 1 + RNG::rnd(3),
                .ordered = 0,
                .produced = 0,
            });
            if (RNG::rnd(100) < 35) {
                group.push_back(s_groupKind{
                    .buildType = eBuildType::UNIT,
                    .type = unitTypeID::TANK,
                    .required = 2 + RNG::rnd(4),
                    .ordered = 0,
                    .produced = 0,
                });
            }
            group.push_back(s_groupKind{
                .buildType = eBuildType::UNIT,
                .type = unitTypeID::SIEGETANK,
                .required = 3 + RNG::rnd(4),
                .ordered = 0,
                .produced = 0,
            });

            if (player->getHouse() == houseID::ATREIDES) {
                group.push_back(s_groupKind{
                    .buildType = eBuildType::UNIT,
                    .type = unitTypeID::SONICTANK,
                    .required = 2,
                    .ordered = 0,
                    .produced = 0,
                });
            }
            else if (player->getHouse() == houseID::HARKONNEN || player->getHouse() == houseID::SARDAUKAR) {
                group.push_back(s_groupKind{
                    .buildType = eBuildType::UNIT,
                    .type = unitTypeID::DEVASTATOR,
                    .required = 2,
                    .ordered = 0,
                    .produced = 0,
                });
            }
        }
        else {
            group.push_back(s_groupKind{
                .buildType = eBuildType::UNIT,
                .type = unitTypeID::TANK,
                .required = 2 + RNG::rnd(4),
                .ordered = 0,
                .produced = 0,
            });
            group.push_back(s_groupKind{
                .buildType = eBuildType::UNIT,
                .type = unitTypeID::SIEGETANK,
                .required = 3 + RNG::rnd(3),
                .ordered = 0,
                .produced = 0,
            });
            group.push_back(s_groupKind{
                .buildType = eBuildType::UNIT,
                .type = unitTypeID::DEVIATOR,
                .required = 2,
                .ordered = 0,
                .produced = 0,
            });
        }
        addMission(PLAYERBRAINMISSION_KIND_ATTACK, group, RNG::rnd(15), 1);
    }

    if (!hasMission(2)) {
        // 25% chance we want another different attack force
        if (RNG::rnd(100) < 25) {
            group = std::vector<s_groupKind>();
            group.push_back(s_groupKind{
                .buildType = eBuildType::UNIT,
                .type = unitTypeID::TANK,
                .required = 2,
                .ordered = 0,
                .produced = 0,
            });
            if (RNG::rnd(100) < 75) {
                group.push_back(s_groupKind{
                    .buildType = eBuildType::UNIT,
                    .type = unitTypeID::SIEGETANK,
                    .required = 1 + RNG::rnd(2),
                    .ordered = 0,
                    .produced = 0,
                });
            }
            if (player->getHouse() != houseID::ORDOS) {
                group.push_back(s_groupKind{
                    .buildType = eBuildType::UNIT,
                    .type = unitTypeID::LAUNCHER,
                    .required = 1 + RNG::rnd(2),
                    .ordered = 0,
                    .produced = 0,
                });
            }
            addMission(PLAYERBRAINMISSION_KIND_ATTACK, group, 10 + RNG::rnd(10), 2);
        }
    }
    if (!hasMission(3)) {
        group = std::vector<s_groupKind>();
        if (RNG::rnd(100) < 5) {
            group.push_back(s_groupKind{
                .buildType = eBuildType::UNIT,
                .type = infantryKind,
                .required = 1 + RNG::rnd(2),
                .ordered = 0,
                .produced = 0,
            });
            addMission(PLAYERBRAINMISSION_KIND_ATTACK, group, RNG::rnd(10), 3);
        }
    }
    // build additional harvester (we want 2 harvesters in total)
    int harvesters = player->getAmountOfUnitsForType(unitTypeID::HARVESTER);
    if (harvesters < 4) {
        if (!hasMission(4)) {
            group = std::vector<s_groupKind>();
            group.push_back(s_groupKind{
                .buildType = eBuildType::UNIT,
                .type = unitTypeID::HARVESTER,
                .required = 2,
                .ordered = 0,
                .produced = 0,
            });
            addMission(PLAYERBRAINMISSION_IMPROVE_ECONOMY, group, RNG::rnd(25), 4);
        }
        else {
            // we already have mission 4, meaning we have the additional harvester.
            // If we have only 1 harvester than that means the harvester we got
            // from our refinery got destroyed (2 refineries in this mission).
            // Rebuild that one; and assign that to mission "4".
            if (!hasMission(5)) {
                if (harvesters > 0) {
                    group = std::vector<s_groupKind>();
                    group.push_back(s_groupKind{
                        .buildType = eBuildType::UNIT,
                        .type = unitTypeID::HARVESTER,
                        .required = 2,
                        .ordered = 0,
                        .produced = 0,
                    });
                    // different mission ID
                    addMission(PLAYERBRAINMISSION_IMPROVE_ECONOMY, group, RNG::rnd(25), 5);
                }
            }
        }
    }
    // build ornithopters
    if (player->getHouse() == houseID::ATREIDES || player->getHouse() == houseID::ORDOS) {
        if (player->hasAtleastOneStructure(structureID::HIGHTECH)) {
            if (!hasMission(6)) {
                group = std::vector<s_groupKind>();
                if (RNG::rnd(100) < 10) {
                    group.push_back(s_groupKind{
                        .buildType = eBuildType::UNIT,
                        .type = unitTypeID::ORNITHOPTER,
                        .required = 1 + RNG::rnd(2),
                        .ordered = 0,
                        .produced = 0,
                    });
                    addMission(PLAYERBRAINMISSION_KIND_ATTACK, group, RNG::rnd(10), 6);
                }
            }
        }
    }
    // build carry-alls if required
    if (player->hasAtleastOneStructure(structureID::HIGHTECH)) {
        if (!hasMission(7)) {
            group = std::vector<s_groupKind>();
            if (RNG::rnd(100) < 10) {
                group.push_back(s_groupKind{
                    .buildType = eBuildType::UNIT,
                    .type = unitTypeID::CARRYALL,
                    .required = 2,
                    .ordered = 0,
                    .produced = 0,
                });
                addMission(PLAYERBRAINMISSION_IMPROVE_ECONOMY, group, RNG::rnd(10), 7);
            }
        }
    }
    // build ornithopters
    if (player->getHouse() == houseID::ATREIDES || player->getHouse() == houseID::ORDOS) {
        if (player->hasAtleastOneStructure(structureID::HIGHTECH)) {
            if (!hasMission(6)) {
                group = std::vector<s_groupKind>();
                if (RNG::rnd(100) < 10) {
                    group.push_back(s_groupKind{
                        .buildType = eBuildType::UNIT,
                        .type = unitTypeID::ORNITHOPTER,
                        .required = 1 + RNG::rnd(2),
                        .ordered = 0,
                        .produced = 0,
                    });
                    addMission(PLAYERBRAINMISSION_KIND_ATTACK, group, RNG::rnd(10), 6);
                }
            }
        }
    }
    // build carry-alls if required
    if (player->hasAtleastOneStructure(structureID::HIGHTECH)) {
        if (!hasMission(7)) {
            group = std::vector<s_groupKind>();
            if (RNG::rnd(100) < 10) {
                group.push_back(s_groupKind{
                    .buildType = eBuildType::UNIT,
                    .type = unitTypeID::CARRYALL,
                    .required = 2,
                    .ordered = 0,
                    .produced = 0,
                });
                addMission(PLAYERBRAINMISSION_IMPROVE_ECONOMY, group, RNG::rnd(10), 7);
            }
        }
    }
}

void cPlayerBrainCampaign::produceLevel4Missions(unitTypeID trikeKind, unitTypeID infantryKind)
{
    std::vector<s_groupKind> group = std::vector<s_groupKind>();
    if (!hasMission(0)) {
        if (player->getHouse() != houseID::HARKONNEN && player->getHouse() != houseID::SARDAUKAR) {
            group.push_back(s_groupKind{
                .buildType = eBuildType::UNIT,
                .type = trikeKind,
                .required = 1 + RNG::rnd(1),
                .ordered = 0,
                .produced = 0,
            });
            group.push_back(s_groupKind{
                .buildType = eBuildType::UNIT,
                .type = unitTypeID::QUAD,
                .required = 1 + RNG::rnd(3),
                .ordered = 0,
                .produced = 0,
            });
        }
        else {
            group.push_back(s_groupKind{
                .buildType = eBuildType::UNIT,
                .type = unitTypeID::QUAD,
                .required = 2 + RNG::rnd(2),
                .ordered = 0,
                .produced = 0,
            });
        }
        addMission(PLAYERBRAINMISSION_KIND_ATTACK, group, RNG::rnd(15), 0);
    }
    if (!hasMission(1)) {
        group = std::vector<s_groupKind>();
        group.push_back(s_groupKind{
            .buildType = eBuildType::UNIT,
            .type = unitTypeID::TANK,
            .required = 1 + RNG::rnd(3),
            .ordered = 0,
            .produced = 0,
        });
        group.push_back(s_groupKind{
            .buildType = eBuildType::UNIT,
            .type = unitTypeID::QUAD,
            .required = 1,
            .ordered = 0,
            .produced = 0,
        });
        addMission(PLAYERBRAINMISSION_KIND_ATTACK, group, 10 + RNG::rnd(10), 1);
    }
    if (!hasMission(2)) {
        group = std::vector<s_groupKind>();
        if (RNG::rnd(100) < 50) {
            group.push_back(s_groupKind{
                .buildType = eBuildType::UNIT,
                .type = infantryKind,
                .required = 2 + RNG::rnd(4),
                .ordered = 0,
                .produced = 0,
            });
            addMission(PLAYERBRAINMISSION_KIND_ATTACK, group, RNG::rnd(10), 2);
        }
    }

    // build additional harvester (we want 2 harvesters in total)
    int harvesters = player->getAmountOfUnitsForType(unitTypeID::HARVESTER);
    if (harvesters < 2) {
        if (!hasMission(3)) {
            group = std::vector<s_groupKind>();
            group.push_back(s_groupKind{
                .buildType = eBuildType::UNIT,
                .type = unitTypeID::HARVESTER,
                .required = 1,
                .ordered = 0,
                .produced = 0,
            });
            addMission(PLAYERBRAINMISSION_IMPROVE_ECONOMY, group, RNG::rnd(25), 3);
        }
        else {
            // we already have mission 3, meaning we have the additional harvester.
            // If we have only 1 harvester than that means the harvester we got
            // from our refinery got destroyed. Rebuild that one; and assign that to mission "4".
            if (!hasMission(4)) {
                if (harvesters > 0) {
                    group = std::vector<s_groupKind>();
                    group.push_back(s_groupKind{
                        .buildType = eBuildType::UNIT,
                        .type = unitTypeID::HARVESTER,
                        .required = 1,
                        .ordered = 0,
                        .produced = 0,
                    });
                    // different mission ID
                    addMission(PLAYERBRAINMISSION_IMPROVE_ECONOMY, group, RNG::rnd(25), 4);
                }
            }
        }
    }
}

void cPlayerBrainCampaign::produceLevel3Missions(unitTypeID trikeKind, unitTypeID soldierKind, unitTypeID infantryKind)
{
    std::vector<s_groupKind> group = std::vector<s_groupKind>();
    if (!hasMission(0)) {
        if (player->getHouse() != houseID::HARKONNEN && player->getHouse() != houseID::SARDAUKAR) {
            group.push_back(s_groupKind{
                .buildType = eBuildType::UNIT,
                .type = unitTypeID::QUAD,
                .required = 1 + RNG::rnd(2),
                .ordered = 0,
                .produced = 0,
            });
            group.push_back(s_groupKind{
                .buildType = eBuildType::UNIT,
                .type = trikeKind,
                .required = 1 + RNG::rnd(1),
                .ordered = 0,
                .produced = 0,
            });
        }
        else {
            group.push_back(s_groupKind{
                .buildType = eBuildType::UNIT,
                .type = unitTypeID::QUAD,
                .required = 2 + RNG::rnd(3),
                .ordered = 0,
                .produced = 0,
            });
        }
        addMission(PLAYERBRAINMISSION_KIND_ATTACK, group, RNG::rnd(15), 0);
    }
    if (!hasMission(1)) {
        group = std::vector<s_groupKind>();

        group.push_back(s_groupKind{
            .buildType = eBuildType::UNIT,
            .type = soldierKind,
            .required = 1 + RNG::rnd(3),
            .ordered = 0,
            .produced = 0,
        });
        group.push_back(s_groupKind{
            .buildType = eBuildType::UNIT,
            .type = infantryKind,
            .required = 1 + RNG::rnd(2),
            .ordered = 0,
            .produced = 0,
        });
        addMission(PLAYERBRAINMISSION_KIND_ATTACK, group, RNG::rnd(10), 1);
    }
}

void cPlayerBrainCampaign::produceLevel2Missions(unitTypeID soldierKind, unitTypeID infantryKind)
{
    if (!hasMission(0)) {
        std::vector<s_groupKind> group = std::vector<s_groupKind>();
        group.push_back(s_groupKind{
            .buildType = eBuildType::UNIT,
            .type = soldierKind,
            .required = 2 + RNG::rnd(1),
            .ordered = 0,
            .produced = 0,
        });
        group.push_back(s_groupKind{
            .buildType = eBuildType::UNIT,
            .type = infantryKind,
            .required = 1 + RNG::rnd(1),
            .ordered = 0,
            .produced = 0,
        });
        addMission(PLAYERBRAINMISSION_KIND_ATTACK, group, RNG::rnd(10), 0);
    }
}

bool cPlayerBrainCampaign::hasMission(const int id)
{
    auto position = std::find_if(m_missions.begin(), m_missions.end(), [&id](const cPlayerBrainMission & mission) {
        return mission.getUniqueId() == id;
    });
    bool hasMission = position != m_missions.end();
    return hasMission;
}

void cPlayerBrainCampaign::addMission(ePlayerBrainMissionKind kind, const std::vector<s_groupKind> &group,
                                      int initialDelay,
                                      int id)
{
    cPlayerBrainMission someMission(player, kind, this, group, initialDelay, id);
    m_missions.push_back(someMission);
}

void cPlayerBrainCampaign::thinkState_Evaluate()
{
    log("thinkState_Evaluate()");

    if (player->getAmountOfStructuresForType(structureID::CONSTYARD) == 0) {
        // no constyards, endgame
        changeThinkStateTo(ePlayerBrainCampaignThinkState::PLAYERBRAIN_CAMPAIGN_STATE_ENDGAME);
        return;
    }

    // Re-iterate over all (pending) m_buildOrders - and check if we are still going to do that or we might want to
    // up/downplay some priorities and re-sort?
    // Example: Money is short, Harvester is in build queue, but not high in priority?

    // take a little rest, before going into a new loop again?
    m_TIMER_rest = m_aiParameters.shared.restTime;
    changeThinkStateTo(ePlayerBrainCampaignThinkState::PLAYERBRAIN_CAMPAIGN_STATE_REST);
}

void cPlayerBrainCampaign::thinkState_EndGame()
{
    // ...
//    char msg[255];
//    sprintf(msg, "cPlayerBrainCampaign::thinkState_EndGame(), for player [%d]", player->getId());
//    logbook(msg);
}

void cPlayerBrainCampaign::thinkState_ProcessBuildOrders()
{
    log("thinkState_ProcessBuildOrders()");

    // check if we can find a similar build order
    for (auto &buildOrder : m_buildOrders) {
        if (buildOrder.state != buildOrder::eBuildOrderState::PROCESSME)
            continue; // only process those which are marked

        d2tm_assert(buildOrder.buildId > -1 && "(cPlayerBrainCampaign) A build order with no buildId got in the m_buildOrders list, which is not allowed!");

        if (buildOrder.buildType == eBuildType::STRUCTURE) {
            if (player->canBuildStructure(toStructureID(buildOrder.buildId)) == eCantBuildReason::NONE) {
                if (player->startBuildingStructure(toStructureID(buildOrder.buildId))) {
                    buildOrder.state = buildOrder::eBuildOrderState::BUILDING;
                }
            }
        }
        else if (buildOrder.buildType == eBuildType::UNIT) {
            if (player->canBuildUnit(toUnitTypeID(buildOrder.buildId)) == eCantBuildReason::NONE) {
                if (player->startBuildingUnit(toUnitTypeID(buildOrder.buildId))) {
                    buildOrder.state = buildOrder::eBuildOrderState::REMOVEME;
                }
            }
        }
        else if (buildOrder.buildType == eBuildType::SPECIAL) {
            if (player->startBuildingSpecial(buildOrder.buildId)) {
                buildOrder.state = buildOrder::eBuildOrderState::REMOVEME;
            }
        }
    }

    // delete any m_buildOrders which are flagged to remove
    m_buildOrders.erase(
        std::remove_if(
            m_buildOrders.begin(),
            m_buildOrders.end(),
    [](const s_buildOrder &o) {
        return o.state == buildOrder::eBuildOrderState::REMOVEME;
    }),
    m_buildOrders.end()
    );

    if (player->isBuildingStructureAwaitingPlacement()) {
        structureID structureType = player->getStructureTypeBeingBuilt();
        for (auto &buildOrder : m_buildOrders) {
            if (buildOrder.buildType != eBuildType::STRUCTURE) {
                continue;
            }

            if (toStructureID(buildOrder.buildId) == structureType) {
                int iCll = buildOrder.placeAt;

                cBuildingListItem *pItem = player->getStructureBuildingListItemBeingBuilt();
                // no structure slot free: keep the order, so placing is retried once a slot frees up
                if (m_objects->getStructureFactory()->isStructureLimitReached() && !cStructureFactory::isModifyingTerrain(structureType)) break;

                player->placeItem(iCll, pItem);

                buildOrder.state = buildOrder::eBuildOrderState::REMOVEME;
                break;
            }
        }
    }

    changeThinkStateTo(ePlayerBrainCampaignThinkState::PLAYERBRAIN_CAMPAIGN_STATE_EVALUATE);
}

void cPlayerBrainCampaign::changeThinkStateTo(const ePlayerBrainCampaignThinkState &newState)
{
    log(std::format("changeThinkStateTo(), from {} to {}",
                    ePlayerBrainCampaignThinkStateString(m_thinkState),
                    ePlayerBrainCampaignThinkStateString(newState)));
    this->m_thinkState = newState;
}

void cPlayerBrainCampaign::thinkState_Rest()
{
    if (m_TIMER_rest > 0) {
        m_TIMER_rest--;
        log(std::format("thinkState_Rest(), rest {}", m_TIMER_rest));
        return;
    }

    // resting is done, now go into the scan base/missions/evaluate loop
    changeThinkStateTo(ePlayerBrainCampaignThinkState::PLAYERBRAIN_CAMPAIGN_STATE_SCAN_BASE);
}

void cPlayerBrainCampaign::onEntityDiscoveredEvent(const CommonEvent &event)
{
    bool wormsign = event.entityType == eBuildType::UNIT && toUnitTypeID(event.entitySpecificType) == unitTypeID::SANDWORM;
    if (m_state == ePlayerBrainState::PLAYERBRAIN_PEACEFUL) {
        if (!wormsign) {
            if (event.player == player) {
                // i discovered something
                if (event.entityType == eBuildType::UNIT) {
                    cUnit *pUnit = m_objects->getUnit(event.entityID);
                    if (pUnit->isValid() && !pUnit->getPlayer()->isSameTeamAs(player)) {
                        // found enemy unit
                        m_state = ePlayerBrainState::PLAYERBRAIN_ENEMY_DETECTED;
                        m_TIMER_rest = 0; // if we where still 'resting' then stop this now.
                        m_discoveredEnemyAtCell.insert(event.atCell);

                        if (m_centerOfBaseCell > -1 && m_objects->getMapGeometry()->distance(m_centerOfBaseCell, event.atCell) < m_aiParameters.shared.baseDefenseRadius) {
                            respondToThreat(pUnit, nullptr, event.atCell, m_aiParameters.shared.respondersWhenEnemyNearBase.roll());
                        }
                    }
                }
                else if (event.entityType == eBuildType::STRUCTURE) {
                    cAbstractStructure *pStructure = m_objects->getStructures()[event.entityID];
                    if (!pStructure->getPlayer()->isSameTeamAs(player)) {
                        // found enemy structure
                        m_state = ePlayerBrainState::PLAYERBRAIN_ENEMY_DETECTED;
                        m_TIMER_rest = 0; // if we where still 'resting' then stop this now.
                        m_discoveredEnemyAtCell.insert(event.atCell);
                    }
                }
            }
            else {
                // event.player == player who discovered something
                if (event.player == m_objects->getPlayer(AI_WORM)) {
                    // ignore anything that the WORM AI player detected.
                }
                else if (!event.player->isSameTeamAs(player)) {
                    if (event.entityType == eBuildType::UNIT) {
                        cUnit *pUnit = m_objects->getUnit(event.entityID);
                        // the other player discovered a unit of mine
                        if (pUnit->isValid() && pUnit->getPlayer() == player) {
                            // found my unit
                            m_state = ePlayerBrainState::PLAYERBRAIN_ENEMY_DETECTED;
                            m_TIMER_rest = 0; // if we where still 'resting' then stop this now.
                            m_discoveredEnemyAtCell.insert(pUnit->getCell());
                        }
                    }
                    else if (event.entityType == eBuildType::STRUCTURE) {
                        cAbstractStructure *pStructure = m_objects->getStructures()[event.entityID];
                        // the other player discovered a structure of mine
                        if (pStructure->getPlayer() == player) {
                            // found my structure
                            m_state = ePlayerBrainState::PLAYERBRAIN_ENEMY_DETECTED;
                            m_TIMER_rest = 0; // if we where still 'resting' then stop this now.
//                                m_discoveredEnemyAtCell.insert(pStructure.getCell());
                            // TODO: Record we have found an enemy structure...
                        }
                    }
                }
                else {
                    // discovered teammate... (do something else?)
                }
            }
        }
        else {

        }
    }
    else {
        if (!wormsign) {
            if (event.player == player) {
                // i discovered something
                if (event.entityType == eBuildType::UNIT) {
                    cUnit *pUnit = m_objects->getUnit(event.entityID);
                    if (pUnit->isValid() && !pUnit->getPlayer()->isSameTeamAs(player)) {
                        if (m_centerOfBaseCell > -1 && m_objects->getMapGeometry()->distance(m_centerOfBaseCell, event.atCell) < m_aiParameters.shared.baseDefenseRadius) {
                            respondToThreat(pUnit, nullptr, event.atCell, m_aiParameters.shared.respondersWhenEnemyNearBase.roll());
                        }
                    }
                }
            }
        }
    }
}

void cPlayerBrainCampaign::thinkFast()
{
    for (auto &mission : m_missions) {
        mission.thinkFast();
    }
}

void cPlayerBrainCampaign::log(const std::string &txt)
{
    player->log(std::format(
                    "cPlayerBrainCampaign [m_state={}, m_TIMER_rest={}] | {}",
                    ePlayerBrainStateString(m_state),
                    this->m_TIMER_rest,
                    txt)
               );
}

void cPlayerBrainCampaign::respondToThreat(cUnit *threat, cUnit *victim, int cellOriginOfThreat, int maxUnitsToOrder)
{
    cRespondToThreatAction(this->player, threat, victim, cellOriginOfThreat, maxUnitsToOrder).execute();
}
}