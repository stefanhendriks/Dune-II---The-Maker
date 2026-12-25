/**
 * @file cPlayerBrainSkirmish.cpp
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

#include "include/PerfLog.hpp"
#include "cPlayerBrainSkirmish.h"
#include "PlayerAIBlackboard.hpp"
#include "cPlayerBrainRules.h"
#include "gameobjects/structures/StructureID.hpp"
#include "context/cInfoContext.h"
#include "context/cGameObjectContext.h"
#include "game/cGameSettings.h"
#include "game/cEventEmitter.h"
#include "include/sGameServices.h"
#include "actions/cRespondToThreatAction.h"
//#include "gameobjects/particles/cParticles.h"
#include "gameobjects/structures/cStructures.h"
#include "utils/cStructureUtils.h"
#include "gameobjects/units/cUnits.h"
#include "include/enums/BuildEnums.h"
#include "gameobjects/map/cMap.h"
#include "gameobjects/players/cPlayer.h"
#include "gameobjects/players/cPlayers.h"
#include "utils/common.h"
#include "utils/RNG.hpp"
#include "utils/Log.h"
#include <format>
#include "include/cAssert.h"

#include <algorithm>

#include "gameobjects/structures/cStructureFactory.h"
#include "gameobjects/cSpecialInfos.h"
#include "include/sGameEvent.h"
#include "gameobjects/units/UnitTypeID.hpp"
#include "gameobjects/players/brains/cPlayerBrainCampaign.h"
#include "include/sDataCampaign.h"

namespace brains {

std::unique_ptr<cPlayerBrain> createSkirmishBrain(cPlayer *player, bool noRules)
{
    if (noRules) {
        // a skirmish has no mission: the old brain plays the scripts of the last campaign mission
        static s_DataCampaign skirmishCampaign{houseID::INVALID, 0, LAST_CAMPAIGN_MISSION};
        return std::make_unique<cPlayerBrainCampaign>(player, &skirmishCampaign);
    }
    return std::make_unique<cPlayerBrainRules>(player, cPlayerBrainRules::Rules::SKIRMISH);
}

cPlayerBrainSkirmish::cPlayerBrainSkirmish(cPlayer *player) :
    cPlayerBrain(player),
    m_state(ePlayerBrainState::PLAYERBRAIN_PEACEFUL),
    m_thinkState(ePlayerBrainSkirmishThinkState::PLAYERBRAIN_SKIRMISH_STATE_REST)
{
    d2tm_assert(player != nullptr);
//         timer is subtracted every 100 ms with 1 (ie, 10 == 10*100 = 1000ms == 1 second)
//         10*60 -> 1 minute. * 4 -> 4 minutes
//        m_TIMER_rest = (10 * 60) * 4;
    m_TIMER_rest = RNG::rnd(m_aiParameters.skirmish.initialRestRandom); // todo: based on difficulty?
    m_TIMER_produceMissionCooldown = 0;
    m_TIMER_ai = 0; // increased every 100 ms with 1. (ie 10 ticks is 1 second)

    // These are all kinds of things we can use to influence AI's behavior
    int multiplier = m_aiParameters.skirmish.considerAdditionalRefineryMultiplier.roll(); // TODO: base this on difficulty setting?
    m_MOMENT_whenToBuildAdditionalRefinery = m_aiParameters.skirmish.considerAdditionalRefineryAfter * multiplier;
    int randomizer = m_aiParameters.skirmish.mayBuildAdditionalUnitsOffset.roll(); // TODO: base this on difficulty setting?
    m_TIMER_mayBuildAdditionalUnits = m_aiParameters.skirmish.mayBuildAdditionalUnitsAfter + randomizer;
    m_TIMER_additionalUnitsCooldown = 0;
    m_eagernessToBuildRandomUnits = m_aiParameters.skirmish.eagernessToBuildRandomUnits; // TODO: base this on difficulty setting?
    m_idealRefineriesCount = m_aiParameters.skirmish.idealRefineries.roll(); // TODO: base this on difficulty setting?
    m_idealHarvesterCount = m_idealRefineriesCount * m_aiParameters.skirmish.harvestersPerRefinery + RNG::rnd(m_aiParameters.skirmish.idealHarvestersRandomExtra); // TODO: base this on difficulty setting?
    m_idealCarryallCount = m_aiParameters.skirmish.idealCarryalls.roll(); // TODO: base this on difficulty setting?
    m_idealOrnisCount = m_aiParameters.skirmish.idealOrnithopters.roll(); // TODO: base this on difficulty setting?

    m_myBase = std::vector<s_structurePosition>();
    m_buildOrders = std::vector<s_buildOrder>();
    m_discoveredEnemyAtCell = std::set<int>();
    m_economyState = ePlayerBrainSkirmishEconomyState::PLAYERBRAIN_ECONOMY_STATE_NORMAL;
    m_economyScore = m_aiParameters.skirmish.initialEconomyScore;
    m_centerOfBaseCell = 0;

    // see cPlayerBrain: a player may not have its infos yet
    if (player->getInfos() != nullptr) {
        m_ruleRunner = AIRuleRunner(player->getInfos()->getSkirmishRules(), 0); // a skirmish has no missions
    }
}

void cPlayerBrainSkirmish::serviceInit(sGameServices* services)
{
    cPlayerBrain::serviceInit(services);
    if (m_settings->isNoAiRest()) {
        m_TIMER_rest = m_aiParameters.shared.restTimeWhenNoAiRest;
    }
    m_blackboard = std::make_unique<PlayerAIBlackboard>(player, m_objects, m_basePlan, m_squads, m_reservation, m_aiParameters.missions, m_enemyDetected, nullptr, nullptr, &m_TIMER_ai);
    m_commander = std::make_unique<PlayerAICommander>(player, m_objects, m_basePlan, m_squads, m_reservation, m_aiParameters.missions, *this);
}

cPlayerBrainSkirmish::~cPlayerBrainSkirmish()
{
    m_discoveredEnemyAtCell.clear();
    m_buildOrders.clear();
    m_myBase.clear();
    m_missions.clear();
}

std::optional<RunnerSnapshot> cPlayerBrainSkirmish::ruleSnapshot() const
{
    RunnerSnapshot snapshot = m_ruleRunner.snapshot(m_scriptMemory, m_blackboard.get());
    snapshot.squads = squadSnapshots(m_squads);
    return snapshot;
}

void cPlayerBrainSkirmish::think()
{
    thinkUnitsEjectedFromRepair();
    m_TIMER_ai++;
    const perf::PerfScope perfScope(perf::Part::BrainDecide, perf::PLAYER_OF_PARENT);
    // in the end game (no construction yard left) only the code below plays
    if (m_thinkState != ePlayerBrainSkirmishThinkState::PLAYERBRAIN_SKIRMISH_STATE_ENDGAME) {
        m_enemyDetected = m_state == ePlayerBrainState::PLAYERBRAIN_ENEMY_DETECTED;
        m_ruleRunner.think(*m_blackboard, m_scriptMemory, *m_commander, false);
    }
    // for now use a switch statement for this state machine. If we need anything
    // more sophisticated we can always use the State Pattern.
    switch (m_thinkState) {
        case ePlayerBrainSkirmishThinkState::PLAYERBRAIN_SKIRMISH_STATE_REST:
            thinkState_Rest();
            return;
        case ePlayerBrainSkirmishThinkState::PLAYERBRAIN_SKIRMISH_STATE_BASE:
            thinkState_Base();
            return;
        case ePlayerBrainSkirmishThinkState::PLAYERBRAIN_SKIRMISH_STATE_MISSIONS:
            thinkState_Missions();
            return;
        case ePlayerBrainSkirmishThinkState::PLAYERBRAIN_SKIRMISH_STATE_PROCESS_BUILDORDERS:
            thinkState_ProcessBuildOrders();
            return;
        case ePlayerBrainSkirmishThinkState::PLAYERBRAIN_SKIRMISH_STATE_EVALUATE:
            thinkState_Evaluate();
            return;
        case ePlayerBrainSkirmishThinkState::PLAYERBRAIN_SKIRMISH_STATE_ENDGAME:
            thinkState_EndGame();
            return;
    }

    log("think() - FINISHED");
}

void cPlayerBrainSkirmish::addBuildOrder(s_buildOrder order)
{
    // check if we can find a similar build order
    if (order.buildType == eBuildType::STRUCTURE) {
        for (auto &buildOrder : m_buildOrders) {
            if (buildOrder.buildType != order.buildType) continue;
            if (buildOrder.buildId != order.buildId) continue;

            if (order.buildType == eBuildType::STRUCTURE) {
                if (buildOrder.placeAt != order.placeAt) continue;
            }

            // found same, if so, then simply increase priority?
            //        buildOrder.priority++;
            return; // stop
        }
    }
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

void cPlayerBrainSkirmish::onNotifyGameEvent(const s_GameEvent &event)
{
    switch (event.eventType) {
        case eGameEventType::GAME_EVENT_DESTROYED:
            if (const auto *commonEvent = std::get_if<CommonEvent>(&event.data)) {
                if ((commonEvent->player == player) && (commonEvent->entityType == eBuildType::STRUCTURE)) {
                    onMyStructureDestroyed(*commonEvent);
                }
            } else {
                Logger::warn(COMP_AI, "cPlayerBrainSkirmish::onNotifyGameEvent", "GAME_EVENT_DESTROYED did not carry a CommonEvent");
            }
            break;
        case eGameEventType::GAME_EVENT_CREATED:
            if (const auto *commonEvent = std::get_if<CommonEvent>(&event.data)) {
                if ((commonEvent->player == player) && (commonEvent->entityType == eBuildType::STRUCTURE)) {
                    onMyStructureCreated(*commonEvent);
                }
            } else {
                Logger::warn(COMP_AI, "cPlayerBrainSkirmish::onNotifyGameEvent", "GAME_EVENT_CREATED did not carry a CommonEvent");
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
                Logger::warn(COMP_AI, "cPlayerBrainSkirmish::onNotifyGameEvent", "GAME_EVENT_DAMAGED did not carry a DamagedEvent");
            }
            break;
        case eGameEventType::GAME_EVENT_DECAY:
            if (const auto *commonEvent = std::get_if<CommonEvent>(&event.data)) {
                if ((commonEvent->player == player) && (commonEvent->entityType == eBuildType::STRUCTURE)) {
                    onMyStructureDecayed(*commonEvent);
                }
            } else {
                Logger::warn(COMP_AI, "cPlayerBrainSkirmish::onNotifyGameEvent", "GAME_EVENT_DECAY did not carry a CommonEvent");
            }
            // should repair when under 75%?
            break;
        case eGameEventType::GAME_EVENT_DISCOVERED:
            if (const auto *commonEvent = std::get_if<CommonEvent>(&event.data)) {
                onEntityDiscoveredEvent(*commonEvent);
            } else {
                Logger::warn(COMP_AI, "cPlayerBrainSkirmish::onNotifyGameEvent", "GAME_EVENT_DISCOVERED did not carry a CommonEvent");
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

void cPlayerBrainSkirmish::onMyStructureCreated(const CommonEvent &event)
{
    // a structure was created, update our baseplan
    cAbstractStructure *pStructure = m_objects->getStructures()[event.entityID];

    if (toStructureID(event.entitySpecificType) == structureID::PALACE) {
        // built a palace, create super weapon missions asap!
        m_TIMER_produceMissionCooldown = 0;
    }

    int placedAtCell = pStructure->getCell();
    bool foundExistingStructureInBase = false;
    for (auto &structurePosition : m_myBase) {
        if (!structurePosition.isDestroyed) continue; // not destroyed, hence cannot be rebuilt

        if (structurePosition.cell == placedAtCell) {
            if (structurePosition.type == toStructureID(event.entitySpecificType)) {
                // same structure type, at same place
                structurePosition.structureId = event.entityID;
                structurePosition.isDestroyed = false; // no longer destroyed!
                foundExistingStructureInBase = true;
            }
            else {
                // different structure type, but same place! So our base layout no longer matches up.
                structurePosition.structureId = event.entityID;
                structurePosition.type = structurePosition.type; // overwrite type
                structurePosition.isDestroyed = false; // overwrite type
            }
        }
    }

    if (!foundExistingStructureInBase) {
        log(std::format("cPlayerBrainSkirmish::onNotifyGameEvent() - concluded to add structure {} to base register:",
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

void cPlayerBrainSkirmish::onMyStructureDestroyed(const CommonEvent &event)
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

void cPlayerBrainSkirmish::onMyStructureAttacked(const DamagedEvent &event)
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

void cPlayerBrainSkirmish::respondToThreat(cUnit *threat, cUnit *victim, int cellOriginOfThreat, int maxUnitsToOrder)
{
    const perf::PerfScope perfScope(perf::Part::ActAttack, perf::PLAYER_OF_PARENT);
    // when we pass in a cell here by accident, it gets easily > 20
    d2tm_assert(maxUnitsToOrder < 20 && "Are you sure you used the correct parameter here?");

    cRespondToThreatAction(this->player, threat, victim, cellOriginOfThreat, maxUnitsToOrder).execute();
}

void cPlayerBrainSkirmish::onMyStructureDecayed(const CommonEvent &event)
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

void cPlayerBrainSkirmish::thinkState_Base()
{
    const perf::PerfScope perfScope(perf::Part::ActBuild, perf::PLAYER_OF_PARENT);
    log("thinkState_ScanBase()");

    // structure placement is done in thinkState_ProcessBuildOrders() !

    bool economyAllowsUpgrade = m_economyState == PLAYERBRAIN_ECONOMY_STATE_NORMAL
                                || m_economyState == PLAYERBRAIN_ECONOMY_STATE_GOOD;
    if (player->hasEnoughCreditsFor(m_aiParameters.skirmish.unitUpgradeMinCredits) && economyAllowsUpgrade) {
        // we have money to do a (unit) upgrade, structure sUpgradeInfo are done via the "thinkAboutNextStructure" thing
        // which will enforce an upgrade via that path
        if (player->startUpgradingForUnitIfPossible(unitTypeID::QUAD)) {
            return;
        }

        if (player->startUpgradingForUnitIfPossible(unitTypeID::TROOPERS)) {
            return;
        }

        if (player->startUpgradingForUnitIfPossible(unitTypeID::INFANTRY)) {
            return;
        }

        if (player->startUpgradingForUnitIfPossible(unitTypeID::MCV)) {
            return;
        }

        if (player->startUpgradingForUnitIfPossible(unitTypeID::LAUNCHER)) {
            return;
        }

        if (player->startUpgradingForUnitIfPossible(unitTypeID::SIEGETANK)) {
            return;
        }

        if (player->startUpgradingForUnitIfPossible(unitTypeID::ORNITHOPTER)) {
            return;
        }

        if (player->startUpgradingForUnitIfPossible(unitTypeID::SONICTANK)) {
            return;
        }

        if (player->startUpgradingForUnitIfPossible(unitTypeID::DEVIATOR)) {
            return;
        }

        if (player->startUpgradingForUnitIfPossible(unitTypeID::DEVASTATOR)) {
            return;
        }
    }

    if (player->hasAtleastOneStructure(structureID::CONSTYARD)) {
        if (!player->isBuildingStructure() &&
                !player->isUpgradingConstyard() &&
                !player->isBuildingStructureAwaitingPlacement() &&
                !hasBuildOrderQueuedForStructure()) {
            // think about what structure to build AND where to place it

            const s_SkirmishPlayer_PlaceForStructure &result = thinkAboutNextStructureToBuildAndPlace();
            // add it to the build queue

            if (result.structureType != structureID::INVALID && result.cell > -1) {
                addBuildOrder(s_buildOrder{
                    .buildType = STRUCTURE,
                    .priority = 1,
                    .buildId = std::to_underlying(result.structureType),
                    .placeAt = result.cell,
                    .state = buildOrder::PROCESSME,
                });
            }
        }
    }

    // reset timer (for the next time we end up here)
    changeThinkStateTo(ePlayerBrainSkirmishThinkState::PLAYERBRAIN_SKIRMISH_STATE_MISSIONS);
}

void cPlayerBrainSkirmish::thinkState_Missions()
{
    log("thinkState_Missions()");
    std::optional<perf::PerfScope> perfScope;
    perfScope.emplace(perf::Part::ActAttack, perf::PLAYER_OF_PARENT);

    if (m_settings->isDebugMode()) {
        log("Missions - before deleting");
        logMissions();
    }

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

    if (m_settings->isDebugMode()) {
        log("Missions - after deleting - before produceMissions()");
        logMissions();
    }

    produceMissions();

    if (m_settings->isDebugMode()) {
        log("Missions - after produceMissions()");
        logMissions();
    }

    perfScope.reset();
    perfScope.emplace(perf::Part::ActProduce, perf::PLAYER_OF_PARENT);
    if (m_TIMER_ai > m_TIMER_mayBuildAdditionalUnits) {
        if (m_economyState == PLAYERBRAIN_ECONOMY_STATE_BAD) {
            // build additional harvesters and carryalls
            if (player->getAmountOfUnitsForType(unitTypeID::HARVESTER) < m_aiParameters.skirmish.badEconomyMinHarvesters) {
                buildUnitIfICanAndNotAlreadyQueued(unitTypeID::HARVESTER);
            }
            if (player->getAmountOfUnitsForType(unitTypeID::CARRYALL) < m_aiParameters.skirmish.badEconomyMinCarryalls) {
                buildUnitIfICanAndNotAlreadyQueued(unitTypeID::CARRYALL);
            }
        }
        else if (m_economyState == PLAYERBRAIN_ECONOMY_STATE_IMPROVE) {
            // build additional harvesters and carryalls
            if (player->getAmountOfUnitsForType(unitTypeID::HARVESTER) < m_idealHarvesterCount) {
                buildUnitIfICanAndNotAlreadyQueued(unitTypeID::HARVESTER);
            }
            if (player->getAmountOfUnitsForType(unitTypeID::CARRYALL) < m_idealCarryallCount) {
                buildUnitIfICanAndNotAlreadyQueued(unitTypeID::CARRYALL);
            }
        }
        else {
            if (mayBuildAdditionalResources()) {
                int chance = m_eagernessToBuildRandomUnits + (m_economyState == PLAYERBRAIN_ECONOMY_STATE_GOOD ? m_aiParameters.skirmish.additionalUnitsChanceBonusGoodEconomy : m_aiParameters.skirmish.additionalUnitsChanceBonusOtherEconomy);

                // time to try again... randomized (TODO: Can be difficulty setting?)
                m_TIMER_additionalUnitsCooldown += RNG::rnd(m_aiParameters.skirmish.additionalUnitsCooldownRandom);

                log(std::format("mayBuildAdditionalResources(): Will attempt to build additional resources. Chance = {}, new coolDown = {}", chance, m_TIMER_additionalUnitsCooldown));

                // build units, as long as we have some money on the bank.
                // these units are produced without a mission.
                if (RNG::rnd(100) < chance) {
                    // when the player has it, it will be build
                    buildUnitIfICanAndNotAlreadyQueued(unitTypeID::SONICTANK);
                    buildUnitIfICanAndNotAlreadyQueued(unitTypeID::DEVIATOR);
                    buildUnitIfICanAndNotAlreadyQueued(unitTypeID::DEVASTATOR);
                }
                if (RNG::rnd(100) < chance) {
                    if (player->getAmountOfUnitsForType(unitTypeID::SIEGETANK) < m_aiParameters.skirmish.additionalUnitsMaxSiegeTanks) {
                        buildUnitIfICanAndNotAlreadyQueued(unitTypeID::SIEGETANK);
                    }
                }
                if (RNG::rnd(100) < chance) {
                    if (player->getAmountOfUnitsForType(unitTypeID::LAUNCHER) < m_aiParameters.skirmish.additionalUnitsMaxLaunchers) {
                        buildUnitIfICanAndNotAlreadyQueued(unitTypeID::LAUNCHER);
                    }
                }
                if (RNG::rnd(100) < chance) {
                    if (player->getAmountOfUnitsForType(unitTypeID::QUAD) < m_aiParameters.skirmish.additionalUnitsMaxQuads) {
                        buildUnitIfICanAndNotAlreadyQueued(unitTypeID::QUAD);
                    }
                }
                if (RNG::rnd(100) < chance) {
                    if (player->getAmountOfUnitsForType(unitTypeID::TANK) < m_aiParameters.skirmish.additionalUnitsMaxTanks) {
                        buildUnitIfICanAndNotAlreadyQueued(unitTypeID::TANK);
                    }
                }
                if (RNG::rnd(100) < chance) {
                    if (player->getAmountOfUnitsForType(unitTypeID::ORNITHOPTER) < m_idealOrnisCount) {
                        buildUnitIfICanAndNotAlreadyQueued(unitTypeID::ORNITHOPTER);
                    }
                }
                if (RNG::rnd(100) < chance) {
                    if (player->getAmountOfUnitsForType(unitTypeID::HARVESTER) < m_idealHarvesterCount) {
                        buildUnitIfICanAndNotAlreadyQueued(unitTypeID::HARVESTER);
                    }
                }
                if (RNG::rnd(100) < chance) {
                    if (player->getAmountOfUnitsForType(unitTypeID::CARRYALL) < m_idealCarryallCount) {
                        buildUnitIfICanAndNotAlreadyQueued(unitTypeID::CARRYALL);
                    }
                }
            }
        }
    }

    changeThinkStateTo(ePlayerBrainSkirmishThinkState::PLAYERBRAIN_SKIRMISH_STATE_PROCESS_BUILDORDERS);
}

void cPlayerBrainSkirmish::logMissions()
{
    for (auto &mission : m_missions) {
        mission.log("Exists");
    }
}

void cPlayerBrainSkirmish::buildUnitIfICanAndNotAlreadyQueued(unitTypeID type)
{
    if (player->canBuildUnitBool(type) && !hasBuildOrderQueuedForUnit(std::to_underlying(type))) {
        addBuildOrderForUnit(type);
    }
}

void cPlayerBrainSkirmish::addBuildOrderForUnit(unitTypeID type)
{
    addBuildOrder(s_buildOrder{
        .buildType = UNIT,
        .priority = 0,
        .buildId = std::to_underlying(type),
        .placeAt = -1,
        .state = buildOrder::PROCESSME,
    });
}

void cPlayerBrainSkirmish::produceMissions()
{
    // super weapon missions are required to be active at all times.
    produceSuperWeaponMissionsWhenApplicable();

    // if cooldown is set, do that, so we don't spam missions in a very short amount of time
    if (m_TIMER_produceMissionCooldown > 0) {
        log(std::format("m_TIMER_produceMissionCooldown [{}] is in effect.", m_TIMER_produceMissionCooldown));
        m_TIMER_produceMissionCooldown--;
        return;
    }

    unitTypeID scoutingUnitType = player->getScoutingUnitType();

    if (m_economyState == ePlayerBrainSkirmishEconomyState::PLAYERBRAIN_ECONOMY_STATE_IMPROVE) {
        produceEconomyImprovingMissions();
        return; // bail, because we don't want to build additional things that might worsen economy at this point
    }

    if (m_economyState == PLAYERBRAIN_ECONOMY_STATE_BAD) {
        log("produceMissions() - aborting because economy state is BAD");
        return; // do nothing for now
    }

    if (m_state == ePlayerBrainState::PLAYERBRAIN_PEACEFUL) {
        produceMissionsDuringPeacetime(scoutingUnitType);
    }
    else if (m_state == ePlayerBrainState::PLAYERBRAIN_ENEMY_DETECTED) {
        produceMissionsWhenEnemyDetected();
    }
}

void cPlayerBrainSkirmish::produceEconomyImprovingMissions()
{
    int idealAmountHarvesters = player->getAmountOfStructuresForType(structureID::REFINERY) * m_aiParameters.skirmish.harvestersPerRefinery;
    int amountOfHarvesters = player->getAmountOfUnitsForType(unitTypeID::HARVESTER);
    if (player->hasAtleastOneStructure(structureID::HEAVYFACTORY)) {
        if (amountOfHarvesters < idealAmountHarvesters) {
            if (!hasMission(MISSION_IMPROVE_ECONOMY_BUILD_ADDITIONAL_HARVESTER)) {
                std::vector<s_groupKind> group = std::vector<s_groupKind>();
                group.push_back(s_groupKind{
                    .buildType = UNIT,
                    .type = unitTypeID::HARVESTER,
                    .required = m_aiParameters.skirmish.harvestersPerEconomyMission,
                    .ordered = 0,
                    .produced = 0,
                });
                addMission(PLAYERBRAINMISSION_IMPROVE_ECONOMY, group, RNG::rnd(m_aiParameters.skirmish.missionDelayRandom), MISSION_IMPROVE_ECONOMY_BUILD_ADDITIONAL_HARVESTER);
            }
        }
    }

    if (player->hasAtleastOneStructure(structureID::HIGHTECH)) {
        if (player->getAmountOfUnitsForType(unitTypeID::CARRYALL) < m_idealCarryallCount) {
            if (!hasMission(MISSION_IMPROVE_ECONOMY_BUILD_ADDITIONAL_CARRYALL)) {
                std::vector<s_groupKind> group = std::vector<s_groupKind>();
                group.push_back(s_groupKind{
                    .buildType = UNIT,
                    .type = unitTypeID::CARRYALL,
                    .required = m_aiParameters.skirmish.carryallsPerEconomyMission,
                    .ordered = 0,
                    .produced = 0,
                });
                addMission(PLAYERBRAINMISSION_IMPROVE_ECONOMY, group, RNG::rnd(m_aiParameters.skirmish.missionDelayRandom), MISSION_IMPROVE_ECONOMY_BUILD_ADDITIONAL_CARRYALL);
            }
        }
    }
    // focus on economy first, before anything else
}

void cPlayerBrainSkirmish::produceSuperWeaponMissionsWhenApplicable()
{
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

void cPlayerBrainSkirmish::produceMissionsWhenEnemyDetected()
{
    if (!hasMission(MISSION_ATTACK1)) {
        produceSkirmishGroundAttackMission(MISSION_ATTACK1);
    }
    else if (!hasMission(MISSION_ATTACK2)) {
        produceSkirmishGroundAttackMission(MISSION_ATTACK2);
    }
    else if (!hasMission(MISSION_ATTACK3)) {
        produceSkirmishGroundAttackMission(MISSION_ATTACK3);
    }
    else if (!hasMission(MISSION_ATTACK4)) {
        produceSkirmishGroundAttackMission(MISSION_ATTACK4);
    }

    if (!hasMission(MISSION_GUARDFORCE) && player->canBuildUnitBool(unitTypeID::QUAD) && player->canBuildUnitBool(unitTypeID::TANK)) {
        // add a minimum defending force
        std::vector<s_groupKind> group = std::vector<s_groupKind>();
        group.push_back(s_groupKind{
            .buildType = UNIT,
            .type = unitTypeID::QUAD,
            .required = m_aiParameters.skirmish.guardForceQuads,
            .ordered = 0,
            .produced = 0,
        });
        group.push_back(s_groupKind{
            .buildType = UNIT,
            .type = unitTypeID::TANK,
            .required = m_aiParameters.skirmish.guardForceTanks,
            .ordered = 0,
            .produced = 0,
        });
        addMission(PLAYERBRAINMISSION_KIND_DEFEND, group, RNG::rnd(m_aiParameters.skirmish.missionDelayRandom), MISSION_GUARDFORCE);
    }

    // separate mission for air attacks
    if (!hasMission(MISSION_ATTACK5)) {
        if (player->canBuildUnitBool(unitTypeID::ORNITHOPTER)) {
            std::vector<s_groupKind> group = std::vector<s_groupKind>();
            group.push_back(s_groupKind{
                .buildType = UNIT,
                .type = unitTypeID::ORNITHOPTER,
                .required = m_aiParameters.skirmish.airAttackOrnithopters.roll(),
                .ordered = 0,
                .produced = 0,
            });
            addMission(PLAYERBRAINMISSION_KIND_ATTACK, group, RNG::rnd(m_aiParameters.skirmish.missionDelayRandom),
                       MISSION_ATTACK5);
        }
    }
}

void cPlayerBrainSkirmish::produceMissionsDuringPeacetime(unitTypeID scoutingUnitType)
{
    if (player->canBuildUnitBool(scoutingUnitType)) {
        if (!hasMission(MISSION_SCOUT1)) {
            // add scouting mission
            std::vector<s_groupKind> group = std::vector<s_groupKind>();
            group.push_back(s_groupKind{
                .buildType = UNIT,
                .type = scoutingUnitType,
                .required = m_aiParameters.skirmish.scoutsPerScoutMission,
                .ordered = 0,
                .produced = 0,
            });

            addMission(PLAYERBRAINMISSION_KIND_EXPLORE, group, RNG::rnd(m_aiParameters.skirmish.missionDelayRandom),
                       MISSION_SCOUT1);
        }
        else if (!hasMission(MISSION_SCOUT2)) {
            // add scouting mission
            std::vector<s_groupKind> group = std::vector<s_groupKind>();
            group.push_back(s_groupKind{
                .buildType = UNIT,
                .type = scoutingUnitType,
                .required = m_aiParameters.skirmish.scoutsPerScoutMission,
                .ordered = 0,
                .produced = 0,
            });

            addMission(PLAYERBRAINMISSION_KIND_EXPLORE, group, RNG::rnd(m_aiParameters.skirmish.missionDelayRandom),
                       MISSION_SCOUT2);
        }
        else if (!hasMission(MISSION_SCOUT3)) {
            // add scouting mission
            std::vector<s_groupKind> group = std::vector<s_groupKind>();
            group.push_back(s_groupKind{
                .buildType = UNIT,
                .type = scoutingUnitType,
                .required = m_aiParameters.skirmish.scoutsPerScoutMission,
                .ordered = 0,
                .produced = 0,
            });

            addMission(PLAYERBRAINMISSION_KIND_EXPLORE, group, RNG::rnd(m_aiParameters.skirmish.missionDelayRandom), MISSION_SCOUT3);
        }
    }

    if (!hasMission(MISSION_GUARDFORCE) && player->canBuildUnitBool(unitTypeID::QUAD) && player->canBuildUnitBool(unitTypeID::TANK)) {
        // add defending force
        std::vector<s_groupKind> group = std::vector<s_groupKind>();
        group.push_back(s_groupKind{
            .buildType = UNIT,
            .type = unitTypeID::QUAD,
            .required = m_aiParameters.skirmish.guardForceQuads,
            .ordered = 0,
            .produced = 0,
        });
        group.push_back(s_groupKind{
            .buildType = UNIT,
            .type = unitTypeID::TANK,
            .required = m_aiParameters.skirmish.guardForceTanks,
            .ordered = 0,
            .produced = 0,
        });
        addMission(PLAYERBRAINMISSION_KIND_DEFEND, group, RNG::rnd(m_aiParameters.skirmish.missionDelayRandom), MISSION_GUARDFORCE);
    }
}

void cPlayerBrainSkirmish::produceSkirmishGroundAttackMission(int missionId)
{
    log(std::format("produceSkirmishGroundAttackMission for mission id %d - called", missionId));
    std::vector<s_groupKind> group = std::vector<s_groupKind>();
    int smallChance = m_aiParameters.skirmish.groundAttackSmallChance;
    int normalChance = m_aiParameters.skirmish.groundAttackNormalChance;
    int bigChance = m_aiParameters.skirmish.groundAttackBigChance;

    if (player->getCredits() > m_aiParameters.skirmish.groundAttackRichCredits) {
        // we can afford a bit more, so up the chances
        smallChance *= m_aiParameters.skirmish.groundAttackRichChanceMultiplier;
        normalChance *= m_aiParameters.skirmish.groundAttackRichChanceMultiplier;
        bigChance *= m_aiParameters.skirmish.groundAttackRichChanceMultiplier;
    }
    else if (player->getCredits() > m_aiParameters.skirmish.groundAttackWealthyCredits) {
        // we can afford a bit more, so up the chances
        smallChance *= m_aiParameters.skirmish.groundAttackWealthyChanceMultiplier;
        normalChance *= m_aiParameters.skirmish.groundAttackWealthyChanceMultiplier;
        bigChance *= m_aiParameters.skirmish.groundAttackWealthyChanceMultiplier;
    }

    if (RNG::rnd(100) < normalChance && player->canBuildUnitBool(unitTypeID::SIEGETANK)) {
        group.push_back(s_groupKind{
            .buildType = UNIT,
            .type = unitTypeID::SIEGETANK,
            .required = m_aiParameters.skirmish.groundAttackSiegeTanks.roll(),
            .ordered = 0,
            .produced = 0,
        });
    }

    if (RNG::rnd(100) < smallChance && player->hasAtleastOneStructure(structureID::WOR)) {
        unitTypeID trooperUnit = unitTypeID::TROOPER;
        if (player->canBuildUnitBool(unitTypeID::TROOPERS)) {
            trooperUnit = unitTypeID::TROOPERS;
        }
        group.push_back(s_groupKind{
            .buildType = UNIT,
            .type = trooperUnit,
            .required = m_aiParameters.skirmish.groundAttackTroopers.roll(),
            .ordered = 0,
            .produced = 0,
        });
    }

    if (RNG::rnd(100) < smallChance && player->hasAtleastOneStructure(structureID::BARRACKS)) {
        unitTypeID infantryUnit = unitTypeID::INFANTRY;
        if (player->canBuildUnitBool(unitTypeID::INFANTRY)) {
            infantryUnit = unitTypeID::INFANTRY;
        }
        group.push_back(s_groupKind{
            .buildType = UNIT,
            .type = infantryUnit,
            .required = m_aiParameters.skirmish.groundAttackInfantry.roll(),
            .ordered = 0,
            .produced = 0,
        });
    }

    if (RNG::rnd(100) < bigChance && player->canBuildUnitBool(unitTypeID::LAUNCHER)) {
        group.push_back(s_groupKind{
            .buildType = UNIT,
            .type = unitTypeID::LAUNCHER,
            .required = m_aiParameters.skirmish.groundAttackLaunchers.roll(),
            .ordered = 0,
            .produced = 0,
        });
    }

    if (RNG::rnd(100) < bigChance && player->canBuildUnitBool(unitTypeID::TANK)) {
        group.push_back(s_groupKind{
            .buildType = UNIT,
            .type = unitTypeID::TANK,
            .required = m_aiParameters.skirmish.groundAttackTanks.roll(),
            .ordered = 0,
            .produced = 0,
        });
    }

    unitTypeID scoutingUnitType = player->getScoutingUnitType();
    if (RNG::rnd(100) < smallChance && player->canBuildUnitBool(scoutingUnitType)) {
        group.push_back(s_groupKind{
            .buildType = UNIT,
            .type = scoutingUnitType,
            .required = m_aiParameters.skirmish.groundAttackScouts.roll(),
            .ordered = 0,
            .produced = 0,
        });
    }

    if (unitTypeID::QUAD != scoutingUnitType && player->canBuildUnitBool(unitTypeID::QUAD) && RNG::rnd(100) < normalChance) {
        group.push_back(s_groupKind{
            .buildType = UNIT,
            .type = unitTypeID::QUAD,
            .required = m_aiParameters.skirmish.groundAttackQuads.roll(),
            .ordered = 0,
            .produced = 0,
        });
    }

    unitTypeID specialType = player->getSpecialUnitType();
    if (RNG::rnd(100) < normalChance && player->canBuildUnitBool(specialType)) {
        group.push_back(s_groupKind{
            .buildType = UNIT,
            .type = specialType,
            .required = m_aiParameters.skirmish.groundAttackSpecialUnits.roll(),
            .ordered = 0,
            .produced = 0,
        });
    }

    addMission(PLAYERBRAINMISSION_KIND_ATTACK, group, RNG::rnd(m_aiParameters.skirmish.missionDelayRandom), missionId);
}

bool cPlayerBrainSkirmish::hasMission(const int id)
{
    auto position = std::find_if(m_missions.begin(), m_missions.end(), [&id](const cPlayerBrainMission & mission) {
        return mission.getUniqueId() == id;
    });
    bool hasMission = position != m_missions.end();
    return hasMission;
}

void cPlayerBrainSkirmish::addMission(ePlayerBrainMissionKind kind, std::vector<s_groupKind> &group,
                                      int initialDelay,
                                      int id)
{

    for (auto &item : group) {
        if (item.buildType == eBuildType::UNIT) {
            if (!player->canBuildUnitBool(item.type)) {
                item.required = 0; // set it to required 0, so it won't be built
                log(std::format("addMission - cannot build unit [{}] so setting required to 0, for mission kind [{}].",
                                toStringBuildTypeSpecificType(eBuildType::UNIT, std::to_underlying(item.type), m_info),
                                ePlayerBrainMissionKindString(kind))
                   );
            }
        }
    }

    cPlayerBrainMission someMission(player, kind, this, group, initialDelay, id);
    m_missions.push_back(someMission);

    // do note the cooldown is within the whole cylce of the AI thinking process. So this means the cooldown
    // here is the amount of 'iterations'. Since 1 iteration has a RestTime to wait, this means a cooldown of 10
    // is cooling down in 10 seconds.
    int cooldown = m_aiParameters.shared.restTime;
    m_TIMER_produceMissionCooldown += cooldown;
    log(std::format("addMission - upping cooldown with {} to a total of {}", cooldown, m_TIMER_produceMissionCooldown));
    // rest for a few seconds before producing a new mission)

}

void cPlayerBrainSkirmish::thinkState_Evaluate()
{
    const perf::PerfScope perfScope(perf::Part::BrainSense, perf::PLAYER_OF_PARENT);
    log(std::format("thinkState_Evaluate() : credits [{}], m_economyScore [{}], m_economyState [{}]",
                    player->getCredits(),
                    m_economyScore,
                    ePlayerBrainSkirmishEconomyStateString(m_economyState))
       );

    if (player->getAmountOfStructuresForType(structureID::CONSTYARD) == 0) {
        // no constyards, endgame
        changeThinkStateTo(ePlayerBrainSkirmishThinkState::PLAYERBRAIN_SKIRMISH_STATE_ENDGAME);
        return;
    }

    // Re-iterate over all (pending) m_buildOrders - and check if we are still going to do that or we might want to
    // up/downplay some priorities and re-sort?
    // Example: Money is short, Harvester is in build queue, but not high in priority?
    if (player->hasAtleastOneStructure(structureID::REFINERY)) {
        evaluateEconomyState();
    }

    // take a little rest, before going into a new loop again?
    m_TIMER_rest = m_aiParameters.shared.restTime;
    changeThinkStateTo(ePlayerBrainSkirmishThinkState::PLAYERBRAIN_SKIRMISH_STATE_REST);
}

void cPlayerBrainSkirmish::evaluateEconomyState()
{
    ePlayerBrainSkirmishEconomyState state = determineEconomyState();
    log(std::format("evaluateEconomyState: {} credits - {} score --> {}", player->getCredits(), m_economyScore, ePlayerBrainSkirmishEconomyStateString(m_economyState)));
    changeEconomyStateTo(state);
}

int cPlayerBrainSkirmish::calculateEconomyScore()
{
    int credits = player->getCredits();
    int idealMoneyCount = m_aiParameters.skirmish.idealCredits;
    int economyScore = ((credits / static_cast<float>(idealMoneyCount)) * 100);
    if (economyScore > 100) {
        economyScore = 100;
    }

    log(std::format("calculateEconomyScore -> ideal = {}, current = {}, moneyScore = {}, m_economyScore = {}",
                    idealMoneyCount, credits, economyScore, m_economyScore));

    return economyScore;
}
ePlayerBrainSkirmishEconomyState cPlayerBrainSkirmish::determineEconomyState()
{
    // positive development...
    int economyScore = calculateEconomyScore();

    // first check how 'far' the desired score is from the current score
    int distance = abs(m_economyScore - economyScore);

    int delta = distance/m_aiParameters.skirmish.economyScoreStepDivisor;
    if (delta < 1) delta = 1;

    // at first, decrease badness of economy by default
    if (m_economyScore < economyScore) {
        m_economyScore += delta;
    }
    if (m_economyScore > economyScore) {
        m_economyScore -= delta;
    }

    log(std::format("determineEconomyState -> economyScore = {}, m_economyScore = {}, distance = {}, delta = {}", economyScore, m_economyScore, distance, delta));

    // Evaluate economy score
    if (m_economyScore < m_aiParameters.skirmish.economyBadBelow) {
        return PLAYERBRAIN_ECONOMY_STATE_BAD;
    }
    if (m_economyScore < m_aiParameters.skirmish.economyImproveBelow) {
        return PLAYERBRAIN_ECONOMY_STATE_IMPROVE;
    }
    if (m_economyScore > m_aiParameters.skirmish.economyGoodAbove) {
        return PLAYERBRAIN_ECONOMY_STATE_GOOD;
    }

    return PLAYERBRAIN_ECONOMY_STATE_NORMAL;
}

void cPlayerBrainSkirmish::thinkState_EndGame()
{
    const perf::PerfScope perfScope(perf::Part::ActAttack, perf::PLAYER_OF_PARENT);
    bool foundIdleUnit = false;
    std::vector<int> ids = player->getAllMyUnits();
    for (auto &id : ids) {
        cUnit *cUnit = m_objects->getUnit(id);
        if (cUnit->isIdle()) {
            foundIdleUnit = true;
            break;
        }
    }

    if (!foundIdleUnit) {
        return;
    }

    int cellToAttack = -1;
    if (RNG::rnd(100) < m_aiParameters.skirmish.endGameAttackUnitChance) {
        for (int i = 0; i < m_objects->getUnitsSize(); i++) {
            cUnit *cUnit = m_objects->getUnit(i);
            if (!cUnit->isValid()) continue;
            if (cUnit->getPlayer()->isSameTeamAs(player)) continue; // skip allies and self
            if (!cUnit->isAttackingUnit()) continue; // skip units that cannot 'attack' stuff
            // enemy structure
            cellToAttack = cUnit->getCell();
            if (RNG::rnd(100) < m_aiParameters.skirmish.endGamePickUnitChance) {
                break; // this way we kind of have randomly another target...
            }
        }
    }
    else {
        for (int i = 0; i < MAX_STRUCTURES; i++) {
            cAbstractStructure *theStructure = m_objects->getStructures()[i];
            if (!theStructure) continue;
            if (!theStructure->isValid()) continue;
            if (theStructure->getPlayer()->isSameTeamAs(player)) continue; // skip allies and self
            // enemy structure
            cellToAttack = theStructure->getCell();
            if (RNG::rnd(100) < m_aiParameters.skirmish.endGamePickStructureChance) {
                break; // this way we kind of have randomly another target...
            }
        }
    }

    if (cellToAttack > -1) {
        for (auto &id : ids) {
            cUnit *pUnit = m_objects->getUnit(id);
            if (pUnit->isIdle()) {
                pUnit->attackAt(cellToAttack);
            }
        }
    }
}

void cPlayerBrainSkirmish::thinkState_ProcessBuildOrders()
{
    log("thinkState_ProcessBuildOrders()");

    // check if we can find a similar build order
    for (auto &buildOrder : m_buildOrders) {
        if (buildOrder.state != buildOrder::eBuildOrderState::PROCESSME)
            continue; // only process those which are marked

        d2tm_assert(buildOrder.buildId > -1 && "(cPlayerBrainSkirmish) A build order with no buildId got in the m_buildOrders list, which is not allowed!");

        const perf::PerfScope perfScope(buildOrder.buildType == eBuildType::STRUCTURE ? perf::Part::ActBuild
                                        : buildOrder.buildType == eBuildType::UNIT  ? perf::Part::ActProduce
                                                                                    : perf::Part::ActAttack,
                                        perf::PLAYER_OF_PARENT);
        if (buildOrder.buildType == eBuildType::STRUCTURE) {
            if (player->canBuildStructure(toStructureID(buildOrder.buildId)) == eCantBuildReason::NONE) {
                if (player->startBuildingStructure(toStructureID(buildOrder.buildId))) {
                    buildOrder.state = buildOrder::eBuildOrderState::BUILDING;
                }
            }
            else {
                buildOrder.state = buildOrder::eBuildOrderState::REMOVEME;
            }
        }
        else if (buildOrder.buildType == eBuildType::UNIT) {
            eCantBuildReason reason = player->canBuildUnit(toUnitTypeID(buildOrder.buildId), false);
            if (reason == eCantBuildReason::NONE) {
                if (player->startBuildingUnit(toUnitTypeID(buildOrder.buildId))) {
                    buildOrder.state = buildOrder::eBuildOrderState::REMOVEME;
                }
            }
            else if (reason == eCantBuildReason::REQUIRES_UPGRADE) {
                // first check if there is an upgrade available directly granting the unit we want (ie LAUNCHER?)
                cBuildingListItem *pItem = player->isUpgradeAvailableToGrantUnit(toUnitTypeID(buildOrder.buildId));

                if (toUnitTypeID(buildOrder.buildId) != unitTypeID::ORNITHOPTER) {
                    if (!pItem) {
                        // not found, first check if MCV upgrade exists. It is required before anything else.
                        pItem = player->isUpgradeAvailableToGrantUnit(unitTypeID::MCV);
                    }

                    if (!pItem) {
                        if (toUnitTypeID(buildOrder.buildId) == unitTypeID::SIEGETANK) {
                            // still not found, if we want to build a SIEGETANK, we need to upgrade to LAUNCHER?
                            // check that too
                            pItem = player->isUpgradeAvailableToGrantUnit(unitTypeID::LAUNCHER);
                        }
                    }
                }
                else {
                    pItem = player->isUpgradeAvailableToGrantUnit(unitTypeID::ORNITHOPTER);
                }

                if (pItem) {
                    if (!pItem->isBuilding()) {
                        bool b = player->startUpgrading(pItem->getBuildId());
                        if (!b) {
                            // not upgrading... for whatever reason, remove it from the list
                            buildOrder.state = buildOrder::eBuildOrderState::REMOVEME;
                        }
                    }
                    else {
                        // wait for upgrade to pass, so don't do anything.
                    }
                }
            }
            else if (reason == eCantBuildReason::REQUIRES_ADDITIONAL_STRUCTURE || reason == eCantBuildReason::REQUIRES_STRUCTURE) {
                // notify whoever is interested that the requested thing being built is not available for building...
                const s_GameEvent event {
                    .eventType = eGameEventType::GAME_EVENT_CANNOT_BUILD,
                    .data = CommonEvent {
                        .entityType = buildOrder.buildType,
                        .player = player,
                        .entitySpecificType = buildOrder.buildId,
                    }
                };
                m_eventEmitter->emit(event);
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

    // TODO: use an event "structure ready for placement" for this?
    if (player->isBuildingStructureAwaitingPlacement()) {
        const perf::PerfScope perfScope(perf::Part::ActBuild, perf::PLAYER_OF_PARENT);
        structureID structureType = player->getStructureTypeBeingBuilt();

        s_buildOrder *matchingOrder = nullptr;
        for (auto &buildOrder : m_buildOrders) {
            if (buildOrder.buildType != eBuildType::STRUCTURE) {
                continue;
            }
            if (toStructureID(buildOrder.buildId) == structureType) {
                matchingOrder = &buildOrder;
            }
        }

        if (matchingOrder) {
            int iCll = matchingOrder->placeAt;

            cBuildingListItem *pItem = player->getStructureBuildingListItemBeingBuilt();
            const s_PlaceResult &placeResult = player->canPlaceStructureAt(iCll, toStructureID(pItem->getBuildId()));

            if (placeResult.success) {
                // no structure slot free: keep the order, so placing is retried once a slot frees up
                if (!m_objects->getStructureFactory()->isStructureLimitReached() && !cStructureFactory::isModifyingTerrain(toStructureID(pItem->getBuildId()))) {
                    player->placeItem(iCll, pItem);
                    matchingOrder->state = buildOrder::eBuildOrderState::REMOVEME;
                }
            }
            else {
                findNewLocationOrMoveAnyBlockingUnitsOrCancelBuild(matchingOrder, pItem, placeResult);
            }
        }
        else {
            // whut? there is something in progress, but we are not aware of it? cancel build
            player->cancelStructureBuildingListItemBeingBuilt();
        }
    }

    changeThinkStateTo(ePlayerBrainSkirmishThinkState::PLAYERBRAIN_SKIRMISH_STATE_EVALUATE);
}

bool cPlayerBrainSkirmish::findNewPlaceToPlaceStructureOrCancelBuild(s_buildOrder *pBuildOrder, cBuildingListItem *pItem)
{
    // pick a new spot?
    int newCell = player->findCellToPlaceStructure(toStructureID(pItem->getBuildId()));

    if (newCell < 0) {
        // cancel building this thing
        player->cancelBuildingListItem(pItem);
        pBuildOrder->state = buildOrder::REMOVEME;
        return false;
    }

    // update the cell, it will be retried in the next think iteration
    pBuildOrder->placeAt = newCell;
    return true;
}

void cPlayerBrainSkirmish::findNewLocationOrMoveAnyBlockingUnitsOrCancelBuild(s_buildOrder *pBuildOrder,
        cBuildingListItem *pItem,
        const s_PlaceResult &placeResult)
{
    // unable to place it, we determined previously that we could, so what to do?
    if (placeResult.badTerrain) {
        findNewPlaceToPlaceStructureOrCancelBuild(pBuildOrder, pItem);
        return;
    }

    // find any unit that is from us, and move it away
    // if there is any enemy player, then find a new place.
    if (!placeResult.unitIds.empty()) {
        for (auto &unitId : placeResult.unitIds) {
            cUnit *aUnit = m_objects->getUnit(unitId);
            if (!aUnit->isValid()) continue;
            if (aUnit->getPlayer() == player) {
                if (aUnit->isUnableToMove()) {
                    // it can't move, so we have to think of another place position
                    findNewPlaceToPlaceStructureOrCancelBuild(pBuildOrder, pItem);
                    return;
                }
                // move it when idle, else don't do a thing
                if (aUnit->isIdle()) {
                    aUnit->move_to(m_objects->getMapGeometry()->getRandomCellFrom(aUnit->getCell(), m_aiParameters.skirmish.moveAsideDistance));
                }
            }
            else {
                // if (aUnit->getPlayer()->isSameTeamAs(player)) { // who knows, a teammate is willing to move away when it is AI?
                findNewPlaceToPlaceStructureOrCancelBuild(pBuildOrder, pItem);
                return;
            }
        }
    }

    // find any unit that is from us, and move it away
    // if there is any enemy player, then find a new place.
    if (!placeResult.structureIds.empty()) {
        findNewPlaceToPlaceStructureOrCancelBuild(pBuildOrder, pItem);
    }
}

void cPlayerBrainSkirmish::changeThinkStateTo(const ePlayerBrainSkirmishThinkState &newState)
{
    log(std::format("changeThinkStateTo(), from {} to {}",
                    ePlayerBrainSkirmishThinkStateString(m_thinkState),
                    ePlayerBrainSkirmishThinkStateString(newState))
       );
    this->m_thinkState = newState;
}

void cPlayerBrainSkirmish::changeEconomyStateTo(const ePlayerBrainSkirmishEconomyState &newState)
{
    if (newState != m_economyState) {
        log(std::format("cPlayerBrainSkirmish::changeEconomyStateTo(), from {} to {}",
                        ePlayerBrainSkirmishEconomyStateString(m_economyState),
                        ePlayerBrainSkirmishEconomyStateString(newState))
           );
        m_economyState = newState;
    }
}

void cPlayerBrainSkirmish::thinkState_Rest()
{
    if (m_TIMER_rest > 0) {
        m_TIMER_rest--;
        log(std::format("cPlayerBrainSkirmish::thinkState_Rest(), rest {}", m_TIMER_rest));
        return;
    }

    // resting is done, now go into the base/missions/evaluate loop
    changeThinkStateTo(ePlayerBrainSkirmishThinkState::PLAYERBRAIN_SKIRMISH_STATE_BASE);
}

void cPlayerBrainSkirmish::onEntityDiscoveredEvent(const CommonEvent &event)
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
                        m_TIMER_produceMissionCooldown = 0;
                        m_state = ePlayerBrainState::PLAYERBRAIN_ENEMY_DETECTED;
                        m_TIMER_rest = 0; // if we were still 'resting' then stop this now.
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
                        m_TIMER_produceMissionCooldown = 0;
                        m_state = ePlayerBrainState::PLAYERBRAIN_ENEMY_DETECTED;
                        m_TIMER_rest = 0; // if we were still 'resting' then stop this now.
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
                            m_TIMER_produceMissionCooldown = 0;
                            m_state = ePlayerBrainState::PLAYERBRAIN_ENEMY_DETECTED;
                            m_TIMER_rest = 0; // if we were still 'resting' then stop this now.
                            m_discoveredEnemyAtCell.insert(pUnit->getCell());
                        }
                    }
                    else if (event.entityType == eBuildType::STRUCTURE) {
                        cAbstractStructure *pStructure = m_objects->getStructures()[event.entityID];
                        // the other player discovered a structure of mine
                        if (pStructure->getPlayer() == player) {
                            // found my structure
                            m_TIMER_produceMissionCooldown = 0;
                            m_state = ePlayerBrainState::PLAYERBRAIN_ENEMY_DETECTED;
                            m_TIMER_rest = 0; // if we were still 'resting' then stop this now.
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

s_SkirmishPlayer_PlaceForStructure cPlayerBrainSkirmish::thinkAboutNextStructureToBuildAndPlace()
{
    s_SkirmishPlayer_PlaceForStructure result;

    // think about structure type first
    structureID structureTypeToBuild = getStructureToBuild();

    // then where to place it
    int cellToPlaceStructureAt = -1;
    if (structureTypeToBuild != structureID::INVALID) {
        cellToPlaceStructureAt = player->findCellToPlaceStructure(structureTypeToBuild);
    }

    result.structureType = structureTypeToBuild;
    result.cell = cellToPlaceStructureAt;
    return result;

}

/**
 * A very crude way to determine which structure to build.
 * This can be improved much further still, but that will be done another time...
 * @return
 */
