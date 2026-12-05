/**
 * @file cGameControlsContext.h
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

#include <memory>
#include <optional>

// this class holds the game controls context. This means, the updateMouseAndKeyboardStateAndGamePlaying() method
// will check how the mouse is positioned in this particular frame. It then updates any ids, or other relevant data.
//
// For instance, this class knows if a mouse is hovering above a structure, or a unit. The sidebar
// or above the minimap. It also knows if an order has been issued (attack, move, repair, etc).
//
// a context belongs to a player

#include "controls/mousestates/eMouseStates.h"
#include "controls/cMouse.h"
#include "controls/eMouseTile.h"
#include "observers/cInputObserver.h"
#include "observers/cScenarioObserver.h"

class cPlayer;

// Forward declarations for mouse states
class cMouseNormalState;
class cMouseUnitsSelectedState;
class cMouseRepairState;
class cMousePlaceState;
class cMouseDeployState;

class cAbstractStructure;
class cGameObjectContext;
class cMapCamera;
class cGameSettings;
class cDrawManager;
class cRectangle;
class cEventEmitter;
class cStructureUtils;
class cInfoContext;
class AudioContext;
struct sGameServices;

class cGameControlsContext : public cInputObserver, cScenarioObserver {
public:
    explicit cGameControlsContext(cPlayer *player, cMouse *mouse);
    ~cGameControlsContext() override;

    void serviceInit(sGameServices *services);

    cGameObjectContext *getObjects() const { return m_objects; }
    cMapCamera *getMapCamera() const { return m_mapCamera; }
    cGameSettings *getSettings() const { return m_settings; }
    cDrawManager *getDrawManager() const { return m_drawManager; }
    cEventEmitter *getEventEmitter() const { return m_eventEmitter; }
    cStructureUtils *getStructureUtils() const { return m_structureUtils; }
    cInfoContext *getInfos() const { return m_infos; }
    AudioContext *getAudioContext() const { return m_audioContext; }
    cRectangle *getMapViewport() const { return m_mapViewport; }

    int getIdOfStructureWhereMouseHovers() const {
        return m_mouseHoveringOverStructureId;
    }
    int getIdOfUnitWhereMouseHovers() const;

    int getMouseCell() const {
        return m_mouseCell;
    }
    int getMouseCellClamped() const {
        return m_mouseCellClamped;
    }

    bool isMouseOverStructure() const {
        return m_mouseHoveringOverStructureId > -1;
    }
    bool isMouseOverUnit() const {
        return getIdOfUnitWhereMouseHovers() > -1;
    }

    bool isMouseOnSidebar() const {
        return m_mouseCell == MOUSE_CELL_HOVER_SIDEBAR;
    }
    bool isMouseOnTopBar() const {
        return m_mouseCell == MOUSE_CELL_HOVER_TOPBAR;
    }
    bool isMouseOnMiniMap() const {
        return m_mouseCell == MOUSE_CELL_HOVER_MINIMAP;
    }
    bool isMouseOnSidebarOrMinimap() const {
        return isMouseOnSidebar() || isMouseOnMiniMap();
    }

    bool isMouseOnBattleField() const;

    bool isMouseRightButtonPressed() const{
        return m_mouse->isRightButtonPressed();
    }

    cAbstractStructure *getStructurePointerWhereMouseHovers() const;

    int getMouseCellFromScreen(int mouseX, int mouseY) const;
    int getMouseCellFromScreenClamped(int mouseX, int mouseY) const;

    void onNotifyMouseEvent(const s_MouseEvent &event) override;
    void onNotifyKeyboardEvent(const cKeyboardEvent &event) override;
    void onNotifyGameEvent(const s_GameEvent &event) override;

    void setMouseState(eMouseState newState);

    void toPreviousState();

    // orders for the selected units. The move and attack cursor stay while the mouse is off the battlefield
    void showMoveCursor();
    void orderAttack();
    void orderRepair();
    void orderSelfDestruct();

    bool isState(eMouseState other) const;

    void onFocusMouseStateEvent();

protected:
    void determineHoveringOverStructureId();
    void determineHoveringOverUnitId();

private:
    int m_mouseHoveringOverStructureId;
    int m_mouseHoveringOverUnitId; // the unit marked as hovered at the last mouse move
    bool m_mouseOnBattleField;
    std::optional<eMouseTile> m_orderCursor; // shown while off the battlefield

    // on what cell is the mouse hovering
    int m_mouseCell;
    int m_mouseCellClamped;

    // context belongs to specific player
    cPlayer *m_player;

    // the state to direct events to
    eMouseState m_state;
    eMouseState m_prevState;             // used to switch back previous state (ie from Place, or Repair mode)
    eMouseState m_prevStateBeforeRepair; // the state before repair mode only, used when Place/Repair mode is used
    eMouseState m_prevStateBeforeDeploy; // the state before deploy mode only, used when Deploy->Place->Deploy happens
    // in conjunction

    cMouse *m_mouse;

    cGameObjectContext *m_objects = nullptr;
    cMapCamera *m_mapCamera = nullptr;
    cGameSettings *m_settings = nullptr;
    cDrawManager *m_drawManager = nullptr;
    cEventEmitter *m_eventEmitter = nullptr;
    cStructureUtils *m_structureUtils = nullptr;
    cInfoContext *m_infos = nullptr;
    AudioContext *m_audioContext = nullptr;
    cRectangle *m_mapViewport = nullptr;

    // the states, initialized once to save a lot of construct/destructs (and make it possible
    // to switch between states without needing to restore 'state' within the state object)
    std::unique_ptr<cMouseNormalState> m_mouseNormalState;
    std::unique_ptr<cMouseUnitsSelectedState> m_mouseUnitsSelectedState;
    std::unique_ptr<cMouseRepairState> m_mouseRepairState;
    std::unique_ptr<cMousePlaceState> m_mousePlaceState;
    std::unique_ptr<cMouseDeployState> m_mouseDeployState;

    //
    bool m_prevTickMouseAtBattleField;

    // mouse state
    void onNotifyMouseStateEvent(const s_MouseEvent &event);
    void onBlurMouseStateEvent();
    void onMouseMovedTo(const s_MouseEvent &event);
    void updateMouseCell(const cPoint &coords);

    static constexpr int MOUSE_CELL_HOVER_TOPBAR = -1;
    static constexpr int MOUSE_CELL_HOVER_MINIMAP = -2;
    static constexpr int MOUSE_CELL_HOVER_SIDEBAR = -3;
};
