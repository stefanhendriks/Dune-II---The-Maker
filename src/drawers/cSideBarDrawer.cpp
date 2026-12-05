/**
 * @file cSideBarDrawer.cpp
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

#include "cSideBarDrawer.h"
#include "gameobjects/players/HouseID.hpp"
#include "gameobjects/structures/StructureID.hpp"
#include "include/sGameServices.h"
#include "drawers/SDLDrawer.hpp"
#include "drawers/cOrderDrawer.h"
#include "managers/cDrawManager.h"
#include "drawers/IconSlotPanel.hpp"
#include "gameobjects/players/cPlayer.h"
#include "utils/Graphics.hpp"
#include "utils/texture_utils.h"
#include "context/GameContext.hpp"
#include "context/GraphicsContext.hpp"
#include "context/cInfoContext.h"
#include "context/cGameObjectContext.h"
#include "gameobjects/units/cUnits.h"
#include "controls/cMouse.h"
#include "controls/cGameControlsContext.h"
#include <SDL3/SDL.h>
#include <algorithm>
#include <array>
#include "include/cAssert.h"
#include "game/cGameSettings.h"
#include "include/Texture.hpp"

cSideBarDrawer::cSideBarDrawer(GameContext *ctx, cPlayer *player, sGameServices *services) :
    m_player(player),
    m_gfxinter(ctx->getGraphicsContext()->gfxinter.get()),
    m_sdlDrawer(ctx->getSDLDrawer()),
    m_ctx(ctx),
    m_services(services),
    m_buildingListDrawer(ctx, player),
    m_sidebar(nullptr),
    m_sidebarColor(Color{214, 149, 20,255})
{
    d2tm_assert(player!= nullptr);
    d2tm_assert(ctx != nullptr);
    d2tm_assert(services != nullptr);

    m_candiBarRenderer = m_sdlDrawer->createRenderTargetTexture(cSideBar::SidebarWidth, m_services->settings->getScreenH()-40);
    m_surfBmpGeraldCandybarBall = m_gfxinter->getSurfaceID("BMP_GERALD_CANDYBAR_BALL");
    m_surfBmpGeraldCandybarPiece = m_gfxinter->getSurfaceID("BMP_GERALD_CANDYBAR_PIECE");
    m_surfHorizontalCandybar = m_gfxinter->getSurfaceID("HORIZONTAL_CANDYBAR");
    m_texBmpGeraldIconlistBackground = m_gfxinter->getTextureID("BMP_GERALD_ICONLIST_BACKGROUND");
    m_texBmpGeraldSidebarPiece = m_gfxinter->getTextureID("BMP_GERALD_SIDEBAR_PIECE");
    m_texBmpSelectHouseAtreides = m_gfxinter->getTextureID("BMP_SELECT_HOUSE_ATREIDES");
    m_texBmpSelectHouseHarkonnen = m_gfxinter->getTextureID("BMP_SELECT_HOUSE_HARKONNEN");
    m_texBmpSelectHouseOrdos = m_gfxinter->getTextureID("BMP_SELECT_HOUSE_ORDOS");
    m_texBmpSelectHouseSardaukar = m_gfxinter->getTextureID("BMP_SELECT_HOUSE_SARDAUKAR");
    m_texBmpGeraldCandybarBallTiny = m_gfxinter->getTextureID("BMP_GERALD_CANDYBAR_BALL_TINY");
    m_texBmpGeraldCandybarHorizEndLeft = m_gfxinter->getTextureID("BMP_GERALD_CANDYBAR_HORIZ_END_LEFT");
    m_texBmpGeraldCandybarHorizEndRight = m_gfxinter->getTextureID("BMP_GERALD_CANDYBAR_HORIZ_END_RIGHT");
    m_texBmpGeraldCandybarTop = m_gfxinter->getTextureID("BMP_GERALD_CANDYBAR_TOP");
    m_texBmpGeraldCandybarBottom = m_gfxinter->getTextureID("BMP_GERALD_CANDYBAR_BOTTOM");
    m_texIconPowerHigh = m_gfxinter->getTextureID("ICON_POWER_HIGH");
    m_texIconPower = m_gfxinter->getTextureID("ICON_POWER");
    m_texIconSolarisFull = m_gfxinter->getTextureID("ICON_SOLARIS_FULL");
    m_texIconSolarisLow = m_gfxinter->getTextureID("ICON_SOLARIS_LOW");
    m_texIconSolaris = m_gfxinter->getTextureID("ICON_SOLARIS");

    createPlayerCandyBar();
    m_iconSlotPanel = std::make_unique<IconSlotPanel>(m_sdlDrawer, m_services->settings->getScreenW(), m_services->settings->getScreenH());
    // order buttons that are pictures only so far; the others follow the selection, see updateOrderButtons()
    setOrderButton(2, "STOP");
    setOrderButton(3, "GUARD");
    setOrderButton(5, "ENTERSTRUCTURE");
    setOrderButton(6, "CAPTURE");
}

void cSideBarDrawer::setOrderButton(int slot, const std::string &order, std::function<void(int)> action)
{
    const std::string name = "BTN_ORDER_" + order;
    Texture *unpressed = m_gfxinter->getTexture(m_gfxinter->getTextureID(name + "_UNPRESSED"));
    Texture *pressed = m_gfxinter->getTexture(m_gfxinter->getTextureID(name + "_PRESSED"));
    m_iconSlotPanel->setIcon(slot, unpressed, pressed, std::move(action));
}

void cSideBarDrawer::clearOrderButton(int slot)
{
    m_iconSlotPanel->setIcon(slot, nullptr, nullptr, {});
}

// The buttons follow the orders of the selected unit type. Slot 4 stays empty.
void cSideBarDrawer::updateOrderButtons(int unitId)
{
    const cUnit *unit = m_services->objects->getUnit(unitId);
    const auto showMoveCursor = [this](int) { m_player->getGameControlsContext()->showMoveCursor(); };

    if (unit->canGive(eUnitOrder::Move)) {
        setOrderButton(0, "MOVE", showMoveCursor);
    }
    else {
        clearOrderButton(0);
    }

    // Harvest takes the place of Attack
    if (unit->canGive(eUnitOrder::Harvest)) {
        // a move order: a harvester sent to spice starts harvesting there
        setOrderButton(1, "HARVEST", showMoveCursor);
    }
    else if (unit->canGive(eUnitOrder::Attack)) {
        setOrderButton(1, "ATTACK", [this](int) { m_player->getGameControlsContext()->orderAttack(); });
    }
    else {
        clearOrderButton(1);
    }

    if (unit->canGive(eUnitOrder::Repair)) {
        setOrderButton(7, "REPAIR", [this](int) { m_player->getGameControlsContext()->orderRepair(); });
    }
    else {
        clearOrderButton(7);
    }

    // one special order per unit type
    if (unit->canGive(eUnitOrder::Deploy)) {
        // placeholder art: there is no Deploy button yet
        setOrderButton(8, "RALLYPOINT", [this](int) { m_player->deploySelectedUnits(); });
    }
    else if (unit->canGive(eUnitOrder::SelfDestruct)) {
        setOrderButton(8, "SELFDESTRUCT", [this](int) { m_player->getGameControlsContext()->orderSelfDestruct(); });
    }
    else {
        clearOrderButton(8);
    }
}

cSideBarDrawer::~cSideBarDrawer()
{
    // smart pointers handle cleanup
    // delete m_candyBarBall; --- IGNORE ---
    // delete m_candyBarPiece; --- IGNORE ---
    // delete m_candyHorizonBar; --- IGNORE ---
    // delete m_candiBarRenderer; --- IGNORE ---
}

void cSideBarDrawer::serviceInit(sGameServices* services)
{
    m_infos = services->info;
    m_mouse = services->mouse;
    m_buildingListDrawer.serviceInit(services);
}

void cSideBarDrawer::onNotifyMouseEvent(const s_MouseEvent &event)
{
    m_buildingListDrawer.onNotifyMouseEvent(event);
    m_iconSlotPanel->onNotifyMouseEvent(event);
}

void cSideBarDrawer::onNotifyKeyboardEvent(const cKeyboardEvent &event)
{
    m_buildingListDrawer.onNotifyKeyboardEvent(event);
}

// draws the sidebar on screen
void cSideBarDrawer::draw()
{
    // black out sidebar
    m_sdlDrawer->renderRectFillColor((m_services->settings->getScreenW() - cSideBar::SidebarWidth), 0, cSideBar::SidebarWidth, m_services->settings->getScreenH(), Color{0, 0, 0,255});

    // first, the vertical candybar and power bar depend on whether the panel is visible
    const std::vector<int> selectedUnits = m_player->getSelectedUnits();
    // the order panel is for a single unit; a group gets none
    m_iconSlotPanel->setSelectedUnit(selectedUnits.size() == 1 ? std::optional<int>(selectedUnits.front()) : std::nullopt);
    if (selectedUnits.size() == 1) {
        updateOrderButtons(selectedUnits.front());
    }
    drawCandybar();
    drawPanelJunction();

    drawMinimap();
    drawCapacities();
    drawBuildingLists();
    // last, so it covers the build menu where they overlap
    m_iconSlotPanel->draw(m_candyHorizonBar.get(),
                          m_gfxinter->getTexture(m_texBmpGeraldCandybarHorizEndLeft),
                          m_gfxinter->getTexture(m_texBmpGeraldCandybarHorizEndRight),
                          m_gfxinter->getTexture(m_texBmpGeraldCandybarBallTiny));
}

bool cSideBarDrawer::isOverPanelIcon(const cPoint &point) const
{
    return m_iconSlotPanel->isOverIcon(point);
}

void cSideBarDrawer::setPlayer(cPlayer *pPlayer)
{
    const bool houseChanged = m_player->getHouse() != pPlayer->getHouse();
    m_player = pPlayer;
    m_buildingListDrawer.setPlayer(pPlayer);
    if (houseChanged) {
        createPlayerCandyBar();
    }
}

// (re)creates the house-colored candybar textures and renders them into the candybar texture
void cSideBarDrawer::createPlayerCandyBar()
{
    m_candyBarBall.reset(createPlayerTextureFromIndexedSurfaceWithPalette(m_sdlDrawer,
        m_player, m_gfxinter->getSurface(m_surfBmpGeraldCandybarBall), TransparentColorIndex));
    m_candyBarPiece.reset(createPlayerTextureFromIndexedSurfaceWithPalette(m_sdlDrawer,
        m_player, m_gfxinter->getSurface(m_surfBmpGeraldCandybarPiece), TransparentColorIndex));
    m_candyHorizonBar.reset(createPlayerTextureFromIndexedSurfaceWithPalette(m_sdlDrawer,
        m_player, m_gfxinter->getSurface(m_surfHorizontalCandybar), TransparentColorIndex));

    m_sdlDrawer->beginDrawingToTexture(m_candiBarRenderer);
    createCandyBar();
    m_sdlDrawer->endDrawingToTexture();
}

void cSideBarDrawer::drawBuildingLists()
{
    // draw the sidebar itself (the backgrounds, borders, etc)

    // !??! sidebar is not set earlier...but can be re-set, so keep doing this :(
    // This basically means the allocation goes wrong somewhere! :(
    m_sidebar = m_player->getSideBar();

    // draw the buildlist icons
    int selectedListId = m_sidebar->getSelectedListID();

    int startPos = eListTypeAsInt(eListType::LIST_CONSTYARD);
    for (int listId = startPos; listId < cSideBar::LIST_MAX; listId++) {
        cBuildingList *list = m_sidebar->getList(listId);
        bool isListIdSelectedList = (selectedListId == listId);
        m_buildingListDrawer.drawButton(list, isListIdSelectedList);
    }

    // draw background of buildlist
    Texture *backgroundSprite = m_gfxinter->getTexture(m_texBmpGeraldIconlistBackground);

    int drawX = m_services->settings->getScreenW() - cSideBar::SidebarWidthWithoutCandyBar + 1;

    int startY = cSideBar::TopBarHeight + cSideBar::HeightOfMinimap + cSideBar::HorizontalCandyBarHeight +
                 cSideBar::HeightOfListButton;

    for (; drawX < m_services->settings->getScreenW(); drawX += backgroundSprite->w) {
        for (int drawY=startY; drawY < m_services->settings->getScreenH(); drawY += backgroundSprite->h) {
            m_sdlDrawer->renderSprite(backgroundSprite, drawX, drawY);
        }
    }

    // draw the 'lines' between the icons    // draw the buildlist itself (take scrolling into account)
    cBuildingList *selectedList = nullptr;

    int iDrawX = m_buildingListDrawer.getDrawX();
    int iDrawY = m_buildingListDrawer.getDrawY();

    Texture *horBar = m_gfxinter->getTexture(m_texBmpGeraldSidebarPiece);
    m_sdlDrawer->renderSprite(horBar, iDrawX-1, iDrawY-38); // above sublist buttons
    m_sdlDrawer->renderSprite(horBar, iDrawX-1, iDrawY-5); // above normal icons

    if (selectedListId > -1) {
        selectedList = m_sidebar->getList(selectedListId);
    }

    int endY = m_services->settings->getScreenH();
    int rows = 6;
    if (selectedList && selectedList->getType() == eListType::LIST_STARPORT) {
        rows = 5;
        endY = m_services->settings->getScreenH() - 50; // leave room for button "order" at bottom sidebar
    }

    for (int i = 1; i < 3; i++) {
        int barX = (iDrawX - 1) + (i * 66);
        Color darker = Color{89, 56, 0,255};
        Color veryDark = Color{48, 28, 0,255};
        m_sdlDrawer->renderLine( barX - 1, iDrawY, barX - 1, endY, darker);
        m_sdlDrawer->renderLine( barX, iDrawY, barX, endY, veryDark);

        // horizontal lines
        for (int j = 1; j < rows; j++) {
            int barY = iDrawY - 1 + (j * 50);
            m_sdlDrawer->renderLine( iDrawX, barY-1, m_services->settings->getScreenW(), barY - 1, darker);
            m_sdlDrawer->renderLine( iDrawX, barY, m_services->settings->getScreenW(), barY, veryDark);
        }
    }

    if (selectedList && selectedList->getType() == eListType::LIST_STARPORT) {
        m_sdlDrawer->renderRectFillColor(iDrawX, endY, m_services->settings->getScreenW()-iDrawX, m_services->settings->getScreenH()-endY, m_sidebarColor);
        m_sdlDrawer->renderSprite(horBar, iDrawX-1, endY); // just below the last icons
    }

    // vertical lines at the side
    m_sdlDrawer->renderLine( iDrawX - 1, iDrawY-38, iDrawX-1, m_services->settings->getScreenH(), Color{255, 211, 125,255}); // left
    m_sdlDrawer->renderLine( m_services->settings->getScreenW() - 1, iDrawY - 38, m_services->settings->getScreenW() - 1, endY, Color{209, 150, 28,255}); // right

    // END drawing icons grid

    if (selectedList) {
        m_buildingListDrawer.drawList(selectedList, selectedListId);
    }

    // button interaction
    for (int i = startPos; i < cSideBar::LIST_MAX; i++) {
        if (i == selectedListId) continue; // skip selected list for button interaction
        cBuildingList *list = m_sidebar->getList(i);

        if (list->isAvailable() == false) continue; // not available, so no interaction possible

        // render hover over border
        if (list->isOverButton(m_mouse->getX(), m_mouse->getY())) {
            m_buildingListDrawer.drawButtonHoverRectangle(list);
        }
    }

    cOrderDrawer *orderDrawer = m_services->drawManager->getOrderDrawer();

    // allow clicking on the order button
    if (selectedList && selectedList->getType() == eListType::LIST_STARPORT) {
        orderDrawer->drawOrderButton(m_player);
    }
}

void cSideBarDrawer::drawCapacities()
{
    drawPowerUsage();
    drawCreditsUsage();
}

void cSideBarDrawer::drawCandybar()
{
    m_sdlDrawer->renderSprite(m_candiBarRenderer,m_services->settings->getScreenW() - cSideBar::SidebarWidth,40);
}

// splits the vertical candybar where the panel starts, like around the ball: end cap, gap for the orb, begin cap
void cSideBarDrawer::drawPanelJunction()
{
    if (!m_iconSlotPanel->isVisible()) return;

    const int x = m_services->settings->getScreenW() - cSideBar::SidebarWidth;
    const int y = m_iconSlotPanel->getY();
    m_sdlDrawer->renderSprite(m_gfxinter->getTexture(m_texBmpGeraldCandybarBottom), x, y - 10);
    m_sdlDrawer->renderRectFillColor(x, y, cSideBar::VerticalCandyBarWidth, cSideBar::HorizontalCandyBarHeight, Color::Black);
    m_sdlDrawer->renderSprite(m_gfxinter->getTexture(m_texBmpGeraldCandybarTop), x, y + cSideBar::HorizontalCandyBarHeight);
}

void cSideBarDrawer::drawMinimap()
{
    Texture *sprite = m_candyHorizonBar.get();
    int drawX = (m_services->settings->getScreenW() - sprite->w) + 1;
    // 128 pixels (each pixel is a cell) + 8 margin
    int heightMinimap = cSideBar::HeightOfMinimap;
    int drawY = cSideBar::TopBarHeight + heightMinimap;
    m_sdlDrawer->renderSprite(sprite, drawX, drawY);

    // 11, 10
    // 78, 60
    // ------
    // 67, 50 (width/height)

    bool hasRadarAndEnoughPower = m_player->hasRadarAndEnoughPower();

    if (hasRadarAndEnoughPower) {
        return; // bail, because we render the minimap
    }

    // else, we render the house emblem
    m_sdlDrawer->renderRectFillColor(drawX + 1, cSideBar::TopBarHeight + 1,m_services->settings->getScreenW()-(drawX + 1), drawY-(cSideBar::TopBarHeight + 1),
                                      m_player->getEmblemBackgroundColor());

    if (m_player->isHouse(houseID::ATREIDES) || m_player->isHouse(houseID::HARKONNEN) || m_player->isHouse(houseID::ORDOS) || m_player->isHouse(houseID::SARDAUKAR)) {
        TextureID bitmapId = m_texBmpSelectHouseAtreides;

        int srcX = 11;
        int srcY = 10;

        // draw house emblem, which is the same as the 'select house x' picture, but partially
        int emblemWidth = 68;
        int emblemHeight = 50;

        if (m_player->isHouse(houseID::HARKONNEN)) {
            bitmapId = m_texBmpSelectHouseHarkonnen;
        }

        if (m_player->isHouse(houseID::ORDOS)) {
            bitmapId = m_texBmpSelectHouseOrdos;
            emblemHeight = 49;
            srcY = 11;
        }

        if (m_player->isHouse(houseID::SARDAUKAR)) {
            bitmapId = m_texBmpSelectHouseSardaukar;
            //emblemHeight = 49;
            //srcY = 11;
        }

        int emblemDesiredWidth = (emblemWidth * 2);
        int emblemDesiredHeight = (emblemHeight * 2);

        drawX += (sprite->w / 2) - (emblemDesiredWidth / 2);
        drawY = cSideBar::TopBarHeight + ((heightMinimap / 2) - (emblemDesiredHeight / 2));

        cRectangle src = {srcX, srcY, emblemWidth,emblemHeight};
        cRectangle dest = {drawX, drawY, emblemDesiredWidth, emblemDesiredHeight};
        m_sdlDrawer->renderStrechSprite(m_gfxinter->getTexture(bitmapId), src, dest);
    }
}

void cSideBarDrawer::createCandyBar()
{
    int heightInPixels = (m_services->settings->getScreenH() - cSideBar::TopBarHeight);
    // ball first
    m_sdlDrawer->renderSprite(m_candyBarBall.get(), 0,0); // height of ball = 25
    m_sdlDrawer->renderSprite(m_gfxinter->getTexture(m_texBmpGeraldCandybarTop), 0, 26); // height of top = 10
    // now draw pieces untill the end (height of piece is 23 pixels)
    int startY = 26 + 10; // end of ball (26) + height of top m_candybar (=10) , makes 36
    int heightMinimap = cSideBar::HeightOfMinimap;
    // auto tmp = cRectangle{0,0,24, heightMinimap - (6 + 1)};  // (add 1 pixel for room between ball and bar)
    for (int y = startY; y < (heightMinimap); y += 24) {
        m_sdlDrawer->renderSprite(m_candyBarPiece.get(), 0, y);
    }
    // note: no need to take top bar into account because 'm_candybar' is a separate bitmap so coords start at 0,0
    // ball is 6 pixels higher than horizontal m_candybar
    int ballY = (heightMinimap) - 6;

    // draw bottom m_candybar
    m_sdlDrawer->renderSprite(m_gfxinter->getTexture(m_texBmpGeraldCandybarBottom), 0, ballY - 10); // height of bottom = 9

    // draw ball
    m_sdlDrawer->renderSprite(m_candyBarBall.get(), 0, ballY); // height of ball = 25

    // draw top m_candybar again
    m_sdlDrawer->renderSprite(m_gfxinter->getTexture(m_texBmpGeraldCandybarTop), 0, ballY + 26); // height of top = 10

    startY = ballY + 26 + 10;
    for (int y = startY; y < (heightInPixels + 23); y += 24) {
        m_sdlDrawer->renderSprite(m_candyBarPiece.get(), 0, y);
    }
    // draw bottom
    m_sdlDrawer->renderSprite(m_gfxinter->getTexture(m_texBmpGeraldCandybarBottom), 0, heightInPixels - 10); // height of top = 10
}

void cSideBarDrawer::drawPowerUsage() const
{
    int arbitraryMargin = 6;
    int barX = (m_services->settings->getScreenW() - cSideBar::SidebarWidth) + (cSideBar::VerticalCandyBarWidth / 3);
    int barY = cSideBar::TotalHeightBeforePowerBarStarts + arbitraryMargin;
    int barTotalHeight = m_services->settings->getScreenH() - (cSideBar::TotalHeightBeforePowerBarStarts + cSideBar::PowerBarMarginHeight);
    if (m_iconSlotPanel->isVisible()) {
        // ends above the cap of the candybar at the panel (10 pixels cap, 10 pixels margin)
        barTotalHeight = m_iconSlotPanel->getY() - 20 - barY;
    }
    int barWidth = (cSideBar::VerticalCandyBarWidth / 3) - 1;
    //cRectangle powerBarRect(barX, barY, barWidth, barTotalHeight);
    m_sdlDrawer->renderRectFillColor(barX, barY, barWidth, barTotalHeight, Color::Black); //sdlDrawer->getColor_BLACK());

    // the maximum power (ie a full bar) is 1 + amount windtraps * power_give (100)
    int maxPowerOutageOfWindtrap = m_infos->getStructureInfo(structureID::WINDTRAP).power_give;
    float totalPowerOutput = (1 + (m_player->getAmountOfStructuresForType(structureID::WINDTRAP))) * maxPowerOutageOfWindtrap;
    float powerIn = static_cast<float>(m_player->getPowerProduced()) / totalPowerOutput;
    float powerUse = static_cast<float>(m_player->getPowerUsage()) / totalPowerOutput;

    float barHeightToDraw = barTotalHeight * powerIn;
    if (barHeightToDraw > barTotalHeight) barHeightToDraw = barTotalHeight;
    int powerInY = barY + (barTotalHeight - barHeightToDraw);

    m_sdlDrawer->renderRectFillColor(barX, powerInY, barWidth, barY+barTotalHeight-powerInY, Color{0, 232, 0,255});

    barHeightToDraw = barTotalHeight * powerUse;
    if (barHeightToDraw > barTotalHeight) barHeightToDraw = barTotalHeight;
    int powerOutY = barY + (barTotalHeight - barHeightToDraw);

    float powerUsageRatio = (static_cast<float>(m_player->getPowerUsage()) + 1) / (static_cast<float>(m_player->getPowerProduced()) + 1);
    int r = powerUsageRatio * 255;
    int g = (1.1 - powerUsageRatio) * 255;

    if (r > 255) r = 255;
    if (g > 255) g = 255;

    if (m_player->bEnoughPower()) {
        m_sdlDrawer->renderRectFillColor(barX, powerOutY, barWidth, barY + barTotalHeight-powerOutY, Color{static_cast<Uint8>(r), static_cast<Uint8>(g), 32,255});
    }
    else {
        m_sdlDrawer->renderRectFillColor(barX, powerOutY, barWidth, barY + barTotalHeight-powerOutY, m_player->getErrorFadingColor());
    }

    m_sdlDrawer->renderLine(barX, powerOutY, barX+barWidth, powerOutY, Color{255, 255, 255,255});

    m_sdlDrawer->renderRectColor(barX, barY, barWidth, barTotalHeight, m_sidebarColor);

    // draw darker 'sides' at the left and top
    Color darker = Color{89, 56, 0,255};
    m_sdlDrawer->renderLine(barX, barY, barX, barY + barTotalHeight, darker); // left side |
    m_sdlDrawer->renderLine(barX, barY, barX+barWidth, barY, darker); // top side _
    if (m_player->bEnoughPower()) {
        m_sdlDrawer->renderSprite(m_gfxinter->getTexture(m_texIconPowerHigh),barX-3, barY - 21);
    }
    else {
        m_sdlDrawer->renderSprite(m_gfxinter->getTexture(m_texIconPower),barX-3, barY - 21);
    }
}

void cSideBarDrawer::drawCreditsUsage()
{
    int barTotalHeight = (cSideBar::HeightOfMinimap - 76);
    int barX = (m_services->settings->getScreenW() - cSideBar::SidebarWidth) + (cSideBar::VerticalCandyBarWidth / 3);
    int barY = cSideBar::TopBarHeight + 48;
    int barWidth = (cSideBar::VerticalCandyBarWidth / 3) - 1;
    // cRectangle powerBarRect(barX, barY, barWidth, barTotalHeight);
    m_sdlDrawer->renderRectFillColor(barX, barY, barWidth, barTotalHeight, 0,0,0,255);

    // STEFAN: 01/05/2021 -> looks like a lot of this code can be moved to the player class to retrieve max spice capacity
    // and so forth.

    // the maximum power (ie a full bar) is 1 + amount windtraps * power_give (100)
    int maxSpiceCapacity = 1000; // this is still hard coded, need to move to INI file
    int structuresWithSpice = m_player->getAmountOfStructuresForType(structureID::REFINERY) + m_player->getAmountOfStructuresForType(structureID::SILO);
    float totalSpiceCapacity = (1 + structuresWithSpice) * maxSpiceCapacity;
    float maxSpice = m_player->getMaxCredits() / totalSpiceCapacity;
    float spiceStored = static_cast<float>(m_player->getCredits()) / totalSpiceCapacity;

    float barHeightToDraw = barTotalHeight * maxSpice;
    if (barHeightToDraw > barTotalHeight) barHeightToDraw = barTotalHeight;
    int powerInY = barY + (barTotalHeight - barHeightToDraw);

    m_sdlDrawer->renderRectFillColor(barX, powerInY, barWidth, barY + barTotalHeight - powerInY, Color{0, 232, 0,255});

    barHeightToDraw = barTotalHeight * spiceStored;
    if (barHeightToDraw > barTotalHeight) barHeightToDraw = barTotalHeight;
    int powerOutY = barY + (barTotalHeight - barHeightToDraw);

    auto spiceCapacityRatio = static_cast<float>(m_player->getCredits() + 1) / (m_player->getMaxCredits() + 1);
    spiceCapacityRatio = std::clamp(spiceCapacityRatio, 0.0f, 1.0f);
    int r = spiceCapacityRatio * 255;
    int g = (1.1 - spiceCapacityRatio) * 255;

    if (r > 255) r = 255;
    if (g > 255) g = 255;

    if (m_player->bEnoughSpiceCapacityToStoreCredits()) {
        m_sdlDrawer->renderRectFillColor(barX, powerOutY, barWidth, barY + barTotalHeight - powerOutY, static_cast<Uint8>(r),static_cast<Uint8>(g), 32,255);
    }
    else {
        m_sdlDrawer->renderRectFillColor(barX, powerOutY, barWidth, barY + barTotalHeight - powerOutY, m_player->getErrorFadingColor());
    }

    m_sdlDrawer->renderLine( barX, powerOutY, barX+barWidth, powerOutY, Color{255, 255, 255,255});

    // draw darker 'sides' at the left and top
    Color darker = Color{89, 56, 0,255};
    m_sdlDrawer->renderLine( barX, barY, barX, barY + barTotalHeight, darker); // left side |
    m_sdlDrawer->renderLine( barX, barY, barX+barWidth, barY, darker); // top side _

    if (spiceCapacityRatio>0.95) {
        m_sdlDrawer->renderSprite(m_gfxinter->getTexture(m_texIconSolarisFull), barX-5, barY-20);
    } else  if (spiceCapacityRatio<0.05) {
        m_sdlDrawer->renderSprite(m_gfxinter->getTexture(m_texIconSolarisLow), barX-5, barY-20);
    } else {
        m_sdlDrawer->renderSprite(m_gfxinter->getTexture(m_texIconSolaris), barX-5, barY-20);
    }
}
