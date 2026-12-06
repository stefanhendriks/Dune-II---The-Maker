/**
 * @file ConcreteFootprint.cpp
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

#include "gameobjects/map/ConcreteFootprint.hpp"
#include "gameobjects/map/MapGeometry.hpp"

namespace ConcreteFootprint {

bool hasValidTerrain(const MapGeometry &geometry, int cell, int width, int height, const std::function<bool(int)> &isValidTerrain)
{
    if (!geometry.isValidCell(cell)) return false;

    const int x = geometry.getCellX(cell);
    const int y = geometry.getCellY(cell);
    for (int cx = 0; cx < width; cx++) {
        for (int cy = 0; cy < height; cy++) {
            const int footprintCell = geometry.getCellWithMapBorders(x + cx, y + cy);
            if (footprintCell < 0) continue;
            if (isValidTerrain(footprintCell)) return true;
        }
    }
    return false;
}

}
