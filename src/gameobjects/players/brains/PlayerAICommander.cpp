/**
 * @file PlayerAICommander.cpp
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

#include "PlayerAICommander.hpp"

#include "gameobjects/players/cPlayer.h"

namespace brains {

PlayerAICommander::PlayerAICommander(cPlayer *player) :
    m_player(player)
{
}

void PlayerAICommander::trainUnit(unitTypeID type)
{
    if (m_player->canBuildUnit(type) == eCantBuildReason::NONE) {
        m_player->startBuildingUnit(type);
    }
}

void PlayerAICommander::buildStructure(structureID type)
{
    if (m_player->canBuildStructure(type) == eCantBuildReason::NONE) {
        m_player->startBuildingStructure(type);
    }
}

}
