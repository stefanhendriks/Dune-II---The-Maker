/**
 * @file cMouseNormalState.cpp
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

#include "cMouseNormalState.h"
#include "controls/eMouseTile.h"

#include "controls/cGameControlsContext.h"
#include "controls/eKeyAction.h"

#include "utils/cRectangle.h"
#include "utils/cSoundPlayer.h"
#include "managers/cDrawManager.h"
#include "context/AudioContext.hpp"
#include "gameobjects/units/cUnit.h"
#include "gameobjects/structures/cAbstractStructure.h"
#include "gameobjects/players/cPlayer.h"



#include "utils/Log.h"
#include "context/cInfoContext.h"
#include "context/cGameObjectContext.h"

#include <format>
#include <algorithm>
#include "include/cAssert.h"

#include "sidebar/cSideBar.h"

cMouseNormalState::cMouseNormalState(cPlayer *player, cGameControlsContext *context, cMouse *mouse) :
    cMouseState(player, context, mouse),
    m_state(SELECT_STATE_NORMAL)
{
    d2tm_assert(player!=nullptr);
    d2tm_assert(context!=nullptr);
    d2tm_assert(mouse!=nullptr);
}

void cMouseNormalState::resolveSounds(const AudioContext *audioContext)
{
    m_reportingSound = audioContext->indexOf("SOUND_REPORTING");
    m_yesSirSound = audioContext->indexOf("SOUND_YESSIR");
}

void cMouseNormalState::onNotifyMouseEvent(const s_MouseEvent &event)
{

    // these methods can have a side-effect which changes m_mouseTile...
    switch (event.eventType) {
        case MOUSE_LEFT_BUTTON_PRESSED:
            m_mouse->boxSelectLogic(m_context->getMouseCell());
            break;
        case MOUSE_LEFT_BUTTON_CLICKED:
            onMouseLeftButtonClicked();
            break;
        case MOUSE_RIGHT_BUTTON_PRESSED:
            onMouseRightButtonPressed();
            break;
        case MOUSE_RIGHT_BUTTON_CLICKED:
            onMouseRightButtonClicked();
            break;
        case MOUSE_MOVED_TO:
            onMouseMovedTo();
            break;
        default:
            break;
    }

    // ... so set it here
    if (m_context->isState(MOUSESTATE_SELECT)) { // if , required in case we switched state
        m_mouse->setTile(m_mouseTile);
    }
}

void cMouseNormalState::onMouseLeftButtonClicked()
{
    bool selectedUnits = false;
    if (m_mouse->isBoxSelecting()) {
        m_player->deselectAllUnits();

        // remember, these are screen coordinates
        // TODO: Make it use absolute coordinates? (so we could have a rectangle bigger than the screen at one point?)
        cRectangle boxSelectRectangle = m_mouse->getBoxSelectRectangle();

        const std::vector<int> &ids = m_player->getAllMyUnitsWithinViewportRect(boxSelectRectangle, *m_context->getMapCamera());
        selectedUnits = m_player->selectUnits(ids);

        if (!ids.empty()) {
            if (ids.size() > 1) {
                m_context->getDrawManager()->setMessage(std::format("{} units selected", ids.size()));
            }
            else {
                cUnit *pUnit = m_context->getObjects()->getUnit(ids[0]);
                m_context->getDrawManager()->setMessage(pUnit->getUnitStatusForMessageBar());
            }
        }
    }
    else {
        bool infantrySelected = false;
        bool unitSelected = false;

        if (m_state == SELECT_STATE_NORMAL) {
            // single click, no box select
            int hoverUnitId = m_context->getIdOfUnitWhereMouseHovers();
            if (hoverUnitId > -1) {
                m_player->deselectAllUnits();

                cUnit *pUnit = m_context->getObjects()->getUnit(hoverUnitId);
                if (pUnit->isValid() && pUnit->belongsTo(m_player) && !pUnit->isSelected()) {
                    pUnit->select();
                    if (pUnit->isInfantryUnit()) {
                        infantrySelected = true;
                    }
                    else {
                        unitSelected = true;
                    }
                    m_context->getDrawManager()->setMessage(pUnit->getUnitStatusForMessageBar());
                }
            }

            int hoverStructureId = m_context->getIdOfStructureWhereMouseHovers();
            if (hoverStructureId > -1) {
                m_player->selected_structure = hoverStructureId;
                cAbstractStructure *pStructure = m_player->getSelectedStructure();
                if (pStructure && pStructure->isValid() && pStructure->belongsTo(m_player)) {
                    eListType listId = pStructure->getAssociatedListID();
                    if (listId != eListType::LIST_NONE) {
                        m_player->getSideBar()->setSelectedListId(listId);
                    }
                }
                else {
                    m_player->selected_structure = -1;
                }

                if (pStructure && pStructure->isValid()) {
                    m_context->getDrawManager()->setMessage(pStructure->getStatusForMessageBar());
                }
            }
        }
        else if (m_state == SELECT_STATE_RALLY) {
            // setting a rally point!
            cAbstractStructure *pStructure = m_player->getSelectedStructure();
            if (pStructure && pStructure->isValid()) {
                pStructure->setRallyPoint(m_context->getMouseCell());
            }
        }

        if (unitSelected) {
            m_context->getAudioContext()->playSound(m_reportingSound);
        }

        if (infantrySelected) {
            m_context->getAudioContext()->playSound(m_yesSirSound);
        }

        selectedUnits = unitSelected || infantrySelected;
    }

    if (selectedUnits) {
        m_context->setMouseState(MOUSESTATE_UNITS_SELECTED);
    }

    m_mouse->resetBoxSelect();
}

void cMouseNormalState::onMouseRightButtonPressed()
{
    m_mouse->dragViewportInteraction();
}

void cMouseNormalState::onMouseRightButtonClicked()
{
    if (!m_mouse->isMapScrolling()) {
        m_player->deselectAllUnits();
        m_player->deselectStructure();
    }
    m_mouse->resetDragViewportInteraction();
}

void cMouseNormalState::onMouseMovedTo()
{
    if (m_state == SELECT_STATE_NORMAL) {
        m_mouseTile = getMouseTileForNormalState();
    }
    else if (m_state == SELECT_STATE_RALLY) {
        m_mouseTile = eMouseTile::RALLY;
    }
}

eMouseTile cMouseNormalState::getMouseTileForNormalState() const
{
    int hoverUnitId = m_context->getIdOfUnitWhereMouseHovers();
    if (hoverUnitId > -1) {
        cUnit *pUnit = m_context->getObjects()->getUnit(hoverUnitId);
        if (pUnit->isValid() && pUnit->belongsTo(m_player)) {
            // only show this for units
            return eMouseTile::PICK;
        }
        // non-selectable units (all from other players), don't give a "pick" mouse tile
        return eMouseTile::NORMAL;
    }
    return eMouseTile::NORMAL;
}

void cMouseNormalState::onStateSet()
{
    setState(SELECT_STATE_NORMAL);
    m_mouseTile = eMouseTile::NORMAL;
    m_mouse->setTile(m_mouseTile);
}

void cMouseNormalState::onNotifyKeyboardEvent(const cKeyboardEvent &event)
{
    // these methods can have a side-effect which changes m_mouseTile...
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

    // ... so set it here
    if (m_context->isState(MOUSESTATE_SELECT)) { // if , required in case we switched state
        m_mouse->setTile(m_mouseTile);
    }
}

void cMouseNormalState::onKeyDown(const cKeyboardEvent &event)
{
    if (event.isAction(eKeyAction::ATTACK_MODE)) {
        cAbstractStructure *pSelectedStructure = m_player->getSelectedStructure();
        // when selecting a structure
        if (pSelectedStructure && pSelectedStructure->belongsTo(m_player) && pSelectedStructure->canHaveRallyPoint()) {
            setState(SELECT_STATE_RALLY);
            m_mouseTile = eMouseTile::RALLY;
        }
    }
    if (event.isAction(eKeyAction::SELECT_INFANTRY_ON_MAP)) {
        const auto infantryUnits = m_player->getInfantryUnitsOnMap();
        bool hasUnit = m_player->selectUnits(infantryUnits);
        if (hasUnit) {
            m_context->setMouseState(MOUSESTATE_UNITS_SELECTED);
        }
    }

    if (event.isAction(eKeyAction::SELECT_INFANTRY_ON_SCREEN)) {
        const auto infantryUnits = m_player->getInfantryUnitsOnViewport(*m_context->getMapViewport(), *m_context->getMapCamera());
        bool hasUnit = m_player->selectUnits(infantryUnits);
        if (hasUnit) {
            m_context->setMouseState(MOUSESTATE_UNITS_SELECTED);
        }
    }


    if (event.isAction(eKeyAction::SELECT_WHEELS_ON_MAP)) {
        const auto wheelUnits = m_player->getWheelUnitsOnMap();
        bool hasUnit = m_player->selectUnits(wheelUnits);
        if (hasUnit) {
            m_context->setMouseState(MOUSESTATE_UNITS_SELECTED);
        }
    }

    if (event.isAction(eKeyAction::SELECT_WHEELS_ON_SCREEN)) {
        const auto wheelUnits = m_player->getWheelUnitsOnViewport(*m_context->getMapViewport(), *m_context->getMapCamera());
        bool hasUnit = m_player->selectUnits(wheelUnits);
        if (hasUnit) {
            m_context->setMouseState(MOUSESTATE_UNITS_SELECTED);
        }
    }

    if (event.isAction(eKeyAction::SELECT_TANKS_ON_MAP)) {
        const auto tankUnits = m_player->getTankUnitsOnMap();
        bool hasUnit = m_player->selectUnits(tankUnits);
        if (hasUnit) {
            m_context->setMouseState(MOUSESTATE_UNITS_SELECTED);
        }
    }

    if (event.isAction(eKeyAction::SELECT_TANKS_ON_SCREEN)) {
        const auto tankUnits = m_player->getTankUnitsOnViewport(*m_context->getMapViewport(), *m_context->getMapCamera());
        bool hasUnit = m_player->selectUnits(tankUnits);
        if (hasUnit) {
            m_context->setMouseState(MOUSESTATE_UNITS_SELECTED);
        }
    }

    if (event.isAction(eKeyAction::SELECT_LAUNCHERS_ON_MAP)) {
        const auto launcherUnits = m_player->getLauncherUnitsOnMap();
        bool hasUnit = m_player->selectUnits(launcherUnits);
        if (hasUnit) {
            m_context->setMouseState(MOUSESTATE_UNITS_SELECTED);
        }
    }


    if (event.isAction(eKeyAction::SELECT_LAUNCHERS_ON_SCREEN)) {
        const auto launcherUnits = m_player->getLauncherUnitsOnViewport(*m_context->getMapViewport(), *m_context->getMapCamera());
        bool hasUnit = m_player->selectUnits(launcherUnits);
        if (hasUnit) {
            m_context->setMouseState(MOUSESTATE_UNITS_SELECTED);
        }
    }


    if (event.isAction(eKeyAction::SELECT_HARVESTERS_ON_MAP)) {
        const auto harvesterUnits = m_player->getHarvesterUnitsOnMap();
        bool hasUnit = m_player->selectUnits(harvesterUnits);
        if (hasUnit) {
            m_context->setMouseState(MOUSESTATE_UNITS_SELECTED);
        }
    }


    if (event.isAction(eKeyAction::SELECT_HARVESTERS_ON_SCREEN)) {
        const auto harvesterUnits = m_player->getHarvesterUnitsOnViewport(*m_context->getMapViewport(), *m_context->getMapCamera());
        bool hasUnit = m_player->selectUnits(harvesterUnits);
        if (hasUnit) {
            m_context->setMouseState(MOUSESTATE_UNITS_SELECTED);
        }
    }


    if (event.isAction(eKeyAction::SELECT_ATTACKING_ON_MAP)) {
        const auto attackingUnits = m_player->getAttackingUnitsOnMap();
        bool hasUnit = m_player->selectUnits(attackingUnits);
        if (hasUnit) {
            m_context->setMouseState(MOUSESTATE_UNITS_SELECTED);
        }
    }
}

void cMouseNormalState::onKeyPressed(const cKeyboardEvent &event)
{
    if (event.isAction(eKeyAction::ATTACK_MODE)) {
        // actual group creation is at cGameLogic onKeyPressed
        setState(SELECT_STATE_NORMAL);
        m_mouseTile = eMouseTile::NORMAL;
        m_mouse->resetBoxSelect();
    }
    else {
        // select group
        int iGroup = event.getGroupNumber();

        if (iGroup > 0) {
            // select all units for group
            m_player->deselectAllUnits();
            bool anyUnitSelected = m_player->selectUnitsFromGroup(iGroup);
            if (anyUnitSelected) {
                m_player->setContextMouseState(MOUSESTATE_UNITS_SELECTED);
            }
        }
    }

    if (event.isAction(eKeyAction::REPAIR_UNIT) && m_player->getSelectedUnits().size() == 0) {
        m_context->setMouseState(MOUSESTATE_REPAIR);
    }
}

void cMouseNormalState::setState(eMouseNormalState newState)
{
    Logger::debug(COMP_GAMESTATE, "cMouseNormalState::setState", "from {} to {}", mouseNormalStateString(m_state), mouseNormalStateString(newState));
    m_state = newState;
}

void cMouseNormalState::onFocus()
{
    m_mouse->setTile(m_mouseTile);
}

void cMouseNormalState::onBlur()
{
    m_mouse->resetBoxSelect();
    m_mouse->resetDragViewportInteraction();
}
