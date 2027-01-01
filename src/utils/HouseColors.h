/**
 * @file HouseColors.h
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

#include <array>
#include <SDL3/SDL_stdinc.h>

struct HouseColor {
    Uint8 r,g,b;
};

using HouseColors = std::array<HouseColor, 7>;

// first palette index of the band in a sprite that is recoloured with the house colours
inline constexpr int HouseColorPaletteStart = 144;
