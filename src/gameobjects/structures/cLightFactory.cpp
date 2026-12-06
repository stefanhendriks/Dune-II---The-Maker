/**
 * @file cLightFactory.cpp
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

#include "cLightFactory.h"

#include "drawers/SDLDrawer.hpp"
#include "definitions.h"
#include "gameobjects/structures/StructureID.hpp"
#include "gameobjects/map/cMapCamera.h"
#include "gameobjects/players/cPlayer.h"

// Constructor
cLightFactory::cLightFactory() : cAbstractStructure()
{
    // other variables (class specific)
    drawFlash = false;
    flashes = 0;
}

structureID cLightFactory::getType() const
{
    return structureID::LIGHTFACTORY;
}

void cLightFactory::thinkFast()
{
    // last but not least, think like our abstraction
    cAbstractStructure::thinkFast();
}

void cLightFactory::think_animation_unitDeploy()
{
    if (!isAnimating()) {
        drawFlash = false;
        flashes = 0;
        return; // do nothing when not animating
    }

    if (flashes > 0) {
        TIMER_flag++;
        if (TIMER_flag > 70) {
            flashes--;
            drawFlash = !drawFlash;
            TIMER_flag = 0;
        }
    }
    else {
        setAnimating(false);
    }
}

// Specific Animation thinking (flag animation OR its deploy animation)
void cLightFactory::think_animation()
{
    cAbstractStructure::think_animation();
    cAbstractStructure::think_flag_new();
    think_animation_unitDeploy();
}

void cLightFactory::think_guard()
{

}

void cLightFactory::draw()
{
    drawWithShadow();
    // draw flashing light
    if (drawFlash) {
        int pixelWidth = getWidthInPixels();
        int pixelHeight = getHeightInPixels();

        // structures are animated within the same source bitmap. The Y coordinates determine
        // what frame is being drawn. So multiply the height of the structure size times frame
        int iSourceY = pixelHeight * 0; // flash have only 1 frame for now

        int drawX = iDrawX();
        int drawY = iDrawY();

        int scaledWidth = m_mapCamera->factorZoomLevel(pixelWidth);
        int scaledHeight = m_mapCamera->factorZoomLevel(pixelHeight);

        Texture *bitmapToDraw = getPlayer()->getStructureBitmapFlash(getType());
        cRectangle src = { 0, iSourceY, pixelWidth, pixelHeight};
        cRectangle dest= {drawX, drawY, scaledWidth, scaledHeight};
        m_renderer->renderStrechSprite(bitmapToDraw, src, dest);
    }
}

void cLightFactory::startAnimating()
{
    if (isAnimating()) {
        flashes = 5;
        drawFlash = true;
    }
    else {
        TIMER_flag = 0;
        drawFlash = false;
    }
}