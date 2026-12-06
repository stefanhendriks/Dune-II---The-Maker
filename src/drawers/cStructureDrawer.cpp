/**
 * @file cStructureDrawer.cpp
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

#include "cStructureDrawer.h"
#include "gameobjects/structures/StructureID.hpp"
#include "include/sGameServices.h"
#include "drawers/SDLDrawer.hpp"
#include "drawers/cTextDrawer.h"
#include "controls/cGameControlsContext.h"
#include "gameobjects/particles/cParticle.h"
#include "gameobjects/structures/cStructures.h"
#include "controls/cMouse.h"
#include "gameobjects/structures/cGunTurret.h"
#include "gameobjects/structures/cRepairFacility.h"
#include "gameobjects/structures/cRocketTurret.h"
#include "gameobjects/structures/cWindTrap.h"
#include "gameobjects/units/cUnits.h"
#include "sidebar/cSideBar.h"
#include "gameobjects/map/cMapCamera.h"
#include "gameobjects/map/cMap.h"
#include "gameobjects/players/cPlayer.h"
#include "gameobjects/players/cPlayers.h"
#include "utils/Graphics.hpp"
#include "context/GameContext.hpp"
#include "context/GraphicsContext.hpp"
#include "context/cInfoContext.h"
#include "context/cGameObjectContext.h"
#include "utils/d2tm_math.h"
#include "utils/LowPowerBlink.hpp"
#include <SDL3/SDL.h>
#include "include/cAssert.h"
#include "context/TextContext.hpp"
#include "game/cGameSettings.h"
#include "include/Texture.hpp"
#include "utils/cRectangle.h"

cStructureDrawer::cStructureDrawer(GameContext *ctx, cPlayer *player, cStructureUtils *structureUtils) :
    m_sdlDrawer(ctx->getSDLDrawer()),
    m_textDrawer(ctx->getTextContext()->getBeneTextDrawer()),
    m_gfxinter(ctx->getGraphicsContext()->gfxinter.get()),
    m_gfxdata(ctx->getGraphicsContext()->gfxdata.get()),
    m_structureUtils(structureUtils),
    m_player(player),
    m_ctx(ctx)
{
    d2tm_assert(ctx != nullptr);
    d2tm_assert(m_sdlDrawer != nullptr);
    d2tm_assert(m_textDrawer != nullptr);
    d2tm_assert(m_gfxinter != nullptr);
    d2tm_assert(m_gfxdata != nullptr);
    d2tm_assert(m_player != nullptr);

    m_texBuildPre1x1 = m_gfxdata->getTextureID("BUILD_PRE_1X1");
    m_texBuildPre2x2 = m_gfxdata->getTextureID("BUILD_PRE_2X2");
    m_texBuildPre3x2 = m_gfxdata->getTextureID("BUILD_PRE_3X2");
    m_texBuildPre3x3 = m_gfxdata->getTextureID("BUILD_PRE_3X3");
    m_texIconPowerLow = m_gfxinter->getTextureID("ICON_POWER_LOW");
    m_surfMouseRepair = m_gfxdata->getSurfaceID("MOUSE_REPAIR");
    m_texMouseRepair = m_gfxdata->getTextureID("MOUSE_REPAIR");
}


void cStructureDrawer::serviceInit(sGameServices* services)
{
    m_objects = services->objects;
    m_infos = services->info;
    m_mapCamera = services->mapCamera;
    m_settings = services->settings;
    m_mouse = services->mouse;
}

void cStructureDrawer::drawStructuresFirstLayer()
{
    drawStructuresForLayer(0);
}

void cStructureDrawer::drawRememberedStructures()
{
    int iPl = m_player->getId();
    if (!m_settings->isFogOfWarEnabled() || iPl != HUMAN) return;

    cMap *map = m_objects->getMap();
    MapGeometry *geometry = m_objects->getMapGeometry();
    int iTileWidth = static_cast<int>(std::ceil(m_mapCamera->getZoomedTileWidth()));
    int iTileHeight = static_cast<int>(std::ceil(m_mapCamera->getZoomedTileHeight()));

    for (int viewportX = m_mapCamera->getViewportStartX(); viewportX < m_mapCamera->getViewportEndX() + 32; viewportX += 32) {
        for (int viewportY = m_mapCamera->getViewportStartY(); viewportY < m_mapCamera->getViewportEndY() + 32; viewportY += 32) {
            int iCell = m_mapCamera->getCellFromAbsolutePosition(viewportX, viewportY);
            if (iCell < 0) continue;
            if (!geometry->isWithinBoundaries(iCell)) continue;
            if (map->isSeen(iCell, iPl)) continue;

            const s_RememberedStructure *remembered = map->getRememberedStructure(iCell, iPl);
            if (!remembered) continue;

            const s_StructureInfo &info = m_infos->getStructureInfo(remembered->type);
            Texture *bitmap = m_objects->getPlayer(remembered->ownerId)->getStructureBitmap(remembered->type);
            if (!bitmap) continue;

            // the slice of the structure bitmap that covers this cell, for the remembered animation frame
            cRectangle src = {remembered->offsetX * 32, (info.bmp_height * remembered->frame) + (remembered->offsetY * 32), 32, 32};
            int drawX = static_cast<int>(std::floor(m_mapCamera->getWindowXPosition(geometry->getAbsoluteXPositionFromCell(iCell))));
            int drawY = static_cast<int>(std::floor(m_mapCamera->getWindowYPosition(geometry->getAbsoluteYPositionFromCell(iCell))));
            cRectangle dest = {drawX, drawY, iTileWidth, iTileHeight};
            if (info.shadow) {
                m_sdlDrawer->renderStrechSprite(info.shadow, src, dest, ShadowTrans);
            }
            m_sdlDrawer->renderStrechSprite(bitmap, src, dest);
        }
    }
}

void cStructureDrawer::drawStructuresSecondLayer()
{
    drawStructuresForLayer(2);
}

void cStructureDrawer::drawStructuresHealthBars()
{
    cGameControlsContext *context = m_objects->getPlayer(HUMAN)->getGameControlsContext();

    // DRAW HEALTH
    if (context->isMouseOverStructure()) {
        int i = context->getIdOfStructureWhereMouseHovers();
        drawStructureHealthBar(i);
    }
}

void cStructureDrawer::drawRectangleOfStructure(cAbstractStructure *theStructure, Color color)
{
    d2tm_assert(theStructure);
    int drawX = theStructure->iDrawX();
    int drawY = theStructure->iDrawY();
    int width = m_infos->getStructureInfo(theStructure->getType()).bmp_width - 1;
    int height = m_infos->getStructureInfo(theStructure->getType()).bmp_height - 1;

    int width_x = m_mapCamera->factorZoomLevel(width);
    int height_y = m_mapCamera->factorZoomLevel(height);

    m_sdlDrawer->renderRectColor(drawX, drawY, width_x, height_y, color.r, color.g, color.b, 96);
}

void cStructureDrawer::drawStructurePrebuildAnimation(cAbstractStructure *structure)
{
    TextureID iDrawPreBuild = determinePreBuildAnimationIndex(structure);
    if (iDrawPreBuild == TextureID::invalid) return; // bail, don't draw invalid tiles

    int pixelWidth = structure->getWidthInPixels();
    int pixelHeight = structure->getHeightInPixels();

    int drawX = structure->iDrawX();
    int drawY = structure->iDrawY();

    int scaledWidth = m_mapCamera->factorZoomLevel(pixelWidth);
    int scaledHeight = m_mapCamera->factorZoomLevel(pixelHeight);

    // Draw prebuild
    cRectangle dest= {drawX, drawY, scaledWidth, scaledHeight};
    m_sdlDrawer->renderStrechFullSprite(m_gfxdata->getTexture(iDrawPreBuild), dest);
}

void cStructureDrawer::drawStructureAnimation(cAbstractStructure *structure)
{
    if (!structure) return;
    structure->draw();
}

TextureID cStructureDrawer::determinePreBuildAnimationIndex(cAbstractStructure *structure)
{
    d2tm_assert(structure);
    int iBuildFase = structure->getBuildingFase();
    int height = structure->getHeight();
    int width = structure->getWidth();

    // prebuild
    if (iBuildFase == 1 ||
            iBuildFase == 3 ||
            iBuildFase == 5 ||
            iBuildFase == 7 ||
            iBuildFase == 9) {

        // determine what kind of prebuild picture should be used.
        if (width == 1 && height == 1) {
            return m_texBuildPre1x1;
        }

        if (width == 2 && height == 2) {
            return m_texBuildPre2x2;
        }

        if (width == 3 && height == 2) {
            return m_texBuildPre3x2;
        }

        if (width == 3 && height == 3) {
            return m_texBuildPre3x3;
        }
    }

    return TextureID::invalid;
}

void cStructureDrawer::drawStructureAnimationTurret(cAbstractStructure *structure)
{
    d2tm_assert(structure);
    d2tm_assert(structure->getType() == structureID::TURRET || structure->getType() == structureID::RTURRET);

    int iHeadFacing = -1;
    int facingAngles = 8;
    if (structure->getType() == structureID::TURRET) {
        cGunTurret *gunTurret = dynamic_cast<cGunTurret *>(structure);
        iHeadFacing = gunTurret->getHeadFacing();
        facingAngles = gunTurret->getFacingAngles();
    }
    else if (structure->getType() == structureID::RTURRET) {
        cRocketTurret *rocketTurret = dynamic_cast<cRocketTurret *>(structure);
        iHeadFacing = rocketTurret->getHeadFacing();
        facingAngles = rocketTurret->getFacingAngles();
    }
    d2tm_assert(iHeadFacing > -1);

    // for now support these 2 facing angles amounts
    if (facingAngles == 16) {
        structure->setFrame(convertAngleToDrawIndex(iHeadFacing, false, 4, 16));
    }
    else if (facingAngles == 8) {
        structure->setFrame(convertAngleToDrawIndex(iHeadFacing, false, 2, 8));
    }

    // :-/
    if (m_settings->isDebugMode()) {
        cAbstractStructure *pStructure = m_player->getSelectedStructure();
        if (pStructure && pStructure == structure) {
            cGameControlsContext *pContext = m_player->getGameControlsContext();

            int x1 = m_mouse->getX();
            int y1 = m_mouse->getY();
            int x2 = m_mapCamera->getWindowXPosition(structure->pos_x() + 16);
            int y2 = m_mapCamera->getWindowYPosition(structure->pos_y() + 16);

            m_sdlDrawer->renderLine( x1, y1, x2, y2, Color{255, 255, 255,255});

            int mouseCellX = m_objects->getMapGeometry()->getCellX(pContext->getMouseCell());
            int mouseCellY = m_objects->getMapGeometry()->getCellY(pContext->getMouseCell());

            int cellX = m_objects->getMapGeometry()->getCellX(structure->getCell());
            int cellY = m_objects->getMapGeometry()->getCellY(structure->getCell());

            float degrees = fDegrees(cellX, cellY, mouseCellX, mouseCellY);

            int facingAngle = faceAngle(degrees, facingAngles);

            m_textDrawer->drawText(x1 + 32, y1, std::format("degrees = {:.1f}, faceAngle = {}", degrees, facingAngle));

//            int frame = convertAngleToDrawIndex(facingAngle, false, 4, 16);
            // override frame
//            structure->setFrame(frame);

            if (structure->getType() == structureID::TURRET) {
                cGunTurret *gunTurret = dynamic_cast<cGunTurret *>(structure);
                gunTurret->setShouldHeadFacing(facingAngle);
            }
            else if (structure->getType() == structureID::RTURRET) {
                cRocketTurret *rocketTurret = dynamic_cast<cRocketTurret *>(structure);
                rocketTurret->setShouldHeadFacing(facingAngle);
            }

        }
    }

    drawStructureAnimation(structure);
}

void cStructureDrawer::drawStructureAnimationRefinery(cAbstractStructure *structure)
{
    d2tm_assert(structure);
    d2tm_assert(structure->getType() == structureID::REFINERY);

    drawStructureAnimation(structure);
}

void cStructureDrawer::drawStructureForLayer(cAbstractStructure *structure, int layer)
{
    d2tm_assert(structure);

    // always select proper palette (of owner)
    // select_palette(players[structure->getOwner()].pal);

    // when layer is <= 1 the building is just being placed. The prebuild
    // animation should be be drawn or, the normal drawing is shown (ie the
    // structure is not in action, like deploying harvester etc).

    // when stage == 2, it means only to draw the repair animation above the structure
    // this is done after all the structures have been drawn with stage 1 or lower. Causing
    // the repair icons to always overlap other structures. This is ugly, the repair icons
    // should be 'particles' (like smoke etc) instead of being hacked here!

    if (layer <= 1) {
        TextureID iDrawPreBuild = determinePreBuildAnimationIndex(structure);

        // if no prebuild picture is selected, than we should draw the building
        // itself. The reason why the above if uses only buildfase 1, 3, 5, 7 and 9 means
        // that it will cause the switching between pre-build/building state as if the
        // building is being 'readied' after placement.
        if (iDrawPreBuild == TextureID::invalid) {
            if (structure->getType() == structureID::TURRET || structure->getType() == structureID::RTURRET) {
                drawStructureAnimationTurret(structure);
            }
            else if (structure->getType() == structureID::REFINERY) {
                drawStructureAnimationRefinery(structure);
            }
            else {
                drawStructureAnimation(structure);
            }
            structure->drawFlags();
        }
        else {
            drawStructurePrebuildAnimation(structure);
        }
    }
    else if (layer == 2) {
        // TODO: REMOVE THIS CODE AND create particles for this
        // now draw the repair alpha when repairing
        if (structure->getType() == structureID::REPAIR && structure->hasUnitWithin()) {
            renderIconOfUnitBeingRepaired(structure);
        }

        if (structure->isRepairing()) {
            renderIconThatStructureIsBeingRepaired(structure);
        }

        if (m_settings->isShowLowPowerIcon() && structure->needPowerToWork() && structure->getOwner() == m_player->getId() && !m_player->bEnoughPower()) {
            renderIconThatPowerIsLow(structure);
        }
    }
}

void cStructureDrawer::renderIconThatPowerIsLow(cAbstractStructure *structure) const
{
    Texture *icon = m_gfxinter->getTexture(m_texIconPowerLow);
    if (!icon) return;

    const s_StructureInfo info = structure->getStructureInfo();
    int offsetX = info.lowPowerIconX;
    int offsetY = info.lowPowerIconY;
    cRectangle src = {0, 0, icon->w, icon->h};
    cRectangle dest = {
        static_cast<int>(structure->iDrawX() + m_mapCamera->factorZoomLevel(offsetX)),
        static_cast<int>(structure->iDrawY() + m_mapCamera->factorZoomLevel(offsetY)),
        static_cast<int>(m_mapCamera->factorZoomLevel(icon->w)),
        static_cast<int>(m_mapCamera->factorZoomLevel(icon->h))
    };
    m_sdlDrawer->renderStrechSprite(icon, src, dest, static_cast<Uint8>(LowPowerBlink::opacityAt(SDL_GetTicks())));
}

void cStructureDrawer::renderIconThatStructureIsBeingRepaired(cAbstractStructure *structure) const
{
    int iconWidth = (m_gfxdata->getSurface(m_surfMouseRepair))->w;
    int iconHeight = (m_gfxdata->getSurface(m_surfMouseRepair))->h;
    int drawX = structure->iDrawX();
    int drawY = structure->iDrawY();
    int offsetX = (structure->getWidthInPixels() - iconWidth) / 2;
    int offsetY = (structure->getHeightInPixels() - iconHeight) / 2;
    int offsetXScaled = m_mapCamera->factorZoomLevel(offsetX);
    int offsetYScaled = m_mapCamera->factorZoomLevel(offsetY);
    int scaledWidth = m_mapCamera->factorZoomLevel(iconWidth);
    int scaledHeight = m_mapCamera->factorZoomLevel(iconHeight);
    cRectangle dest = {drawX+offsetXScaled, drawY + offsetYScaled, scaledWidth, scaledHeight};
    m_sdlDrawer->renderStrechFullSprite(m_gfxdata->getTexture(m_texMouseRepair), dest);
}

void cStructureDrawer::renderIconOfUnitBeingRepaired(cAbstractStructure *structure) const
{
    cRepairFacility *repairFacility = dynamic_cast<cRepairFacility *>(structure);
    d2tm_assert(repairFacility);
    int unitId = repairFacility->getUnitIdWithin();
    cUnit *pUnit = m_objects->getUnit(unitId);
    TextureID iconId = pUnit->getUnitInfo().icon;

    int iconWidth = (m_gfxinter->getSurface(toSurfaceID(iconId)))->w;
    int iconHeight = (m_gfxinter->getSurface(toSurfaceID(iconId)))->h;

    // draw health bar of unit on top of icon?
    int draw_x = 3;
    int draw_y = iconHeight - 8;

    int width_x = iconWidth - 6;

    int height_y = 5;

    float healthNormalized = pUnit->getHealthNormalized();

    int w = healthNormalized * width_x;
    int r = (1.1 - healthNormalized) * 255;
    int g = healthNormalized * 255;

    if (r > 255) r = 255;

    // bar itself
    m_sdlDrawer->renderRectFillColor(draw_x, draw_y, width_x+1, height_y+1, 0,0,0,255);
    m_sdlDrawer->renderRectFillColor(draw_x, draw_y, (w-1), height_y,r,g,32,255);

    // bar around it
    m_sdlDrawer->renderRectColor(draw_x, draw_y, width_x, height_y, Color{255, 255, 255,255});
    int drawX = structure->iDrawX();
    int drawY = structure->iDrawY();
    int offsetX = (structure->getWidthInPixels() - iconWidth) / 2;
    int offsetY = (structure->getHeightInPixels() - iconHeight) / 2;
    int offsetXScaled = m_mapCamera->factorZoomLevel(offsetX);
    int offsetYScaled = m_mapCamera->factorZoomLevel(offsetY);
    int scaledWidth = m_mapCamera->factorZoomLevel(iconWidth);
    int scaledHeight = m_mapCamera->factorZoomLevel(iconHeight);
    cRectangle dest = {drawX + offsetXScaled, drawY + offsetYScaled, scaledWidth, scaledHeight};
    m_sdlDrawer->renderStrechFullSprite(m_gfxinter->getTexture(iconId), dest);
}

void cStructureDrawer::drawStructuresForLayer(int layer)
{
    for (int i=0; i < MAX_STRUCTURES; i++) {
        cAbstractStructure *theStructure = m_objects->getStructures()[i];

        if (!theStructure) continue;

        // in the fog of war only the remembered structure is shown (see drawRememberedStructures)
        if (m_player->getId() == HUMAN && m_objects->getMap()->isHiddenByFogOfWar(theStructure)) continue;

        if (m_structureUtils->isStructureVisibleOnScreen(theStructure)) {
            // draw
            drawStructureForLayer(theStructure, layer);

            if (m_player->isPrimaryStructureForStructureType(theStructure->getType(), i)) {
                drawRectangleOfStructure(theStructure, m_player->getPrimaryBuildingFadingColor());
                continue;
            }

            if (i == m_player->selected_structure) {
                drawRectangleOfStructure(theStructure, m_player->getSelectFadingColor());
            }
        }
    }

    m_sdlDrawer->renderRectFillColor((m_settings->getScreenW() - cSideBar::SidebarWidth), 0,
                                      cSideBar::SidebarWidth, m_settings->getScreenH(), 0, 0, 0,255);
}

void cStructureDrawer::drawStructureHealthBar(int iStructure)
{
    if (iStructure < 0 || iStructure >= MAX_STRUCTURES) return;

    cAbstractStructure *theStructure = m_objects->getStructures()[iStructure];

    if (!theStructure) {
        return;
    }

    // Draw structure health
    int draw_x = theStructure->iDrawX() - 1;
    int draw_y = theStructure->iDrawY() - 5;

    int widthBmp = m_mapCamera->factorZoomLevel(theStructure->getStructureInfo().bmp_width);
    int width_x = widthBmp - 1;

    int height_y = 4;

    float healthNormalized = theStructure->getHealthNormalized();

    int w = healthNormalized * width_x;
    int r = (1.1 - healthNormalized) * 255;
    int g = healthNormalized * 255;

    if (r > 255) r = 255;

    // bar itself
    m_sdlDrawer->renderRectFillColor(draw_x, draw_y, width_x+1, height_y+1, 0,0,0,255);
    m_sdlDrawer->renderRectFillColor(draw_x, draw_y, (w-1), height_y, static_cast<Uint8>(r),static_cast<Uint8>(g),32,255);

    // bar around it
    m_sdlDrawer->renderRectColor(draw_x, draw_y, width_x, height_y, Color{255, 255, 255,255});
}
