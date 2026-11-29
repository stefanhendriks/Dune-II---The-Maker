/**
 * @file UnitScreenPosition.cpp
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

#include "drawers/UnitScreenPosition.hpp"

#include "gameobjects/map/cMap.h"
#include "gameobjects/map/cMapCamera.h"
#include "gameobjects/units/cUnit.h"

namespace UnitScreenPosition {

int drawX(cUnit &unit, cMapCamera &camera)
{
    return drawX(unit, camera, unit.getBmpWidth());
}

int drawX(cUnit &unit, cMapCamera &camera, int bmpWidth)
{
    // Example:
    // unit with 48 width (harvester, carry-all)
    // (32 - 48) = -16 / 2 = -8
    int bmpOffset = (TILESIZE_WIDTH_PIXELS - bmpWidth) / 2;
    // x is -8 pixels (ie, 8 pixels more to the left than top-left corner (pos_x) of a cell
    return camera.getWindowXPositionWithOffset(unit.pos_x(), bmpOffset);
}

int drawY(cUnit &unit, cMapCamera &camera)
{
    return drawY(unit, camera, unit.getBmpHeight());
}

int drawY(cUnit &unit, cMapCamera &camera, int bmpHeight)
{
    // same as drawX
    int bmpOffset = (TILESIZE_HEIGHT_PIXELS - bmpHeight) / 2;
    return camera.getWindowYPositionWithOffset(unit.pos_y(), bmpOffset);
}

int centerDrawX(cUnit &unit, cMapCamera &camera)
{
    return camera.getWindowXPosition(unit.pos_x_centered());
}

int centerDrawY(cUnit &unit, cMapCamera &camera)
{
    return camera.getWindowYPosition(unit.pos_y_centered());
}

cRectangle dimensions(cUnit &unit, cMapCamera &camera)
{
    return cRectangle(drawX(unit, camera), drawY(unit, camera),
                      static_cast<int>(camera.factorZoomLevel(unit.getBmpWidth())),
                      static_cast<int>(camera.factorZoomLevel(unit.getBmpHeight())));
}

bool isWithinViewport(cUnit &unit, cMapCamera &camera, const cRectangle *viewport)
{
    if (viewport == nullptr) return false;
    return dimensions(unit, camera).isOverlapping(viewport);
}

} // namespace UnitScreenPosition
