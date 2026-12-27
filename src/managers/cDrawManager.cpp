/**
 * @file cDrawManager.cpp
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

#include "cDrawManager.h"

#include "controls/cGameControlsContext.h"
#include "gameobjects/particles/cParticles.h"
#include "gameobjects/structures/cStructures.h"
#include "game/GameStateTransition.hpp"
#include "controls/cMouse.h"
#include "utils/cRectangle.h"
#include "include/eGameState.h"
#include "include/sGameServices.h"
#include "drawers/SDLDrawer.hpp"
#include "gameobjects/particles/cParticle.h"
#include "gameobjects/projectiles/bullet.h"
#include "gameobjects/projectiles/cBullets.h"
#include "gameobjects/players/cPlayer.h"
#include "gameobjects/players/cPlayers.h"
#include "gameobjects/units/cUnits.h"
#include "utils/Graphics.hpp"
#include "utils/texture_utils.h"
#include "context/GameContext.hpp"
#include "context/GraphicsContext.hpp"
#include "context/cInfoContext.h"
#include "context/cGameObjectContext.h"
#include "gameobjects/map/cMapCamera.h"
#include "gameobjects/map/cMap.h"
#include "gameobjects/map/TerrainTypes.hpp"
#include "drawers/cSideBarDrawer.h"

#include <SDL3/SDL.h>
#include "include/cAssert.h"
#include "context/TextContext.hpp"
#include "drawers/CreditsDrawer.h"
#include "drawers/cMapDrawer.h"
#include "drawers/cMessageDrawer.h"
#include "drawers/cMiniMapDrawer.h"
#include "drawers/cMouseDrawer.h"
#include "drawers/cOrderDrawer.h"
#include "drawers/cParticleDrawer.h"
#include "drawers/cPlaceItDrawer.h"
#include "game/cGameSettings.h"
#include "include/Texture.hpp"
#include "controls/cKeyboardEvent.h"

cDrawManager::cDrawManager(GameContext *ctx, cPlayer *thePlayer, sGameServices *services) :
    m_sidebarColor(Color{214, 149, 20,255}),
    m_player(thePlayer),
    m_ctx(ctx),
    m_textDrawer(ctx->getTextContext()->getGameTextDrawer()),
    m_sdlDrawer(ctx->getSDLDrawer()),
    m_gfxinter(ctx->getGraphicsContext()->gfxinter.get()),
    m_gfxdata(ctx->getGraphicsContext()->gfxdata.get()),
    m_stateTransitions(services->stateTransitions),
    m_mouse(services->mouse),
    m_mapViewport(services->mapViewport),
    m_objects(services->objects),
    m_mapCamera(services->mapCamera),
    m_gameSettings(services->settings),
    m_structureUtils(services->structureUtils),
    m_services(services)
{
    d2tm_assert(m_player!=nullptr);
    d2tm_assert(ctx != nullptr);
    d2tm_assert(m_textDrawer != nullptr);
    d2tm_assert(m_sdlDrawer != nullptr);
    d2tm_assert(m_gfxdata != nullptr);
    d2tm_assert(m_gfxinter != nullptr);
    d2tm_assert(m_stateTransitions != nullptr);
    d2tm_assert(m_objects != nullptr);
    d2tm_assert(m_mapCamera != nullptr);
    d2tm_assert(m_gameSettings != nullptr);
    m_surfBtnOptions = m_gfxinter->getSurfaceID("BTN_OPTIONS");
    m_surfMouseMove = m_gfxdata->getSurfaceID("MOUSE_MOVE");
    m_texMouseMove = m_gfxdata->getTextureID("MOUSE_MOVE");
    m_texBmpTopbarBackground = m_gfxinter->getTextureID("BMP_TOPBAR_BACKGROUND");
    m_texBmpGeraldTopBar = m_gfxinter->getTextureID("BMP_GERALD_TOP_BAR");

    this->reset();
}

void cDrawManager::reset()
{
    m_sidebarColor = Color{214, 149, 20,255};
    m_sidebarDrawer = std::make_unique<cSideBarDrawer>(m_ctx, m_player, m_services);
    m_creditsDrawer = std::make_unique<CreditsDrawer>(m_ctx, m_gameSettings, m_player);
    m_orderDrawer = std::make_unique<cOrderDrawer>(m_ctx, m_player, m_services);
    m_mapDrawer = std::make_unique<cMapDrawer>(m_ctx, m_objects->getMap(), m_player, m_mapCamera, m_services);
    m_miniMapDrawer = std::make_unique<cMiniMapDrawer>(m_ctx, m_gameSettings, m_objects->getMap(), m_player, m_mapCamera);
    m_particleDrawer = std::make_unique<cParticleDrawer>();
    m_messageDrawer = std::make_unique<cMessageDrawer>(m_ctx, m_services);
    m_placeitDrawer = std::make_unique<cPlaceItDrawer>(m_ctx, m_player, m_structureUtils);
    m_structureDrawer = std::make_unique<cStructureDrawer>(m_ctx, m_player, m_structureUtils);
    m_btnOptions.reset(createPlayerTextureFromIndexedSurfaceWithPalette(m_ctx->getSDLDrawer(),m_player, m_gfxinter->getSurface(m_surfBtnOptions), TransparentColorIndex));
    m_mouseDrawer = std::make_unique<cMouseDrawer>(m_player, m_ctx->getTextContext()->getSmallTextDrawer());

    m_sidebarDrawer->serviceInit(m_services);
    m_creditsDrawer->serviceInit(m_services);
    m_orderDrawer->serviceInit(m_services);
    m_mapDrawer->serviceInit(m_services);
    m_miniMapDrawer->serviceInit(m_services);
    m_particleDrawer->serviceInit(m_services);
    m_messageDrawer->serviceInit(m_services);
    m_placeitDrawer->serviceInit(m_services);
    m_structureDrawer->serviceInit(m_services);
    m_mouseDrawer->serviceInit(m_services);
}

cDrawManager::~cDrawManager()
{
}

void cDrawManager::drawCombatState()
{
    // MAP
    m_sdlDrawer->setClippingFor(0, cSideBar::TopBarHeight, m_mapCamera->getWindowWidth(), m_gameSettings->getScreenH());
    m_mapDrawer->drawTerrain();

    m_structureDrawer->drawStructuresFirstLayer();

    // draw layer 1 (beneath units, on top of terrain)
    m_particleDrawer->determineParticlesToDraw(*m_mapViewport);
    m_particleDrawer->drawLowerLayer();

    m_objects->getMap()->draw_units();

    m_objects->getMap()->draw_bullets();

    m_structureDrawer->drawStructuresSecondLayer();

    m_objects->getMap()->draw_units_2nd();

    m_particleDrawer->drawTopLayer();

    // what was last seen of fogged cells covers anything live in the fog
    m_mapDrawer->drawRememberedTerrain();
    m_structureDrawer->drawRememberedStructures();
    m_objects->getMap()->drawRememberedUnits();

    m_structureDrawer->drawStructuresHealthBars();

    m_mapDrawer->drawShroud();

    // after the shroud: an attacker on a never explored cell would otherwise be painted over in black
    m_objects->getMap()->drawRevealedUnitsInFog();

    // the shroud and fog paint over bullets, but everyone is told of a Death Hand, so it is seen flying
    m_objects->getMap()->draw_deathHandMissiles();

    // debug mode: after all map layers, so particles, structures and the shroud never paint over it
    m_objects->getMap()->drawSelectedUnitsOrderName();

    drawRallyPoint();

    m_sdlDrawer->resetClippingFor();

    // GUI
    drawSidebar();

    drawOptionBar();

    m_sdlDrawer->setClippingFor(0, cSideBar::TopBarHeight, m_mapCamera->getWindowWidth(), m_mapCamera->getWindowHeight() + cSideBar::TopBarHeight);
    drawStructurePlacing();
    m_sdlDrawer->resetClippingFor();

    drawTopBarBackground();
    drawCredits();

    // THE MESSAGE
    drawMessage();

    m_sdlDrawer->resetClippingFor();

    if (m_gameSettings->isDrawUsages()) {
        drawDebugInfoUsages();
    }
}

void cDrawManager::drawDebugInfoUsages() const
{
    int unitsUsed = 0;
    for (int i = 0; i < m_objects->getUnitsSize(); i++) {
        if (m_objects->getUnit(i)->isValid()) {
            unitsUsed++;
        }
    }

    int structuresUsed = 0;
    for (int i = 0; i < MAX_STRUCTURES; i++) {
        cAbstractStructure *pStructure = m_objects->getStructures()[i];
        if (pStructure) {
            structuresUsed++;
        }
    }

    int bulletsUsed = 0;
    for (const auto& bullet : m_objects->getBullets()) {
        if (bullet.bAlive) {
            bulletsUsed++;
        }
    }

    int particlesUsed = 0;
    for (const auto& particle : m_objects->getParticles()) {
        if (particle.isValid()) {
            particlesUsed++;
        }
    }

    int startY = 74;
    int height = 14;
    m_textDrawer->drawText(0, startY, std::format("Units {}/{}", unitsUsed, m_objects->getUnitsSize()));
    m_textDrawer->drawText(0, startY + (1*height), std::format("Structures {}/{}", structuresUsed, MAX_STRUCTURES));
    m_textDrawer->drawText(0, startY + (2*height), std::format("Bullets {}/{}", bulletsUsed, m_objects->getBullets().size()));
    m_textDrawer->drawText(0, startY + (3*height), std::format("Particles {}/{}", particlesUsed, cParticles::size()));
    m_textDrawer->drawText(0, startY + (4*height), std::format("Visible particles BOTTOM: {}/ TOP: {}", m_particleDrawer->getParticlesLowerLayerAmount(), m_particleDrawer->getParticlesTopLayerAmount()));
}

void cDrawManager::drawCredits()
{
    m_creditsDrawer->draw();
}

void cDrawManager::drawRallyPoint()
{
    if (m_player->selected_structure < 0) return;
    cAbstractStructure *theStructure = m_objects->getStructures()[m_player->selected_structure];
    if (!theStructure) return;
    int rallyPointCell = theStructure->getRallyPoint();
    if (rallyPointCell < 0) return;

    int drawX = m_mapCamera->getWindowXPositionFromCell(rallyPointCell);
    int drawY = m_mapCamera->getWindowYPositionFromCell(rallyPointCell);

    SDL_Surface *mouseMoveBitmap = m_gfxdata->getSurface(m_surfMouseMove);

    int rallyPointWidthScaled = m_mapCamera->factorZoomLevel(mouseMoveBitmap->w);
    int rallyPointHeightScaled = m_mapCamera->factorZoomLevel(mouseMoveBitmap->h);
    cRectangle dest = {drawX, drawY, rallyPointWidthScaled, rallyPointHeightScaled};
    m_sdlDrawer->renderStrechFullSprite(m_gfxdata->getTexture(m_texMouseMove), dest);

    int startX = theStructure->iDrawX() + m_mapCamera->factorZoomLevel(theStructure->getWidthInPixels() / 2);
    int startY = theStructure->iDrawY() + m_mapCamera->factorZoomLevel(theStructure->getHeightInPixels() / 2);

    int offset = (mouseMoveBitmap->w/2);
    drawX = m_mapCamera->getWindowXPositionFromCellWithOffset(rallyPointCell, offset);
    drawY = m_mapCamera->getWindowYPositionFromCellWithOffset(rallyPointCell, offset);

    int endX = drawX;
    int endY = drawY;

    m_sdlDrawer->renderLine( startX, startY, endX, endY, m_player->getMinimapColor());
}

void cDrawManager::drawSidebar()
{
    m_sdlDrawer->setClippingFor(m_gameSettings->getScreenW() - cSideBar::SidebarWidth, 0, m_gameSettings->getScreenW(), m_gameSettings->getScreenH());
    m_sidebarDrawer->draw();
    m_miniMapDrawer->draw();
    m_sdlDrawer->resetClippingFor();
}

/**
 * When placing a structure, draw a transparent version of the structure we want to place.
 */
