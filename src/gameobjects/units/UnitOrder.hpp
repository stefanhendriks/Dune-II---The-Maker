/**
 * @file UnitOrder.hpp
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

#include "include/enums/CombatEnums.h"

#include <string_view>
#include <variant>

enum class eUnitOrderKind {
    MOVE,       // drive to goalCell, optionally to enter a structure or pick up a unit
    ATTACK,     // attack a unit, structure or cell
};

/**
 * One order given to a unit (by the player, an AI brain or the game itself), as it was given.
 * The unit carries it out with its own movement and combat state.
 */
struct UnitOrder {
    eUnitOrderKind kind = eUnitOrderKind::MOVE;
    int goalCell = -1;

    // MOVE
    int structureToEnter = -1;
    int unitToPickup = -1;
    eUnitActionIntent intent = INTENT_MOVE;

    // ATTACK
    int attackUnit = -1;
    int attackStructure = -1;
    int attackCell = -1;
    bool chaseWhenOutOfRange = true;
};

// carry-all: fly to unitId and pick it up
struct PickupUnitOrder {
    int unitId = -1;
};

// carry-all or frigate: fly to cell and set down what it carries; a new unit then drives to unitMoveToCell (-1 = stays)
struct DropUnitOrder {
    int cell = -1;
    int unitMoveToCell = -1;
};

// air unit: fly to the closest map edge and leave the map (the unit is removed there)
struct LeaveMapOrder {
};

// harvester: drive to the closest spice (around the spice cell it remembers first) and harvest there until full
struct HarvestOrder {
};

// harvester: bring the spice to the best refinery (drive there, or wait for a carry-all or a free refinery)
// and unload it there
struct UnloadSpiceOrder {
    bool retreatToBaseWhenNoRefinery = false;   // ie, a harvester under attack while there is no refinery
};

// any unit: wait thinkFastCycles thinkFast cycles (5 ms each) before the next order. Only thinkFast waits (no moving,
// no guard scan); think() (100 ms: attacking, harvesting, ...) still runs for a waiting unit.
struct WaitOrder {
    int thinkFastCycles = 0;

    // one thinkFast cycle has passed; true when the wait is over
    bool countDown() {
        thinkFastCycles--;
        return thinkFastCycles <= 0;
    }
};

// The n_ orders (#1854): today's behaviour as small, single-purpose orders. The n_ prefix marks them while the
// orders above move onto them. No order at all (an empty queue, the unit guards) is n_None, it needs no struct.

// any unit: drive to cell
struct n_MoveTo {
    int cell = -1;
    int unitToPickup = -1;      // the unit at cell when the order was given, as today's MOVE order keeps it
};

// any unit: drive to structure (at cell) and enter it, for intent (ie repair, unload spice, capture)
struct n_EnterStructure {
    int structure = -1;
    int cell = -1;
    eUnitActionIntent intent = INTENT_MOVE;
    int unitToPickup = -1;      // the unit at cell when the order was given, as today's MOVE order keeps it
};

// any unit that can attack: attack a unit, a structure or a cell; goalCell is where the target is
struct n_Attack {
    int goalCell = -1;
    int attackUnit = -1;
    int attackStructure = -1;
    int attackCell = -1;
    bool chaseWhenOutOfRange = true;
};

// harvester: drive to the closest spice (around the spice cell it remembers first) and harvest there until full
struct n_Harvest {
};

// harvester: bring the spice to the best refinery (drive there, or wait for a carry-all or a free refinery)
// and unload it there
struct n_UnloadSpice {
    bool retreatToBaseWhenNoRefinery = false;   // ie, a harvester under attack while there is no refinery
};

// carry-all: fly to unitId and pick it up
struct n_Pickup {
    int unitId = -1;
};

// carry-all or frigate: fly to cell and set down what it carries; a new unit then drives to unitMoveToCell (-1 = stays)
struct n_Drop {
    int cell = -1;
    int unitMoveToCell = -1;
};

// air unit: fly to the closest map edge and leave the map (the unit is removed there)
struct n_LeaveMap {
};

// any unit: wait thinkFastCycles thinkFast cycles (5 ms each) before the next order. Only thinkFast waits (no moving,
// no guard scan); think() (100 ms: attacking, harvesting, ...) still runs for a waiting unit.
struct n_Wait {
    int thinkFastCycles = 0;

    // one thinkFast cycle has passed; true when the wait is over
    bool countDown() {
        thinkFastCycles--;
        return thinkFastCycles <= 0;
    }
};

// One order in a unit's queue; the variant is the kind of order
using QueuedOrder = std::variant<UnitOrder, PickupUnitOrder, DropUnitOrder, LeaveMapOrder, HarvestOrder, UnloadSpiceOrder, WaitOrder,
                                 n_MoveTo, n_EnterStructure, n_Attack, n_Harvest, n_UnloadSpice, n_Pickup, n_Drop, n_LeaveMap, n_Wait>;

// the name of an order, for debug output (ie "HarvestOrder")
[[nodiscard]] inline std::string_view orderName(const QueuedOrder &order)
{
    struct Namer {
        std::string_view operator()(const UnitOrder &o) const {
            return o.kind == eUnitOrderKind::ATTACK ? "AttackOrder" : "MoveOrder";
        }
        std::string_view operator()(const PickupUnitOrder &) const { return "PickupUnitOrder"; }
        std::string_view operator()(const DropUnitOrder &) const { return "DropUnitOrder"; }
        std::string_view operator()(const LeaveMapOrder &) const { return "LeaveMapOrder"; }
        std::string_view operator()(const HarvestOrder &) const { return "HarvestOrder"; }
        std::string_view operator()(const UnloadSpiceOrder &) const { return "UnloadSpiceOrder"; }
        std::string_view operator()(const WaitOrder &) const { return "WaitOrder"; }
        std::string_view operator()(const n_MoveTo &) const { return "n_MoveTo"; }
        std::string_view operator()(const n_EnterStructure &) const { return "n_EnterStructure"; }
        std::string_view operator()(const n_Attack &) const { return "n_Attack"; }
        std::string_view operator()(const n_Harvest &) const { return "n_Harvest"; }
        std::string_view operator()(const n_UnloadSpice &) const { return "n_UnloadSpice"; }
        std::string_view operator()(const n_Pickup &) const { return "n_Pickup"; }
        std::string_view operator()(const n_Drop &) const { return "n_Drop"; }
        std::string_view operator()(const n_LeaveMap &) const { return "n_LeaveMap"; }
        std::string_view operator()(const n_Wait &) const { return "n_Wait"; }
    };
    return std::visit(Namer{}, order);
}
