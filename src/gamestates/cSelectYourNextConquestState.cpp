/**
 * @file cSelectYourNextConquestState.cpp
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

#include "cSelectYourNextConquestState.h"
#include "gameobjects/players/HouseID.hpp"
#include "controls/eMouseTile.h"

#include <cmath>
#include "controls/eKeyAction.h"
#include "controls/cMouse.h"
#include "drawers/SDLDrawer.hpp"
#include "drawers/cMessageDrawer.h"
#include "utils/ScenarioLoader.hpp"
#include "utils/texture_utils.h"
#include "include/sDataCampaign.h"
#include "managers/cDrawManager.h"
#include "gameobjects/players/cPlayer.h"
#include "gui/GuiButton.h"
#include "utils/Graphics.hpp"
#include "context/GameContext.hpp"
#include "context/AudioContext.hpp"
#include "context/cGameObjectContext.h"
#include "game/GameStateTransition.hpp"
#include "game/MentatFlow.hpp"
#include "game/MissionFlow.hpp"
#include "game/ScenarioFlow.hpp"
#include "drawers/cTextDrawer.h"

#include <SDL3/SDL.h>
#include <iostream>
#include <format>
#include "include/cAssert.h"
#include "context/GraphicsContext.hpp"
#include "context/TextContext.hpp"
#include "game/cGameSettings.h"
#include "include/sGameServices.h"
#include "include/eGameState.h"
#include "controls/cKeyboardEvent.h"
#include "controls/sMouseEvent.h"
#include <algorithm>

// Return color index from pixel (x, y) in surface
static Uint8 getPixelColorIndexFromSurface(SDL_Surface *surface, int x, int y)
{
    if (surface == nullptr) {
        std::cerr << "Error : nullptr surface" << std::endl;
        return 0;
    }

    if (surface->format != SDL_PIXELFORMAT_INDEX8) {
        std::cerr << "Error : no indexed 8 bits surface (format actuel : "
                  << SDL_GetPixelFormatName(surface->format) << ")." << std::endl;
        return 0;
    }

    if (x < 0 || x >= surface->w || y < 0 || y >= surface->h) {
        //std::cerr << "Error : out of range pixel (" << x << ", " << y << ") in (" << surface->w << ", " << surface->h << ")." << std::endl;
        return 0;
    }
    Uint8 *pixelData = static_cast<Uint8 *>(surface->pixels);
    Uint8 colorIndex = pixelData[y * (surface->pitch) + x];
    return colorIndex;
}

cSelectYourNextConquestState::cSelectYourNextConquestState(sGameServices* services, ScenarioLoader* scenarioLoader, s_DataCampaign* dataCompaign) :
    cGameState(services),
    m_settings(services->settings),
    m_scenarioFlow(services->scenarioFlow),
    m_audioContext(m_ctx->getAudioContext()),
    m_stateTransitions(services->stateTransitions),
    m_mentatFlow(services->mentatFlow),
    m_missionFlow(services->missionFlow),
    m_textDrawer(m_ctx->getTextContext()->getBeneTextDrawer()),
    m_objects(services->objects),
    m_dataCampaign(dataCompaign),
    m_gfxworld(m_ctx->getGraphicsContext()->gfxworld.get()),
    m_gfxinter(m_ctx->getGraphicsContext()->gfxinter.get()),
    m_scenarioLoader(scenarioLoader)
{
    d2tm_assert(m_settings != nullptr);
    d2tm_assert(m_scenarioFlow != nullptr);
    d2tm_assert(m_audioContext != nullptr);
    d2tm_assert(m_stateTransitions != nullptr);
    d2tm_assert(m_mentatFlow != nullptr);
    d2tm_assert(m_missionFlow != nullptr);
    d2tm_assert(m_textDrawer != nullptr);
    d2tm_assert(m_dataCampaign != nullptr);
    d2tm_assert(m_gfxworld != nullptr);
    d2tm_assert(m_gfxinter != nullptr);
    d2tm_assert(m_scenarioLoader != nullptr);
    state = eRegionState::REGSTATE_INIT;
    regionSceneState = eRegionSceneState::SCENE_INIT;
    m_mouse = services->mouse;
    d2tm_assert(m_mouse != nullptr);

    m_drawManager = services->drawManager;
	d2tm_assert(m_drawManager != nullptr);
    iRegionSceneAlpha = 0;  // alpha for scene in introduction state

    std::fill(std::begin(iRegionConquer), std::end(iRegionConquer), -1);
    std::fill(std::begin(iRegionHouse), std::end(iRegionHouse), houseID::INVALID);
    for (auto &text : cRegionText) {
        text.clear();
    }

    calculateOffset();

    regionClickMapBmp = nullptr;

    regionMouseIsHoveringOver = -1;
    isFinishedConqueringRegions = true;

    int length = m_textDrawer->getTextLength("Mission select");
    const cRectangle &toMissionSelectRect = m_textDrawer->getAsRectangle(m_settings->getScreenW() - length,
                                            m_settings->getScreenH() - m_textDrawer->getFontHeight(),
                                            "Mission select");
    m_guiBtnToMissionSelect = GuiButtonBuilder()
            .withRect(toMissionSelectRect)        
            .withLabel("Mission select")
            .withKind(GuiRenderKind::TRANSPARENT_WITHOUT_BORDER)
            .withTextDrawer(m_textDrawer)
            .withRenderer(m_sdlDrawer)
            .withTheme(cGuiThemeBuilder().light().build())
            .onClick([this]() {
                m_stateTransitions->setNextState(eGameState::MISSIONSELECT);})
            .build();

    m_surfWorldDuneClick = m_gfxworld->getSurfaceID("WORLD_DUNE_CLICK");
    m_texBmpNextconq = m_gfxworld->getTextureID("BMP_NEXTCONQ");
    m_texBmpNcatr = m_gfxworld->getTextureID("BMP_NCATR");
    m_texBmpNcord = m_gfxworld->getTextureID("BMP_NCORD");
    m_texBmpNchar = m_gfxworld->getTextureID("BMP_NCHAR");
    m_texBmpGameDune = m_gfxinter->getTextureID("BMP_GAME_DUNE");
    m_texWorldDune = m_gfxworld->getTextureID("WORLD_DUNE");
    m_texWorldDuneRegions = m_gfxworld->getTextureID("WORLD_DUNE_REGIONS");
}

void cSelectYourNextConquestState::calculateOffset()
{
    offsetX = (m_settings->getScreenW() - 640) / 2;
    offsetY = (m_settings->getScreenH() - 480) / 2; // same goes for offsetY (but then for 480 height).
}

cSelectYourNextConquestState::~cSelectYourNextConquestState()
{
    // Smart pointers handle cleanup
}

void cSelectYourNextConquestState::thinkFast()
{

    // First time INIT
    if (state == eRegionState::REGSTATE_INIT) {
        // temp bitmap to read from
        regionClickMapBmp = m_gfxworld->getSurface(m_surfWorldDuneClick); // 8 bit bitmap
        // NOTE: No need to use Offset here, as it is on a tempreg and we pretend our mouse is on that BMP as well
        // we substract the offset from mouse coordinates to compensate
        state = fastForward ? eRegionState::REGSTATE_CONQUER_REGIONS : eRegionState::REGSTATE_INTRODUCTION;
        return;
    }

    if (state == eRegionState::REGSTATE_INTRODUCTION) {
        if (iRegionSceneAlpha < 255) {
            iRegionSceneAlpha += 1;
        }

        if (iRegionSceneAlpha > 255) {
            iRegionSceneAlpha = 255;
        }

        houseID iHouse = m_objects->getPlayer(0)->getHouse();
        int iMission = m_dataCampaign->mission;

        bool hasMessage = m_drawManager->hasMessage();

        if (regionSceneState == SCENE_INIT) {
            regionSetupNextMission(iMission, iHouse);
            m_drawManager->setMessage("3 Houses have come to Dune.");
            transitionToNextRegionSceneState(SCENE_THREE_HOUSES_COME_FOR_DUNE);
        }
        else if (regionSceneState == SCENE_THREE_HOUSES_COME_FOR_DUNE) {
            if (!hasMessage && iRegionSceneAlpha >= 255) {
                m_drawManager->setMessage("To take control of the land.");
                transitionToNextRegionSceneState(SCENE_TO_TAKE_CONTROL_OF_THE_LAND);
            }
        }
        else if (regionSceneState == SCENE_TO_TAKE_CONTROL_OF_THE_LAND) {
            if (!hasMessage && iRegionSceneAlpha >= 255) {
                m_drawManager->setMessage("That has become divided.");
                transitionToNextRegionSceneState(SCENE_THAT_HAS_BECOME_DIVIDED);
            }
        }
        else if (regionSceneState == SCENE_THAT_HAS_BECOME_DIVIDED) {
            if (iRegionSceneAlpha >= 255) {
                transitionToNextRegionSceneState(SCENE_SELECT_YOUR_NEXT_CONQUEST);
                conquerRegions(); // this will change the message bar and state
            }
        }
    }

    if (state == eRegionState::REGSTATE_CONQUER_REGIONS || state == eRegionState::REGSTATE_INTRODUCTION) {
        for (int i = 0; i < 27; i++) {
            cRegion &regionPiece = world[i];

            if (regionPiece.iHouse == houseID::INVALID) continue; // skip pieces that do not belong to any house

            if (regionPiece.iAlpha < 255) {
                regionPiece.iAlpha += 3;

                // speed up when holding mouse button
                if (m_mouse->isLeftButtonPressed()) {
                    regionPiece.iAlpha += 3;
                }
            }
        }

        isFinishedConqueringRegions = true;

        for (int i = 0; i < MAX_REGIONS; i++) {
            if (iRegionConquer[i] < 0) continue;
            houseID houseThatConquersTheRegion = iRegionHouse[i];
            if (houseThatConquersTheRegion == houseID::INVALID) continue;

            int iRegNr = iRegionConquer[i];

            cRegion &region = world[iRegNr];

            // when the region is NOT this house, turn it into this house
            if (region.iHouse != houseThatConquersTheRegion) {
                const std::string &regionTextString = cRegionText[i];
                bool isRegionTextGiven = !regionTextString.empty();
                bool isRegionTextEmpty = regionTextString.empty();

                if ((isRegionTextGiven && !m_drawManager->hasMessage()) || isRegionTextEmpty) {
                    // set this up
                    region.iHouse = houseThatConquersTheRegion;
                    region.iAlpha = 1; // this makes it > 0 and thus it will become opaque over time (see THINK function)

                    if (isRegionTextGiven) {
                        m_drawManager->setMessage(regionTextString);
                    }
                    isFinishedConqueringRegions = false;
                    break;
                }
                else {
                    isFinishedConqueringRegions = false;
                    break;

                }
            }
            else {
                // house = the same
                if (region.iAlpha >= 255) {
                    // remove this from the 'regionToConquer' index
                    iRegionConquer[i] = -1;
                    houseThatConquersTheRegion = houseID::INVALID; //
                    isFinishedConqueringRegions = false;

                    break;
                }
                else if (region.iAlpha < 255) {
                    isFinishedConqueringRegions = false;
                    break; // not done yet, so wait before we do another region!
                }
            }
        }

        if (isFinishedConqueringRegions) {
            state = REGSTATE_SELECT_NEXT_CONQUEST;
        }
    }

    // select your next conquest... always draw them in the human playing house color
    if (state == REGSTATE_SELECT_NEXT_CONQUEST) {
        if (selectNextConquestAlpha < 255) {
            selectNextConquestAlpha += 1;
        }
        else {
            selectNextConquestAlpha = 1;
        }

        for (int i = 0; i < 27; i++) {
            cRegion &regionPiece = world[i];

            if (!regionPiece.bSelectable) continue; // only animate selectable pieces

            regionPiece.iAlpha = selectNextConquestAlpha;
        }
    }

}

void cSelectYourNextConquestState::draw() const
{
    m_mouse->setTile(eMouseTile::NORMAL); // global state of mouse
    // STEPS:
    // 1. Show current conquered regions
    // 2. Show next progress + story (in message bar)
    // 3. Click next region
    // 4. Set up region and go to eGameState::BRIEFING, which will do the rest...-> fade out

    houseID iHouse = m_objects->getPlayer(0)->getHouse();
    if (state == eRegionState::REGSTATE_INTRODUCTION) {
        drawStateIntroduction();
    }
    else if (state == eRegionState::REGSTATE_CONQUER_REGIONS) {
        drawStateConquerRegions();
    }
    else if (state == eRegionState::REGSTATE_SELECT_NEXT_CONQUEST) {
        drawStateSelectYourNextConquest();
    }
    else if (state == eRegionState::REGSTATE_FADEOUT) {
        drawStateConquerRegions();
    }


    // Draw this last
    m_sdlDrawer->renderSprite(m_gfxworld->getTexture(m_texBmpNextconq), offsetX, offsetY); // title "Select your next Conquest"
    drawLogoInFourCorners(iHouse);
    m_drawManager->drawMessageBar();

    m_guiBtnToMissionSelect->draw();

    m_drawManager->drawMouse();
}

void cSelectYourNextConquestState::drawLogoInFourCorners(houseID iHouse) const
{
    TextureID iLogo = TextureID::invalid;

    // Draw your logo
    if (iHouse == houseID::ATREIDES)
        iLogo = m_texBmpNcatr;

    if (iHouse == houseID::ORDOS)
        iLogo = m_texBmpNcord;

    if (iHouse == houseID::HARKONNEN)
        iLogo = m_texBmpNchar;

    if (iHouse == houseID::SARDAUKAR)
        iLogo = m_texBmpNchar;

        // Draw 4 times the logo (in each corner)
    if (iLogo != TextureID::invalid) {
        m_sdlDrawer->renderSprite(m_gfxworld->getTexture(iLogo), offsetX, offsetY);
        m_sdlDrawer->renderSprite(m_gfxworld->getTexture(iLogo), offsetX + (640) - 64, offsetY);
        m_sdlDrawer->renderSprite(m_gfxworld->getTexture(iLogo), offsetX, offsetY + (480) - 64);
        m_sdlDrawer->renderSprite(m_gfxworld->getTexture(iLogo), offsetX + (640) - 64, offsetY + (480) - 64);
    }
}

void cSelectYourNextConquestState::drawStateIntroduction() const
{
    if (regionSceneState == SCENE_THREE_HOUSES_COME_FOR_DUNE) {
        // draw dune planet (being faded in)
        m_sdlDrawer->renderSprite(m_gfxinter->getTexture(m_texBmpGameDune),offsetX, offsetY + 12,iRegionSceneAlpha);
    }
    else if (regionSceneState == SCENE_TO_TAKE_CONTROL_OF_THE_LAND) {
        m_sdlDrawer->renderSprite(m_gfxinter->getTexture(m_texBmpGameDune), offsetX, offsetY + 12); // dune is opaque
        m_sdlDrawer->renderSprite(m_gfxworld->getTexture(m_texWorldDune), offsetX + 16, offsetY + 73, iRegionSceneAlpha);
    }
    else if (regionSceneState == SCENE_THAT_HAS_BECOME_DIVIDED) {
        // now the world map is opaque
        m_sdlDrawer->renderSprite(m_gfxworld->getTexture(m_texWorldDune), offsetX + 16, offsetY + 73);
        m_sdlDrawer->renderSprite(m_gfxworld->getTexture(m_texWorldDuneRegions), offsetX + 16, offsetY + 73,iRegionSceneAlpha);
    }
    else if (regionSceneState == SCENE_SELECT_YOUR_NEXT_CONQUEST) {
        m_sdlDrawer->renderSprite(m_gfxworld->getTexture(m_texWorldDuneRegions), offsetX + 16, offsetY + 73);
    }
}

void cSelectYourNextConquestState::drawStateConquerRegions() const   // draw dune first
{
    m_sdlDrawer->renderSprite(m_gfxworld->getTexture(m_texWorldDune), offsetX + 16, offsetY + 73);
    m_sdlDrawer->renderSprite(m_gfxworld->getTexture(m_texWorldDuneRegions), offsetX + 16, offsetY + 73);

    // draw here stuff
    for (int i = 0; i < 27; i++) {
        regionDraw(world[i]);
    }

    // Animate here (so add regions that are conquered)
    if (isFinishedConqueringRegions && !m_drawManager->hasMessage()) {
        m_drawManager->setMessage("Select your next region.", true);
    }
}

void cSelectYourNextConquestState::drawStateSelectYourNextConquest() const
{
    m_sdlDrawer->renderSprite(m_gfxworld->getTexture(m_texWorldDune), offsetX + 16, offsetY + 73);
    m_sdlDrawer->renderSprite(m_gfxworld->getTexture(m_texWorldDuneRegions), offsetX + 16, offsetY + 73);

    cRegion *pRegion = getRegionMouseIsOver();
    if (pRegion && pRegion->bSelectable) {
        pRegion->iAlpha = 256;
        m_mouse->setTile(eMouseTile::ATTACK);
    }

    // draw here stuff
    for (int i = 0; i < 27; i++) {
        regionDraw(world[i]);
    }

    // Animate here (so add regions that are conquered)
    if (isFinishedConqueringRegions && !m_drawManager->hasMessage()) {
        m_drawManager->setMessage("Select your next region.", true);
    }
}

void cSelectYourNextConquestState::loadScenarioAndTransitionToNextState(int iMission)
{
    // Calculate mission from region:
    // region 1 = mission 1
    // region 2, 3, 4 = mission 2
    // region 5, 6, 7 = mission 3
    // region 8, 9, 10 = mission 4
    // region 11,12,13 = mission 5
    // region 14,15,16 = mission 6
    // region 17,18,19 = mission 7
    // region 20,21    = mission 8
    // region 22 = mission 9

    // calculate region stuff, and add it up
    int iNewReg = 0;
    if (iMission == 0) iNewReg = 1;
    if (iMission == 1) iNewReg = 2;
    if (iMission == 2) iNewReg = 5;
    if (iMission == 3) iNewReg = 8;
    if (iMission == 4) iNewReg = 11;
    if (iMission == 5) iNewReg = 14;
    if (iMission == 6) iNewReg = 17;
    if (iMission == 7) iNewReg = 20;
    if (iMission == 8) iNewReg = 22;

    // selected....
    int iReg = 0;
    for (int ir = 0; ir < MAX_REGIONS; ir++) {
        if (world[ir].bSelectable) {
            if (ir != regionMouseIsHoveringOver) {
                iReg++;
            }
            else {
                break;
            }
        }
    }

    iNewReg += iReg;

    m_missionFlow->init();
    m_stateTransitions->setNextState(eGameState::BRIEFING);
    m_dataCampaign->region = iNewReg;
    m_dataCampaign->zooMap = false;
    m_dataCampaign->mission++;                        // FINALLY ADD MISSION NUMBER...

    // set up drawStateMentat
    m_mentatFlow->prepareForPlayer();

    // load map
    m_scenarioFlow->loadScenario();

    m_audioContext->playMusicByType(eMusicType::BRIEFING, false, false, m_objects->getPlayer(HUMAN)->getHouse());

    state = REGSTATE_FADEOUT;
    m_stateTransitions->fadeOut();
}

cRegion *cSelectYourNextConquestState::getRegionMouseIsOver() const
{
    if (regionMouseIsHoveringOver < 0) {
        return nullptr;
    }
    return &world[regionMouseIsHoveringOver];
}

void cSelectYourNextConquestState::regionSetupLostMission()
{
    m_drawManager->regionInit(offsetX, offsetY);

    selectNextConquestAlpha = 1;

    // prepare players, so we know house index == player index (for colorizing region pieces)
    for (int i = 1; i < std::to_underlying(houseID::FREMEN); i++) {
        m_objects->getPlayer(i)->init(i, nullptr);
        m_objects->getPlayer(i)->setHouse(toHouseID(i));
    }

    return;
}

void cSelectYourNextConquestState::regionSetupNextMission(int iMission, houseID iHouse)
{
    // The first mission, nothing is 'ready', as the pieces gets placed and taken by the houses.
    // Later, after mission 2, the pieces are already taken. That's what this function takes care off
    // making sure everything is 'there' to go on with. Hard-coded stuff.
    m_drawManager->regionInit(offsetX, offsetY);

    // make world pieces not selectable
    for (int i = 0; i < MAX_REGIONS; i++) {
        world[i].bSelectable = false;
    }

    // clear conquer stuff
    std::fill(std::begin(iRegionConquer), std::end(iRegionConquer), -1);
    std::fill(std::begin(iRegionHouse), std::end(iRegionHouse), houseID::INVALID);
    for (auto &text : cRegionText) {
        text.clear();
    }

    // Per mission assign:
    // Every house has a different campaign, so...
    m_scenarioLoader->loadRegionfile(world, iHouse, iMission, this);

    selectNextConquestAlpha = 1;

    // prepare players, so we know house index == player index (for colorizing region pieces)
    for (int i = 1; i < std::to_underlying(houseID::FREMEN); i++) {
        m_objects->getPlayer(i)->init(i, nullptr);
        m_objects->getPlayer(i)->setHouse(toHouseID(i));
    }

    return;
}

void cSelectYourNextConquestState::regionDraw(cRegion &regionPiece) const
{
    if (regionPiece.iAlpha <= 0) {
        // no alpha, no use in drawing
        return;
    }

    // HACK HACK - Using a temp player variable, we do a trick to calculate the proper palette for this
    // highly not efficient.... but will do for now
    if (regionPiece.iHouse != houseID::INVALID) {
        // single player campaign has house ID == player ID, so we can do this hack and assume player with iHouse
        // is the player we want to get the correct house collor for this piece...
        cPlayer* temp = m_objects->getPlayer(std::to_underlying(regionPiece.iHouse));
        // select_palette(temp.pal);
        if (regionPiece.iHouse!=regionPiece.oldHouse) {
            regionPiece.bmpColor = createPlayerTextureFromIndexedSurfaceWithPalette(m_ctx->getSDLDrawer(), temp, regionPiece.bmp, TransparentColorIndex);
            regionPiece.oldHouse=regionPiece.iHouse;
        }
        drawRegion(regionPiece);
    } // House > -1

    // select your next conquest... always draw them in the human playing house color
    if (regionPiece.bSelectable && state == eRegionState::REGSTATE_SELECT_NEXT_CONQUEST) {
        houseID iHouse = m_objects->getPlayer(HUMAN)->getHouse();
        cPlayer* temp = m_objects->getPlayer(std::to_underlying(iHouse));
        if (regionPiece.iHouse!=regionPiece.oldHouse) {
            regionPiece.bmpColor = createPlayerTextureFromIndexedSurfaceWithPalette(m_ctx->getSDLDrawer(), temp, regionPiece.bmp, TransparentColorIndex);
        }
        drawRegion(regionPiece);
    }

}

void cSelectYourNextConquestState::drawRegion(cRegion &regionPiece) const
{
    if (regionPiece.bmpColor ==nullptr) {
        return;
    }
    int regionX = offsetX + regionPiece.x;
    int regionY = offsetY + regionPiece.y;

    if (regionPiece.iAlpha >= 255) {
        m_sdlDrawer->renderSprite(regionPiece.bmpColor, regionX, regionY);
    }
    else {
        m_sdlDrawer->renderSprite(regionPiece.bmpColor, regionX, regionY,regionPiece.iAlpha);
    }
}
// End of function

int cSelectYourNextConquestState::regionOver(int mouseX, int mouseY)
{
    // when mouse is not even on the map, return -1
    cRectangle mapRect(offsetX + 16, offsetY + 72, 608, 241);
    if (!mapRect.isPointWithin(mouseX, mouseY)) return -1;

    // from here, we are on a region
    int wCalc = round((mouseX-offsetX-16)*608.0/regionClickMapBmp->w);
    int hCalc = round((mouseY-offsetY-73)*240.0/regionClickMapBmp->h);
    int c = getPixelColorIndexFromSurface(regionClickMapBmp, wCalc, hCalc);
    m_drawManager->setMessage(std::format("region {}",c-1));
    return c - 1;
}

void cSelectYourNextConquestState::regionNew(int x, int y, int iAlpha, houseID iHouse, TextureID iTile)
{
    int iNew = -1;

    for (int i = 0; i < MAX_REGIONS; i++) {
        if (world[i].x < 0 || world[i].y < 0) {
            iNew = i;
            break;
        }
    }

    // invalid index
    if (iNew < 0)
        return;

    cRegion &region = world[iNew];
    region.x = x;
    region.y = y;
    region.iAlpha = iAlpha;
    region.iHouse = iHouse;
    region.iTile = iTile;
    region.bmp = m_gfxworld->getSurface(toSurfaceID(iTile));
}

void cSelectYourNextConquestState::installWorld()
{
    // create regions
    for (int i = 0; i < MAX_REGIONS; i++) {
        world[i].bSelectable = false;
        world[i].iAlpha = 0;
        world[i].iHouse = houseID::INVALID;
        world[i].oldHouse.reset(); // never equal to iHouse (for cache)
        world[i].iTile = TextureID::invalid;
        world[i].x = -1;
        world[i].y = -1;
        world[i].bmp = nullptr;
    }

    // Now create the regions (x,y wise)

    // FIRST ROW (EASY, SAME Y AXIS)
    regionNew(16, 73, 1, houseID::INVALID, m_gfxworld->getTextureID("PIECE_DUNE_001"));
    regionNew(126, 73, 1, houseID::INVALID, m_gfxworld->getTextureID("PIECE_DUNE_002"));
    regionNew(210, 73, 1, houseID::INVALID, m_gfxworld->getTextureID("PIECE_DUNE_003"));
    regionNew(306, 73, 1, houseID::INVALID, m_gfxworld->getTextureID("PIECE_DUNE_004"));
    regionNew(438, 73, 1, houseID::INVALID, m_gfxworld->getTextureID("PIECE_DUNE_005"));
    regionNew(510, 73, 1, houseID::INVALID, m_gfxworld->getTextureID("PIECE_DUNE_006"));

    // SECOND ROW, HARDER FROM NOW ON (DIFFERENT Y AXIS ALL THE TIME)
    regionNew(16, 91, 1, houseID::INVALID, m_gfxworld->getTextureID("PIECE_DUNE_007"));
    regionNew(158, 149, 1, houseID::INVALID, m_gfxworld->getTextureID("PIECE_DUNE_008"));
    regionNew(282, 135, 1, houseID::INVALID, m_gfxworld->getTextureID("PIECE_DUNE_009"));
    regionNew(362, 105, 1, houseID::INVALID, m_gfxworld->getTextureID("PIECE_DUNE_010"));
    regionNew(456, 117, 1, houseID::INVALID, m_gfxworld->getTextureID("PIECE_DUNE_011"));
    regionNew(544, 105, 1, houseID::INVALID, m_gfxworld->getTextureID("PIECE_DUNE_012"));

    // THIRD ROW
    regionNew(16, 155, 1, houseID::INVALID, m_gfxworld->getTextureID("PIECE_DUNE_013"));
    regionNew(58, 165, 1, houseID::INVALID, m_gfxworld->getTextureID("PIECE_DUNE_014"));
    regionNew(190, 213, 1, houseID::INVALID, m_gfxworld->getTextureID("PIECE_DUNE_015"));
    regionNew(312, 163, 1, houseID::INVALID, m_gfxworld->getTextureID("PIECE_DUNE_016"));
    regionNew(388, 163, 1, houseID::INVALID, m_gfxworld->getTextureID("PIECE_DUNE_017"));
    regionNew(502, 167, 1, houseID::INVALID, m_gfxworld->getTextureID("PIECE_DUNE_018"));
    regionNew(576, 167, 1, houseID::INVALID, m_gfxworld->getTextureID("PIECE_DUNE_019"));

    // FOURTH ROW
    regionNew(16, 237, 1, houseID::INVALID, m_gfxworld->getTextureID("PIECE_DUNE_020"));
    regionNew(62, 255, 1, houseID::INVALID, m_gfxworld->getTextureID("PIECE_DUNE_021"));
    regionNew(134, 245, 1, houseID::INVALID, m_gfxworld->getTextureID("PIECE_DUNE_022"));
    regionNew(282, 257, 1, houseID::INVALID, m_gfxworld->getTextureID("PIECE_DUNE_023"));
    regionNew(360, 253, 1, houseID::INVALID, m_gfxworld->getTextureID("PIECE_DUNE_024"));
    regionNew(406, 213, 1, houseID::INVALID, m_gfxworld->getTextureID("PIECE_DUNE_025"));
    regionNew(448, 269, 1, houseID::INVALID, m_gfxworld->getTextureID("PIECE_DUNE_026"));
    regionNew(514, 227, 1, houseID::INVALID, m_gfxworld->getTextureID("PIECE_DUNE_027"));
}

eGameStateType cSelectYourNextConquestState::getType()
{
    return GAMESTATE_SELECT_YOUR_NEXT_CONQUEST;
}

void cSelectYourNextConquestState::conquerRegions()
{
    fastForward = false;
    state = REGSTATE_CONQUER_REGIONS;
}

void cSelectYourNextConquestState::transitionToNextRegionSceneState(eRegionSceneState newSceneState)
{
    regionSceneState = newSceneState;
    iRegionSceneAlpha = 0;
}

void cSelectYourNextConquestState::onNotifyMouseEvent(const s_MouseEvent &event)
{
    switch (event.eventType) {
        case MOUSE_MOVED_TO:
            onMouseMove(event);
            break;
        case MOUSE_LEFT_BUTTON_CLICKED:
            if (onMouseLeftButtonClicked(event)) {
                return;
            }
            break;
        default:
            break;
    }
    // WARNING: m_guiBtnToMissionSelect can trigger fast-forward. That will destroy this state object,
    // so it will crash if you do anything beyond here with this object!!
    m_guiBtnToMissionSelect->onNotifyMouseEvent(event);
}

void cSelectYourNextConquestState::onMouseMove(const s_MouseEvent &event)
{
    // no interaction unless we select next conquest
    if (state != eRegionState::REGSTATE_SELECT_NEXT_CONQUEST) return;

    this->regionMouseIsHoveringOver = regionOver(event.coords.x, event.coords.y);

    cRegion *region = getRegionMouseIsOver();
    if (region && region->bSelectable) {
        region->iAlpha = 255;
        m_mouse->setTile(eMouseTile::ATTACK);
    }
}

bool cSelectYourNextConquestState::onMouseLeftButtonClicked(const s_MouseEvent &)
{
    // no interaction unless we select next conquest
    if (state != eRegionState::REGSTATE_SELECT_NEXT_CONQUEST) return false;

    cRegion *pRegion = getRegionMouseIsOver();
    if (pRegion && pRegion->bSelectable) {
        loadScenarioAndTransitionToNextState(m_dataCampaign->mission);
        return true;
    }
    return false;
}

void cSelectYourNextConquestState::onNotifyKeyboardEvent(const cKeyboardEvent &event)
{
    if (event.isType(eKeyEventType::PRESSED)) {
        if (event.isAction(eKeyAction::MENU_BACK)) {
            m_stateTransitions->setNextState(eGameState::OPTIONS);
        }
    }
}

void cSelectYourNextConquestState::fastForwardUntilMission(int missionNr, houseID house)
{
    fastForward = true;
    for (int m = 1; m < missionNr; m++) {
        regionSetupNextMission(m, house);

        for (int i = 0; i < MAX_REGIONS; i++) {
            if (iRegionConquer[i] < 0) continue;
            houseID houseThatConquersTheRegion = iRegionHouse[i];
            if (houseThatConquersTheRegion == houseID::INVALID) continue;

            int iRegNr = iRegionConquer[i];

            cRegion &region = world[iRegNr];

            region.iAlpha = 255;
            region.iHouse = houseThatConquersTheRegion;

            iRegionConquer[i] = -1;
        }
    }
}
