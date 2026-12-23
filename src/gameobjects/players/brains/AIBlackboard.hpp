/**
 * @file AIBlackboard.hpp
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

#include "AIRule.hpp"
#include "EventSensors.hpp"
#include "Squad.hpp"
#include "SpecialType.hpp"
#include "gameobjects/structures/StructureID.hpp"
#include "gameobjects/UpgradeTypeID.hpp"
#include "gameobjects/units/UnitTypeID.hpp"

#include <optional>
#include <string_view>
#include <vector>

namespace brains {

// What an AI brain can see of the game. Read only.
// As it is, it sees nothing; a brain overrides what its rules need.
class AIBlackboard {
public:
    virtual ~AIBlackboard() = default;

    virtual std::vector<UnitId> mySandworms() const { return {}; }

    virtual bool isIdle(UnitId /*unit*/) const { return false; }

    virtual bool isWaiting(UnitId /*unit*/) const { return false; }

    // empty when no cell was found. Draws from the game RNG.
    virtual std::optional<CellId> randomSandwormCell() const { return std::nullopt; }

    // the worm is idle and due to look for food (it is not for a while after eating)
    virtual bool isReadyToHunt(UnitId /*worm*/) const { return false; }

    // nearest unit the worm can eat, at most this many cells away
    virtual std::optional<UnitId> nearestPreyWithin(UnitId /*worm*/, int /*cells*/) const { return std::nullopt; }

    virtual int sandwormCount() const { return 0; }

    // as the scenario or skirmish setup asks for
    virtual int desiredSandworms() const { return 0; }

    // empty when no cell was found. Draws from the game RNG.
    virtual std::optional<CellId> randomSandwormSpawnCell() const { return std::nullopt; }

    // credits the player can spend
    virtual int money() const { return 0; }

    // credits kept aside by reserve_money()
    virtual int reservedMoney() const { return 0; }

    // power produced minus power used, negative when short
    virtual int powerBalance() const { return 0; }

    // the power a structure of this type drains, as in structures.ini
    virtual int powerDrain(structureID /*type*/) const { return 0; }

    // spice cells at most this many cells away from a refinery of the player
    virtual int spiceCellsNearRefineries(int /*cells*/) const { return 0; }

    // harvesters that stand still and are not harvesting
    virtual int idleHarvesterCount() const { return 0; }

    // living units that can attack units or air units, harvesters and the like not counted
    virtual int armySize() const { return 0; }

    // those of armySize() that stand idle and are in no mission
    virtual int idleArmyCount() const { return 0; }

    // brain ticks (100 ms each) since the brain of the player started
    virtual int gameTime() const { return 0; }

    // the campaign mission being played, 1 and up; 0 in skirmish
    virtual int missionLevel() const { return 0; }

    // how full the spice storage of the player is, 0 to 100
    virtual int spiceCapacityRatio() const { return 0; }

    // structures of this type that the player has on the map
    virtual int structureCount(structureID /*type*/) const { return 0; }

    virtual int unitCount(unitTypeID /*type*/) const { return 0; }

    // the construction yard is building it, or it waits to be placed
    virtual bool isBuildingStructure(structureID /*type*/) const { return false; }

    virtual bool isTrainingUnit(unitTypeID /*type*/) const { return false; }

    virtual bool isConstructionYardIdle() const { return false; }

    // the queue of the building that trains this unit (GENERAL when there is none)
    virtual BuildQueue queueOf(unitTypeID /*type*/) const { return BuildQueue::GENERAL; }

    // the building of the queue exists and is idle: nothing from its list is being built and no upgrade is going on.
    // Always true for GENERAL and STARPORT. Rules of a queue that is not idle (busy or no such building) are not evaluated.
    virtual bool isQueueIdle(BuildQueue /*queue*/) const { return true; }

    // BARRACKS, WOR, LIGHTFACTORY or HEAVYFACTORY
    virtual bool isFactoryIdle(structureID /*factory*/) const { return false; }

    // enough credits, and the tech tree allows it now
    virtual bool canAfford(structureID /*type*/) const { return false; }
    virtual bool canAfford(unitTypeID /*type*/) const { return false; }

    // the tech tree offers it now, whatever the credits and the queues
    virtual bool canBuild(structureID /*type*/) const { return false; }
    virtual bool canBuild(unitTypeID /*type*/) const { return false; }
    // brain ticks building one takes now, 0 while it can not be built
    virtual int buildTimeTicks(unitTypeID /*type*/) const { return 0; }

    // an upgrade is on offer that grants the player this structure or unit
    virtual bool isUpgradeAvailable(structureID /*type*/) const { return false; }
    virtual bool isUpgradeAvailable(unitTypeID /*type*/) const { return false; }

    // the upgrade itself is on offer: not applied and not in progress, credits aside
    virtual bool isUpgradeAvailable(upgradeTypeID /*type*/) const { return false; }

    virtual bool isUpgradeApplied(upgradeTypeID /*type*/) const { return false; }

    virtual bool isUpgrading(upgradeTypeID /*type*/) const { return false; }

    // the palace of the player offers this special
    virtual bool isSpecialAvailable(SpecialType /*special*/) const { return false; }

    // this special is made and waits for a target
    virtual bool isSpecialReady(SpecialType /*special*/) const { return false; }

    // structures of this type that were destroyed and are not rebuilt yet
    virtual int lostStructureCount(structureID /*type*/) const { return 0; }

    // a structure of any type was destroyed and is not rebuilt yet
    virtual bool hasLostStructure() const { return false; }

    // a structure of the construction yard is finished and waits to be placed
    // the construction yard has finished a structure of this type that is not placed yet
    virtual bool isStructureAwaitingPlacement(structureID /*type*/) const { return false; }

    // a structure waits to be placed on the cell of its destroyed predecessor, that cell is no good, and there is no other cell
    virtual bool isPlacementBlocked() const { return false; }

    // units in the squad
    virtual int squadSize(SquadId /*squad*/) const { return 0; }

    // units of this type in the squad
    virtual int squadUnitCount(SquadId /*squad*/, unitTypeID /*type*/) const { return 0; }

    // units of this type of the player that are in no squad, whatever they are doing
    virtual int unassignedUnitCount(unitTypeID /*type*/) const { return 0; }

    // idle units of this type that can move and are in no squad
    virtual int idleUnitCount(unitTypeID /*type*/) const { return 0; }

    virtual bool squadHasTarget(SquadId /*squad*/) const { return false; }

    // a unit of the squad is at, or nearly at, the target of the squad
    // whether the player has met an enemy (or an enemy has met the player)
    virtual bool isEnemyDetected() const { return false; }

    // the player has explored a structure of an enemy, and that structure still stands
    virtual bool isEnemyBaseFound() const { return false; }

    virtual bool squadArrived(SquadId /*squad*/) const { return false; }

    // the player has a starport, and it takes a new order (none is being delivered)
    virtual bool starportAcceptsOrders() const { return false; }

    // brain ticks the alarm stays on when nobody handles it, 0 when it is off
    virtual int alarmTicksLeft(std::string_view /*alarm*/) const { return 0; }

    // brain ticks since the alarm was last raised, EventSensors::NEVER_RAISED when it never was
    virtual int alarmTicksSince(std::string_view /*alarm*/) const { return EventSensors::NEVER_RAISED; }

    // from 0 up to, not including, the given number. Draws from the game RNG.
    virtual int randomNumberBelow(int /*number*/) const { return 0; }
};

}
