/**
 * @file cPlayerBrainRules.h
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

#include "cPlayerBrain.h"
#include "AIRuleRunner.hpp"
#include "BasePlan.hpp"
#include "EventSensors.hpp"
#include "PlayerAICommander.hpp"
#include "Squads.hpp"

#include "include/sGameEvent.h"

#include <memory>

struct s_DataCampaign;

namespace brains {

// runs EmptyRules.brn, or, when asked for them, SkirmishRules<House>.brn or the campaign's CampaignRules<House>.brn of
// the player's house
class cPlayerBrainRules : public brains::cPlayerBrain {

public:
    enum class Rules { EMPTY, CAMPAIGN, SKIRMISH };

    // the campaign is for mission_level()
    explicit cPlayerBrainRules(cPlayer *player, Rules rules = Rules::EMPTY, const s_DataCampaign *campaign = nullptr);

    void serviceInit(sGameServices *services) override;

    void think() override;

    std::optional<RunnerSnapshot> ruleSnapshot() const override;

    void onNotifyGameEvent(const s_GameEvent &event) override;

private:
    // on the first think(): a scenario sets the player's house after its brain is created
    void loadRules();
    void onEntityDiscovered(const CommonEvent &event);
    void raiseWhenNearBase(const CommonEvent &event);
    void forgetTarget(SquadDestination enemy);
    void onUnitEvent(eGameEventType eventType, const CommonEvent &event);
    void onDamaged(const DamagedEvent &event);

    Rules m_rules;
    bool m_rulesLoaded = false;
    AIRuleRunner m_ruleRunner;
    ScriptMemory m_scriptMemory;
    EventSensors m_sensors;
    std::unique_ptr<AIBlackboard> m_blackboard;
    BasePlan m_basePlan;
    Squads m_squads;
    CreditReservation m_reservation;
    bool m_enemyDetected = false;
    int m_brainTicks = 0; // brain ticks since the brain started, for game_time()
    const s_DataCampaign *m_campaign;
    std::unique_ptr<PlayerAICommander> m_commander;
};

}
