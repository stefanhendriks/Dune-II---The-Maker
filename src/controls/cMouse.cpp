/**
 * @file cMouse.cpp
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

#include "cMouse.h"
#include "game/cGameSettings.h"
#include "controls/cGameControlsContext.h"
#include "observers/cInputObserver.h"
#include "drawers/SDLDrawer.hpp"
#include "sidebar/cSideBar.h"
#include "utils/d2tm_math.h"
#include "utils/Graphics.hpp"
#include "context/GameContext.hpp"
#include "context/cInfoContext.h"
#include "context/cGameObjectContext.h"
#include "utils/common.h"
#include "utils/Log.h"
#include <SDL3/SDL.h>
#include <iostream>
#include "include/cAssert.h"
#include "context/GraphicsContext.hpp"
#include "include/Texture.hpp"
#include "utils/cRectangle.h"

cMouse::cMouse(GameContext *ctx) :
    m_ctx(ctx),
    m_sdlDrawer(ctx->getSDLDrawer()),
    m_coords(cPoint(0,0))
{
    d2tm_assert(m_ctx!=nullptr);
    d2tm_assert(m_sdlDrawer!=nullptr);
    m_leftButtonPressed=false;
    m_rightButtonPressed=false;
    m_leftButtonClicked = false;
    m_rightButtonClicked = false;
    m_leftButtonReleased=false;
    m_rightButtonReleased=false;
    m_mouseScrolledUp=false;
    m_mouseScrolledDown=false;
    m_leftButtonDoubleClicked = false;
    m_leftButtonClickedInPreviousFrame = false;
    m_rightButtonClickedInPreviousFrame = false;
    m_mouseObserver = nullptr; // set later
    m_didMouseMove = false;
    init();
}

cMouse::~cMouse()
{
    m_mouseObserver = nullptr; // we do not own this, so don't delete
}

void cMouse::init()
{
    m_mouseTile = eMouseTile::NORMAL;

    m_mouseCoX1 = -1;
    m_mouseCoY1 = -1;
    m_mouseCoX2 = -1;
    m_mouseCoY2 = -1;

    m_mouseMvX1 = -1;
    m_mouseMvY1 = -1;
    m_mouseMvX2 = -1;
    m_mouseMvY2 = -1;
}

void cMouse::handleEvent(const SDL_Event &event)
{
    SDL_Renderer *renderer = m_sdlDrawer->getRenderer();
    switch (event.type) {
        case SDL_EVENT_MOUSE_BUTTON_DOWN: {
            float px, py;
            SDL_RenderCoordinatesFromWindow(renderer, event.button.x, event.button.y, &px, &py);
            if (event.button.button == SDL_BUTTON_LEFT) {
                m_leftButtonPressed = (event.button.clicks == 1);
                m_coordsOnClick.x = static_cast<int>(px);
                m_coordsOnClick.y = static_cast<int>(py);
            }
            if (event.button.button == SDL_BUTTON_RIGHT) {
                m_rightButtonPressed = true;
                m_coordsOnClick.x = static_cast<int>(px);
                m_coordsOnClick.y = static_cast<int>(py);
            }
            break;
        }
        case SDL_EVENT_MOUSE_BUTTON_UP: {
            float px, py;
            SDL_RenderCoordinatesFromWindow(renderer, event.button.x, event.button.y, &px, &py);
            if (event.button.button == SDL_BUTTON_LEFT) {
                m_leftButtonPressed = false;
                m_leftButtonReleased = true;
                int dx = m_coordsOnClick.x - static_cast<int>(px);
                int dy = m_coordsOnClick.y - static_cast<int>(py);
                if (dx*dx + dy*dy < 16) {
                    if (event.button.clicks == 2) {
                        m_leftButtonDoubleClicked = true;
                    } else {
                        m_leftButtonClicked = true;
                    }
                }
            }
            if (event.button.button == SDL_BUTTON_RIGHT) {
                m_rightButtonPressed = false;
                m_rightButtonReleased = true;
                int dx = m_coordsOnClick.x - static_cast<int>(px);
                int dy = m_coordsOnClick.y - static_cast<int>(py);
                if (dx*dx + dy*dy < 16) {
                    m_rightButtonClicked = true;
                }
            }
            break;
        }
        case SDL_EVENT_MOUSE_MOTION: {
            float px, py;
            SDL_RenderCoordinatesFromWindow(renderer, event.motion.x, event.motion.y, &px, &py);
            m_coords.x = static_cast<int>(px);
            m_coords.y = static_cast<int>(py);
            m_didMouseMove = true;
            m_padDriven = false;
            break;
        }
        case SDL_EVENT_MOUSE_WHEEL:
            if (event.wheel.y > 0) m_mouseScrolledUp = true;
            if (event.wheel.y < 0) m_mouseScrolledDown = true;
            break;
    }
}

namespace {
constexpr Uint64 PAD_DOUBLE_CLICK_MS = 400;

// same movement threshold between press and release as used for real mouse clicks
bool isWithinClickThreshold(const cPoint &a, const cPoint &b)
{
    const int dx = a.x - b.x;
    const int dy = a.y - b.y;
    return dx * dx + dy * dy < 16;
}
}

void cMouse::moveTo(int x, int y)
{
    if (m_coords.x == x && m_coords.y == y) return;
    m_coords.x = x;
    m_coords.y = y;
    m_didMouseMove = true;
    m_padDriven = true;
}

void cMouse::setLeftButton(bool down)
{
    if (down == m_padLeftHeld) return;
    m_padLeftHeld = down;
    const Uint64 now = SDL_GetTicks();
    if (down) {
        m_coordsOnClick = m_coords;
        // like SDL's click count: a second press shortly after a click is a double click
        m_padLeftIsDoubleClick = m_padLastLeftClickTicks != 0 && (now - m_padLastLeftClickTicks) <= PAD_DOUBLE_CLICK_MS;
        m_leftButtonPressed = !m_padLeftIsDoubleClick;
        return;
    }
    m_leftButtonPressed = false;
    m_leftButtonReleased = true;
    if (isWithinClickThreshold(m_coordsOnClick, m_coords)) {
        if (m_padLeftIsDoubleClick) {
            m_leftButtonDoubleClicked = true;
            m_padLastLeftClickTicks = 0;
        } else {
            m_leftButtonClicked = true;
            m_padLastLeftClickTicks = now;
        }
    } else {
        m_padLastLeftClickTicks = 0;
    }
    m_padLeftIsDoubleClick = false;
}

void cMouse::setRightButton(bool down)
{
    if (down == m_padRightHeld) return;
    m_padRightHeld = down;
    if (down) {
        m_rightButtonPressed = true;
        m_coordsOnClick = m_coords;
        return;
    }
    m_rightButtonPressed = false;
    m_rightButtonReleased = true;
    if (isWithinClickThreshold(m_coordsOnClick, m_coords)) {
        m_rightButtonClicked = true;
    }
}

void cMouse::scroll(bool up)
{
    if (up) {
        m_mouseScrolledUp = true;
    } else {
        m_mouseScrolledDown = true;
    }
}

void cMouse::updateState()
{
    if (m_leftButtonClickedInPreviousFrame == true)
        m_leftButtonClicked = false;
    if (m_rightButtonClickedInPreviousFrame == true)
        m_rightButtonClicked = false;

    // mouse moved
    if (m_mouseObserver) {
        s_MouseEvent event {eMouseEventType::MOUSE_MOVED_TO, m_coords};

        if (m_didMouseMove) {
            s_MouseEvent event {eMouseEventType::MOUSE_MOVED_TO, m_coords};
            m_mouseObserver->onNotifyMouseEvent(event);
        }

        if (m_mouseScrolledUp) {
            event.eventType = eMouseEventType::MOUSE_SCROLLED_UP;
            m_mouseObserver->onNotifyMouseEvent(event);
        }

        if (m_mouseScrolledDown) {
            event.eventType = eMouseEventType::MOUSE_SCROLLED_DOWN;
            m_mouseObserver->onNotifyMouseEvent(event);
        }

        if (m_leftButtonPressed) {
            event.eventType = eMouseEventType::MOUSE_LEFT_BUTTON_PRESSED;
            m_mouseObserver->onNotifyMouseEvent(event);
        }

        if (m_leftButtonDoubleClicked) {
            event.eventType = eMouseEventType::MOUSE_LEFT_BUTTON_DOUBLE_CLICKED;
            m_mouseObserver->onNotifyMouseEvent(event);
        } else if (m_leftButtonReleased) {
            event.eventType = eMouseEventType::MOUSE_LEFT_BUTTON_CLICKED;
            m_mouseObserver->onNotifyMouseEvent(event);
        }

        if (m_rightButtonPressed) {
            event.eventType = eMouseEventType::MOUSE_RIGHT_BUTTON_PRESSED;
            m_mouseObserver->onNotifyMouseEvent(event);
        }

        if (m_rightButtonReleased) {
            event.eventType = eMouseEventType::MOUSE_RIGHT_BUTTON_CLICKED;
            m_mouseObserver->onNotifyMouseEvent(event);
        }
    }

    // HACK HACK:
    // make -1 to -2, so that we can prevent placeIt/deployIt=false when just stopped viewport dragging
    if (m_mouseMvX2 == -1) {
        m_mouseMvX2 = -2;
    }
    if (m_mouseMvY2 == -1) {
        m_mouseMvY2 = -2;
    }
    m_didMouseMove = false;
    m_leftButtonReleased = false;
    m_leftButtonDoubleClicked = false;
    m_rightButtonReleased = false;
    m_mouseScrolledDown = false;
    m_mouseScrolledUp = false;
    m_leftButtonClickedInPreviousFrame = m_leftButtonClicked;
    m_rightButtonClickedInPreviousFrame = m_rightButtonClicked;
}

void cMouse::setCursorPosition(SDL_Window *_windows, int x, int y)
{
    float wx, wy;
    SDL_RenderCoordinatesToWindow(m_sdlDrawer->getRenderer(), static_cast<float>(x), static_cast<float>(y), &wx, &wy);
    SDL_WarpMouseInWindow(_windows, wx, wy);
    if (m_mouseObserver) {
        s_MouseEvent event {
            eMouseEventType::MOUSE_MOVED_TO,
            cPoint(x,y)};
        m_mouseObserver->onNotifyMouseEvent(event);
    }
}

bool cMouse::isOverRectangle(int x, int y, int width, int height)
{
    return cRectangle::isWithin(getX(), getY(), x, y, width, height);
}

bool cMouse::isOverRectangle(cRectangle *rectangle)
{
    if (rectangle == nullptr) return false;
    return rectangle->isPointWithin(getX(), getY());
}

/**
 * Is player moving map camera with right mouse button pressed/dragging?
 * @return
 */
