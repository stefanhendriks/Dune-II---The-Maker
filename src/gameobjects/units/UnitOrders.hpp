/**
 * @file UnitOrders.hpp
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

#include <cstdint>
#include <utility>

// The orders a unit type can give: a set of bits, only to be combined with each other
enum class eUnitOrder : std::uint16_t {
    None         = 0,
    Move         = 1 << 0,
    Attack       = 1 << 1,
    Repair       = 1 << 2,
    // special orders, set with SpecialOrders in units.ini (one per unit type)
    Harvest      = 1 << 3,
    SelfDestruct = 1 << 4,
    Deploy       = 1 << 5,
};

constexpr eUnitOrder operator|(eUnitOrder a, eUnitOrder b) {
    return static_cast<eUnitOrder>(std::to_underlying(a) | std::to_underlying(b));
}

constexpr eUnitOrder &operator|=(eUnitOrder &a, eUnitOrder b) {
    return a = a | b;
}

constexpr bool contains(eUnitOrder orders, eUnitOrder order) {
    return (std::to_underlying(orders) & std::to_underlying(order)) != 0;
}
