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

#include "cPlayerBrainRules.h"
#include "PlayerAIBlackboard.hpp"
#include "context/cGameObjectContext.h"
#include "context/cInfoContext.h"
#include "gameobjects/players/cPlayer.h"
#include "gameobjects/structures/cAbstractStructure.h"
#include "include/sGameEvent.h"

namespace brains {

cPlayerBrainRules::cPlayerBrainRules(cPlayer *player) : cPlayerBrain(player)
{
    // see cPlayerBrain: a player may not have its infos yet
    if (player->getInfos() != nullptr) {
        m_ruleRunner = AIRuleRunner(player->getInfos()->getEmptyRules());
    }
}

void cPlayerBrainRules::serviceInit(sGameServices *services)
{
    cPlayerBrain::serviceInit(services);
    m_blackboard = std::make_unique<PlayerAIBlackboard>(player, m_objects, m_basePlan);
    m_commander = std::make_unique<PlayerAICommander>(player, m_objects, m_basePlan);
}

void cPlayerBrainRules::think()
{
    m_ruleRunner.think(*m_blackboard, m_scriptMemory, *m_commander, true);
}

// the structures of the player that stand and fall, for rebuilding them
void cPlayerBrainRules::onNotifyGameEvent(const s_GameEvent &event)
{
    const auto *commonEvent = std::get_if<CommonEvent>(&event.data);
    if (!commonEvent || commonEvent->player != player || commonEvent->entityType != eBuildType::STRUCTURE) return;

    if (event.eventType == eGameEventType::GAME_EVENT_CREATED) {
        cAbstractStructure *structure = m_objects->getStructure(commonEvent->entityID);
        if (!structure) return;
        m_basePlan.structureCreated(structure->getCell(), structure->getType(), structure->getStructureId());
    } else if (event.eventType == eGameEventType::GAME_EVENT_DESTROYED) {
        m_basePlan.structureDestroyed(commonEvent->entityID);
    }
}

}
