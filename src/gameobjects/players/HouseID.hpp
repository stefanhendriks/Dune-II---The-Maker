/**
 * @file HouseID.hpp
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

// House id's. Arrays indexed by house are EnumArray<T, houseID>.
enum class houseID : std::uint8_t {
    GENERALHOUSE = 0, // no house at all, general house (gray)
    HARKONNEN = 1,
    ATREIDES = 2,
    ORDOS = 3,
    SARDAUKAR = 4,
    FREMEN = 5,
    MERCENARY = 6,
    CORRINO = 7, // == SARDAUKAR!!!   ---- in this code we use this 'house' for sandworms
    SANDHOUSE = 9,
    GREYHOUSE = 10,

    COUNT = 12, // not a house: the size of an EnumArray<T, houseID> (12 different types of houses), and the first value that is out of range

    INVALID = 0xFFu // no house at all
};

[[nodiscard]] constexpr houseID toHouseID(int value) noexcept
{
    return static_cast<houseID>(value);
}

// Log and format a house as its number, like the int it replaced.
template <>
struct std::formatter<houseID> : std::formatter<unsigned int> {
    auto format(houseID id, std::format_context &ctx) const
    {
        return std::formatter<unsigned int>::format(static_cast<unsigned int>(std::to_underlying(id)), ctx);
    }
};
