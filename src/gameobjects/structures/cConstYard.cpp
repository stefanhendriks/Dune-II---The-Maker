/**
 * @file cConstYard.cpp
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

#include "cConstYard.h"

#include "definitions.h"
#include "gameobjects/structures/StructureID.hpp"

cConstYard::cConstYard()
{
    frames = 0;
}

structureID cConstYard::getType() const
{
    return structureID::CONSTYARD;
}

void cConstYard::thinkFast()
{
    cAbstractStructure::thinkFast();
}

void cConstYard::think_animation()
{
    cAbstractStructure::think_animation();
    cAbstractStructure::think_flag_new();
}

void cConstYard::think_guard()
{
// do nothing
}