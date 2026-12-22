/**
 * @file cPlayerBrainSkirmish.h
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

#include "gameobjects/units/cUnit.h"
#include "gameobjects/structures/StructureID.hpp"
#include "gameobjects/players/brains/cPlayerBrain.h"
#include "gameobjects/players/brains/cPlayerBrainData.h"
#include "gameobjects/players/brains/AIRuleRunner.hpp"
#include "gameobjects/players/brains/BasePlan.hpp"
#include "gameobjects/players/brains/PlayerAICommander.hpp"
#include "gameobjects/players/brains/Squads.hpp"
#include "gameobjects/players/brains/missions/cPlayerBrainMission.h"

#include <memory>
#include <set>
#include "gameobjects/units/UnitTypeID.hpp"

struct CommonEvent;
struct DamagedEvent;

struct s_PlaceResult;

namespace brains {

const int MISSION_IMPROVE_ECONOMY_BUILD_ADDITIONAL_HARVESTER = 98;
const int MISSION_IMPROVE_ECONOMY_BUILD_ADDITIONAL_CARRYALL = 99;
const int MISSION_SCOUT1 = 97;
const int MISSION_SCOUT2 = 96;
const int MISSION_SCOUT3 = 95;
const int MISSION_GUARDFORCE = 94;
const int MISSION_ATTACK1 = 93;
const int MISSION_ATTACK2 = 92;
const int MISSION_ATTACK3 = 91;
const int MISSION_ATTACK4 = 90;
const int MISSION_ATTACK5 = 89;

const int SPECIAL_MISSION1 = 50;
const int SPECIAL_MISSION2 = 51;
const int SPECIAL_MISSION3 = 52;

struct s_SkirmishPlayer_PlaceForStructure {
    structureID structureType = structureID::INVALID;
    int cell;
};

/**
 * The cPlayerBrainSkirmish is responsible for being an AI brain during skirmish games.
 */
class cPlayerBrainSkirmish : public cPlayerBrain {

public:
    explicit cPlayerBrainSkirmish(cPlayer *player);

    ~cPlayerBrainSkirmish();

    void serviceInit(sGameServices* services) override;

    void think() override;

    std::optional<RunnerSnapshot> ruleSnapshot() const override;

    void thinkFast() override;

    void onNotifyGameEvent(const s_GameEvent &event) override;

    void addBuildOrder(s_buildOrder order) override;

    void log(const std::string &txt);

private:
    ePlayerBrainState m_state;

    ePlayerBrainSkirmishThinkState m_thinkState;

    ePlayerBrainSkirmishEconomyState m_economyState;

    /**
     * A score between 0 (BAD) and 100 (GOOD) economy
     * A neutral economy score is between 30-70
     */
    int m_economyScore;

    int m_TIMER_rest;

    int m_TIMER_produceMissionCooldown;

    int m_TIMER_ai;

    int m_MOMENT_whenToBuildAdditionalRefinery;

    int m_TIMER_mayBuildAdditionalUnits;

    int m_TIMER_additionalUnitsCooldown;

    int m_eagernessToBuildRandomUnits;

    int m_centerOfBaseCell;

    int m_idealRefineriesCount;
    int m_idealHarvesterCount;
    int m_idealCarryallCount;
    int m_idealOrnisCount;

    // at which cells did we detect an enemy? Remember those.
    std::set<int> m_discoveredEnemyAtCell;

    std::vector<cPlayerBrainMission> m_missions;
    std::vector<s_structurePosition> m_myBase;
    std::vector<s_buildOrder> m_buildOrders;

    // SkirmishRules.brn, run next to the code of this brain: what the rules do, this code no longer does
    AIRuleRunner m_ruleRunner;
    ScriptMemory m_scriptMemory;
    std::unique_ptr<AIBlackboard> m_blackboard;
    BasePlan m_basePlan;
    Squads m_squads;
    CreditReservation m_reservation;
    bool m_enemyDetected = false; // follows m_state
    std::unique_ptr<PlayerAICommander> m_commander;

    void onMyStructureDestroyed(const CommonEvent &event);

    void onMyStructureCreated(const CommonEvent &event);

    void onMyStructureAttacked(const DamagedEvent &event);

    void onMyStructureDecayed(const CommonEvent &event);

    void onMyUnitAttacked(const DamagedEvent &event);

    void thinkState_Base();

    void thinkState_Missions();

    void thinkState_Evaluate();

    void thinkState_EndGame();

    void thinkState_ProcessBuildOrders();

    void changeThinkStateTo(const ePlayerBrainSkirmishThinkState &newState);

    void changeEconomyStateTo(const ePlayerBrainSkirmishEconomyState &newState);

    bool mayBuildAdditionalResources();

