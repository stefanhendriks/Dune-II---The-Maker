/**
 * @file SpecialId.hpp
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

#include "SpecialType.hpp"
#include "include/definitions.h"

#include <utility>

namespace brains {

// the number the sidebar lists a special by
inline int specialId(SpecialType special)
{
    switch (special) {
        case SpecialType::SABOTEUR:
            return SPECIAL_SABOTEUR;
        case SpecialType::FREMEN:
            return SPECIAL_FREMEN;
        case SpecialType::DEATHHAND:
            return SPECIAL_DEATHHAND;
    }
    std::unreachable();
}

}
