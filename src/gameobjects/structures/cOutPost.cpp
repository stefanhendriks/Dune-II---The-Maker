/**
 * @file cOutPost.cpp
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

#include "cOutPost.h"

#include "definitions.h"
#include "gameobjects/structures/StructureID.hpp"

cOutPost::cOutPost()
{
    // other variables (class specific)
}

structureID cOutPost::getType() const
{
    return structureID::RADAR;
}

void cOutPost::thinkFast()
{
    // last but not least, think like our abstraction
    cAbstractStructure::thinkFast();

    // this is not really flag animation anymore, but just base animation (ie, turning around of
    // dish on outpost)
    TIMER_flag++;

    if (TIMER_flag > 54) {
        iFrame++;

        // switch between 0 and 7.
        if (iFrame > 7) {
            iFrame=0;
        }

        TIMER_flag=0;
    }
}

void cOutPost::think_animation()
{
    cAbstractStructure::think_animation();
    cAbstractStructure::think_flag_new();
}


void cOutPost::think_guard()
{

}

/*  STRUCTURE SPECIFIC FUNCTIONS  */
