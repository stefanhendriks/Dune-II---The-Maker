/**
 * @file IconSlotPanel.hpp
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

#pragma once

class SDLDrawer;
class Texture;

// Panel in the bottom right corner of the screen with a 3x3 grid of (for now dummy) icon slots.
class IconSlotPanel {
public:
    IconSlotPanel(SDLDrawer *sdlDrawer, int screenWidth, int screenHeight);

    void draw(Texture *horizontalCandybar, Texture *candybarBall) const;

private:
    SDLDrawer *m_sdlDrawer;
    int m_x;
    int m_y;
};