bool cMouse::isMapScrolling()
{
    return m_mouseMvX1 > -1 && m_mouseMvY1 > -1 && m_mouseMvX2 > -1 && m_mouseMvY2 > -1;
}

bool cMouse::isBoxSelecting()
{
    return m_mouseCoX1 > -1 && m_mouseCoY1 > -1 &&
           m_mouseCoX2 != m_mouseCoX1 && m_mouseCoY2 != m_mouseCoY1 &&
           m_mouseCoX2 > -1 && m_mouseCoY2 > -1;
}

void cMouse::resetDragViewportInteraction()
{
    if (m_mouseMvX1 > -1 || m_mouseMvY1 > -1 || m_mouseMvX2 > -1 || m_mouseMvY2 > -1) {
        m_mouseMvX1 = -1;
        if (m_mouseMvX2 > -1) m_mouseMvX2 = -1;

        m_mouseMvY1 = -1;
        if (m_mouseMvY2 > -1) m_mouseMvY2 = -1;
    }
}

void cMouse::dragViewportInteraction()
{
    if (m_mouseMvX1 < 0 || m_mouseMvY1 < 0) {
        m_mouseMvX1 = m_coords.x;
        m_mouseMvY1 = m_coords.y;
    }
    else {
        // mouse mv 1st coordinates filled
        // when mouse is deviating from this coordinate, draw a line

        if (ABS_length(m_coords.x, m_coords.y, m_mouseMvX1, m_mouseMvY1) > 4) {
            // assign 2nd coordinates
            m_mouseMvX2 = m_coords.x;
            m_mouseMvY2 = m_coords.y;
        }
    }
}

