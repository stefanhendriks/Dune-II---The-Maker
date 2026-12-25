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

#include "utils/cRectangle.h"

#include <array>
#include <functional>
#include <optional>

class SDLDrawer;
class Texture;
struct s_MouseEvent;

// Panel in the bottom right corner of the screen with a 3x3 grid of icon slots. Empty slots show a dummy.
// Only visible, and only clickable, while a unit is selected.
class IconSlotPanel {
public:
    static constexpr int SlotCount = 9;

    // run when an icon is clicked, receives the id of the selected unit
    using Action = std::function<void(int unitId)>;

    IconSlotPanel(SDLDrawer *sdlDrawer, int screenWidth, int screenHeight);

    void draw(Texture *horizontalCandybar, Texture *leftEnd, Texture *rightEnd, Texture *tinyCandybarBall) const;

    // slot is 0 to SlotCount-1, row by row; the textures are not owned by the panel.
    // pressed is shown while this is the slot clicked last
    void setIcon(int slot, Texture *texture, Texture *pressed, Action action);

    void setSelectedUnit(std::optional<int> unitId);

    bool isVisible() const { return m_selectedUnitId.has_value(); }

    // top of the panel, where its horizontal candybar is
    int getY() const { return m_y; }

    void onNotifyMouseEvent(const s_MouseEvent &event);

    // true when the point is on a slot which holds an icon
    bool isOverIcon(const cPoint &point) const;

private:
    struct s_Slot {
        cRectangle area;
        Texture *texture = nullptr;
        Texture *pressed = nullptr;
        Action action;
    };

    SDLDrawer *m_sdlDrawer;
    int m_x;
    int m_y;
    std::array<s_Slot, SlotCount> m_slots;
    std::optional<int> m_selectedUnitId;
    std::optional<int> m_lastClickedSlot; // shown pressed
};