void cDrawManager::drawStructurePlacing()
{
    // TODO: move drawing this into mouse state draw function ??
    if (m_player->isContextMouseState(eMouseState::MOUSESTATE_DEPLOY)) return;
    if (!m_player->isContextMouseState(eMouseState::MOUSESTATE_PLACE)) return;

    cBuildingListItem *itemToPlace = m_player->getSideBar()->getList(eListType::LIST_CONSTYARD)->getItemToPlace();
    if (itemToPlace == nullptr) return;

    m_placeitDrawer->draw(itemToPlace, m_player->getGameControlsContext()->getMouseCell());
}

void cDrawManager::drawMessage()
{
    m_messageDrawer->draw();
    // TODO: replace messageDrawer with drawMessageBar?
    // messageBarDrawer->drawMessageBar();
}

void cDrawManager::drawCombatMouse()
{
    cGameControlsContext *context = m_player->getGameControlsContext();

    // shrouded terrain must not be given away by the shadow
    bool overMountain = false;
    if (context->isMouseOnBattleField()) {
        cMap *map = m_objects->getMap();
        const int mouseCell = context->getMouseCell();
        overMountain = map->getCellType(mouseCell) == TERRAIN_MOUNTAIN && map->isVisible(mouseCell, m_player);
    }
    m_mouseDrawer->draw(overMountain);

    if (m_drawToolTip && context->isMouseOnBattleField() ) {
        m_mouseDrawer->drawToolTip();
    }
}

