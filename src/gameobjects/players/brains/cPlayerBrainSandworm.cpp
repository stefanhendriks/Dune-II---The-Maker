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
#include "EngineAIBlackboard.hpp"
#include "EngineAICommander.hpp"
#include "SandwormThink.hpp"
#include "include/cAssert.h"
#include "gameobjects/players/brains/cPlayerBrainData.h"

namespace brains {
cPlayerBrainSandworm::cPlayerBrainSandworm(cPlayer *player) : cPlayerBrain(player)
{
    d2tm_assert(player != nullptr);
    TIMER_think = 0;
}

cPlayerBrainSandworm::~cPlayerBrainSandworm()
{

}

void cPlayerBrainSandworm::serviceInit(sGameServices* services)
{
    cPlayerBrain::serviceInit(services);
    m_blackboard = std::make_unique<EngineAIBlackboard>(player, m_objects);
    m_commander = std::make_unique<EngineAICommander>(m_objects);
}

void cPlayerBrainSandworm::think()
{
    TIMER_think++;
    if (TIMER_think < m_aiParameters.sandworm.thinkInterval) {
        return;
    }

    TIMER_think = 0;
    moveIdleSandworms(*m_blackboard, *m_commander);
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