structureID cPlayerBrainSkirmish::getStructureToBuild() const
{
    if (!player->bEnoughPower()) {
        return structureID::WINDTRAP;
    }

    structureID structureIWantToBuild = getStructureIdToBuildWithoutConsideringPowerUsage();

    // nothing the AI wants to build right now...
    if (structureIWantToBuild == structureID::INVALID) {
        return structureID::INVALID;
    }

    // determine if we have enough power for the thing we want to build, if not, build a windtrap first...
    if (!player->hasEnoughPowerFor(structureIWantToBuild)) {
        return structureID::WINDTRAP;
    }

    // can build it?
    eCantBuildReason reason = player->canBuildStructure(structureIWantToBuild);
    switch (reason) {
        case NONE:
            // We can build. Carry on.
            break;
        case REQUIRES_UPGRADE:
            // build the upgrade instead
            if (structureIWantToBuild == structureID::RTURRET) {
                // upgrade ...
                cBuildingListItem *pItem = player->isUpgradeAvailableToGrantStructure(structureID::RTURRET);
                if (!pItem) {
                    // we first need to upgrade to SLAB4 before we can upgrade to RTURRET
                    pItem = player->isUpgradeAvailableToGrantStructure(structureID::SLAB4);
                }

                if (pItem != nullptr) {
                    // we have something to upgrade
                    if (!player->startUpgrading(pItem->getBuildId())) {
                        // failed to build upgrade.
                    }
                    else {
                        // we should wait a bit before re-evaluating base building
                    }
                }

                // in both cases, we should first wait, so return -1 anyways
                return structureID::INVALID;
            }
            else if (structureIWantToBuild == structureID::SLAB4) {

            }
            break;
        case REQUIRES_STRUCTURE:
            // update state, we don't have a constyard anymore!
            break;
        case REQUIRES_ADDITIONAL_STRUCTURE:
            break;
        case NOT_ENOUGH_MONEY:
            // economy is bad? set state for that
            break;
        case ALREADY_BUILDING:
            // already building something, so don't return any id to build
            return structureID::INVALID;
        case NOT_AVAILABLE:
            // The building is not available
            return structureID::INVALID;
        case STRUCTURE_LIMIT_REACHED:
            // no structure slot left, wait until one frees up
            return structureID::INVALID;
        case UNIT_LIMIT_REACHED:
            // only returned for units, never for structures
            return structureID::INVALID;
    }

    return structureIWantToBuild;
}

