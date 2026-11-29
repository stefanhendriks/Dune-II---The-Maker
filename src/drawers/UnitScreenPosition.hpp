/**
 * @file UnitScreenPosition.hpp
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

#include "utils/cRectangle.h"

class cUnit;
class cMapCamera;

/**
 * Where a unit is on the screen, given the camera. Kept out of cUnit so the unit's logic does not depend on the camera.
 */
namespace UnitScreenPosition {

// top-left window position to draw the unit's bitmap (of its own size, or of the given size) centered on its cell
int drawX(cUnit &unit, cMapCamera &camera);
int drawX(cUnit &unit, cMapCamera &camera, int bmpWidth);
int drawY(cUnit &unit, cMapCamera &camera);
int drawY(cUnit &unit, cMapCamera &camera, int bmpHeight);

// window position of the unit's center
int centerDrawX(cUnit &unit, cMapCamera &camera);
int centerDrawY(cUnit &unit, cMapCamera &camera);

// the window rectangle the unit's bitmap covers (zoomed)
cRectangle dimensions(cUnit &unit, cMapCamera &camera);

bool isWithinViewport(cUnit &unit, cMapCamera &camera, const cRectangle *viewport);

} // namespace UnitScreenPosition
