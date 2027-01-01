/**
 * @file SonicWaveDamage.hpp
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

#include <algorithm>
#include <cmath>

// The math behind how strong a sonic wave still is, as a factor on its max damage (1.0 = full damage).
namespace sonicwave {

// Linear from full damage at distance 1 (adjacent to the shooter) to minDamagePercent at the max range.
inline double distanceFactor(double distanceInCells, double rangeInCells, int minDamagePercent)
{
    if (rangeInCells <= 1.0) return 1.0;
    const double t = std::clamp((distanceInCells - 1.0) / (rangeInCells - 1.0), 0.0, 1.0);
    return 1.0 - t * (1.0 - minDamagePercent / 100.0);
}

// Every unit the wave damaged on its way takes absorbPercent of what is left of the wave.
inline double absorbFactor(int unitsAbsorbed, int absorbPercent)
{
    return std::pow(1.0 - absorbPercent / 100.0, unitsAbsorbed);
}

} // namespace sonicwave
