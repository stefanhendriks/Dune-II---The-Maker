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
    // Heavy Factory: ordos only (ordos can only access Launcher via Starport)
    HEAVYFCTRY_SIEGETANK_ORD = 6, // upgrade HeavyFctry to get Siege Tank (later techlevel, after MVC)
    // Hi-Tech:
    HITECH_ORNI = 7, // upgrade HiTech to get Ornithopter
    // WOR (Harkonnen & Ordos)
    WOR_TROOPERS = 8, // upgrade WOR to get Troopers
    // Barracks (Atreides & Ordos)
    BARRACKS_INFANTRY = 9, // upgrade BARRACKS to get Infantry

    // Heavy Factory: Sardaukar only
    HEAVYFCTRY_SAR_SONICTANK = 10, // upgrade for Sardaukar to get Sonic Tank
    HEAVYFCTRY_SAR_DEVIATOR = 11, // upgrade for Sardaukar to get Deviator
    HEAVYFCTRY_SAR_DEVASTATOR = 12, // upgrade for Sardaukar to get Devastator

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
