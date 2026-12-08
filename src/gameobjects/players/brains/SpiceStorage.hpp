/**
 * @file SpiceStorage.hpp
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

namespace brains {

// whole percentage, rounded down. Starting credits can be more than fit in storage: that is 100.
inline int storagePercentage(int stored, int capacity)
{
    if (capacity <= 0) return 0;
    return std::clamp(stored * 100 / capacity, 0, 100);
}

}
