/**
 * @file IconSlotPanel.cpp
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

#include "IconSlotPanel.hpp"

#include "controls/sMouseEvent.h"
#include "drawers/SDLDrawer.hpp"
#include "include/cAssert.h"
#include "include/Texture.hpp"
#include "include/Texture.hpp"
#include "sidebar/cSideBar.h"

#include <utility>

namespace {

constexpr int Columns = 3;
constexpr int Rows = IconSlotPanel::SlotCount / Columns;
constexpr int IconWidth = 63;
constexpr int IconHeight = 47;
constexpr int SlotWidth = 66;  // same spacing as the build menu
constexpr int SlotHeight = 50;
constexpr int PanelHeight = cSideBar::HorizontalCandyBarHeight + (Rows * SlotHeight);

}

IconSlotPanel::IconSlotPanel(SDLDrawer *sdlDrawer, int screenWidth, int screenHeight) :
    m_sdlDrawer(sdlDrawer),
    m_x(screenWidth - cSideBar::SidebarWidthWithoutCandyBar),
    m_y(screenHeight - PanelHeight)
{
    const int gridY = m_y + cSideBar::HorizontalCandyBarHeight;
    for (int i = 0; i < SlotCount; i++) {
        const int iconX = m_x + 2 + ((i % Columns) * SlotWidth);
        const int iconY = gridY + 1 + ((i / Columns) * SlotHeight);
        m_slots[i].area = cRectangle(iconX, iconY, IconWidth, IconHeight);
    }
}

void IconSlotPanel::setIcon(int slot, Texture *texture, Texture *pressed, Action action)
{
    d2tm_assert(slot >= 0 && slot < SlotCount);
    m_slots[slot].texture = texture;
    m_slots[slot].pressed = pressed;
    m_slots[slot].action = std::move(action);
}

void IconSlotPanel::setSelectedUnit(std::optional<int> unitId)
{
    m_selectedUnitId = unitId;
    if (!unitId) {
        m_lastClickedSlot.reset();
    }
}

void IconSlotPanel::onNotifyMouseEvent(const s_MouseEvent &event)
{
    const bool leftClick = event.eventType == eMouseEventType::MOUSE_LEFT_BUTTON_CLICKED ||
                           event.eventType == eMouseEventType::MOUSE_LEFT_BUTTON_DOUBLE_CLICKED;
    if (!leftClick || !isVisible()) return;

    for (int i = 0; i < SlotCount; i++) {
        const auto &slot = m_slots[i];
        if (slot.texture && slot.area.isPointWithin(event.coords.x, event.coords.y)) {
            m_lastClickedSlot = i;
            if (slot.action) {
                slot.action(*m_selectedUnitId);
            }
            return;
        }
    }
}

void IconSlotPanel::draw(Texture *horizontalCandybar, Texture *leftEnd, Texture *rightEnd, Texture *tinyCandybarBall) const
{
    if (!isVisible()) return;

    m_sdlDrawer->renderRectFillColor(m_x, m_y, cSideBar::SidebarWidthWithoutCandyBar, PanelHeight, Color{48, 28, 0, 255});
    // same position as the bar below the minimap: one pixel to the right of the vertical candybar
    m_sdlDrawer->renderRectFillColor(m_x, m_y, 1, cSideBar::HorizontalCandyBarHeight, Color::Black);
    m_sdlDrawer->renderSprite(horizontalCandybar, m_x + 1, m_y);
    m_sdlDrawer->renderSprite(leftEnd, m_x + 1, m_y);
    m_sdlDrawer->renderSprite(rightEnd, m_x + cSideBar::SidebarWidthWithoutCandyBar - rightEnd->w, m_y);
    // orb in the gap of the vertical candybar, centered on both bars
    const int orbX = m_x - (cSideBar::VerticalCandyBarWidth / 2) - (tinyCandybarBall->w / 2);
    const int orbY = m_y + (cSideBar::HorizontalCandyBarHeight / 2) - (tinyCandybarBall->h / 2);
    m_sdlDrawer->renderSprite(tinyCandybarBall, orbX, orbY);

    for (int i = 0; i < SlotCount; i++) {
        const auto &slot = m_slots[i];
        if (slot.texture) {
            Texture *texture = m_lastClickedSlot == i ? slot.pressed : slot.texture;
            m_sdlDrawer->renderStrechFullSprite(texture, slot.area);
        } else {
            // dummy icon
            m_sdlDrawer->renderRectFillColor(slot.area, Color{89, 56, 0, 255});
            m_sdlDrawer->renderRectColor(slot.area, Color{214, 149, 20, 255});
        }
    }
}

bool IconSlotPanel::isOverIcon(const cPoint &point) const
{
    if (!isVisible()) return false;

    for (const auto &slot : m_slots) {
        if (slot.texture && slot.area.isPointWithin(point.x, point.y)) return true;
    }
    return false;
}