void cDrawManager::drawMouse()
{
    m_mouseDrawer->draw();
}

void cDrawManager::drawTopBarBackground()
{
    Texture *topbarPiece = m_gfxinter->getTexture(m_texBmpTopbarBackground);
    for (int x = 0; x < m_gameSettings->getScreenW(); x+= topbarPiece->w) {
        m_sdlDrawer->renderSprite(topbarPiece, x, 0);
    }

    m_sdlDrawer->renderSprite(m_btnOptions.get(), 1, 0);

    //HACK HACK: for now do it like this, instead of using an actual GUI object here
    cRectangle optionsRect = cRectangle(0,0, 162, 30);
    if (m_mouse->isLeftButtonClicked() && m_mouse->isOverRectangle(&optionsRect)) {
        m_stateTransitions->setNextState(eGameState::OPTIONS);
    }
}

void cDrawManager::setPlayerToDraw(cPlayer *playerToDraw)
{
    const bool houseChanged = m_player->getHouse() != playerToDraw->getHouse();
    m_player = playerToDraw;
    if (houseChanged) {
        m_btnOptions.reset(createPlayerTextureFromIndexedSurfaceWithPalette(m_ctx->getSDLDrawer(), m_player, m_gfxinter->getSurface(m_surfBtnOptions), TransparentColorIndex));
    }
    m_creditsDrawer->setPlayer(playerToDraw);
    m_sidebarDrawer->setPlayer(playerToDraw);
    m_orderDrawer->setPlayer(playerToDraw);
    m_miniMapDrawer->setPlayer(playerToDraw);
    m_mapDrawer->setPlayer(playerToDraw);
    m_structureDrawer->setPlayer(playerToDraw);
    m_placeitDrawer->setPlayer(playerToDraw);
}

