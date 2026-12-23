/**
 * @file PlayerAIBlackboard.hpp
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

#pragma once

#include "AIBlackboard.hpp"
#include "BasePlan.hpp"
#include "EventSensors.hpp"
#include "CreditReservation.hpp"
#include "Squads.hpp"

class cGameObjectContext;
class cPlayer;
struct s_DataCampaign;

namespace brains {

struct s_AiMissionParameters;

// what the brain of a player can see
class PlayerAIBlackboard : public AIBlackboard {
public:
    PlayerAIBlackboard(cPlayer *player, cGameObjectContext *objects, const BasePlan &basePlan, const Squads &squads,
                       const CreditReservation &reservation,
                       const s_AiMissionParameters &missionParameters, const bool &enemyDetected, const EventSensors *sensors = nullptr,
                       const ScriptMemory *memory = nullptr, const int *brainTicks = nullptr,
                       const s_DataCampaign *campaign = nullptr);

    int money() const override;

    int reservedMoney() const override;

    int powerBalance() const override;

    int spiceCellsNearRefineries(int cells) const override;

    int idleHarvesterCount() const override;

    int armySize() const override;

    int idleArmyCount() const override;

    int gameTime() const override;

    int missionLevel() const override;

    int spiceCapacityRatio() const override;

    int structureCount(structureID type) const override;

    int unitCount(unitTypeID type) const override;

    bool isBuildingStructure(structureID type) const override;

    bool isTrainingUnit(unitTypeID type) const override;

    bool isConstructionYardIdle() const override;
    BuildQueue queueOf(unitTypeID type) const override;
    bool isQueueIdle(BuildQueue queue) const override;

    bool isFactoryIdle(structureID factory) const override;

    bool canAfford(structureID type) const override;

    bool canAfford(unitTypeID type) const override;

    bool canBuild(structureID type) const override;

    bool canBuild(unitTypeID type) const override;
    int buildTimeTicks(unitTypeID type) const override;

    bool isUpgradeAvailable(structureID type) const override;

    bool isUpgradeAvailable(unitTypeID type) const override;

    bool isUpgradeAvailable(upgradeTypeID type) const override;

    bool isUpgradeApplied(upgradeTypeID type) const override;

    bool isUpgrading(upgradeTypeID type) const override;

    bool isSpecialAvailable(SpecialType special) const override;

    bool isSpecialReady(SpecialType special) const override;

    int powerDrain(structureID type) const override;
    int lostStructureCount(structureID type) const override;
    bool hasLostStructure() const override;

    bool isStructureAwaitingPlacement(structureID type) const override;

    bool isPlacementBlocked() const override;

    int squadSize(SquadId squad) const override;

    int squadUnitCount(SquadId squad, unitTypeID type) const override;
    int unassignedUnitCount(unitTypeID type) const override;
    int idleUnitCount(unitTypeID type) const override;

    bool squadHasTarget(SquadId squad) const override;

    bool isEnemyDetected() const override;

    bool isEnemyBaseFound() const override;

    bool squadArrived(SquadId squad) const override;

    bool starportAcceptsOrders() const override;

    int alarmTicksLeft(std::string_view alarm) const override;

    int alarmTicksSince(std::string_view alarm) const override;

    int randomNumberBelow(int number) const override;

private:
    cPlayer *m_player;
    cGameObjectContext *m_objects;
    const BasePlan &m_basePlan;
    const Squads &m_squads;
    const CreditReservation &m_reservation;
    const bool &m_enemyDetected;
    const ScriptMemory *m_memory; // with m_sensors, to see that a rule handled an alarm
    const int *m_brainTicks; // of the brain; none: the time is 0
    const s_DataCampaign *m_campaign; // none when no campaign is played: the mission level is 0
    const EventSensors *m_sensors; // of the brains that have alarms; none: every alarm timer is 0
    const s_AiMissionParameters &m_missionParameters;
};

}
