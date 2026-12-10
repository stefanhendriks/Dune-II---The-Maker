/**
 * @file ExitCell.hpp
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

#include <vector>

class MapGeometry;

namespace ExitCell {

// The cell of freeCells where a unit leaves a structure: the one closest to targetCell. Ties go to the cell
// that comes first in freeCells. -1 when freeCells is empty.
int choose(const MapGeometry &geometry, const std::vector<int> &freeCells, int targetCell);

}
