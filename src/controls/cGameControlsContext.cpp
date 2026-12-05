/**
 * @file cGameControlsContext.cpp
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

#include "cGameControlsContext.h"
#include "controls/eMouseTile.h"
#include "game/cGameSettings.h"
#include "gameobjects/structures/cAbstractStructure.h"
#include "gameobjects/structures/cStructures.h"
#include "gameobjects/units/cUnits.h"
#include "gameobjects/map/cMap.h"
#include "managers/cDrawManager.h"
#include "gameobjects/map/cMapCamera.h"
#include "context/cInfoContext.h"
#include "context/cGameObjectContext.h"
#include "include/sGameServices.h"
#include "utils/cStructureUtils.h"
#include "utils/Log.h"
#include "context/GameContext.hpp"

#include "controls/mousestates/cMouseNormalState.h"
#include "controls/mousestates/cMouseUnitsSelectedState.h"
#include "controls/mousestates/cMouseRepairState.h"
#include "controls/mousestates/cMousePlaceState.h"
#include "controls/mousestates/cMouseDeployState.h"

#include "include/cAssert.h"
#include "drawers/cMiniMapDrawer.h"
#include "sidebar/cSideBar.h"

cGameControlsContext::cGameControlsContext(cPlayer *player, cMouse *mouse) :
    m_mouseHoveringOverStructureId(-1),
    m_mouseHoveringOverUnitId(-1),
    m_mouseOnBattleField(false),
    m_mouseCell(-99),
    m_mouseCellClamped(0),
    m_player(player),
    m_state(MOUSESTATE_SELECT),
    m_prevState(MOUSESTATE_SELECT),
    m_prevStateBeforeRepair(MOUSESTATE_SELECT),
    m_prevStateBeforeDeploy(MOUSESTATE_SELECT),
    m_mouse(mouse),
    m_mouseNormalState(std::make_unique<cMouseNormalState>(player, this, m_mouse)),
    m_mouseUnitsSelectedState(std::make_unique<cMouseUnitsSelectedState>(player, this, m_mouse)),
    m_mouseRepairState(std::make_unique<cMouseRepairState>(player, this, m_mouse)),
    m_mousePlaceState(std::make_unique<cMousePlaceState>(player, this, m_mouse)),
    m_mouseDeployState(std::make_unique<cMouseDeployState>(player, this, m_mouse)),
    m_prevTickMouseAtBattleField(false)
{
    d2tm_assert(player!=nullptr && "Expected player in cGameControlsContext constructor");
    d2tm_assert(mouse!=nullptr && "Expected mouse in cGameControlsContext constructor");
}

cGameControlsContext::~cGameControlsContext()
{
    // not owner
    m_player = nullptr;
    m_mouse = nullptr;

    // smart pointers handle cleanup
}

void cGameControlsContext::serviceInit(sGameServices *services)
{
    m_objects = services->objects;
    m_mapCamera = services->mapCamera;
    m_settings = services->settings;
    m_drawManager = services->drawManager;
    m_eventEmitter = services->eventEmitter;
    m_structureUtils = services->structureUtils;
    m_infos = services->info;
    m_audioContext = services->ctx->getAudioContext();
    m_mapViewport = services->mapViewport;
    m_mouseNormalState->resolveSounds(m_audioContext);
    m_mousePlaceState->resolveSounds(m_audioContext);
}

void cGameControlsContext::updateMouseCell(const cPoint &coords)
{
    if (coords.y < cSideBar::TopBarHeight) {
        m_mouseCell = MOUSE_CELL_HOVER_TOPBAR; // at the top bar or higher, so no mouse cell id.
        m_mouseOnBattleField = false;
        return;
    }

    if (m_drawManager->getMiniMapDrawer()->isMouseOver()) {
        m_mouseCell = MOUSE_CELL_HOVER_MINIMAP; // on minimap
        m_mouseOnBattleField = false;
        return;
    }

    if (coords.x > (m_settings->getScreenW() - cSideBar::SidebarWidth)) {
        m_mouseCell = MOUSE_CELL_HOVER_SIDEBAR; // on sidebar
        m_mouseOnBattleField = false;
        return;
    }
    m_mouseOnBattleField = true;
    m_mouseCell = getMouseCellFromScreen(coords.x, coords.y);
    if (m_mouseCell < 0) { // clamp mouse cell to map
        m_mouseCellClamped = getMouseCellFromScreenClamped(coords.x, coords.y);
    }
}

int cGameControlsContext::getMouseCellFromScreen(int mouseX, int mouseY) const
{
    int absMapX = m_mapCamera->getAbsMapMouseX(mouseX);
    int absMapY = m_mapCamera->getAbsMapMouseY(mouseY);
    return m_mapCamera->getCellFromAbsolutePosition(absMapX, absMapY);
}

int cGameControlsContext::getMouseCellFromScreenClamped(int mouseX, int mouseY) const
{
    int absMapX = m_mapCamera->getAbsMapMouseX(mouseX);
    int absMapY = m_mapCamera->getAbsMapMouseY(mouseY);
    return m_mapCamera->getCellFromAbsolutePositionClamped(absMapX, absMapY);
}

void cGameControlsContext::determineHoveringOverStructureId()
{
    m_mouseHoveringOverStructureId = -1;

    if (!m_objects->getMap()->isVisible(m_mouseCell, this->m_player)) {
        return; // cell not visible
    }

    int structureId = m_objects->getMap()->getCellIdStructuresLayer(m_mouseCell);
    if (structureId > -1) {
        cAbstractStructure *pStructure = m_objects->getStructures()[structureId];
        if (pStructure && m_objects->getMap()->isHiddenByFogOfWar(pStructure)) {
            return; // hidden in the fog of war, only a remembered (visual) structure is shown there
        }
    }
    m_mouseHoveringOverStructureId = structureId;
}

void cGameControlsContext::determineHoveringOverUnitId()
{
    if (m_mouseHoveringOverUnitId > -1) {
        cUnit *aUnit = m_objects->getUnit(m_mouseHoveringOverUnitId);
        if (aUnit->isValid()) {
            aUnit->rendering.bHovered = false;
        }
    }
    m_mouseHoveringOverUnitId = getIdOfUnitWhereMouseHovers();

    if (m_mouseHoveringOverUnitId > -1) {
        cUnit *aUnit = m_objects->getUnit(m_mouseHoveringOverUnitId);
        if (aUnit->isValid()) {
            aUnit->rendering.bHovered = true;
        }
    }
}

// Looked up on every call: a unit can die, hide or move while the mouse rests, so a remembered id goes stale.
int cGameControlsContext::getIdOfUnitWhereMouseHovers() const
{
    int mc = getMouseCell();
    tCell *cellOfMouse = m_objects->getMap()->getCell(mc);
    if (cellOfMouse == nullptr) return -1; // mouse is not on battlefield

    if (!m_objects->getMap()->isVisible(mc, this->m_player)) {
        return -1; // cell not visible
    }

    int unitId = -1;
    if (cellOfMouse->id[MAPID_UNITS] > -1) {
        int iUnitId = cellOfMouse->id[MAPID_UNITS];

        if (!m_objects->getUnit(iUnitId)->isHidden()) {
            unitId = iUnitId;
        }

    }
    else if (cellOfMouse->id[MAPID_WORMS] > -1) {
        unitId = cellOfMouse->id[MAPID_WORMS];
    }

    if (unitId > -1 && m_objects->getMap()->isHiddenByFogOfWar(m_objects->getUnit(unitId))) {
        return -1; // hidden in the fog of war
    }
    return unitId;
}

cAbstractStructure *cGameControlsContext::getStructurePointerWhereMouseHovers() const
{
    if (m_mouseHoveringOverStructureId < 0) {
        return nullptr;
    }
    return m_objects->getStructures()[m_mouseHoveringOverStructureId];
}

void cGameControlsContext::onMouseMovedTo(const s_MouseEvent &event)
{
    updateMouseCell(event.coords);
    bool mouseOnBattleField = isMouseOnBattleField();
    if (mouseOnBattleField) {
        determineHoveringOverStructureId();
        determineHoveringOverUnitId();

        if (!m_prevTickMouseAtBattleField) {
            onFocusMouseStateEvent();
        }
    }
    else {
        m_mouseHoveringOverStructureId = -1;

        if (m_prevTickMouseAtBattleField) {
            onBlurMouseStateEvent();
        }
    }

    // remember state
    m_prevTickMouseAtBattleField = mouseOnBattleField;
}

void cGameControlsContext::onNotifyMouseEvent(const s_MouseEvent &event)
{
    if (event.eventType == eMouseEventType::MOUSE_MOVED_TO) {
        onMouseMovedTo(event);
    }

    // mouse states only apply to battlefield (for now)
    onNotifyMouseStateEvent(event);

    if (isMouseOnBattleField() || m_state != MOUSESTATE_UNITS_SELECTED ||
        event.eventType == eMouseEventType::MOUSE_RIGHT_BUTTON_CLICKED) {
        m_orderCursor.reset();
    }

    if (!isMouseOnBattleField()) {
        if (event.eventType == eMouseEventType::MOUSE_RIGHT_BUTTON_CLICKED) {
            m_mouseUnitsSelectedState->cancelAttackOrder();
        }
        m_mouse->setTile(m_orderCursor.value_or(eMouseTile::NORMAL));
    }

}

bool cGameControlsContext::isMouseOnBattleField() const
{
    return m_mouseOnBattleField;
}

void cGameControlsContext::onNotifyMouseStateEvent(const s_MouseEvent &event)
{
    if (isMouseOnBattleField()) {
        switch (m_state) {
            case MOUSESTATE_SELECT:
                m_mouseNormalState->onNotifyMouseEvent(event);
                break;
            case MOUSESTATE_UNITS_SELECTED:
                m_mouseUnitsSelectedState->onNotifyMouseEvent(event);
                break;
            case MOUSESTATE_REPAIR:
                m_mouseRepairState->onNotifyMouseEvent(event);
                break;
            case MOUSESTATE_PLACE:
                m_mousePlaceState->onNotifyMouseEvent(event);
                break;
            case MOUSESTATE_DEPLOY:
                m_mouseDeployState->onNotifyMouseEvent(event);
                break;
        }
    }
    else {
        // if
    }
}

void cGameControlsContext::onNotifyKeyboardEvent(const cKeyboardEvent &event)
{
    switch (m_state) {
        case MOUSESTATE_SELECT:
            m_mouseNormalState->onNotifyKeyboardEvent(event);
            break;
        case MOUSESTATE_UNITS_SELECTED:
            m_mouseUnitsSelectedState->onNotifyKeyboardEvent(event);
            break;
        case MOUSESTATE_REPAIR:
            m_mouseRepairState->onNotifyKeyboardEvent(event);
            break;
        case MOUSESTATE_PLACE:
            m_mousePlaceState->onNotifyKeyboardEvent(event);
            break;
        case MOUSESTATE_DEPLOY:
            m_mouseDeployState->onNotifyKeyboardEvent(event);
            break;
    }
}

void cGameControlsContext::showMoveCursor()
{
    if (m_state != MOUSESTATE_UNITS_SELECTED) return;
    m_mouseUnitsSelectedState->cancelAttackOrder();
    m_orderCursor = eMouseTile::MOVE;
    m_mouse->setTile(eMouseTile::MOVE);
}

void cGameControlsContext::orderAttack()
{
    if (m_state != MOUSESTATE_UNITS_SELECTED) return;
    m_mouseUnitsSelectedState->orderAttack();
    m_orderCursor = eMouseTile::ATTACK;
    m_mouse->setTile(eMouseTile::ATTACK);
}

void cGameControlsContext::orderRepair()
{
    if (m_state != MOUSESTATE_UNITS_SELECTED) return;
    m_mouseUnitsSelectedState->repairSelectedUnits();
}

void cGameControlsContext::orderSelfDestruct()
{
    if (m_state != MOUSESTATE_UNITS_SELECTED) return;
    m_mouseUnitsSelectedState->selfDestructSelectedDevastators();
}

void cGameControlsContext::setMouseState(eMouseState newState)
{
    if (newState != m_state) {
        // Remember previous state as long as it is not the PLACE state, since we can't go back to that state
        if (m_state != eMouseState::MOUSESTATE_PLACE) {
            m_prevState = m_state;
            if (newState == eMouseState::MOUSESTATE_REPAIR) {
                m_prevStateBeforeRepair = m_state;
            }
            if (newState == eMouseState::MOUSESTATE_DEPLOY) {
                m_prevStateBeforeDeploy = m_state;
            }
        }

        // we might get into a situation where our previous state was repair state, and we get into
        // repair state again (ie, Repair->Place->Repair state). In that case, we override the 'prevState'
        // with the 'prevStateBeforeRepair'.
        // since we don't have a real 'history' or 'stack' of mouse states, this is for now good enough.
        if (newState == m_prevState && newState == eMouseState::MOUSESTATE_REPAIR) {
            m_prevState = m_prevStateBeforeRepair;
        }

        // same for Deploy->Place->Deploy: the previous state must never equal the new state, otherwise
        // going back to the previous state is a no-op and the mouse is stuck in deploy state.
        if (newState == m_prevState && newState == eMouseState::MOUSESTATE_DEPLOY) {
            m_prevState = m_prevStateBeforeDeploy;
        }

        Logger::info(COMP_NONE, "cGameControlsContext::setMouseState", "changing state from [{}] to [{}] (prevState=[{}], prevStateBeforeRepair=[{}])", mouseStateString(m_state), mouseStateString(newState), mouseStateString(m_prevState), mouseStateString(m_prevStateBeforeRepair));
        onBlurMouseStateEvent();
        m_state = newState;
        switch (m_state) {
            case MOUSESTATE_SELECT:
                m_mouseNormalState->onStateSet();
                break;
            case MOUSESTATE_UNITS_SELECTED:
                m_mouseUnitsSelectedState->onStateSet();
                break;
            case MOUSESTATE_REPAIR:
                m_mouseRepairState->onStateSet();
                break;
            case MOUSESTATE_PLACE:
                m_mousePlaceState->onStateSet();
                break;
            case MOUSESTATE_DEPLOY:
                m_mouseDeployState->onStateSet();
                break;
        }
    }
}

void cGameControlsContext::toPreviousState()
{
    setMouseState(m_prevState);
}

bool cGameControlsContext::isState(eMouseState other) const
{
    return this->m_state == other;
}

void cGameControlsContext::onBlurMouseStateEvent()
{
    switch (m_state) {
        case MOUSESTATE_SELECT:
            m_mouseNormalState->onBlur();
            break;
        case MOUSESTATE_UNITS_SELECTED:
            m_mouseUnitsSelectedState->onBlur();
            break;
        case MOUSESTATE_REPAIR:
            m_mouseRepairState->onBlur();
            break;
        case MOUSESTATE_PLACE:
            m_mousePlaceState->onBlur();
            break;
        case MOUSESTATE_DEPLOY:
            m_mouseDeployState->onBlur();
            break;
    }
}

void cGameControlsContext::onFocusMouseStateEvent()
{
    switch (m_state) {
        case MOUSESTATE_SELECT:
            m_mouseNormalState->onFocus();
            break;
        case MOUSESTATE_UNITS_SELECTED:
            m_mouseUnitsSelectedState->onFocus();
            break;
        case MOUSESTATE_REPAIR:
            m_mouseRepairState->onFocus();
            break;
        case MOUSESTATE_PLACE:
            m_mousePlaceState->onFocus();
            break;
        case MOUSESTATE_DEPLOY:
            m_mouseDeployState->onFocus();
            break;
    }
}

void cGameControlsContext::onNotifyGameEvent(const s_GameEvent &event)
{
    switch (m_state) {
        case MOUSESTATE_SELECT:
            m_mouseNormalState->onNotifyGameEvent(event);
            break;
        case MOUSESTATE_UNITS_SELECTED:
            m_mouseUnitsSelectedState->onNotifyGameEvent(event);
            break;
        case MOUSESTATE_REPAIR:
            m_mouseRepairState->onNotifyGameEvent(event);
            break;
        case MOUSESTATE_PLACE:
            m_mousePlaceState->onNotifyGameEvent(event);
            break;
        case MOUSESTATE_DEPLOY:
            m_mouseDeployState->onNotifyGameEvent(event);
            break;
    }
}
