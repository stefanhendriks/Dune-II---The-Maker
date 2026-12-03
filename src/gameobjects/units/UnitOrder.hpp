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

// The orders a unit can get (by the player, an AI brain or the game itself), each small and single-purpose. The n_
// prefix marks them while the granular orders work runs (#1854). No order at all (an empty queue, the unit guards)
// is n_None, it needs no struct.

// any unit: drive to cell
struct n_MoveTo {
    int cell = -1;
};

// any unit: drive to structure (at cell) and enter it, for intent (ie repair, return to refinery, capture)
struct n_EnterStructure {
    int structure = -1;
    int cell = -1;
    eUnitActionIntent intent = INTENT_MOVE;
};

// any unit that can attack: attack a unit, a structure or a cell; goalCell is where the target is
struct n_Attack {
    int goalCell = -1;
    int attackUnit = -1;
    int attackStructure = -1;
    int attackCell = -1;
    bool chaseWhenOutOfRange = true;
    bool chasing = false; // out of range and driving a step towards the target, not (yet) in firing position
};

// harvester: drive to the closest spice (around the spice cell it remembers first) and harvest there until full
struct n_Harvest {
};

// harvester: find the best refinery to bring the spice to; the harvester then gets an order to enter it (or waits for a
// carry-all or a free refinery)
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

// any unit: wait thinkFastCycles thinkFast cycles (5 ms each) in front of the order it is carrying out (see
// UnitOrderQueue::waitFirst). Only thinkFast waits (no moving, no guard scan); think() (100 ms: attacking, harvesting,
// ...) still runs for a waiting unit. It is not an order to carry out: the order behind it stays the current order.
struct n_Wait {
    int thinkFastCycles = 0;

    // one thinkFast cycle has passed; true when the wait is over
    bool countDown() {
        thinkFastCycles--;
        return thinkFastCycles <= 0;
    }
};

// One order in a unit's queue; the variant is the kind of order
using QueuedOrder = std::variant<n_MoveTo, n_EnterStructure, n_Attack, n_Harvest, n_UnloadSpice, n_Pickup, n_Drop, n_LeaveMap, n_Wait>;

// the name of an order, for debug output (ie "n_Harvest")
[[nodiscard]] inline std::string_view orderName(const QueuedOrder &order)
{
    struct Namer {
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
