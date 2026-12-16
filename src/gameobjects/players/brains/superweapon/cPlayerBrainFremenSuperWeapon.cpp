/**
 * @file cPlayerBrainFremenSuperWeapon.cpp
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

#include "cPlayerBrainFremenSuperWeapon.h"
// #include "gameobjects/particles/cParticles.h"
#include "gameobjects/structures/cStructures.h"
#include "gameobjects/units/cUnits.h"
#include "context/cInfoContext.h"
#include "context/cGameObjectContext.h"

#include "gameobjects/map/cMap.h"
#include "gameobjects/players/cPlayer.h"
#include "gameobjects/players/cPlayers.h"
#include "utils/RNG.hpp"
#include "utils/common.h"
#include "utils/Log.h"
#include <format>

#include <algorithm>
#include <random>
#include "include/cAssert.h"
#include "gameobjects/players/brains/cPlayerBrainData.h"

namespace brains {

cPlayerBrainFremenSuperWeapon::cPlayerBrainFremenSuperWeapon(cPlayer *player) : cPlayerBrain(player)
{
    d2tm_assert(player != nullptr);
}

void cPlayerBrainFremenSuperWeapon::think()
{
    // find any unit that does not attack, and let it attack an enemy?
    bool foundIdleUnit = false;
    std::vector<int> ids = player->getAllMyUnits();
    for (auto &id : ids) {
        cUnit *cUnit = player->getObjects()->getUnit(id);
        if (cUnit->isIdle()) {
            foundIdleUnit = true;
            break;
        }
    }

    if (!foundIdleUnit) {
        return;
    }

    Logger::info(COMP_AI, "cPlayerBrainFremenSuperWeapon::think", "AI[{}] - found {} idle unit(s) to attack with.", player->getId(), ids.size());

    // attack things!
    int cellToAttack = -1;
    std::random_device rd;
    std::mt19937 g(rd());

    for (int i = 0; i < MAX_PLAYERS; i++) {
        cPlayer *pPlayer = player->getObjects()->getPlayer(i);
        if (pPlayer == nullptr) continue;
        if (pPlayer == player) continue; // skip self
        if (pPlayer->isSameTeamAs(player)) continue; // skip same team players
        if (pPlayer->getId() == AI_WORM) continue; // never send Fremen after sandworms

        // some chance to skip this player...
        if (RNG::rnd(100) > m_aiParameters.fremenSuperWeapon.skipPlayerAbove) {
            continue;
        }

        // nope! now choose which unit to attack
        std::vector<int> unitIds = pPlayer->getAllMyUnits();
        if (!unitIds.empty()) {
            std::shuffle(unitIds.begin(), unitIds.end(), g);
            cellToAttack = player->getObjects()->getUnit(unitIds.front())->getCell();
            if (RNG::rnd(100) > m_aiParameters.fremenSuperWeapon.keepUnitTargetAbove) break;
        }

        // or which structure
        std::vector<int> structureIds = pPlayer->getAllMyStructuresAsId();
        if (!structureIds.empty()) {
            // pick structure to attack
            std::shuffle(structureIds.begin(), structureIds.end(), g);
            cellToAttack = player->getObjects()->getStructures()[structureIds.front()]->getCell();
            if (RNG::rnd(100) > m_aiParameters.fremenSuperWeapon.keepStructureTargetAbove) break;
        }
    }

    player->log(std::format("cPlayerBrainFremenSuperWeapon::think() - cellToAttack = {}", cellToAttack));

    // order units to attack!
    for (auto &id : ids) {
        cUnit *pUnit = player->getObjects()->getUnit(id);
        if (!pUnit->isIdle()) continue;
        pUnit->attackAt(cellToAttack);
    }

    player->log("cPlayerBrainFremenSuperWeapon::think() - FINISHED");
}

void cPlayerBrainFremenSuperWeapon::onNotifyGameEvent(const s_GameEvent &)
{
    // not interested
}

void cPlayerBrainFremenSuperWeapon::addBuildOrder(s_buildOrder)
{

}

void cPlayerBrainFremenSuperWeapon::thinkFast()
{

}

}