structureID cPlayerBrainSkirmish::getStructureIdToBuildWithoutConsideringPowerUsage() const
{
    player->logStructures();

    if (!player->hasAtleastOneStructure(structureID::REFINERY))      return structureID::REFINERY;
    if (m_economyState == PLAYERBRAIN_ECONOMY_STATE_IMPROVE || m_economyState == PLAYERBRAIN_ECONOMY_STATE_BAD) {
        if (player->getAmountOfStructuresForType(structureID::REFINERY) < m_aiParameters.skirmish.lowEconomyRefineries) {
            return structureID::REFINERY;
        }
    }

    // don't build anything else for now
    if (m_economyState == PLAYERBRAIN_ECONOMY_STATE_BAD) {
        return structureID::INVALID;
    }

    if (m_TIMER_ai > m_MOMENT_whenToBuildAdditionalRefinery) {
        // time to think about an additional refinery
        if (RNG::rnd(100) < m_aiParameters.skirmish.additionalRefineryChance && player->getAmountOfStructuresForType(structureID::REFINERY) < m_idealRefineriesCount) {
            // build one
            return structureID::REFINERY;
        }
    }

    if (player->hasAlmostReachMaxSpiceStorageCapacity() && RNG::rnd(100) < m_aiParameters.skirmish.siloWhenStorageAlmostFullChance) {
        return structureID::SILO;
    }

    // play around with the order... (depending on difficulty, or type of ai, etc?)
    if (!player->hasAtleastOneStructure(structureID::LIGHTFACTORY))  return structureID::LIGHTFACTORY;

    // randomize the order a bit, but do make sure that we have both before continueing
    if (!player->hasAtleastOneStructure(structureID::RADAR) && !player->hasAtleastOneStructure(structureID::HEAVYFACTORY)) {
        if (RNG::rnd(100) < m_aiParameters.skirmish.radarBeforeHeavyFactoryChance) {
            return structureID::RADAR;
        }
        else {
            return structureID::HEAVYFACTORY;
        }
    }
    else {
        if (!player->hasAtleastOneStructure(structureID::RADAR)) return structureID::RADAR;
        if (!player->hasAtleastOneStructure(structureID::HEAVYFACTORY)) return structureID::HEAVYFACTORY;
    }

    if (RNG::rnd(100) < m_aiParameters.skirmish.earlyInfantryStructureChance) {
        if (player->isStructureTypeAvailableForConstruction(structureID::WOR)) {
            if (!player->hasAtleastOneStructure(structureID::WOR)) return structureID::WOR;
        }
        if (player->isStructureTypeAvailableForConstruction(structureID::BARRACKS)) {
            if (!player->hasAtleastOneStructure(structureID::BARRACKS)) return structureID::BARRACKS;
        }
    }

    // low chance on early palace (could be a specific "build profile" property?)
    if (RNG::rnd(100) < m_aiParameters.skirmish.earlyPalaceChance) {
        if (!player->hasAtleastOneStructure(structureID::PALACE)) return structureID::PALACE;
    }

    if (RNG::rnd(100) < m_aiParameters.skirmish.earlyTurretChance) {
        if (player->getAmountOfStructuresForType(structureID::TURRET) < m_aiParameters.skirmish.earlyTurretsMax) {
            return structureID::TURRET;
        }
    }

    if (RNG::rnd(100) < m_aiParameters.skirmish.earlyHighTechChance) {
        if (player->isStructureTypeAvailableForConstruction(structureID::HIGHTECH)) {
            if (!player->hasAtleastOneStructure(structureID::HIGHTECH))  return structureID::HIGHTECH;
        }
    }

    int chanceToBuildRocketTurrets = m_aiParameters.skirmish.rocketTurretBaseChance - (player->getAmountOfStructuresForType(structureID::RTURRET) * m_aiParameters.skirmish.rocketTurretChancePenaltyPerTurret);
    if (RNG::rnd(100) < chanceToBuildRocketTurrets) {
        return structureID::RTURRET;
    }

    int chanceToBuildTurrets = m_aiParameters.skirmish.turretBaseChance - (player->getAmountOfStructuresForType(structureID::TURRET) * m_aiParameters.skirmish.turretChancePenaltyPerTurret);
    if (RNG::rnd(100) < chanceToBuildTurrets)  {
        return structureID::TURRET;
    }

    if (!player->hasAtleastOneStructure(structureID::HIGHTECH))  return structureID::HIGHTECH;
    if (!player->hasAtleastOneStructure(structureID::STARPORT))  return structureID::STARPORT;

    if (RNG::rnd(100) < m_aiParameters.skirmish.latePalaceChance) {
        if (!player->hasAtleastOneStructure(structureID::PALACE)) return structureID::PALACE;
    }

    if (!player->hasAtleastOneStructure(structureID::IX))  return structureID::IX;

    // take a shot at building the palace
    if (RNG::rnd(100) < m_aiParameters.skirmish.latePalaceChance) {
        if (!player->hasAtleastOneStructure(structureID::PALACE)) return structureID::PALACE;
    }

    if (player->getAmountOfStructuresForType(structureID::RTURRET) < m_aiParameters.skirmish.rocketTurretsMax)  return structureID::RTURRET;

    // take another shot at building the palace
    if (RNG::rnd(100) < m_aiParameters.skirmish.latePalaceChance) {
        if (!player->hasAtleastOneStructure(structureID::PALACE)) return structureID::PALACE;
    }

    if (!player->hasAtleastOneStructure(structureID::REPAIR))  return structureID::REPAIR;

    if (m_economyState == PLAYERBRAIN_ECONOMY_STATE_NORMAL) {
        if (RNG::rnd(100) < m_aiParameters.skirmish.additionalHeavyFactoryChance) {
            if (player->getAmountOfStructuresForType(structureID::HEAVYFACTORY) < m_aiParameters.skirmish.productionStructuresMax) return structureID::HEAVYFACTORY;
        }

        if (!player->hasAtleastOneStructure(structureID::PALACE)) return structureID::PALACE;

        if (player->getAmountOfStructuresForType(structureID::HEAVYFACTORY) < m_aiParameters.skirmish.productionStructuresMax) return structureID::HEAVYFACTORY;

        if (player->getAmountOfStructuresForType(structureID::LIGHTFACTORY) < m_aiParameters.skirmish.productionStructuresMax) return structureID::LIGHTFACTORY;

        if (player->isStructureTypeAvailableForConstruction(structureID::WOR)) {
            if (player->getAmountOfStructuresForType(structureID::WOR) < m_aiParameters.skirmish.productionStructuresMax) return structureID::WOR;
        }

        if (player->isStructureTypeAvailableForConstruction(structureID::BARRACKS)) {
            if (player->getAmountOfStructuresForType(structureID::BARRACKS) < m_aiParameters.skirmish.productionStructuresMax) return structureID::BARRACKS;
        }
    }

    // already has everything, this makes more sense now
    if (player->hasAlmostReachMaxSpiceStorageCapacity()) {
        return structureID::SILO;
    }

    // nothing to build
    return structureID::INVALID;
}

