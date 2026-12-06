/**
 * @file cIx.cpp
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

#include "cIx.h"

#include "definitions.h"
#include "gameobjects/structures/StructureID.hpp"

// Constructor
cIx::cIx()
{
    // other variables (class specific)
}

structureID cIx::getType() const
{
    return structureID::IX;
}

void cIx::thinkFast()
{
    cAbstractStructure::thinkFast();
}

// Specific Animation thinking (flag animation OR its deploy animation)
void cIx::think_animation()
{
    cAbstractStructure::think_animation();
    cAbstractStructure::think_flag_new();
}

void cIx::think_guard()
{

}