void cMouse::boxSelectLogic(int mouseCell)
{
// When the mouse is pressed, we will check if the first coordinates are filled in
    // if so, we will update the second coordinates. If the player holds his mouse we
    // keep updating the second coordinates and create a rectangle to select units with.
    if (m_mouseCoX1 > -1 && m_mouseCoY1 > -1) {
        if (abs(m_coords.x - m_mouseCoX1) > 4 && abs(m_coords.y - m_mouseCoY1) > 4) {
            // assign 2nd coordinates
            m_mouseCoX2 = m_coords.x;
            if (m_coords.x > m_settings->getScreenW() - cSideBar::SidebarWidth) {
                m_mouseCoX2 = m_settings->getScreenW() - cSideBar::SidebarWidth - 1;
            }

            m_mouseCoY2 = m_coords.y;
            if (m_mouseCoY2 < cSideBar::TopBarHeight) {
                m_mouseCoY2 = cSideBar::TopBarHeight;
            }
        }

        // Note that we have to fix up the coordinates when checking 'within border'
        // for units (when X2 < X1 for example!)
    }
    else if (mouseCell > -1) {
        // no first coordinates set, so do that here.
        m_mouseCoX1 = m_coords.x;
        m_mouseCoY1 = m_coords.y;
    }
}

cRectangle cMouse::getBoxSelectRectangle()
{
    int min_x, min_y;
    int max_x, max_y;

    // sort out borders:
    if (m_mouseCoX1 < m_mouseCoX2) {
        min_x = m_mouseCoX1;
        max_x = m_mouseCoX2;
    }
    else {
        max_x = m_mouseCoX1;
        min_x = m_mouseCoX2;
    }

    // Y coordinates
    if (m_mouseCoY1 < m_mouseCoY2) {
        min_y = m_mouseCoY1;
        max_y = m_mouseCoY2;
    }
    else {
        max_y = m_mouseCoY1;
        min_y = m_mouseCoY2;
    }
    return cRectangle(min_x, min_y, (max_x-min_x), (max_y-min_y));
}

