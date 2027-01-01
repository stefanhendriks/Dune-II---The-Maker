/**
 * @file cChooseHouseState.cpp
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

#include "include/definitions.h"
#include "gameobjects/players/HouseID.hpp"
#include "gamestates/cChooseHouseState.h"
#include "game/cGameSettings.h"
#include "controls/eKeyAction.h"
#include "drawers/SDLDrawer.hpp"
#include "utils/Graphics.hpp"
#include "include/Texture.hpp"
#include "context/GameContext.hpp"
#include "context/GraphicsContext.hpp"
#include "drawers/cTextDrawer.h"
#include "game/GameStateTransition.hpp"
#include "game/MentatFlow.hpp"
#include "controls/cMouse.h"
#include "include/cAssert.h"
#include "context/TextContext.hpp"
#include "include/sGameServices.h"
#include "include/eGameState.h"
#include "controls/cKeyboardEvent.h"
#include "controls/sMouseEvent.h"

cChooseHouseState::cChooseHouseState(sGameServices* services) :
    cGameState(services),
    m_textDrawer(m_ctx->getTextContext()->getBeneTextDrawer()),
    m_gfxinter(m_ctx->getGraphicsContext()->gfxinter.get()),
    m_stateTransitions(services->stateTransitions),
    m_mentatFlow(services->mentatFlow),
    m_mouse(services->mouse),
    m_settings(services->settings)
{
    d2tm_assert(m_textDrawer != nullptr);
    d2tm_assert(m_gfxinter != nullptr);
    d2tm_assert(m_stateTransitions != nullptr);
    d2tm_assert(m_mentatFlow != nullptr);
    d2tm_assert(m_mouse != nullptr);
    auto settings =services->settings;
    d2tm_assert(settings != nullptr);

    backButtonRect = m_textDrawer->getAsRectangle(0, settings->getScreenH() - m_textDrawer->getFontHeight(), " Back");
    const TextureID texBmpGameDune = m_gfxinter->getTextureID("BMP_GAME_DUNE");
    const TextureID texBmpSelectYourHouse = m_gfxinter->getTextureID("BMP_SELECT_YOUR_HOUSE");
    const TextureID texBmpSelectHouseAtreides = m_gfxinter->getTextureID("BMP_SELECT_HOUSE_ATREIDES");
    const TextureID texBmpSelectHouseOrdos = m_gfxinter->getTextureID("BMP_SELECT_HOUSE_ORDOS");
    const TextureID texBmpSelectHouseHarkonnen = m_gfxinter->getTextureID("BMP_SELECT_HOUSE_HARKONNEN");
    const TextureID texBmpSelectHouseSardaukar = m_gfxinter->getTextureID("BMP_SELECT_HOUSE_SARDAUKAR");
    bmp_Dune = m_gfxinter->getTexture(texBmpGameDune);

    int duneAtTheRight = settings->getScreenW() - bmp_Dune->w;
    int duneAlmostAtBottom = settings->getScreenH() - (bmp_Dune->h * 0.90);
    coords_Dune = cPoint(duneAtTheRight, duneAlmostAtBottom);

    bmp_SelectYourHouseTitle = m_gfxinter->getTexture(texBmpSelectYourHouse);

    selectYourHouseXCentered = (settings->getScreenW() / 2) - bmp_SelectYourHouseTitle->w / 2;
    coords_SelectYourHouseTitle = cPoint(selectYourHouseXCentered, 0);

    bmp_HouseAtreides = m_gfxinter->getTexture(texBmpSelectHouseAtreides);
    bmp_HouseOrdos = m_gfxinter->getTexture(texBmpSelectHouseOrdos);
    bmp_HouseHarkonnen = m_gfxinter->getTexture(texBmpSelectHouseHarkonnen);
    bmp_HouseSardaukar = m_gfxinter->getTexture(texBmpSelectHouseSardaukar);

    int selectYourHouseY = settings->getScreenH() * 0.25f;

    int columnWidth = settings->getScreenW() / 9; // empty, atr, empty, har, empty, ord, empty, sar, empty (9 columns)

    int offset = (columnWidth / 2) - (bmp_HouseAtreides->w / 2);

    houseAtreides = cRectangle((columnWidth * 1) + offset, selectYourHouseY, 90, 98);
    houseOrdos = cRectangle((columnWidth * 3) + offset, selectYourHouseY, 90, 98);
    houseHarkonnen = cRectangle((columnWidth * 5) + offset, selectYourHouseY, 90, 98);
    houseSardaukar = cRectangle((columnWidth * 7) + offset, selectYourHouseY, 90, 98);

    // on the small blue star left of the planet, at (789, 526) on a 1367x795 screen
    const int starSize = 32;
    zooMapStar = cRectangle((m_settings->getScreenW() * 789 / 1367) - starSize / 2,
                            (m_settings->getScreenH() * 526 / 795) - starSize / 2, starSize, starSize);

    hoversOverBackButton = false;

}

cChooseHouseState::~cChooseHouseState()
{
    // not owner of these
    bmp_Dune = nullptr;
    bmp_SelectYourHouseTitle = nullptr;
    bmp_HouseAtreides = nullptr;
    bmp_HouseOrdos = nullptr;
    bmp_HouseHarkonnen = nullptr;
    bmp_HouseSardaukar = nullptr;
}

void cChooseHouseState::thinkFast()
{
}

void cChooseHouseState::draw() const
{
    // Render the planet Dune a bit downward
    m_sdlDrawer->renderSprite(bmp_Dune, coords_Dune.x, coords_Dune.y);

    // HOUSES
    m_sdlDrawer->renderSprite(bmp_SelectYourHouseTitle, coords_SelectYourHouseTitle.x, coords_SelectYourHouseTitle.y);

    m_sdlDrawer->renderSprite(bmp_HouseAtreides, houseAtreides.getX(), houseAtreides.getY());
    m_sdlDrawer->renderSprite(bmp_HouseOrdos, houseOrdos.getX(), houseOrdos.getY());
    m_sdlDrawer->renderSprite(bmp_HouseHarkonnen, houseHarkonnen.getX(),houseOrdos.getY());
    m_sdlDrawer->renderSprite(bmp_HouseSardaukar, houseSardaukar.getX(), houseSardaukar.getY());

    // BACK (bottom right
    // TODO: Use actual cGuiButton
    Color color = hoversOverBackButton ? Color{255, 0, 0,255} : Color{255, 255, 255,255};
    m_textDrawer->drawText(backButtonRect.getX(), backButtonRect.getY(), color, " Back");

    // MOUSE
    m_mouse->draw();
}

eGameStateType cChooseHouseState::getType()
{
    return GAMESTATE_SELECT_YOUR_NEXT_CONQUEST;
}

void cChooseHouseState::onNotifyMouseEvent(const s_MouseEvent &event)
{
    switch (event.eventType) {
        case MOUSE_LEFT_BUTTON_CLICKED:
            onMouseLeftButtonClicked(event);
            break;
        case MOUSE_MOVED_TO:
            onMouseMoved(event);
            break;
        default:
            break;
    }
}

void cChooseHouseState::onMouseLeftButtonClicked(const s_MouseEvent &event) const
{

    if (event.coords.isWithinRectangle(&houseAtreides)) {
        m_mentatFlow->prepareToTellAboutHouse(houseID::ATREIDES);
    }
    else if (event.coords.isWithinRectangle(&houseOrdos)) {
        m_mentatFlow->prepareToTellAboutHouse(houseID::ORDOS);
    }
    else if (event.coords.isWithinRectangle(&houseHarkonnen)) {
        m_mentatFlow->prepareToTellAboutHouse(houseID::HARKONNEN);
    }
    else if (event.coords.isWithinRectangle(&houseSardaukar)) {
        m_mentatFlow->prepareToTellAboutHouse(houseID::SARDAUKAR);
    }
    else if (m_settings->isDebugMode() && event.coords.isWithinRectangle(&zooMapStar)) {
        m_mentatFlow->startZooMap();
    }
    else if (event.coords.isWithinRectangle(&backButtonRect)) {
        m_stateTransitions->setNextStateWithFade(eGameState::MENU);
    }
}

void cChooseHouseState::onMouseMoved(const s_MouseEvent &event)
{
    hoversOverBackButton = event.coords.isWithinRectangle(&backButtonRect);
}

void cChooseHouseState::onNotifyKeyboardEvent(const cKeyboardEvent &event)
{
    if (event.isType(eKeyEventType::PRESSED)) {
        if (event.isAction(eKeyAction::MENU_BACK)) {
            m_stateTransitions->setNextStateWithFade(eGameState::MENU);
        }
    }
}
