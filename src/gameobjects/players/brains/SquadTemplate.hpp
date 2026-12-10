/**
 * @file SquadTemplate.hpp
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

#include "Squad.hpp"
#include "gameobjects/units/UnitTypeID.hpp"

#include <algorithm>
#include <optional>
#include <string>
#include <vector>

namespace brains {

// the squads of the templates of a rule file have a number from here on; a rule file does not use these numbers itself
constexpr SquadId FIRST_TEMPLATE_SQUAD{1000};

enum class UnitCount : int {};

// "<unit>:<count>" of a composition
struct SquadSlot {
    unitTypeID unit{};
    UnitCount count{};
};

// the units a squad should have: the composition of a [SquadTemplate: <name>] of a rule file, in the order of the file
struct SquadComposition {
    SquadId squad{};
    std::vector<SquadSlot> slots{};

    // the unit type of the first slot that has fewer units than it asks for, empty when the squad is complete.
    // unitsOf answers how many units of a type the squad has.
    template <typename UnitsOf>
    std::optional<unitTypeID> nextMissing(const UnitsOf &unitsOf) const
    {
        for (const SquadSlot &slot : slots) {
            if (unitsOf(slot.unit) < static_cast<int>(slot.count)) return slot.unit;
        }
        return std::nullopt;
    }

    // whether unitsOf(type), the units available of a type, are enough for every slot
    template <typename UnitsOf>
    bool isCoveredBy(const UnitsOf &unitsOf) const
    {
        return std::ranges::all_of(slots, [&](const SquadSlot &slot) {
            return unitsOf(slot.unit) >= static_cast<int>(slot.count);
        });
    }
};

struct SquadTemplate {
    std::string name;
    SquadComposition composition;
};

}
