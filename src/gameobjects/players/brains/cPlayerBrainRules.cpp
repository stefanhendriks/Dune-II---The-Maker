/**
 * @file cPlayerBrainRules.cpp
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
#include "cPlayerBrainRules.h"
#include "PlayerAIBlackboard.hpp"
#include "context/cGameObjectContext.h"
#include "context/cInfoContext.h"
#include "game/cGameSettings.h"
#include "gameobjects/map/MapGeometry.hpp"
#include "gameobjects/players/cPlayer.h"
#include "gameobjects/structures/cAbstractStructure.h"
#include "gameobjects/units/cUnit.h"
#include "include/sGameEvent.h"

namespace brains {

cPlayerBrainRules::cPlayerBrainRules(cPlayer *player, Rules rules, const s_DataCampaign *campaign) :
    cPlayerBrain(player),
    m_rules(rules),
    m_campaign(campaign)
{
}

void cPlayerBrainRules::loadRules()
{
    if (player->getInfos() == nullptr) return;
    const cInfoContext &infos = *player->getInfos();
    const AIRuleSet &ruleSet = m_rules == Rules::CAMPAIGN ? infos.getCampaignRules(player->getHouse())
                               : m_rules == Rules::SKIRMISH ? infos.getSkirmishBrainRules(player->getHouse())
                                                            : infos.getEmptyRules();
    m_ruleRunner = AIRuleRunner(ruleSet, m_blackboard->missionLevel());
    for (const auto &[alarm, ticks] : ruleSet.alarmTicks) {
        m_sensors.setTimeout(alarm, ticks);
    }
    m_rulesLoaded = true;
}

void cPlayerBrainRules::serviceInit(sGameServices *services)
{
    cPlayerBrain::serviceInit(services);
    // a skirmish has no missions; its setup keeps the tech level in the mission number
    const s_DataCampaign *campaign = m_settings->isSkirmish() ? nullptr : m_campaign;
    m_blackboard = std::make_unique<PlayerAIBlackboard>(player, m_objects, m_basePlan, m_squads, m_reservation, m_aiParameters.missions, m_enemyDetected, &m_sensors, &m_scriptMemory, &m_brainTicks, campaign);
    m_commander = std::make_unique<PlayerAICommander>(player, m_objects, m_basePlan, m_squads, m_reservation, m_aiParameters.missions, *this);
}

void cPlayerBrainRules::think()
{
    if (!m_rulesLoaded) {
        loadRules();
    }
    m_brainTicks++;
    thinkUnitsEjectedFromRepair();
    {
        const perf::PerfScope perfScope(perf::Part::BrainSense, perf::PLAYER_OF_PARENT);
        m_sensors.think(m_scriptMemory);
    }
    m_reservation.newTick();
    const perf::PerfScope perfScope(perf::Part::BrainDecide, perf::PLAYER_OF_PARENT);
    m_ruleRunner.think(*m_blackboard, m_scriptMemory, *m_commander, true);
}

std::optional<RunnerSnapshot> cPlayerBrainRules::ruleSnapshot() const
{
    RunnerSnapshot snapshot = m_ruleRunner.snapshot(m_scriptMemory, m_blackboard.get());
    snapshot.squads = squadSnapshots(m_squads);
    return snapshot;
}

// the structures of the player that stand and fall, for rebuilding them, and the units that leave a squad
void cPlayerBrainRules::onNotifyGameEvent(const s_GameEvent &event)
{
    if (const auto *damagedEvent = std::get_if<DamagedEvent>(&event.data)) {
        if (damagedEvent->player == player) {
            if (damagedEvent->entityType == eBuildType::STRUCTURE) m_ruleRunner.wakeQueues();
            onDamaged(*damagedEvent);
        }
        return;
    }
    const auto *commonEvent = std::get_if<CommonEvent>(&event.data);
    if (!commonEvent) return;

    // something of the player is finished or lost: rules that start production can act on that at once
    if (commonEvent->player == player && (event.eventType == eGameEventType::GAME_EVENT_CREATED ||
                                          event.eventType == eGameEventType::GAME_EVENT_DESTROYED)) {
        m_ruleRunner.wakeQueues();
    }

    if (event.eventType == eGameEventType::GAME_EVENT_DISCOVERED) {
        onEntityDiscovered(*commonEvent);
        return;
    }

    if (commonEvent->entityType == eBuildType::UNIT) {
        onUnitEvent(event.eventType, *commonEvent);
        return;
    }
    if (event.eventType == eGameEventType::GAME_EVENT_DESTROYED && commonEvent->player != player &&
        commonEvent->entityType == eBuildType::STRUCTURE) {
        forgetTarget(StructureId{commonEvent->entityID});
    }
    if (commonEvent->player != player || commonEvent->entityType != eBuildType::STRUCTURE) return;

    if (event.eventType == eGameEventType::GAME_EVENT_CREATED) {
        cAbstractStructure *structure = m_objects->getStructure(commonEvent->entityID);
        if (!structure) return;
        m_basePlan.structureCreated(structure->getCell(), structure->getType(), structure->getStructureId());
    } else if (event.eventType == eGameEventType::GAME_EVENT_DESTROYED) {
        m_basePlan.structureDestroyed(commonEvent->entityID);
    } else if (event.eventType == eGameEventType::GAME_EVENT_DECAY) {
        m_sensors.raise(m_scriptMemory, EventSensors::STRUCTURE_DECAYED);
    }
}

// a structure or unit of the player is hit: the rules get an alarm, with the cell the threat is at (the attacker when
// it is a unit that is still there, else the cell that was hit). Friendly fire is no alarm.
void cPlayerBrainRules::onDamaged(const DamagedEvent &event)
{
    int threatCell = event.atCell;
    if (event.originType == eBuildType::UNIT && event.originId > -1) {
        cUnit *attacker = m_objects->getUnit(event.originId);
        if (attacker->isValid()) {
            if (attacker->getPlayer()->isSameTeamAs(player)) return;
            threatCell = attacker->getCell();
        }
    }

    if (event.entityType == eBuildType::STRUCTURE) {
        m_sensors.raise(m_scriptMemory, EventSensors::BASE_ATTACKED, threatCell);
        const structureID type = toStructureID(event.entitySpecificType);
        if (type == structureID::CONSTYARD) {
            m_sensors.raise(m_scriptMemory, EventSensors::CONSTYARD_ATTACKED, threatCell);
        } else if (type == structureID::REPAIR) {
            m_sensors.raise(m_scriptMemory, EventSensors::REPAIR_ATTACKED, threatCell);
        }
    } else if (event.entityType == eBuildType::UNIT && event.entityID > -1) {
        if (m_objects->getUnit(event.entityID)->isHarvester()) {
            m_sensors.raise(m_scriptMemory, EventSensors::HARVESTER_ATTACKED, threatCell);
        }
        m_sensors.raise(m_scriptMemory, EventSensors::UNIT_ATTACKED, threatCell);
    }
}

// the enemy is detected when the player discovers an enemy unit or structure, or an enemy discovers something of the
// player (worms do not count)
void cPlayerBrainRules::onEntityDiscovered(const CommonEvent &event)
{
    if (event.entityType == eBuildType::UNIT && toUnitTypeID(event.entitySpecificType) == unitTypeID::SANDWORM) return;
    if (m_rules == Rules::SKIRMISH) raiseWhenNearBase(event);
    if (m_enemyDetected) return;

    if (event.player == player) {
        if (event.entityType == eBuildType::UNIT) {
            cUnit *unit = m_objects->getUnit(event.entityID);
            m_enemyDetected = unit->isValid() && !unit->getPlayer()->isSameTeamAs(player);
        } else if (event.entityType == eBuildType::STRUCTURE) {
            cAbstractStructure *structure = m_objects->getStructure(event.entityID);
            m_enemyDetected = structure && structure->isValid() && !structure->getPlayer()->isSameTeamAs(player);
        }
        return;
    }
    if (event.player == m_objects->getPlayer(AI_WORM) || event.player->isSameTeamAs(player)) return;

    if (event.entityType == eBuildType::UNIT) {
        cUnit *unit = m_objects->getUnit(event.entityID);
        m_enemyDetected = unit->isValid() && unit->getPlayer() == player;
    } else if (event.entityType == eBuildType::STRUCTURE) {
        cAbstractStructure *structure = m_objects->getStructure(event.entityID);
        m_enemyDetected = structure && structure->isValid() && structure->getPlayer() == player;
    }
}

// as the skirmish brain: an enemy unit that the player sees near its construction yard is a threat before it shoots
void cPlayerBrainRules::raiseWhenNearBase(const CommonEvent &event)
{
    if (event.player != player || event.entityType != eBuildType::UNIT) return;
    cUnit *unit = m_objects->getUnit(event.entityID);
    if (!unit->isValid() || unit->getPlayer()->isSameTeamAs(player)) return;

    for (int i = 0; i < MAX_STRUCTURES; i++) {
        cAbstractStructure *structure = m_objects->getStructure(i);
        if (!structure || !structure->isValid() || structure->getPlayer() != player) continue;
        if (structure->getType() != structureID::CONSTYARD) continue;
        if (m_objects->getMapGeometry()->distance(structure->getCell(), event.atCell) >= m_aiParameters.shared.baseDefenseRadius) continue;

        m_sensors.raise(m_scriptMemory, EventSensors::ENEMY_NEAR_BASE, event.atCell);
        return;
    }
}

// the squads that were sent to attack it have no target until they are given a new one
void cPlayerBrainRules::forgetTarget(SquadDestination enemy)
{
    for (SquadId squad : m_squads.squadsTargeting(enemy)) {
        m_squads.clearTarget(squad);
    }
}

// a unit that died, cannot find a path or is taken over by someone else is no longer in a squad
void cPlayerBrainRules::onUnitEvent(eGameEventType eventType, const CommonEvent &event)
{
    const bool lostIt = (eventType == eGameEventType::GAME_EVENT_DESTROYED && event.player == player) ||
                        (eventType == eGameEventType::GAME_EVENT_CANNOT_CREATE_PATH && event.player == player) ||
                        (eventType == eGameEventType::GAME_EVENT_DEVIATED && m_objects->getUnit(event.entityID)->getPlayer() != player);
    // an enemy unit that is destroyed or taken over is no longer a target, as for the attack mission
    if (eventType == eGameEventType::GAME_EVENT_DESTROYED && event.player != player) {
        forgetTarget(UnitId{event.entityID});
    } else if (eventType == eGameEventType::GAME_EVENT_DEVIATED && m_objects->getUnit(event.entityID)->getPlayer() == player) {
        forgetTarget(UnitId{event.entityID});
    }
    if (!lostIt) return;

    const UnitId unit{event.entityID};
    m_squads.remove(unit);
    if (eventType != eGameEventType::GAME_EVENT_DESTROYED) {
        m_objects->getUnit(event.entityID)->unAssignMission();
    }
}

}