void cDrawManager::drawOptionBar()
{
    // upper bar
    m_sdlDrawer->renderRectFillColor(0, 0, m_gameSettings->getScreenW(), cSideBar::TopBarHeight, Color{0, 0, 0,255});
    m_sdlDrawer->renderRectFillColor(0,m_gameSettings->getScreenW(), 40,32, Color{214,149,20,255});

    for (int w = 0; w < (m_gameSettings->getScreenW() + 800); w += 789) {
        m_sdlDrawer->renderSprite(m_gfxinter->getTexture(m_texBmpGeraldTopBar), w, 31);
    }
}

void cDrawManager::think()
{
    m_miniMapDrawer->think();
}

void cDrawManager::init()
{
    m_miniMapDrawer->init();
}

void cDrawManager::onNotifyMouseEvent(const s_MouseEvent &event)
{
    m_sidebarDrawer->onNotifyMouseEvent(event);
}

void cDrawManager::onNotifyKeyboardEvent(const cKeyboardEvent &event)
{
    m_sidebarDrawer->onNotifyKeyboardEvent(event);

    switch (event.getType()) {
        case eKeyEventType::HOLD:
            onKeyDown(event);
            break;
        case eKeyEventType::PRESSED:
            onKeyPressed(event);
            break;
        default:
            break;
    }
}

void cDrawManager::onKeyDown(const cKeyboardEvent &event)
{
    if (m_gameSettings->isDebugMode()) {
        if (event.hasKeys(SDL_SCANCODE_TAB, SDL_SCANCODE_D)) {
            m_mapDrawer->setDrawWithoutShroudTiles(true);
        }
        if (event.hasKey(SDL_SCANCODE_G)) {
            m_mapDrawer->setDrawGrid(true);
        }
    }
    if (event.hasKey(SDL_SCANCODE_T)) {
        m_drawToolTip = true;
    }
}

void cDrawManager::onKeyPressed(const cKeyboardEvent &event)
{
    if (m_gameSettings->isDebugMode()) {
        // one of these we're pressed, that's enough info to revert back as it breaks the
        // mandatory 'both keys must be pressed' state:
        if (event.hasEitherKey(SDL_SCANCODE_TAB, SDL_SCANCODE_D)) {
            m_mapDrawer->setDrawWithoutShroudTiles(false);
        }
        if (event.hasKey(SDL_SCANCODE_G)) {
            m_mapDrawer->setDrawGrid(false);
        }
    }
    if (event.hasKey(SDL_SCANCODE_T)) {
        m_drawToolTip = false;
    }
}

void cDrawManager::missionInit()
{
    m_creditsDrawer->setCredits();
    m_messageDrawer->initCombatPosition();
}

void cDrawManager::thinkFast_statePlaying()
{
    m_creditsDrawer->thinkFast();
}

void cDrawManager::thinkFast()
{
    m_messageDrawer->thinkFast();
}

void cDrawManager::drawMessageBar()
{
    m_messageDrawer->draw();
}

void cDrawManager::setMessage(std::string msg, bool keepMessage)
{
    m_messageDrawer->setMessage(msg, keepMessage);
}

void cDrawManager::setKeepMessage(bool value)
{
    m_messageDrawer->setKeepMessage(value);
}

void cDrawManager::regionInit(int offsetX, int offsetY)
{
    m_messageDrawer->initRegionPosition(offsetX, offsetY);
}

bool cDrawManager::hasMessage()
{
    return m_messageDrawer->hasMessage();
}

bool cDrawManager::isOverPanelIcon(const cPoint &point) const
{
    return m_sidebarDrawer->isOverPanelIcon(point);
}

cBuildingListDrawer *cDrawManager::getBuildingListDrawer() {
    return m_sidebarDrawer->getBuildingListDrawer();
}