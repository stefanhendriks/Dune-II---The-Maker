/**
 * @file cPlayerBrain.cpp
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

#include "include/PerfLog.hpp"
#include "cPlayerBrain.h"
#include "Squads.hpp"
#include "gameobjects/structures/StructureID.hpp"
#include "context/cGameObjectContext.h"
#include "context/cInfoContext.h"
#include "gameobjects/players/cPlayer.h"
#include "game/cGameSettings.h"
#include "context/GameContext.hpp"
#include "include/sGameServices.h"
#include "include/cAssert.h"
#include "gameobjects/map/MapGeometry.hpp"
#include "gameobjects/units/cUnit.h"
#include "gameobjects/structures/cRepairFacility.h"
#include "gameobjects/players/brains/cPlayerBrainData.h"

#include <algorithm>
#include <cstdlib>
#include <format>
#include <map>
#include <utility>

namespace brains {

cPlayerBrain::~cPlayerBrain() = default;

std::vector<SquadSnapshot> cPlayerBrain::squadSnapshots(const Squads &squads) const
{
    std::vector<SquadSnapshot> result;
    for (const SquadId squad : squads.ids()) {
        SquadSnapshot &out = result.emplace_back();
        out.id = std::to_underlying(squad);

        std::map<unitTypeID, int> amounts;
        for (const UnitId member : squads.members(squad)) {
            const cUnit *unit = m_objects->getUnit(std::to_underlying(member));
            if (unit->isValid()) amounts[unit->getType()]++;
        }
        for (const auto &[type, amount] : amounts) {
            if (!out.units.empty()) out.units += ", ";
            out.units += std::format("{} x{}", m_info->getUnitInfo(type).name, amount);
        }

        const std::optional<SquadDestination> target = squads.target(squad);
        if (!target) continue;
        if (const CellId *cell = std::get_if<CellId>(&*target)) {
            out.target = std::format("cell {}", std::to_underlying(*cell));
        } else if (const UnitId *unit = std::get_if<UnitId>(&*target)) {
            out.target = std::format("unit {}", std::to_underlying(*unit));
        } else {
            out.target = std::format("structure {}", std::to_underlying(std::get<StructureId>(*target)));
        }
    }
    return result;
}

cPlayerBrain::cPlayerBrain(cPlayer *player) : player(player)
{
    d2tm_assert(player != nullptr);
    // brains created in cGame::init() come before the player has its infos; they are replaced before a game starts
    if (player->getInfos() != nullptr) {
        m_aiParameters = player->getInfos()->getAiParameters();
    }
}

void cPlayerBrain::serviceInit(sGameServices* services)
{
    m_objects = services->objects;
    m_info = services->info;
    m_settings = services->settings;
    m_eventEmitter = services->eventEmitter;
}

void cPlayerBrain::addBuildOrder(s_buildOrder)
{
}

bool cPlayerBrain::recallForRepairWhenBadlyDamaged(cUnit *unit)
{
    if (!unit->isValid() || !unit->isEligibleForRepair()) return false;
    if (unit->isHeadingForRepair()) return false;
    // ejected to fight; it goes back to repair after the fight (see thinkUnitsEjectedFromRepair)
    if (m_idleTicksOfUnitsEjectedFromRepair.contains(unit->iID)) return false;

    const s_AiSharedParameters &parameters = m_aiParameters.shared;
    const double health = unit->getHealthNormalized();
    // cheap checks first, looking for friendly units near this one is not
    if (health >= std::max(parameters.repairRecallAmbushedBelowHpFraction, parameters.repairRecallSiegingBelowHpFraction)) return false;
    if (!player->hasAtleastOneStructure(structureID::REPAIR)) return false;
    if (health >= parameters.repairRecallBelowHpFraction(hasFriendlyUnitFightingNear(unit))) return false;

    const eHeadTowardsStructureResult result = unit->findBestStructureCandidateAndHeadTowardsItOrWait(structureID::REPAIR, true, INTENT_REPAIR);
    return result == eHeadTowardsStructureResult::SUCCESS_RETURNING ||
           result == eHeadTowardsStructureResult::SUCCESS_AWAITING_CARRYALL;
}

void cPlayerBrain::ejectRepairingUnitsToFight(structureID attackedStructureType, cUnit *attacker)
{
    const bool repairStalled = player->getCredits() <= 0;
    if (!m_aiParameters.shared.ejectRepairingUnitsWhenAttacked(attackedStructureType, repairStalled)) return;
    ejectRepairingUnits(attacker);
}

bool cPlayerBrain::ejectRepairingUnits(cUnit *attacker)
{
    bool ejected = false;

    for (int structureId : player->getAllMyStructuresAsIdForType(structureID::REPAIR)) {
        auto *facility = dynamic_cast<cRepairFacility *>(m_objects->getStructure(structureId));
        if (!facility || !facility->hasUnitWithin()) continue;

        cUnit *unit = m_objects->getUnit(facility->getUnitIdWithin());
        // without a valid target the unit keeps repairing
        const bool canHitAttacker = attacker->isAirbornUnit() ? unit->canAttackAirUnits() : unit->getUnitInfo().canAttackUnits;
        if (!canHitAttacker) continue;

        facility->ejectUnit();
        unit->attackUnit(attacker->iID);
        m_idleTicksOfUnitsEjectedFromRepair[unit->iID] = 0;
        ejected = true;
    }
    return ejected;
}

void cPlayerBrain::thinkUnitsEjectedFromRepair()
{
    const perf::PerfScope perfScope(perf::Part::ActAttack, perf::PLAYER_OF_PARENT);
    for (auto it = m_idleTicksOfUnitsEjectedFromRepair.begin(); it != m_idleTicksOfUnitsEjectedFromRepair.end();) {
        cUnit *unit = m_objects->getUnit(it->first);
        if (!unit->isAlive() || !unit->belongsTo(player)) {
            it = m_idleTicksOfUnitsEjectedFromRepair.erase(it);
            continue;
        }
        if (unit->isAttacking()) {
            // still fighting, the idle time starts after the fight
            it->second = 0;
            ++it;
            continue;
        }
        if (!unit->isIdle()) {
            // got another order (ie, moving somewhere), leave it be
            it = m_idleTicksOfUnitsEjectedFromRepair.erase(it);
            continue;
        }
        if (++it->second < m_aiParameters.shared.repairEjectReturnAfterIdleTicks) {
            ++it;
            continue;
        }
        if (unit->isEligibleForRepair() && player->hasAtleastOneStructure(structureID::REPAIR)) {
            unit->findBestStructureCandidateAndHeadTowardsItOrWait(structureID::REPAIR, true, INTENT_REPAIR);
        }
        it = m_idleTicksOfUnitsEjectedFromRepair.erase(it);
    }
}

bool cPlayerBrain::hasFriendlyUnitFightingNear(cUnit *unit) const
{
    const MapGeometry *geometry = m_objects->getMapGeometry();
    const int radius = m_aiParameters.shared.repairRecallSiegeRadius;
    const int unitX = geometry->getCellX(unit->getCell());
    const int unitY = geometry->getCellY(unit->getCell());
    for (int i = 0; i < m_objects->getUnitsSize(); i++) {
        cUnit *other = m_objects->getUnit(i);
        if (other == unit) continue;
        if (!other->isAlive()) continue;
        if (!other->belongsTo(player)) continue;
        if (other->isAirbornUnit()) continue;
        if (!other->isAttacking()) continue;
        if (std::abs(geometry->getCellX(other->getCell()) - unitX) > radius) continue;
        if (std::abs(geometry->getCellY(other->getCell()) - unitY) > radius) continue;
        return true;
    }
    return false;
}

}