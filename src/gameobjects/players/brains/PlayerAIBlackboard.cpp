/**
 * @file PlayerAIBlackboard.cpp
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

#include "PlayerAIBlackboard.hpp"

#include "CellsNearby.hpp"
#include "PlacementCheck.hpp"
#include "SpecialId.hpp"
#include "SpiceStorage.hpp"
#include "building/cItemBuilder.h"
#include "context/cInfoContext.h"
#include "context/cGameObjectContext.h"
#include "gameobjects/map/cMap.h"
#include "gameobjects/map/TerrainTypes.hpp"
#include "gameobjects/players/cPlayer.h"
#include "gameobjects/structures/cAbstractStructure.h"
#include "gameobjects/structures/cOrderProcesser.h"
#include "gameobjects/units/cUnit.h"
#include "gameobjects/units/UnitTypeID.hpp"
#include "include/sDataCampaign.h"
#include "sAiParameters.h"
#include "sidebar/cBuildingList.h"
#include "sidebar/cBuildingListItem.h"
#include "sidebar/cSideBar.h"
#include "utils/RNG.hpp"

#include <algorithm>
#include <utility>

namespace brains {

namespace {

bool isSpice(cMap &map, int cell)
{
    const int type = map.getCellType(cell);
    return type == TERRAIN_SPICE || type == TERRAIN_SPICEHILL;
}

// whether it is being built or waits in a queue
bool isInProduction(const cPlayer &player, eBuildType buildType, int buildId)
{
    cItemBuilder *itemBuilder = player.getItemBuilder();
    for (int i = 0; i < MAX_ITEMS; i++) {
        cBuildingListItem *item = itemBuilder->getItem(i);
        if (item && item->getBuildType() == buildType && item->getBuildId() == buildId) return true;
    }
    return false;
}

// a production line is a list of the sidebar plus a sublist in it
bool isLineFree(const cPlayer &player, eListType listType, int subList)
{
    cItemBuilder *itemBuilder = player.getItemBuilder();
    for (int i = 0; i < MAX_ITEMS; i++) {
        cBuildingListItem *item = itemBuilder->getItem(i);
        if (item && item->getList()->getType() == listType && item->getSubList() == subList) return false;
    }
    return player.isUpgradingList(listType, subList) == nullptr;
}

}

PlayerAIBlackboard::PlayerAIBlackboard(cPlayer *player, cGameObjectContext *objects, const BasePlan &basePlan,
                                       const Squads &squads, const CreditReservation &reservation, const s_AiMissionParameters &missionParameters,
                                       const bool &enemyDetected, const EventSensors *sensors, const ScriptMemory *memory, const int *brainTicks,
                                       const s_DataCampaign *campaign) :
    m_player(player),
    m_objects(objects),
    m_basePlan(basePlan),
    m_squads(squads),
    m_reservation(reservation),
    m_enemyDetected(enemyDetected),
    m_memory(memory),
    m_brainTicks(brainTicks),
    m_campaign(campaign),
    m_sensors(sensors),
    m_missionParameters(missionParameters)
{
}

int PlayerAIBlackboard::money() const
{
    return m_player->getCredits() - m_reservation.committed();
}

int PlayerAIBlackboard::reservedMoney() const
{
    return m_reservation.amount();
}

int PlayerAIBlackboard::powerBalance() const
{
    return m_player->getPowerProduced() - m_player->getPowerUsage();
}

int PlayerAIBlackboard::spiceCellsNearRefineries(int cells) const
{
    std::vector<int> refineries;
    for (int id : m_player->getAllMyStructuresAsIdForType(structureID::REFINERY)) {
        refineries.push_back(m_objects->getStructure(id)->getCell());
    }
    return countCellsNearby(*m_objects->getMapGeometry(), refineries, cells, [this](int cell) {
        return isSpice(*m_objects->getMap(), cell);
    });
}

int PlayerAIBlackboard::idleHarvesterCount() const
{
    int count = 0;
    for (int id : m_player->getAllMyUnitsForType(unitTypeID::HARVESTER)) {
        cUnit *harvester = m_objects->getUnit(id);
        // a harvester that is harvesting stands still too, on spice
        if (harvester->isAlive() && harvester->isIdle() && !isSpice(*m_objects->getMap(), harvester->getCell())) {
            count++;
        }
    }
    return count;
}

// a unit that can attack units or air units: harvesters, carry-alls and the like do not count
static bool isArmyUnit(cUnit &unit)
{
    return unit.isValid() && unit.isAttackingUnit();
}

int PlayerAIBlackboard::armySize() const
{
    int count = 0;
    for (int unitId : m_player->getAllMyUnits()) {
        if (isArmyUnit(*m_objects->getUnit(unitId))) count++;
    }
    return count;
}

int PlayerAIBlackboard::idleArmyCount() const
{
    int count = 0;
    for (int unitId : m_player->getAllMyUnits()) {
        cUnit *unit = m_objects->getUnit(unitId);
        if (isArmyUnit(*unit) && unit->isIdle() && !unit->isUnableToMove() && !unit->isAssignedAnyMission()) count++;
    }
    return count;
}

int PlayerAIBlackboard::gameTime() const
{
    return m_brainTicks ? *m_brainTicks : 0;
}

int PlayerAIBlackboard::missionLevel() const
{
    return m_campaign ? m_campaign->mission : 0;
}

int PlayerAIBlackboard::spiceCapacityRatio() const
{
    return storagePercentage(m_player->getCredits(), static_cast<int>(m_player->getMaxCredits()));
}

int PlayerAIBlackboard::structureCount(structureID type) const
{
    // -1 for slabs and walls, which are not counted
    return std::max(0, m_player->getAmountOfStructuresForType(type));
}

int PlayerAIBlackboard::unitCount(unitTypeID type) const
{
    return m_player->getAmountOfUnitsForType(type);
}

bool PlayerAIBlackboard::isBuildingStructure(structureID type) const
{
    return isInProduction(*m_player, STRUCTURE, std::to_underlying(type));
}

bool PlayerAIBlackboard::isTrainingUnit(unitTypeID type) const
{
    return isInProduction(*m_player, UNIT, std::to_underlying(type));
}

bool PlayerAIBlackboard::isConstructionYardIdle() const
{
    return m_player->hasAtleastOneStructure(structureID::CONSTYARD) &&
           isLineFree(*m_player, eListType::LIST_CONSTYARD, SUBLIST_CONSTYARD);
}

BuildQueue PlayerAIBlackboard::queueOf(unitTypeID type) const
{
    // the same lists as isFactoryIdle(): the sidebar list and sublist are what makes a building busy
    const s_UnitInfo &info = m_player->getInfos()->getUnitInfo(type);
    if (info.listType == eListType::LIST_FOOT_UNITS) {
        if (info.subListId == SUBLIST_INFANTRY) return BuildQueue::BARRACKS;
        if (info.subListId == SUBLIST_TROOPERS) return BuildQueue::WOR;
    } else if (info.listType == eListType::LIST_UNITS) {
        if (info.subListId == SUBLIST_LIGHTFCTRY) return BuildQueue::LIGHT_FACTORY;
        if (info.subListId == SUBLIST_HEAVYFCTRY) return BuildQueue::HEAVY_FACTORY;
        if (info.subListId == SUBLIST_HIGHTECH) return BuildQueue::HIGHTECH;
    }
    return BuildQueue::GENERAL;
}

bool PlayerAIBlackboard::isQueueIdle(BuildQueue queue) const
{
    // isFactoryIdle() and isConstructionYardIdle() are false without the building, and while it builds or upgrades
    switch (queue) {
        case BuildQueue::CONSTRUCTION_YARD:
            return isConstructionYardIdle();
        case BuildQueue::HEAVY_FACTORY:
            return isFactoryIdle(structureID::HEAVYFACTORY);
        case BuildQueue::LIGHT_FACTORY:
            return isFactoryIdle(structureID::LIGHTFACTORY);
        case BuildQueue::WOR:
            return isFactoryIdle(structureID::WOR);
        case BuildQueue::BARRACKS:
            return isFactoryIdle(structureID::BARRACKS);
        case BuildQueue::HIGHTECH:
            return isFactoryIdle(structureID::HIGHTECH);
        case BuildQueue::GENERAL:
        case BuildQueue::STARPORT:
            return true;
    }
    return true;
}

bool PlayerAIBlackboard::isFactoryIdle(structureID factory) const
{
    if (!m_player->hasAtleastOneStructure(factory)) return false;
    switch (factory) {
        case structureID::BARRACKS:
            return isLineFree(*m_player, eListType::LIST_FOOT_UNITS, SUBLIST_INFANTRY);
        case structureID::WOR:
            return isLineFree(*m_player, eListType::LIST_FOOT_UNITS, SUBLIST_TROOPERS);
        case structureID::LIGHTFACTORY:
            return isLineFree(*m_player, eListType::LIST_UNITS, SUBLIST_LIGHTFCTRY);
        case structureID::HEAVYFACTORY:
            return isLineFree(*m_player, eListType::LIST_UNITS, SUBLIST_HEAVYFCTRY);
        case structureID::HIGHTECH:
            return isLineFree(*m_player, eListType::LIST_UNITS, SUBLIST_HIGHTECH);
        default:
            return false;
    }
}

// the sidebar only offers what the tech tree allows
bool PlayerAIBlackboard::canAfford(structureID type) const
{
    return m_player->hasAtleastOneStructure(structureID::CONSTYARD) &&
           m_player->hasEnoughCreditsForStructure(type) &&
           m_reservation.allows(m_player->getCredits(), m_player->getInfos()->getStructureInfo(type).cost, type) &&
           m_player->isStructureTypeAvailableForConstruction(type);
}

bool PlayerAIBlackboard::canAfford(unitTypeID type) const
{
    const eListType listType = m_player->getInfos()->getUnitInfo(type).listType;
    return m_player->hasEnoughCreditsForUnit(type) &&
           m_reservation.allows(m_player->getCredits(), m_player->getInfos()->getUnitInfo(type).cost, type) &&
           m_player->getSideBar()->getBuildingListItem(listType, std::to_underlying(type)) != nullptr;
}

bool PlayerAIBlackboard::canBuild(structureID type) const
{
    return m_player->hasAtleastOneStructure(structureID::CONSTYARD) &&
           m_player->isStructureTypeAvailableForConstruction(type);
}

bool PlayerAIBlackboard::canBuild(unitTypeID type) const
{
    const eListType listType = m_player->getInfos()->getUnitInfo(type).listType;
    return m_player->getSideBar()->getBuildingListItem(listType, std::to_underlying(type)) != nullptr;
}

int PlayerAIBlackboard::buildTimeTicks(unitTypeID type) const
{
    const eListType listType = m_player->getInfos()->getUnitInfo(type).listType;
    cBuildingListItem *item = m_player->getSideBar()->getBuildingListItem(listType, std::to_underlying(type));
    return item != nullptr ? item->getTotalBuildTimeInMs() / 100 : 0; // a brain tick is 100 ms
}

bool PlayerAIBlackboard::isUpgradeAvailable(structureID type) const
{
    return m_player->isUpgradeAvailableToGrantStructure(type) != nullptr;
}

bool PlayerAIBlackboard::isUpgradeAvailable(unitTypeID type) const
{
    return m_player->isUpgradeAvailableToGrantUnit(type) != nullptr;
}

bool PlayerAIBlackboard::isUpgradeAvailable(upgradeTypeID type) const
{
    cBuildingListItem *item = m_player->getSideBar()->getBuildingListItem(eListType::LIST_UPGRADES, std::to_underlying(type));
    return item && item->isAvailable() && !item->isBuilding() && !isUpgradeApplied(type);
}

bool PlayerAIBlackboard::isUpgradeApplied(upgradeTypeID type) const
{
    return m_player->isUpgradeApplied(type);
}

bool PlayerAIBlackboard::isUpgrading(upgradeTypeID type) const
{
    cBuildingListItem *item = m_player->getSideBar()->getBuildingListItem(eListType::LIST_UPGRADES, std::to_underlying(type));
    return item && item->isBuilding();
}

bool PlayerAIBlackboard::isSpecialAvailable(SpecialType special) const
{
    return m_player->getSideBar()->getBuildingListItem(eListType::LIST_PALACE, specialId(special)) != nullptr;
}

bool PlayerAIBlackboard::isSpecialReady(SpecialType special) const
{
    cBuildingListItem *item = m_player->getSpecialAwaitingPlacement();
    return item && item->getBuildId() == specialId(special);
}

int PlayerAIBlackboard::powerDrain(structureID type) const
{
    return m_player->getInfos()->getStructureInfo(type).power_drain;
}

int PlayerAIBlackboard::lostStructureCount(structureID type) const
{
    return m_basePlan.lostCount(type);
}

bool PlayerAIBlackboard::hasLostStructure() const
{
    return m_basePlan.hasLost();
}

bool PlayerAIBlackboard::isStructureAwaitingPlacement(structureID type) const
{
    return m_player->isBuildingStructureAwaitingPlacement() && m_player->getStructureTypeBeingBuilt() == type;
}

bool PlayerAIBlackboard::isPlacementBlocked() const
{
    if (!m_player->isBuildingStructureAwaitingPlacement()) return false;

    const structureID type = m_player->getStructureTypeBeingBuilt();
    const std::optional<int> cell = m_basePlan.cellToRebuild(type);
    if (cell && placementStateAt(m_player, m_objects, *cell, type) != PlacementState::BLOCKED) return false;

    return m_player->findCellToPlaceStructure(type) < 0;
}

int PlayerAIBlackboard::squadSize(SquadId squad) const
{
    return m_squads.size(squad);
}

int PlayerAIBlackboard::squadUnitCount(SquadId squad, unitTypeID type) const
{
    int count = 0;
    for (UnitId member : m_squads.members(squad)) {
        const cUnit *unit = m_objects->getUnit(std::to_underlying(member));
        if (unit->isValid() && unit->getType() == type) count++;
    }
    return count;
}

int PlayerAIBlackboard::unassignedUnitCount(unitTypeID type) const
{
    int count = 0;
    for (int unitId : m_player->getAllMyUnitsForType(type)) {
        cUnit *unit = m_objects->getUnit(unitId);
        if (unit->isValid() && !unit->isAssignedAnyMission()) count++;
    }
    return count;
}

int PlayerAIBlackboard::idleUnitCount(unitTypeID type) const
{
    int count = 0;
    for (int unitId : m_player->getAllMyUnitsForType(type)) {
        cUnit *unit = m_objects->getUnit(unitId);
        if (unit->isValid() && unit->isIdle() && !unit->isUnableToMove() && !unit->isAssignedAnyMission()) count++;
    }
    return count;
}

bool PlayerAIBlackboard::squadHasTarget(SquadId squad) const
{
    return m_squads.target(squad).has_value();
}

bool PlayerAIBlackboard::isEnemyDetected() const
{
    return m_enemyDetected;
}

bool PlayerAIBlackboard::isEnemyBaseFound() const
{
    for (int i = 0; i < MAX_STRUCTURES; i++) {
        cAbstractStructure *structure = m_objects->getStructure(i);
        if (!structure || !structure->isValid()) continue;
        if (structure->getPlayer() == m_player || structure->getPlayer()->isSameTeamAs(m_player)) continue;
        if (!isBaseStructure(structure->getType())) continue;
        if (m_objects->getMap()->isStructureVisible(structure, m_player)) return true;
    }
    return false;
}

bool PlayerAIBlackboard::starportAcceptsOrders() const
{
    return m_player->getOrderProcesser()->acceptsOrders();
}

// a new target is picked when an idle unit is near enough, or a moving unit is nearly there
bool PlayerAIBlackboard::squadArrived(SquadId squad) const
{
    const std::optional<SquadDestination> destination = m_squads.target(squad);
    if (!destination) return false;
    const CellId *target = std::get_if<CellId>(&*destination);
    if (!target) return false;

    for (UnitId member : m_squads.members(squad)) {
        cUnit *unit = m_objects->getUnit(std::to_underlying(member));
        if (!unit->isValid()) continue;

        const double distance = m_objects->getMapGeometry()->distance(unit->getCell(), std::to_underlying(*target));
        const int arrivedDistance = unit->isIdle() ? m_missionParameters.exploreArrivedDistanceIdle
                                                    : m_missionParameters.exploreArrivedDistanceMoving;
        if (distance < arrivedDistance) return true;
    }
    return false;
}

int PlayerAIBlackboard::alarmTicksLeft(std::string_view alarm) const
{
    return m_sensors && m_memory ? m_sensors->ticksLeft(*m_memory, alarm) : 0;
}

int PlayerAIBlackboard::alarmTicksSince(std::string_view alarm) const
{
    return m_sensors ? m_sensors->ticksSince(alarm) : EventSensors::NEVER_RAISED;
}

int PlayerAIBlackboard::randomNumberBelow(int number) const
{
    return RNG::rnd(number);
}

}
