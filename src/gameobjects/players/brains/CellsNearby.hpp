/**
 * @file CellsNearby.hpp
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

#include "gameobjects/map/MapGeometry.hpp"

#include <algorithm>
#include <vector>

namespace brains {

// the cells that match and are at most this many cells away from one of the centers, each counted once
template <typename Matches>
int countCellsNearby(const MapGeometry &geometry, const std::vector<int> &centers, int radius, const Matches &matches)
{
    int count = 0;
    for (int cell = 0; cell < geometry.getMaxCells(); cell++) {
        const bool isNearby = std::ranges::any_of(centers, [&](int center) {
            return geometry.distance(center, cell) <= radius;
        });
        if (isNearby && matches(cell)) {
            count++;
        }
    }
    return count;
}

}