    static const char *ePlayerBrainSkirmishThinkStateString(const ePlayerBrainSkirmishThinkState &state) {
        switch (state) {
            case ePlayerBrainSkirmishThinkState::PLAYERBRAIN_SKIRMISH_STATE_EVALUATE:
                return "PLAYERBRAIN_SKIRMISH_STATE_EVALUATE";
            case ePlayerBrainSkirmishThinkState::PLAYERBRAIN_SKIRMISH_STATE_PROCESS_BUILDORDERS:
                return "PLAYERBRAIN_SKIRMISH_STATE_PROCESS_BUILDORDERS";
            case ePlayerBrainSkirmishThinkState::PLAYERBRAIN_SKIRMISH_STATE_BASE:
                return "PLAYERBRAIN_SKIRMISH_STATE_BASE";
            case ePlayerBrainSkirmishThinkState::PLAYERBRAIN_SKIRMISH_STATE_ENDGAME:
                return "PLAYERBRAIN_SKIRMISH_STATE_ENDGAME";
            case ePlayerBrainSkirmishThinkState::PLAYERBRAIN_SKIRMISH_STATE_MISSIONS:
                return "PLAYERBRAIN_SKIRMISH_STATE_MISSIONS";
            case ePlayerBrainSkirmishThinkState::PLAYERBRAIN_SKIRMISH_STATE_REST:
                return "PLAYERBRAIN_SKIRMISH_STATE_REST";
            default:
                d2tm_assert(false);
                break;
        }
        return "";
    }

    static const char *ePlayerBrainSkirmishEconomyStateString(const ePlayerBrainSkirmishEconomyState &state) {
        switch (state) {
            case ePlayerBrainSkirmishEconomyState::PLAYERBRAIN_ECONOMY_STATE_NORMAL:
                return "PLAYERBRAIN_ECONOMY_STATE_NORMAL";
            case ePlayerBrainSkirmishEconomyState::PLAYERBRAIN_ECONOMY_STATE_IMPROVE:
                return "PLAYERBRAIN_ECONOMY_STATE_IMPROVE";
            case ePlayerBrainSkirmishEconomyState::PLAYERBRAIN_ECONOMY_STATE_GOOD:
                return "PLAYERBRAIN_ECONOMY_STATE_GOOD";
            case ePlayerBrainSkirmishEconomyState::PLAYERBRAIN_ECONOMY_STATE_BAD:
                return "PLAYERBRAIN_ECONOMY_STATE_BAD";
            case ePlayerBrainSkirmishEconomyState::PLAYERBRAIN_ECONOMY_STATE_SELL_FOR_CASH:
                return "PLAYERBRAIN_ECONOMY_STATE_SELL_FOR_CASH";
            default:
                d2tm_assert(false);
                break;
        }
        return "";
    }

    static const char *ePlayerBrainStateString(const ePlayerBrainState &state) {
        switch (state) {
            case ePlayerBrainState::PLAYERBRAIN_ENEMY_DETECTED:
                return "PLAYERBRAIN_ENEMY_DETECTED";
            case ePlayerBrainState::PLAYERBRAIN_LOSING:
                return "PLAYERBRAIN_LOSING";
            case ePlayerBrainState::PLAYERBRAIN_PEACEFUL:
                return "PLAYERBRAIN_PEACEFUL";
            case ePlayerBrainState::PLAYERBRAIN_WINNING:
                return "PLAYERBRAIN_WINNING";
            default:
                d2tm_assert(false);
                break;
        }
        return "";
    }

    void thinkState_Rest();

    void onEntityDiscoveredEvent(const CommonEvent &event);

    void produceMissions();

    void addMission(ePlayerBrainMissionKind kind, std::vector<s_groupKind> &group, int initialDelay,
                    int id);

    bool hasMission(const int id);

    s_SkirmishPlayer_PlaceForStructure thinkAboutNextStructureToBuildAndPlace();

    structureID getStructureToBuild() const;

    structureID getStructureIdToBuildWithoutConsideringPowerUsage() const;

    bool hasBuildOrderQueuedForStructure();

    bool hasBuildOrderQueuedForUnit(int buildId);

    void evaluateEconomyState();

    void produceSkirmishGroundAttackMission(int missionId);

    void findNewLocationOrMoveAnyBlockingUnitsOrCancelBuild(s_buildOrder *pBuildOrder, cBuildingListItem *pItem, const s_PlaceResult &placeResult);

    bool findNewPlaceToPlaceStructureOrCancelBuild(s_buildOrder *pBuildOrder, cBuildingListItem *pItem);

    void addBuildOrderForUnit(unitTypeID type);

    void buildUnitIfICanAndNotAlreadyQueued(unitTypeID type);

    void logMissions();

    void produceMissionsDuringPeacetime(unitTypeID scoutingUnitType);

    void produceMissionsWhenEnemyDetected();

    void produceSuperWeaponMissionsWhenApplicable();

    void produceEconomyImprovingMissions();

    void respondToThreat(cUnit *threat, cUnit *victim, int cellOriginOfThreat, int maxUnitsToOrder);

    ePlayerBrainSkirmishEconomyState determineEconomyState();

    int calculateEconomyScore();
};

// the brain of a computer player in a skirmish: the skirmish brain, or the rules brain with SkirmishBrainRules.brn
std::unique_ptr<cPlayerBrain> createSkirmishBrain(cPlayer *player, bool fromRules, bool oldCampaignBrain);

}
