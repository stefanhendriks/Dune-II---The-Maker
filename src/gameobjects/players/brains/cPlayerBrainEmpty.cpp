/**
 * @file cPlayerBrainEmpty.cpp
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

#include "cPlayerBrainEmpty.h"
#include "context/cInfoContext.h"
#include "gameobjects/players/cPlayer.h"

namespace brains {

cPlayerBrainEmpty::cPlayerBrainEmpty(cPlayer *player) : cPlayerBrain(player)
{
    // see cPlayerBrain: a player may not have its infos yet
    if (player->getInfos() != nullptr) {
        m_ruleRunner = AIRuleRunner(player->getInfos()->getEmptyRules());
    }
}

void cPlayerBrainEmpty::think()
{
    m_ruleRunner.think(m_blackboard, m_scriptMemory, m_commander, true);
}

}