void cMouse::resetBoxSelect()
{
    m_mouseCoX1 = -1;
    m_mouseCoY1 = -1;
    m_mouseCoX2 = -1;
    m_mouseCoY2 = -1;
}

bool cMouse::isTile(eMouseTile value)
{
    return m_mouseTile == value;
}

void cMouse::setMouseObserver(cInputObserver *mouseObserver)
{
    m_mouseObserver = mouseObserver;
    d2tm_assert(m_mouseObserver != nullptr);
}


void cMouse::draw(bool overMountain)
{
    int mouseDrawX = m_coords.x;
    int mouseDrawY = m_coords.y;

    if (!m_tileTexturesResolved) {
        resolveTileTextures();
    }
    const eMouseTile tile = drawableTile();

    {
        // adjust coordinates of drawing according to the specific mouse sprite/tile
        if (tile == eMouseTile::DOWN || tile == eMouseTile::DOWN_LEFT) {
            mouseDrawY -= 16;
        }
        else if (tile == eMouseTile::RIGHT || tile == eMouseTile::UP_RIGHT) {
            mouseDrawX -= 16;
        }
        else if (tile == eMouseTile::DOWN_RIGHT) {
            mouseDrawX -= 16;
            mouseDrawY -= 16;
        }
        else if (tile == eMouseTile::MOVE || tile == eMouseTile::RALLY) {
            mouseDrawX -= 16;
            mouseDrawY -= 16;
        }
        else if (tile == eMouseTile::ATTACK) {
            mouseDrawX -= 16;
            mouseDrawY -= 16;
        }
        else if (tile == eMouseTile::REPAIR) {
            mouseDrawX -= 16;
            mouseDrawY -= 16;
        }
        else if (tile == eMouseTile::FORBIDDEN) {
            mouseDrawX -= 16;
            mouseDrawY -= 16;
        }
        else if (tile == eMouseTile::PICK) {
            mouseDrawX -= 16;
            mouseDrawY -= 16;
        }
        else {
        }
    }

    auto gfxdata = m_ctx->getGraphicsContext()->gfxdata;
    Texture *cursor = gfxdata->getTexture(m_tileTextures[static_cast<size_t>(tile)]);
    if (cursor && cursor->tex) {
        // drop shadow: the same texture tinted black and half transparent
        const cPoint offset = overMountain ? m_settings->getCursorShadowOffsetMountain()
                                           : m_settings->getCursorShadowOffset();
        SDL_SetTextureColorMod(cursor->tex.get(), 0, 0, 0);
        m_sdlDrawer->renderSprite(cursor, mouseDrawX + offset.x, mouseDrawY + offset.y, 128);
        SDL_SetTextureColorMod(cursor->tex.get(), 255, 255, 255);
    }
    m_sdlDrawer->renderSprite(cursor, mouseDrawX, mouseDrawY);
}

