/**
 * @file UpgradeTypeID.hpp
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

// Upgrade types. Arrays indexed by upgrade type are EnumArray<T, upgradeTypeID>.
enum class upgradeTypeID : std::uint8_t {
    CONSTYARD_SLAB4 = 0, // 4SLAB upgrade
    CONSTYARD_RTURRET = 1, // Rturret
    LIGHTFCTRY_QUAD = 2, // upgrade LightFctry to get Quad
    // Heavy Factory: harkonnen / atreides / ordos
    HEAVYFCTRY_MVC = 3, // upgrade HeavyFctry to get MVC
    // Heavy Factory: harkonnen / atreides only
    HEAVYFCTRY_LAUNCHER = 4, // upgrade HeavyFctry to get Rocker Launcher
    HEAVYFCTRY_SIEGETANK = 5, // upgrade HeavyFctry to get Siege Tank
    // 6 was HEAVYFCTRY_SIEGETANK_ORD, left as a gap so the other values stay the same
    // Hi-Tech:
    HITECH_ORNI = 7, // upgrade HiTech to get Ornithopter
    // WOR (Harkonnen & Ordos)
    WOR_TROOPERS = 8, // upgrade WOR to get Troopers
    // Barracks (Atreides & Ordos)
    BARRACKS_INFANTRY = 9, // upgrade BARRACKS to get Infantry

    // Heavy Factory: Sardaukar only
    HEAVYFCTRY_SONICTANK = 10, // upgrade for Sardaukar to get Sonic Tank
    HEAVYFCTRY_DEVIATOR = 11, // upgrade for Sardaukar to get Deviator
    HEAVYFCTRY_DEVASTATOR = 12, // upgrade for Sardaukar to get Devastator
    // Barracks: Sardaukar only
    WOR_SARDAUKARS = 13, // upgrade WOR to get Sardaukars
    WOR_SARDAUKAR = 14, // second, separate upgrade slot next to WOR_SARDAUKARS (not an alias), enabled independently
    // WOR (Harkonnen): squads of the Harkonnen trooper and gunner, separate upgrade slots (see #1962)
    WOR_HARKONNEN_TROOPERS = 15, // upgrade WOR to get Harkonnen trooper squads
    WOR_HARKONNEN_GUNNERS = 16, // upgrade WOR to get Harkonnen gunner squads
    BARRACKS_FREMEN_SOLDIER = 17, // upgrade Barracks to get the Fremen soldier (Atreides)
    BARRACKS_FREMEN_SOLDIERS = 18, // upgrade Barracks to get Fremen soldier squads (Atreides & Fremen)
    // Ordos and tech tree slots for the units of #2154
    LIGHTFCTRY_RAIDERQUAD = 19, // upgrade LightFctry to get Raider Quad
    BARRACKS_DEVIANT = 20, // upgrade Barracks to get the Deviant
    BARRACKS_DEVIANTS = 21, // upgrade Barracks to get Deviant squads

    COUNT = 50, // not an upgrade: the size of an EnumArray<T, upgradeTypeID> (maximum of upgrades), and the first value that is out of range

    INVALID = 0xFFu // no upgrade type at all
};

[[nodiscard]] constexpr upgradeTypeID toUpgradeTypeID(int value) noexcept
{
    return static_cast<upgradeTypeID>(value);
}

// Log and format an upgrade type as its number, like the int it replaced.
template <>
struct std::formatter<upgradeTypeID> : std::formatter<unsigned int> {
    auto format(upgradeTypeID id, std::format_context &ctx) const
    {
        return std::formatter<unsigned int>::format(static_cast<unsigned int>(std::to_underlying(id)), ctx);
    }
};
