/**
 * @file cPlayerBrainCampaign.h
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
#include "gameobjects/players/brains/cPlayerBrain.h"
#include "gameobjects/players/brains/cPlayerBrainData.h"
#include "gameobjects/players/brains/missions/cPlayerBrainMission.h"

#include <set>

struct CommonEvent;
struct DamagedEvent;
struct s_DataCampaign;

namespace brains {

/**
 * The cPlayerBrainCampaign is responsible for being an AI brain during campaign missions. This is different
 * compared to the Skirmish brain.
 */
class cPlayerBrainCampaign : public cPlayerBrain {

    const int SPECIAL_MISSION1 = 50;
    const int SPECIAL_MISSION2 = 51;
    const int SPECIAL_MISSION3 = 52;

public:
    explicit cPlayerBrainCampaign(cPlayer *player, s_DataCampaign* dataCampaign);

    ~cPlayerBrainCampaign();

    void serviceInit(sGameServices* services) override;

    void think() override;

    void thinkFast() override;

    void onNotifyGameEvent(const s_GameEvent &event) override;

    void addBuildOrder(s_buildOrder order) override;

    void log(const std::string &txt);

private:
    ePlayerBrainState m_state;

    ePlayerBrainCampaignThinkState m_thinkState;

    int m_TIMER_rest;

    // at which cells did we detect an enemy? Remember those.
    std::set<int> m_discoveredEnemyAtCell;

    std::vector<cPlayerBrainMission> m_missions;
    std::vector<s_structurePosition> m_myBase;
    std::vector<s_buildOrder> m_buildOrders;

    int m_centerOfBaseCell;

    void onMyStructureDestroyed(const CommonEvent &event);

    void onMyStructureCreated(const CommonEvent &event);

    void onMyStructureAttacked(const DamagedEvent &event);

    void onMyStructureDecayed(const CommonEvent &event);

    void onMyUnitAttacked(const DamagedEvent &event);

    void thinkState_ScanBase();

    void thinkState_Missions();

    void thinkState_Evaluate();

    void thinkState_EndGame();

    void thinkState_ProcessBuildOrders();

    void changeThinkStateTo(const ePlayerBrainCampaignThinkState &newState);

    static const char *ePlayerBrainCampaignThinkStateString(const ePlayerBrainCampaignThinkState &state) {
        switch (state) {
            case ePlayerBrainCampaignThinkState::PLAYERBRAIN_CAMPAIGN_STATE_EVALUATE:
                return "PLAYERBRAIN_CAMPAIGN_STATE_EVALUATE";
            case ePlayerBrainCampaignThinkState::PLAYERBRAIN_CAMPAIGN_STATE_PROCESS_BUILDORDERS:
                return "PLAYERBRAIN_CAMPAIGN_STATE_PROCESS_BUILDORDERS";
            case ePlayerBrainCampaignThinkState::PLAYERBRAIN_CAMPAIGN_STATE_SCAN_BASE:
                return "PLAYERBRAIN_CAMPAIGN_STATE_SCAN_BASE";
            case ePlayerBrainCampaignThinkState::PLAYERBRAIN_CAMPAIGN_STATE_ENDGAME:
                return "PLAYERBRAIN_CAMPAIGN_STATE_ENDGAME";
            case ePlayerBrainCampaignThinkState::PLAYERBRAIN_CAMPAIGN_STATE_MISSIONS:
                return "PLAYERBRAIN_CAMPAIGN_STATE_MISSIONS";
            case ePlayerBrainCampaignThinkState::PLAYERBRAIN_CAMPAIGN_STATE_REST:
                return "PLAYERBRAIN_CAMPAIGN_STATE_REST";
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

    void addMission(ePlayerBrainMissionKind kind, const std::vector<s_groupKind> &group, int initialDelay,
                    int id);

    bool hasMission(const int id);

    void produceLevel2Missions(unitTypeID soldierKind, unitTypeID infantryKind);

    void produceLevel3Missions(unitTypeID trikeKind, unitTypeID soldierKind, unitTypeID infantryKind);

    void produceLevel4Missions(unitTypeID trikeKind, unitTypeID infantryKind);

    void produceLevel5Missions(unitTypeID trikeKind, unitTypeID infantryKind);

    void produceLevel6Missions(unitTypeID trikeKind, unitTypeID infantryKind);

    void produceLevel7Missions(unitTypeID trikeKind, unitTypeID infantryKind);

    void produceLevel8Missions(unitTypeID trikeKind, unitTypeID infantryKind);

    void produceLevel9Missions(unitTypeID trikeKind, unitTypeID infantryKind);

    void respondToThreat(cUnit *threat, cUnit *victim, int cellOriginOfThreat, int maxUnitsToOrder);

    s_DataCampaign* m_dataCampaign;
};

}