bool cMouse::isNormalRightClick()
{
    // < -1 means we have had this evaluation before :/
    // poor man's solution as opposed to events
    return m_mouseMvX2 < -1 && m_mouseMvY2 < -1;
}

int cMouse::getMouseDragDeltaX()
{
    return m_mouseMvX2 - m_mouseMvX1;
}

int cMouse::getMouseDragDeltaY()
{
    return m_mouseMvY2 - m_mouseMvY1;
}

cPoint cMouse::getMouseCoords() {
    return cPoint(getX(), getY());
}

cPoint cMouse::getDragLineStartPoint()
{
    return cPoint(m_mouseMvX1, m_mouseMvY1);
}

cPoint cMouse::getDragLineEndPoint()
{
    return cPoint(m_mouseMvX2, m_mouseMvY2);
}

void cMouse::resolveTileTextures()
{
    auto gfxdata = m_ctx->getGraphicsContext()->gfxdata;
    // in the order of eMouseTile
    constexpr std::array<std::string_view, 15> names = {
        "MOUSE_NORMAL", "MOUSE_DOWN", "MOUSE_RIGHT", "MOUSE_LEFT",
        "MOUSE_UP", "MOUSE_MOVE", "MOUSE_RALLY", "MOUSE_ATTACK",
        "MOUSE_REPAIR", "MOUSE_FORBIDDEN", "MOUSE_PICK",
        "MOUSE_UP_LEFT", "MOUSE_UP_RIGHT", "MOUSE_DOWN_LEFT", "MOUSE_DOWN_RIGHT"
    };
    for (size_t i = 0; i < names.size(); i++) {
        m_tileTextures[i] = gfxdata->getTextureID(names[i]);
    }
    m_tileTexturesResolved = true;
}

eMouseTile cMouse::drawableTile() const
{
    if (m_tileTextures[static_cast<size_t>(m_mouseTile)] != TextureID::invalid) return m_mouseTile;
    // a graphics pack without the diagonal sprites shows the vertical scroll arrow instead
    switch (m_mouseTile) {
        case eMouseTile::UP_LEFT:
        case eMouseTile::UP_RIGHT:
            return eMouseTile::UP;
        case eMouseTile::DOWN_LEFT:
        case eMouseTile::DOWN_RIGHT:
            return eMouseTile::DOWN;
        default:
            return m_mouseTile;
    }
}

void cMouse::setTile(eMouseTile value)
{
    if (value != m_mouseTile) {
        Logger::info(COMP_NONE, "cMouse::setTile", "Changing mouse tile from {} to {}", mouseTileName(m_mouseTile), mouseTileName(value));
        m_mouseTile = value;
    }
}

std::string cMouse::mouseTileName(eMouseTile tile)
{
    switch (tile) {
        case eMouseTile::NORMAL: return "MOUSE_NORMAL";
        case eMouseTile::DOWN: return "MOUSE_DOWN";
        case eMouseTile::RIGHT: return "MOUSE_RIGHT";
        case eMouseTile::LEFT: return "MOUSE_LEFT";
        case eMouseTile::UP: return "MOUSE_UP";
        case eMouseTile::MOVE: return "MOUSE_MOVE";
        case eMouseTile::RALLY: return "MOUSE_RALLY";
        case eMouseTile::ATTACK: return "MOUSE_ATTACK";
        case eMouseTile::REPAIR: return "MOUSE_REPAIR";
        case eMouseTile::FORBIDDEN: return "MOUSE_FORBIDDEN";
        case eMouseTile::PICK: return "MOUSE_PICK";
        case eMouseTile::UP_LEFT: return "MOUSE_UP_LEFT";
        case eMouseTile::UP_RIGHT: return "MOUSE_UP_RIGHT";
        case eMouseTile::DOWN_LEFT: return "MOUSE_DOWN_LEFT";
        case eMouseTile::DOWN_RIGHT: return "MOUSE_DOWN_RIGHT";
    }
    return "UNKNOWN";
}
