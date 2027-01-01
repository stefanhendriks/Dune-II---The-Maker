/**
 * @file UnitTypeID.hpp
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
#include <format>
#include <utility>

// Unit types. Arrays indexed by unit type are EnumArray<T, unitTypeID>.
enum class unitTypeID : std::uint8_t {
    SOLDIER = 0,
    TROOPER = 1,
    INFANTRY = 2,
    TROOPERS = 3,
    TRIKE = 4,
    RAIDER = 5,
    QUAD = 6,
    TANK = 7,
    LAUNCHER = 8,
    SIEGETANK = 9,
    DEVASTATOR = 10,
    DEVIATOR = 11,
    SONICTANK = 12,
    HARVESTER = 13,
    MCV = 14,
    CARRYALL = 15, // air unit
    ORNITHOPTER = 16, // air unit
    SANDWORM = 17,

    // Fremen soldier and squad, separate from the palace Fremen (FREMENTROOPER/S), see #2091
    FREMEN_SOLDIER = 18,
    FREMEN_SOLDIERS = 28,

    SARDAUKAR =22,
    SARDAUKARS = 23,

    // special units
    SABOTEUR = 19,
    FREMENTROOPER = 20,
    FREMENTROOPERS = 21,

    // Harkonnen infantry: a trooper and a gunner, each with a squad (names may change, see #1962)
    HARKONNEN_TROOPER = 24,
    HARKONNEN_TROOPERS = 25,
    HARKONNEN_GUNNER = 26,
    HARKONNEN_GUNNERS = 27,

    // Frigate
    FRIGATE = 29, // air unit (should be last!!)

    // Ordos infantry that fires gas like the Deviator, a single and a squad (see #2154)
    DEVIANT = 30,
    DEVIANTS = 31,

    // Raider Quad, a Raider Trike style vehicle (see #2154)
    RAIDERQUAD = 32,
    CIVILIAN = 33,

    COUNT = 50, // not a unit: the size of an EnumArray<T, unitTypeID> (maximum of unit types), and the first value that is out of range

    INVALID = 0xFFu // no unit type at all
};

[[nodiscard]] constexpr unitTypeID toUnitTypeID(int value) noexcept
{
    return static_cast<unitTypeID>(value);
}

// Log and format a unit type as its number, like the int it replaced.
template <>
struct std::formatter<unitTypeID> : std::formatter<unsigned int> {
    auto format(unitTypeID id, std::format_context &ctx) const
    {
        return std::formatter<unsigned int>::format(static_cast<unsigned int>(std::to_underlying(id)), ctx);
    }
};
