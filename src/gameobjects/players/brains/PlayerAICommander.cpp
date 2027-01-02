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

#include "include/PerfLog.hpp"
#include "PlayerAICommander.hpp"

#include "context/AIRulesLoader.hpp"
#include "context/cGameObjectContext.h"
#include "context/cInfoContext.h"
#include "gameobjects/players/cPlayer.h"
#include "gameobjects/map/cMap.h"
#include "gameobjects/structures/cStructureFactory.h"
#include "gameobjects/units/cUnit.h"
#include "gameobjects/structures/cAbstractStructure.h"
#include "gameobjects/structures/cOrderProcesser.h"
#include "sidebar/cBuildingList.h"
#include "sidebar/cBuildingListItem.h"
#include "sidebar/cSideBar.h"
#include "PlacementCheck.hpp"
#include "cPlayerBrain.h"
#include "sAiParameters.h"
#include "SpecialId.hpp"
#include "game/cEventEmitter.h"
#include "include/sGameEvent.h"
#include "utils/Log.h"
#include "utils/RNG.hpp"

#include <algorithm>
#include <filesystem>
#include <format>
#include <utility>

namespace brains {

PlayerAICommander::PlayerAICommander(cPlayer *player, cGameObjectContext *objects, BasePlan &basePlan, Squads &squads,
                                   CreditReservation &reservation,
                                   const s_AiMissionParameters &missionParameters, cPlayerBrain &brain) :
    m_player(player),
    m_objects(objects),
    m_basePlan(basePlan),
    m_squads(squads),
    m_reservation(reservation),
    m_missionParameters(missionParameters),
    m_brain(brain)
{
}

bool PlayerAICommander::trainUnit(unitTypeID type)
{
    const perf::PerfScope perfScope(perf::Part::ActProduce, perf::PLAYER_OF_PARENT);
    if (m_player->canBuildUnit(type) != eCantBuildReason::NONE) return false;
    if (!m_reservation.allows(m_player->getCredits(), m_player->getInfos()->getUnitInfo(type).cost, type)) return false;

    m_player->startBuildingUnit(type);
    m_reservation.commit(m_player->getInfos()->getUnitInfo(type).cost);
    m_reservation.onStarted(type);
    return true;
}

bool PlayerAICommander::buildStructure(structureID type)
{
    const perf::PerfScope perfScope(perf::Part::ActBuild, perf::PLAYER_OF_PARENT);
    if (m_player->canBuildStructure(type) != eCantBuildReason::NONE) return false;
    if (!m_reservation.allows(m_player->getCredits(), m_player->getInfos()->getStructureInfo(type).cost, type)) return false;

    m_player->startBuildingStructure(type);
    m_reservation.commit(m_player->getInfos()->getStructureInfo(type).cost);
    m_reservation.onStarted(type);
    return true;
}

bool PlayerAICommander::placeStructure()
{
    const perf::PerfScope perfScope(perf::Part::ActBuild, perf::PLAYER_OF_PARENT);
    if (!m_player->isBuildingStructureAwaitingPlacement()) return false;

    const structureID type = m_player->getStructureTypeBeingBuilt();
    std::optional<int> cell = m_basePlan.cellToRebuild(type);
    if (!cell) return false;

    if (placementStateAt(m_player, m_objects, *cell, type) == PlacementState::BLOCKED) {
        const int otherCell = m_player->findCellToPlaceStructure(type);
        if (otherCell < 0) return false;

        m_basePlan.relocateRebuild(type, otherCell);
        cell = otherCell;
    }
    return placeAt(*cell, type);
}

bool PlayerAICommander::placeNewStructure(structureID type)
{
    const perf::PerfScope perfScope(perf::Part::ActBuild, perf::PLAYER_OF_PARENT);
    if (!m_player->isBuildingStructureAwaitingPlacement() || m_player->getStructureTypeBeingBuilt() != type) return false;

    // findCellToPlaceStructure() picks another cell each time: keep the one chosen until it is placed or no good
    // any more, or the units moved off a cell would not be where the structure goes
    int cell = m_newStructureCell;
    if (cell < 0 || m_newStructureType != type || placementStateAt(m_player, m_objects, cell, type) == PlacementState::BLOCKED) {
        cell = m_player->findCellToPlaceStructure(type);
        if (cell < 0) return false;
        m_newStructureCell = cell;
        m_newStructureType = type;
    }

    if (!placeAt(cell, type)) return false;

    m_newStructureCell = -1;
    return true;
}

// on this cell, when it is free; when only units of the player stand on it they move away and it is tried again
bool PlayerAICommander::placeAt(int cell, structureID type)
{
    // no structure slot free: it keeps waiting, so placing is tried again once a slot frees up
    if (m_objects->getStructureFactory()->isStructureLimitReached() && !cStructureFactory::isModifyingTerrain(type)) return false;

    const PlacementState state = placementStateAt(m_player, m_objects, cell, type);
    if (state == PlacementState::BLOCKED) return false;
    if (state == PlacementState::OWN_UNITS_IN_THE_WAY) {
        moveOwnIdleUnitsAside(cell, type);
        return false;
    }

    m_player->placeItem(cell, m_player->getStructureBuildingListItemBeingBuilt());
    return true;
}

bool PlayerAICommander::cancelStructure()
{
    const perf::PerfScope perfScope(perf::Part::ActBuild, perf::PLAYER_OF_PARENT);
    if (!m_player->isBuildingStructureAwaitingPlacement()) return false;

    m_basePlan.abandonRebuild(m_player->getStructureTypeBeingBuilt());
    m_player->cancelStructureBuildingListItemBeingBuilt();
    return true;
}

// the units of the player on the cells of the structure that are idle go a few cells away, as the skirmish brain does
void PlayerAICommander::moveOwnIdleUnitsAside(int cell, structureID type)
{
    const s_PlaceResult result = m_player->canPlaceStructureAt(cell, type);
    for (const int unitId : result.unitIds) {
        cUnit *unit = m_objects->getUnit(unitId);
        if (!unit->isValid() || unit->getPlayer() != m_player || !unit->isIdle()) continue;

        unit->move_to(m_objects->getMapGeometry()->getRandomCellFrom(unit->getCell(), MOVE_ASIDE_DISTANCE));
    }
}

bool PlayerAICommander::orderFromStarport(unitTypeID type)
{
    const perf::PerfScope perfScope(perf::Part::ActProduce, perf::PLAYER_OF_PARENT);
    cOrderProcesser *orderProcesser = m_player->getOrderProcesser();
    if (!orderProcesser->acceptsOrders()) return false;

    cBuildingListItem *item = m_player->getSideBar()->getList(eListType::LIST_STARPORT)->getItemByBuildId(std::to_underlying(type));
    if (item == nullptr || !m_player->hasEnoughCreditsFor(item->getBuildCost())) return false;
    if (!m_reservation.allows(m_player->getCredits(), item->getBuildCost(), type)) return false;

    // the same steps as a human order (cSideBar::onMouseClickedLeft, then the order button in cOrderDrawer)
    item->increaseTimesOrdered();
    orderProcesser->addOrder(item);
    m_player->substractCredits(item->getBuildCost());
    orderProcesser->placeOrder();
    m_reservation.onStarted(type);
    m_player->log(std::format("PlayerAICommander::orderFromStarport(): ordered unit type [{}] for [{}] credits", type, item->getBuildCost()));
    return true;
}

bool PlayerAICommander::startUpgrade(upgradeTypeID type)
{
    const perf::PerfScope perfScope(perf::Part::ActBuild, perf::PLAYER_OF_PARENT);
    cBuildingListItem *item = m_player->getSideBar()->getBuildingListItem(eListType::LIST_UPGRADES, std::to_underlying(type));
    if (item == nullptr || !item->isAvailable() || item->isBuilding()) return false;
    if (!m_player->hasEnoughCreditsForUpgrade(type)) return false;
    if (!m_reservation.allows(m_player->getCredits(), m_player->getInfos()->getUpgradeInfo(type).cost)) return false;

    const bool started = m_player->startUpgrading(std::to_underlying(type));
    if (started) {
        m_reservation.commit(m_player->getInfos()->getUpgradeInfo(type).cost);
        m_player->log(std::format("PlayerAICommander::startUpgrade(): started upgrade [{}]", type));
    }
    return started;
}

// the cell of an enemy that the player sees, or the given cell
std::optional<int> PlayerAICommander::targetCell(const SpecialDestination &destination) const
{
    if (const CellId *cell = std::get_if<CellId>(&destination)) {
        if (!m_objects->getMapGeometry()->isWithinBoundaries(std::to_underlying(*cell))) return std::nullopt;
        return std::to_underlying(*cell);
    }

    const SpecialTarget target = std::get<SpecialTarget>(destination);
    if (target != SpecialTarget::ENEMY_UNIT) {
        if (const std::optional<StructureId> structure = findEnemyStructure(true)) {
            return m_objects->getStructure(std::to_underlying(*structure))->getCell();
        }
    }
    if (target != SpecialTarget::ENEMY_STRUCTURE) {
        if (const std::optional<UnitId> unit = findEnemyUnit(true)) {
            return m_objects->getUnit(std::to_underlying(*unit))->getCell();
        }
    }
    return std::nullopt;
}

// the same event as the death hand mission sends
bool PlayerAICommander::launchSpecial(SpecialType special, const SpecialDestination &destination)
{
    const perf::PerfScope perfScope(perf::Part::ActAttack, perf::PLAYER_OF_PARENT);
    cBuildingListItem *item = m_player->getSpecialAwaitingPlacement();
    if (!item || item->getBuildId() != specialId(special)) return false;

    const std::optional<int> cell = targetCell(destination);
    if (!cell) return false;

    const s_GameEvent event {
        .eventType = eGameEventType::GAME_EVENT_SPECIAL_LAUNCH,
        .data = LaunchDeathHandEvent {
            .targetCell = *cell,
            .itemToLaunch = item,
            .player = m_player,
            .playerID = m_player->getId()
        }
    };
    m_player->getEventEmitter()->emit(event);
    m_player->log(std::format("PlayerAICommander::launchSpecial(): launched special [{}] at cell [{}]", specialId(special), *cell));
    return true;
}

// the unit of the type that scouts already, else a free one, which is then taken
cUnit *PlayerAICommander::findScout(unitTypeID type)
{
    cUnit *freeUnit = nullptr;
    for (int unitId : m_player->getAllMyUnitsForType(type)) {
        cUnit *unit = m_objects->getUnit(unitId);
        if (!unit->isValid()) continue;
        if (unit->isAssignedMission(SCOUT_MISSION)) return unit;
        if (!freeUnit && unit->isIdle() && !unit->isUnableToMove() && !unit->isAssignedAnyMission()) freeUnit = unit;
    }
    if (freeUnit) {
        freeUnit->assignMission(SCOUT_MISSION);
    }
    return freeUnit;
}

// a cell the player has never seen, as far from the map border as the explore mission stays
std::optional<int> PlayerAICommander::randomDarkCell() const
{
    const MapGeometry *geometry = m_objects->getMapGeometry();
    const int border = m_missionParameters.exploreBorderDistance;

    std::vector<int> cells;
    for (int y = border; y < geometry->getHeight() - border; y++) {
        for (int x = border; x < geometry->getWidth() - border; x++) {
            const int cell = geometry->getCellWithMapBorders(x, y);
            if (cell >= 0 && !m_objects->getMap()->isVisible(cell, m_player)) {
                cells.push_back(cell);
            }
        }
    }
    if (cells.empty()) return std::nullopt;
    return cells[RNG::rnd(static_cast<int>(cells.size()))];
}

bool PlayerAICommander::scout(std::optional<unitTypeID> type)
{
    const perf::PerfScope perfScope(perf::Part::ActAttack, perf::PLAYER_OF_PARENT);
    const unitTypeID scoutType = type.value_or(m_player->getScoutingUnitType());
    cUnit *unit = findScout(scoutType);
    if (!unit) return false;

    // an attacking scout is left to it, a driving one as long as its target is dark
    const bool isTargetDark = m_scoutTargets.contains(scoutType) && !m_objects->getMap()->isVisible(m_scoutTargets.at(scoutType), m_player);
    if (!unit->isIdle() && (!unit->isDriving() || isTargetDark)) return false;

    const std::optional<int> cell = randomDarkCell();
    if (!cell) {
        unit->unAssignMission(); // the whole map is explored
        return false;
    }
    m_scoutTargets[scoutType] = *cell;
    unit->move_to(*cell);
    return true;
}

std::optional<AIRuleSet> PlayerAICommander::loadRules(const std::string &filename)
{
    AIRuleSet ruleSet;
    std::vector<std::string> errors;
    const std::string path = (std::filesystem::path(m_player->getInfos()->getRulesDirectory()) / "brn" / filename).string();
    if (!AIRulesLoader().load(path, ruleSet, errors)) {
        for (const std::string &error : errors) {
            Logger::error(COMP_GAMERULES, "PlayerAICommander::loadRules", "{}: {}", filename, error);
        }
        return std::nullopt;
    }
    if (!ruleSet.squadTemplates.empty()) {
        Logger::error(COMP_GAMERULES, "PlayerAICommander::loadRules", "{}: a file that is loaded while playing can not have squad templates", filename);
        return std::nullopt;
    }
    Logger::info(COMP_GAMERULES, "PlayerAICommander::loadRules", "{}: {} rules added", filename, ruleSet.rules.size());
    return ruleSet;
}

void PlayerAICommander::setRepairRate(int percent)
{
    m_player->setRepairRatePercent(percent);
}

void PlayerAICommander::reserveMoney(int amount)
{
    m_reservation.reserve(amount);
}

void PlayerAICommander::reserveMoney(const BuildItem &item)
{
    const cInfoContext *infos = m_player->getInfos();
    if (const structureID *structure = std::get_if<structureID>(&item)) {
        m_reservation.reserve(item, infos->getStructureInfo(*structure).cost);
    } else {
        m_reservation.reserve(item, infos->getUnitInfo(std::get<unitTypeID>(item)).cost);
    }
}

bool PlayerAICommander::repairStructures(int belowPercent)
{
    const perf::PerfScope perfScope(perf::Part::ActBuild, perf::PLAYER_OF_PARENT);
    bool started = false;
    for (int structureId : m_player->getAllMyStructuresAsId()) {
        cAbstractStructure *structure = m_objects->getStructure(structureId);
        if (!structure || !structure->isValid() || structure->isRepairing()) continue;
        if (structure->getHitPoints() * 100 >= structure->getMaxHP() * belowPercent) continue;

        structure->startRepairing();
        started = true;
    }
    return started;
}

// the units of the squad, or all units of the player when there is none
std::vector<int> PlayerAICommander::unitsOf(std::optional<SquadId> squad) const
{
    if (!squad) return m_player->getAllMyUnits();

    std::vector<int> units;
    for (UnitId member : m_squads.members(*squad)) {
        units.push_back(std::to_underlying(member));
    }
    return units;
}

bool PlayerAICommander::recallDamagedUnits(int belowPercent, std::optional<SquadId> squad,
                                           std::optional<int> belowPercentNearFight)
{
    const perf::PerfScope perfScope(perf::Part::ActAttack, perf::PLAYER_OF_PARENT);
    if (!m_player->hasAtleastOneStructure(structureID::REPAIR)) return false;

    bool recalled = false;
    for (int unitId : unitsOf(squad)) {
        cUnit *unit = m_objects->getUnit(unitId);
        if (!unit->isValid() || unit->isHidden() || !unit->isEligibleForRepair() || unit->isHeadingForRepair()) continue;
        if (m_brain.isEjectedFromRepair(unitId)) continue; // it goes back after its fight
        const double health = unit->getHealthNormalized() * 100;
        if (health >= belowPercent) continue;
        // looking for friendly units near this one is not cheap, so asked last
        if (belowPercentNearFight && health >= *belowPercentNearFight && m_brain.hasFriendlyUnitFightingNear(unit)) continue;

        const eHeadTowardsStructureResult result =
            unit->findBestStructureCandidateAndHeadTowardsItOrWait(structureID::REPAIR, true, INTENT_REPAIR);
        if (result != eHeadTowardsStructureResult::SUCCESS_RETURNING &&
            result != eHeadTowardsStructureResult::SUCCESS_AWAITING_CARRYALL) continue;

        // leaves squad and mission, else these order it back into the fight before it is repaired
        m_squads.remove(UnitId{unitId});
        unit->unAssignMission();
        recalled = true;
    }
    return recalled;
}

bool PlayerAICommander::ejectRepairingUnits(CellId cell)
{
    const perf::PerfScope perfScope(perf::Part::ActAttack, perf::PLAYER_OF_PARENT);
    if (!m_objects->getMapGeometry()->isWithinBoundaries(std::to_underlying(cell))) return false;

    cUnit *attacker = enemyOn(std::to_underlying(cell));
    return attacker && m_brain.ejectRepairingUnits(attacker);
}

// the enemy unit on the cell, on the ground or in the air; nullptr when there is none
cUnit *PlayerAICommander::enemyOn(int cell) const
{
    for (int unitId : {m_objects->getMap()->getCellIdAirUnitLayer(cell), m_objects->getMap()->getCellIdUnitLayer(cell)}) {
        if (unitId < 0) continue;
        cUnit *unit = m_objects->getUnit(unitId);
        if (unit->isValid() && !unit->getPlayer()->isSameTeamAs(m_player)) return unit;
    }
    return nullptr;
}

bool PlayerAICommander::sendToThreat(CellId threatCell, int count, std::optional<SquadId> squad)
{
    const perf::PerfScope perfScope(perf::Part::ActAttack, perf::PLAYER_OF_PARENT);
    const int cell = std::to_underlying(threatCell);
    const MapGeometry *geometry = m_objects->getMapGeometry();
    if (!geometry->isWithinBoundaries(cell)) return false;

    const cUnit *enemy = enemyOn(cell);
    const bool isAirThreat = enemy && enemy->isAirbornUnit();

    bool ordered = false;
    // harvesters under fire drive home, infantry is left to be squished
    if (enemy && !isAirThreat && !enemy->isInfantryUnit()) {
        for (int unitId : unitsOf(squad)) {
            cUnit *unit = m_objects->getUnit(unitId);
            if (!unit->isValid() || unit->isHidden() || !unit->isHarvester() || !unit->isIdle()) continue;
            if (geometry->distance(unit->getCell(), cell) > enemy->getUnitInfo().range) continue;

            unit->giveOrder(n_UnloadSpice{.retreatToBaseWhenNoRefinery = true});
            ordered = true;
        }
    }

    std::vector<std::pair<double, cUnit *>> responders;
    for (int unitId : unitsOf(squad)) {
        cUnit *unit = m_objects->getUnit(unitId);
        if (!unit->isValid() || unit->isHidden() || !unit->isIdle() || unit->isUnableToMove() || unit->isHarvester() || unit->isAirbornUnit()) continue;
        if (isAirThreat ? !unit->canAttackAirUnits() : !unit->isAttackingUnit()) continue;

        responders.emplace_back(geometry->distance(unit->getCell(), cell), unit);
    }
    std::ranges::stable_sort(responders, {}, &std::pair<double, cUnit *>::first);
    responders.resize(std::min(responders.size(), static_cast<std::size_t>(std::max(0, count))));

    for (const auto &[distance, unit] : responders) {
        if (isAirThreat) {
            unit->move_to(cell);
        } else {
            unit->attackAt(cell);
        }
        ordered = true;
    }
    return ordered;
}

bool PlayerAICommander::assignUnit(SquadId squad, unitTypeID type)
{
    const perf::PerfScope perfScope(perf::Part::ActAttack, perf::PLAYER_OF_PARENT);
    for (int unitId : m_player->getAllMyUnitsForType(type)) {
        cUnit *unit = m_objects->getUnit(unitId);
        if (!unit->isValid() || !unit->isIdle() || unit->isUnableToMove() || unit->isAssignedAnyMission()) continue;

        unit->assignMission(std::to_underlying(squad));
        m_squads.add(squad, UnitId{unitId});
        return true;
    }
    return false;
}

bool PlayerAICommander::releaseSquad(SquadId squad)
{
    const perf::PerfScope perfScope(perf::Part::ActAttack, perf::PLAYER_OF_PARENT);
    const std::vector<UnitId> units = m_squads.release(squad);
    for (UnitId unit : units) {
        m_objects->getUnit(std::to_underlying(unit))->unAssignMission();
    }
    return !units.empty();
}

bool PlayerAICommander::selectSquadTarget(SquadId squad, SquadTarget target)
{
    const perf::PerfScope perfScope(perf::Part::ActAttack, perf::PLAYER_OF_PARENT);
    switch (target) {
        case SquadTarget::RANDOM_CELL:
            m_squads.setTarget(squad, CellId{m_objects->getMapGeometry()->getRandomCellWithinMapWithSafeDistanceFromBorder(
                                         m_missionParameters.exploreBorderDistance)});
            return true;
        case SquadTarget::ENEMY:
            return selectEnemyTarget(squad, true);
        case SquadTarget::ANY_ENEMY:
            return selectEnemyTarget(squad, false);
        case SquadTarget::ENEMY_STRUCTURE: {
            const std::optional<StructureId> structure = findEnemyStructure(true);
            if (structure) {
                m_squads.setTarget(squad, *structure);
            }
            return structure.has_value();
        }
    }
    std::unreachable();
}

// the first of the enemies is the target, unless the roll to pick a next one succeeds, as the attack mission does
std::optional<StructureId> PlayerAICommander::findEnemyStructure(bool seenOnly) const
{
    std::optional<StructureId> target;
    for (int i = 0; i < MAX_STRUCTURES; i++) {
        cAbstractStructure *structure = m_objects->getStructure(i);
        if (!structure || !structure->isValid()) continue;
        if (structure->getPlayer() == m_player || structure->getPlayer()->isSameTeamAs(m_player)) continue;
        if (seenOnly && !m_objects->getMap()->isStructureVisible(structure, m_player)) continue;

        target = StructureId{structure->getStructureId()};
        if (RNG::rnd(100) < m_missionParameters.attackPickStructureChance) break;
    }
    return target;
}

std::optional<UnitId> PlayerAICommander::findEnemyUnit(bool seenOnly) const
{
    std::optional<UnitId> target;
    for (int i = 0; i < m_objects->getUnitsSize(); i++) {
        cUnit *unit = m_objects->getUnit(i);
        if (!unit->isValid()) continue;
        if (unit->getPlayer() == m_player || unit->getPlayer()->isSameTeamAs(m_player)) continue;
        if (seenOnly && !m_objects->getMap()->isVisible(unit->getCell(), m_player)) continue;
        if (unit->isSandworm() || unit->isAirbornUnit()) continue;

        target = UnitId{i};
        if (RNG::rnd(100) < m_missionParameters.attackPickUnitChance) break;
    }
    return target;
}

// a unit or a structure, the one looked for first is decided by a roll. False when there is no enemy to pick.
bool PlayerAICommander::selectEnemyTarget(SquadId squad, bool seenOnly)
{
    const perf::PerfScope perfScope(perf::Part::ActAttack, perf::PLAYER_OF_PARENT);
    std::optional<UnitId> unit;
    std::optional<StructureId> structure;
    if (RNG::rnd(100) < m_missionParameters.attackTargetUnitFirstChance) {
        unit = findEnemyUnit(seenOnly);
        if (!unit) structure = findEnemyStructure(seenOnly);
    } else {
        structure = findEnemyStructure(seenOnly);
        if (!structure) unit = findEnemyUnit(seenOnly);
    }

    if (unit) {
        m_squads.setTarget(squad, *unit);
    } else if (structure) {
        m_squads.setTarget(squad, *structure);
    }
    return unit || structure;
}

bool PlayerAICommander::moveSquad(SquadId squad)
{
    const perf::PerfScope perfScope(perf::Part::ActAttack, perf::PLAYER_OF_PARENT);
    const std::optional<SquadDestination> destination = m_squads.target(squad);
    if (!destination) return false;

    bool ordered = false;
    for (UnitId member : m_squads.members(squad)) {
        cUnit *unit = m_objects->getUnit(std::to_underlying(member));
        if (!unit->isValid() || !unit->isIdle()) continue;

        if (const CellId *cell = std::get_if<CellId>(&*destination)) {
            unit->move_to(std::to_underlying(*cell));
        } else if (const UnitId *enemy = std::get_if<UnitId>(&*destination)) {
            unit->attackUnit(std::to_underlying(*enemy));
        } else {
            unit->attackStructure(std::to_underlying(std::get<StructureId>(*destination)));
        }
        ordered = true;
    }
    return ordered;
}

}
