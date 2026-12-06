/**
 * @file cSpiceSilo.cpp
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

#include "cSpiceSilo.h"
#include "context/cInfoContext.h"
#include "definitions.h"
#include "gameobjects/structures/StructureID.hpp"

cSpiceSilo::cSpiceSilo()
{
    // other variables (class specific)

}

structureID cSpiceSilo::getType() const
{
    return structureID::SILO;
}


void cSpiceSilo::thinkFast()
{
    // think like base class
    cAbstractStructure::thinkFast();
}

// Specific Animation thinking (flag animation OR its deploy animation)
void cSpiceSilo::think_animation()
{
    cAbstractStructure::think_animation();
    cAbstractStructure::think_flag_new();
}

void cSpiceSilo::think_guard()
{

}

/*  STRUCTURE SPECIFIC FUNCTIONS  */
int cSpiceSilo::getSpiceSiloCapacity()
{
    float percentage = (static_cast<float>(getHitPoints()) / static_cast<float>(m_info->getStructureInfo(getType()).hp));
    return 1000 * percentage;
}
