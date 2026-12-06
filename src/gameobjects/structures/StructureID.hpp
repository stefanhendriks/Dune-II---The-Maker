/**
 * @file StructureID.hpp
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

#include "include/definitions.h" // MAX_STRUCTURETYPES

#include <cstddef>
#include <cstdint>
#include <format>
#include <utility>

// Structure types. The numeric values are used as array index (see toIndex) and in save data.
enum class structureID : std::uint8_t {
    PALACE = 0, // cPalace
    WINDTRAP = 1, // cWindTrap
    HEAVYFACTORY = 2, // cHeavyFactory
    LIGHTFACTORY = 3, // cLightFactory
    CONSTYARD = 4, // cConstYard
    SILO = 5, // cSpiceSilo
    HIGHTECH = 6, // cHighTech
    IX = 7, // cIX
    REPAIR = 8, // cRepairFacility
    RADAR = 9, // = OUTPOST (cOutPost)
    REFINERY = 10, // cRefinery
    WOR = 11, // cWor
    BARRACKS = 12, // cBarracks
    STARPORT = 13, // cStarPort
    TURRET = 14, // cGunTurret
    RTURRET = 15, // cRocketTurret

    // SPECIAL! -> These are not actually structures. When they are done with building the
    // cell properties will be changed, this is also done in cStructureFactory::createStructure
    SLAB1 = 24, // 1 single slab
    SLAB4 = 25, // 4 slabs
    WALL = 26, // 1 wall

    COUNT = MAX_STRUCTURETYPES, // not a structure: the size of an EnumArray<T, structureID>, and the first value that is out of range

    INVALID = 0xFFu // no structure type at all
};

// The one place where a structure type becomes a number: for indexing arrays by structure type.
[[nodiscard]] constexpr std::size_t toIndex(structureID id) noexcept
{
    return static_cast<std::size_t>(id);
}

[[nodiscard]] constexpr structureID toStructureID(int value) noexcept
{
    return static_cast<structureID>(value);
}

// Log and format a structure type as its number, like the int it replaced.
template <>
struct std::formatter<structureID> : std::formatter<unsigned int> {
    auto format(structureID id, std::format_context &ctx) const
    {
        return std::formatter<unsigned int>::format(static_cast<unsigned int>(std::to_underlying(id)), ctx);
    }
};