bool cPlayerBrainSkirmish::hasBuildOrderQueuedForStructure()
{
    for (auto &buildOrder : m_buildOrders) {
        if (buildOrder.buildType == eBuildType::STRUCTURE && buildOrder.state != buildOrder::REMOVEME) {
            return true;
        }
    }
    return false;
}

bool cPlayerBrainSkirmish::hasBuildOrderQueuedForUnit(int buildId)
{
    for (auto &buildOrder : m_buildOrders) {
        if (buildOrder.buildType == eBuildType::UNIT && buildOrder.state != buildOrder::REMOVEME && buildOrder.buildId == buildId) {
            return true;
        }
    }
    return false;
}

bool cPlayerBrainSkirmish::mayBuildAdditionalResources()
{
    if (m_TIMER_additionalUnitsCooldown > 0) {
        m_TIMER_additionalUnitsCooldown--;
        log(std::format("mayBuildAdditionalResources() cooldown in effect ({})", m_TIMER_additionalUnitsCooldown));
        return false;
    }

    bool goodEconomy = m_economyState == PLAYERBRAIN_ECONOMY_STATE_NORMAL ||
                       m_economyState == PLAYERBRAIN_ECONOMY_STATE_GOOD;

    return goodEconomy && RNG::rnd(100) < m_eagernessToBuildRandomUnits;
}

void cPlayerBrainSkirmish::thinkFast()
{
    const perf::PerfScope perfScope(perf::Part::BrainThinkFast, player->getId());
    for (auto &mission : m_missions) {
        mission.thinkFast();
    }
}

void cPlayerBrainSkirmish::log(const std::string &txt)
{
    player->log(std::format(
                    "cPlayerBrainSkirmish [state={}, m_thinkState={}, m_economyState={}, m_TIMER_rest={}, m_TIMER_ai={}, m_economyScore={}] | {}",
                    ePlayerBrainStateString(m_state),
                    ePlayerBrainSkirmishThinkStateString(m_thinkState),
                    ePlayerBrainSkirmishEconomyStateString(m_economyState),
                    this->m_TIMER_rest,
                    this->m_TIMER_ai,
                    this->m_economyScore,
                    txt)
               );
}

void cPlayerBrainSkirmish::onMyUnitAttacked(const DamagedEvent &event)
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

}
