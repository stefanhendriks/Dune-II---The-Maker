/**
 * @file cPlayerBrainSandworm.cpp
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

#include "cPlayerBrainSandworm.h"
#include "SandwormAIBlackboard.hpp"
#include "SandwormAICommander.hpp"
#include "context/cInfoContext.h"
#include "game/cGameSettings.h"
#include "gameobjects/players/cPlayer.h"
#include "include/cAssert.h"
#include "gameobjects/players/brains/cPlayerBrainData.h"

namespace brains {
cPlayerBrainSandworm::cPlayerBrainSandworm(cPlayer *player) : cPlayerBrain(player)
{
    d2tm_assert(player != nullptr);
    // brains created in cGame::init() come before the player has its infos; they are replaced before a game starts
    if (player->getInfos() != nullptr) {
        m_ruleRunner = AIRuleRunner(player->getInfos()->getSandwormRules(), 0); // a worm has no mission
    }
}

cPlayerBrainSandworm::~cPlayerBrainSandworm()
{

}

void cPlayerBrainSandworm::serviceInit(sGameServices* services)
{
    cPlayerBrain::serviceInit(services);
    m_blackboard = std::make_unique<SandwormAIBlackboard>(player, m_objects);
    m_commander = std::make_unique<SandwormAICommander>(m_objects, m_eventEmitter);
}

void cPlayerBrainSandworm::think()
{
    m_ruleRunner.think(*m_blackboard, m_scriptMemory, *m_commander, !m_settings->isDisableWormAi());
}

void cPlayerBrainSandworm::onNotifyGameEvent(const s_GameEvent &)
{

}

void cPlayerBrainSandworm::addBuildOrder(s_buildOrder)
{

}

void cPlayerBrainSandworm::thinkFast()
{

}
}
