/**
 * @file ExitCell.cpp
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

#include "gameobjects/map/ExitCell.hpp"
#include "gameobjects/map/MapGeometry.hpp"

namespace ExitCell {

int choose(const MapGeometry &geometry, const std::vector<int> &freeCells, int targetCell)
{
    const int targetX = geometry.getCellX(targetCell);
    const int targetY = geometry.getCellY(targetCell);

    int bestCell = -1;
    int bestDistance = 0;
    for (int cell : freeCells) {
        const int dx = geometry.getCellX(cell) - targetX;
        const int dy = geometry.getCellY(cell) - targetY;
        const int distance = dx * dx + dy * dy; // squared: only used to compare
        if (bestCell < 0 || distance < bestDistance) {
            bestCell = cell;
            bestDistance = distance;
        }
    }
    return bestCell;
}

}
