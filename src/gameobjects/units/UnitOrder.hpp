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

#include <optional>
#include <string_view>
#include <variant>

// The orders a unit can get (by the player, an AI brain or the game itself), each small and single-purpose. The n_
// prefix marks them while the granular orders work runs (#1854). No order at all (an empty queue, the unit guards)
// is n_None, it needs no struct.

// any unit: drive to cell
struct n_MoveTo {
    int cell = -1;
};

// any unit: drive to structure (at cell). The structure is not entered, it blocks the unit (a move to a cell with a
// structure on it that the unit has no business in)
struct n_MoveToStructure {
    int structure = -1;
    int cell = -1;
};

// infantry or a unit that attacks by entering (saboteur): drive to structure (at cell) and enter it to capture it, or to
// damage it when it cannot be captured
struct n_Capture {
    int structure = -1;
    int cell = -1;
};

// any unit: drive to a repair facility (at cell) and enter it to be repaired
struct n_Repair {
    int structure = -1;
    int cell = -1;
};

// harvester: drive to a refinery (at cell) and enter it to unload the spice
struct n_ReturnToRefinery {
    int structure = -1;
    int cell = -1;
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
using QueuedOrder = std::variant<n_MoveTo, n_MoveToStructure, n_Capture, n_Repair, n_ReturnToRefinery, n_Attack, n_Harvest, n_UnloadSpice, n_Pickup, n_Drop, n_LeaveMap, n_Wait>;

// the name of an order, for debug output (ie "n_Harvest")
[[nodiscard]] inline std::string_view orderName(const QueuedOrder &order)
{
    struct Namer {
        std::string_view operator()(const n_MoveTo &) const { return "n_MoveTo"; }
        std::string_view operator()(const n_MoveToStructure &) const { return "n_MoveToStructure"; }
        std::string_view operator()(const n_Capture &) const { return "n_Capture"; }
        std::string_view operator()(const n_Repair &) const { return "n_Repair"; }
        std::string_view operator()(const n_ReturnToRefinery &) const { return "n_ReturnToRefinery"; }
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

// the structure and cell of an order that drives to a structure (n_MoveToStructure, n_Capture, n_Repair or
// n_ReturnToRefinery), nothing for other orders
struct StructureTarget {
    int structure = -1;
    int cell = -1;
};

[[nodiscard]] inline std::optional<StructureTarget> structureTargetOf(const QueuedOrder &order)
{
    if (const n_MoveToStructure *o = std::get_if<n_MoveToStructure>(&order)) return StructureTarget{o->structure, o->cell};
    if (const n_Capture *o = std::get_if<n_Capture>(&order)) return StructureTarget{o->structure, o->cell};
    if (const n_Repair *o = std::get_if<n_Repair>(&order)) return StructureTarget{o->structure, o->cell};
    if (const n_ReturnToRefinery *o = std::get_if<n_ReturnToRefinery>(&order)) return StructureTarget{o->structure, o->cell};
    return std::nullopt;
}

// the order to drive to a structure for a reason (the one place that turns an intent into an order). INTENT_MOVE (and the
// intents that are not about a structure) only drives there.
[[nodiscard]] inline QueuedOrder enterOrderFor(eUnitActionIntent intent, int structure, int cell)
{
    switch (intent) {
        case INTENT_CAPTURE:
            return n_Capture{.structure = structure, .cell = cell};
        case INTENT_REPAIR:
            return n_Repair{.structure = structure, .cell = cell};
        case INTENT_RETURN_TO_REFINERY:
            return n_ReturnToRefinery{.structure = structure, .cell = cell};
        default:
            return n_MoveToStructure{.structure = structure, .cell = cell};
    }
}

// why an order drives to a structure, INTENT_NONE for an order that does not
[[nodiscard]] inline eUnitActionIntent intentOf(const QueuedOrder &order)
{
    if (std::holds_alternative<n_Capture>(order)) return INTENT_CAPTURE;
    if (std::holds_alternative<n_Repair>(order)) return INTENT_REPAIR;
    if (std::holds_alternative<n_ReturnToRefinery>(order)) return INTENT_RETURN_TO_REFINERY;
    if (std::holds_alternative<n_MoveToStructure>(order)) return INTENT_MOVE;
    return INTENT_NONE;
}
