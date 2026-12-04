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

#include "drawers/SDLDrawer.hpp"
#include "include/Texture.hpp"
#include "sidebar/cSideBar.h"

namespace {

constexpr int Columns = 3;
constexpr int Rows = 3;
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
}

void IconSlotPanel::draw(Texture *horizontalCandybar, Texture *candybarBall) const
{
    m_sdlDrawer->renderRectFillColor(m_x, m_y, cSideBar::SidebarWidthWithoutCandyBar, PanelHeight, Color{48, 28, 0, 255});
    // one pixel to the left, so it connects to the vertical candybar (like the bar below the minimap)
    m_sdlDrawer->renderSprite(horizontalCandybar, m_x - 1, m_y);
    // orb where it meets the vertical candybar, placed like the one below the minimap
    m_sdlDrawer->renderSprite(candybarBall, m_x - cSideBar::VerticalCandyBarWidth, m_y - 8);

    const int gridY = m_y + cSideBar::HorizontalCandyBarHeight;
    for (int row = 0; row < Rows; row++) {
        for (int column = 0; column < Columns; column++) {
            const int iconX = m_x + 2 + (column * SlotWidth);
            const int iconY = gridY + 1 + (row * SlotHeight);
            // dummy icon
            m_sdlDrawer->renderRectFillColor(iconX, iconY, IconWidth, IconHeight, Color{89, 56, 0, 255});
            m_sdlDrawer->renderRectColor(iconX, iconY, IconWidth, IconHeight, Color{214, 149, 20, 255});
        }
    }
}
