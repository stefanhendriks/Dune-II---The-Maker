/**
 * @file cWor.cpp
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

#include "cWor.h"

#include "definitions.h"
#include "gameobjects/structures/StructureID.hpp"

cWor::cWor()
{
    // other variables (class specific)
}

structureID cWor::getType() const
{
    return structureID::WOR;
}

void cWor::thinkFast()
{
    // think like base class
    cAbstractStructure::thinkFast();
}

void cWor::think_animation()
{
    // a wor does not animate, so when set, set it back to false
    if (isAnimating()) {
        setAnimating(false);
    }

    cAbstractStructure::think_animation();
    cAbstractStructure::think_flag_new();
}

void cWor::think_guard()
{

}
