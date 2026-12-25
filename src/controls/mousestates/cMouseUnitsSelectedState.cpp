/**
 * @file cMouseUnitsSelectedState.cpp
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

#include "cMouseUnitsSelectedState.h"
#include "gameobjects/structures/StructureID.hpp"
#include "controls/eMouseTile.h"

#include "controls/eKeyAction.h"
#include "controls/cGameControlsContext.h"
#include "context/cInfoContext.h"
#include "context/AudioContext.hpp"
#include "context/cGameObjectContext.h"
#include "gameobjects/particles/cParticle.h"
#include "gameobjects/units/cUnits.h"
#include "utils/cStructureUtils.h"
#include "sidebar/cSideBar.h"
#include "gameobjects/map/cMapCamera.h"
#include "gameobjects/players/cPlayer.h"
#include "utils/Log.h"
#include <format>

#include <algorithm>
#include <string>
#include "include/cAssert.h"

#include "data/SoundPools.h"
#include "gameobjects/structures/cAbstractStructure.h"
#include "controls/cKeyboardEvent.h"
#include "gameobjects/units/UnitTypeID.hpp"

namespace {

std::string mouseUnitsSelectedStateString(eMouseUnitsSelectedState state)
{
    switch (state) {
        case SELECTED_STATE_MOVE:
            return "SELECTED_STATE_MOVE";
        case SELECTED_STATE_SELECT:
            return "SELECTED_STATE_SELECT";
        case SELECTED_STATE_ADD_TO_SELECTION:
            return "SELECTED_STATE_ADD_TO_SELECTION";
        case SELECTED_STATE_ATTACK:
            return "SELECTED_STATE_ATTACK";
        case SELECTED_STATE_FORCE_ATTACK:
            return "SELECTED_STATE_FORCE_ATTACK";
        case SELECTED_STATE_REPAIR:
            return "SELECTED_STATE_REPAIR";
        case SELECTED_STATE_CAPTURE:
            return "SELECTED_STATE_CAPTURE";
        case SELECTED_STATE_REFINERY:
            return "SELECTED_STATE_REFINERY";
        default:
            d2tm_assert(false);
            break;
    }
    return {};
}

}

cMouseUnitsSelectedState::cMouseUnitsSelectedState(cPlayer *player, cGameControlsContext *context, cMouse *mouse) :
    cMouseState(player, context, mouse),
    m_selectedUnits(),
    m_harvestersSelected(false),
    m_infantrySelected(false),
    m_repairableUnitsSelected(false),
    m_state(SELECTED_STATE_MOVE),
    m_prevState(SELECTED_STATE_MOVE)
{
    d2tm_assert(player!=nullptr);
    d2tm_assert(context!=nullptr);
    d2tm_assert(mouse!=nullptr);
}

void cMouseUnitsSelectedState::onNotifyMouseEvent(const s_MouseEvent &event)
{

    // these methods can have a side-effect which changes m_mouseTile...
    switch (event.eventType) {
        case MOUSE_LEFT_BUTTON_PRESSED:
            m_mouse->boxSelectLogic(m_context->getMouseCell());
            break;
        case MOUSE_LEFT_BUTTON_CLICKED:
            onMouseLeftButtonClicked();
            break;
        case MOUSE_LEFT_BUTTON_DOUBLE_CLICKED:
            onMouseLeftButtonDoubleClicked();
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
    if (m_context->isState(MOUSESTATE_UNITS_SELECTED)) { // if , required in case we switched state
        m_mouse->setTile(m_mouseTile);
    }
}

void cMouseUnitsSelectedState::onMouseLeftButtonClicked()
{
    if (m_mouse->isBoxSelecting()) {
        // clear only when we don't want to add to selection
        if (m_state != SELECTED_STATE_ADD_TO_SELECTION) {
            m_player->deselectAllUnits();
            m_selectedUnits.clear();
        }

        cRectangle boxSelectRectangle = m_mouse->getBoxSelectRectangle();
        const std::vector<int> &ids = m_player->getAllMyUnitsWithinViewportRect(boxSelectRectangle);
        if (m_state == SELECTED_STATE_ADD_TO_SELECTION) {
            m_player->selectAdditionalUnits(ids);
        }
        else {
            m_player->selectUnits(ids);
        }
    }
    else {
        // single click, no box select
        if (m_attackOrdered) {
            setState(SELECTED_STATE_ATTACK);
        }
        evaluateSelectedUnits();

        int mouseCell = m_context->getMouseCell();
        // if mouse cell is invalid, try to get mouse cell in map (Manathan distance)
        if (mouseCell < 0) {
            mouseCell = m_context->getMouseCellClamped();
        }
        bool infantryAcknowledged = false;
        bool unitAcknowledged = false;

        if (m_state == SELECTED_STATE_SELECT) {
            int hoverStructureId = m_context->getIdOfStructureWhereMouseHovers();
            if (hoverStructureId > -1) {
                m_player->selected_structure = hoverStructureId;
                cAbstractStructure *pStructure = m_player->getSelectedStructure();
                if (pStructure && pStructure->isValid() && pStructure->belongsTo(m_player)) {
                    m_player->getSideBar()->setSelectedListId(pStructure->getAssociatedListID());
                }
                else {
                    m_player->selected_structure = -1;
                }
            }
            else {
                int hoverUnitId = m_context->getIdOfUnitWhereMouseHovers();
                if (hoverUnitId > -1) {
                    m_player->deselectAllUnits();
                    m_selectedUnits.clear();

                    auto ids = std::vector<int>();
                    ids.push_back(hoverUnitId);

                    m_player->selectUnits(ids);
                }
            }
        }
        else if (m_state == SELECTED_STATE_REPAIR ||
                 m_state == SELECTED_STATE_REFINERY ||
                 m_state == SELECTED_STATE_MOVE) {

            for (auto id: m_selectedUnits) {
                cUnit *pUnit = m_context->getObjects()->getUnit(id);
                if (m_state == SELECTED_STATE_REPAIR) {
                    // only send units that are eligible for repair to facility
                    if (pUnit->isEligibleForRepair()) {
                        pUnit->move_to(mouseCell);
                    }
                    unitAcknowledged = true;
                }
                else if (m_state == SELECTED_STATE_REFINERY) {
                    // only send harvesters in group
                    if (pUnit->isHarvester()) {
                        pUnit->move_to(mouseCell);
                    }
                    unitAcknowledged = true;
                }
                else {
                    if (pUnit->isInfantryUnit()) {
                        infantryAcknowledged = true;
                    }
                    unitAcknowledged = true;
                    pUnit->move_to_and_stay(mouseCell);
                }
            }
            spawnParticle(D2TM_PARTICLE_MOVE);
        }
        else if (m_state == SELECTED_STATE_ATTACK || m_state == SELECTED_STATE_FORCE_ATTACK) {
            for (auto id: m_selectedUnits) {
                cUnit *pUnit = m_context->getObjects()->getUnit(id);
                if (!pUnit->canGive(eUnitOrder::Attack)) {
                    continue;
                }
                if (pUnit->isInfantryUnit()) {
                    infantryAcknowledged = true;
                }
                else {
                    unitAcknowledged = true;
                }
                pUnit->attackAt(mouseCell);
            }

            spawnParticle(D2TM_PARTICLE_ATTACK);
        }
        else if (m_state == SELECTED_STATE_ADD_TO_SELECTION) {
            const int hoverUnitId = m_context->getIdOfUnitWhereMouseHovers();
            if (hoverUnitId > -1) {
                cUnit *pUnit = m_context->getObjects()->getUnit(hoverUnitId);
                if (pUnit->getPlayer() == m_player) {
                    if (pUnit->isSelected()) {
                        m_player->deselectUnit(hoverUnitId);
                    }
                    else {
                        m_player->selectAdditionalUnits({hoverUnitId});
                    }
                }
            }
        }

        if (infantryAcknowledged) {
            m_context->getAudioContext()->playSound(soundpools::infantryAcknowledge.pick());
        }

        if (unitAcknowledged) {
            m_context->getAudioContext()->playSound(soundpools::vehicleAcknowledge.pick());
        }
    }

    m_attackOrdered = false;
    m_mouse->resetBoxSelect();

    m_selectedUnits = m_player->getSelectedUnits();
    if (m_selectedUnits.empty()) {
        m_context->setMouseState(MOUSESTATE_SELECT);
    }

}

void cMouseUnitsSelectedState::onMouseRightButtonPressed()
{
    m_mouse->dragViewportInteraction();
}

void cMouseUnitsSelectedState::onMouseRightButtonClicked()
{
    // if we were dragging the viewport, keep the units and this state.
    if (!m_mouse->isMapScrolling() && m_attackOrdered) {
        // only cancels the attack order, the units stay selected
        cancelAttackOrder();
        evaluateMouseMoveState();
    }
    else if (!m_mouse->isMapScrolling()) {
        m_player->deselectAllUnits();
        m_player->deselectStructure();
        // back to "select" state
        m_context->setMouseState(MOUSESTATE_SELECT);
    }

    m_mouse->resetDragViewportInteraction();
}

void cMouseUnitsSelectedState::onMouseMovedTo()
{
    if (m_state == SELECTED_STATE_FORCE_ATTACK) {
        m_mouseTile = eMouseTile::ATTACK;
    }
    if (m_state == SELECTED_STATE_ADD_TO_SELECTION) {
        if (m_mouse->isBoxSelecting()) {
            m_mouseTile = eMouseTile::NORMAL;
        }
        else {
            m_mouseTile = eMouseTile::PICK;
        }
    }
    else {
        evaluateMouseMoveState();
    }
}

void cMouseUnitsSelectedState::evaluateMouseMoveState()
{
    if (m_attackOrdered) {
        m_mouseTile = eMouseTile::ATTACK;
        setState(SELECTED_STATE_ATTACK);
        return;
    }

    m_mouseTile = eMouseTile::MOVE;
    setState(SELECTED_STATE_MOVE);

    cAbstractStructure *hoverStructure = m_context->getStructurePointerWhereMouseHovers();

    // this feels a little awkward, but having an extra 'bool' for this if statement
    // is probably a bit too much at this point.
    bool unitsWhichCanAttackSelected = m_infantrySelected || m_repairableUnitsSelected; // don't try to attack with harvesters

    if (hoverStructure) {
        if (!hoverStructure->getPlayer()->isSameTeamAs(m_player)) {
            if (unitsWhichCanAttackSelected) {
                m_mouseTile = eMouseTile::ATTACK;
                setState(SELECTED_STATE_ATTACK);
            }
        }
        else if (hoverStructure->belongsTo(m_player)) {
            if (hoverStructure->getType() == structureID::REFINERY) {
                if (m_harvestersSelected) {
                    setState(SELECTED_STATE_REFINERY);
                }
                else {
                    setState(SELECTED_STATE_SELECT);
                    m_mouseTile = eMouseTile::NORMAL; // allow "selecting" of structure, event though we have units selected
                }
            }
            else if (hoverStructure->getType() == structureID::REPAIR) {
                if (m_repairableUnitsSelected) {
                    setState(SELECTED_STATE_REPAIR);
                }
                else {
                    setState(SELECTED_STATE_SELECT);
                    m_mouseTile = eMouseTile::NORMAL; // allow "selecting" of structure, event though we have units selected
                }
            }
            else {
                setState(SELECTED_STATE_SELECT);
                m_mouseTile = eMouseTile::NORMAL; // allow "selecting" of structure, event though we have units selected
            }
        }
    }

    if (unitsWhichCanAttackSelected) {
        int hoverUnitId = m_context->getIdOfUnitWhereMouseHovers();
        if (hoverUnitId > -1) {
            cUnit *pUnit = m_context->getObjects()->getUnit(hoverUnitId);
            if (pUnit->isValid()) {
                if (!pUnit->getPlayer()->isSameTeamAs(m_player)) {
                    m_mouseTile = eMouseTile::ATTACK;
                    setState(SELECTED_STATE_ATTACK);
                }
                else if (pUnit->getPlayer() == m_player) {
                    m_mouseTile = eMouseTile::PICK;
                    setState(SELECTED_STATE_SELECT); // allow selecting of my unit
                }
            }
        }
    }
}

void cMouseUnitsSelectedState::onStateSet()
{
    // only on state change we refresh the entire vector
    m_selectedUnits = m_player->getSelectedUnits();

    // start fresh: a modifier key released while in another mouse state never reached us,
    // so a mode like 'add to selection' could otherwise still be active (#1009)
    m_state = SELECTED_STATE_MOVE;
    m_prevState = SELECTED_STATE_MOVE;
    m_attackOrdered = false;

    evaluateSelectedUnits();
    updateSelectedUnitsState();

    m_mouseTile = eMouseTile::MOVE; // TODO: check if unit at cell
    m_mouse->setTile(m_mouseTile);
}

void cMouseUnitsSelectedState::updateSelectedUnitsState()
{
    m_harvestersSelected = false;
    m_infantrySelected = false;
    m_repairableUnitsSelected = false;
    for (auto id: m_selectedUnits) {
        cUnit *pUnit = m_context->getObjects()->getUnit(id);
        if (pUnit->isHarvester()) {
            m_harvestersSelected = true;
            m_repairableUnitsSelected = true;
        }
        else if (pUnit->isInfantryUnit()) {
            m_infantrySelected = true;
        }
        else {
            m_repairableUnitsSelected = true;
        }

        if (m_harvestersSelected && m_infantrySelected && m_repairableUnitsSelected) {
            // no need to evaluate further
            break;
        }
    }
}

void cMouseUnitsSelectedState::evaluateSelectedUnits()
{
    // remove all invalid and units that (no longer) belong to us (ie, deviated?)
    // TODO: let this (also?) react to game events, so we remove them when it happens.
    m_selectedUnits.erase(
        std::remove_if(
            m_selectedUnits.begin(),
            m_selectedUnits.end(),
    [this](int id) {
        return !m_context->getObjects()->getUnit(id)->isValid() || // no (longer) valid
               !m_context->getObjects()->getUnit(id)->belongsTo(m_player) || // no longer belongs to player
               m_context->getObjects()->getUnit(id)->isHidden(); // hidden (entered structure, etc). Forget it then.
    }),
    m_selectedUnits.end()
    );
}

void cMouseUnitsSelectedState::setState(eMouseUnitsSelectedState newState)
{
    if (newState != m_state) {
        Logger::info(COMP_NONE, "cMouseUnitsSelectedState::setState", "Changed state from [{}] to [{}]", mouseUnitsSelectedStateString(m_state),
                     mouseUnitsSelectedStateString(newState));
        this->m_prevState = this->m_state;
        this->m_state = newState;
    }
}

void cMouseUnitsSelectedState::onNotifyKeyboardEvent(const cKeyboardEvent &event)
{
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

    if (m_state == SELECTED_STATE_MOVE) {

    }

    if (m_context->isState(MOUSESTATE_UNITS_SELECTED)) { // if , required in case we switched state
        m_mouse->setTile(m_mouseTile);
    }
}

void cMouseUnitsSelectedState::onKeyDown(const cKeyboardEvent &event)
{
    if (event.isAction(eKeyAction::ATTACK_MODE)) {
        setState(SELECTED_STATE_ATTACK);
        m_mouseTile = eMouseTile::ATTACK;
    }

    if (event.isAction(eKeyAction::ADD_TO_SELECTION)) {
        setState(SELECTED_STATE_ADD_TO_SELECTION);
        m_mouseTile = eMouseTile::NORMAL;

        if (!m_mouse->isBoxSelecting()) {
            int hoverUnitId = m_context->getIdOfUnitWhereMouseHovers();
            if (hoverUnitId > -1) {
                cUnit *pUnit = m_context->getObjects()->getUnit(hoverUnitId);
                if (pUnit->getPlayer() == m_player) {
                    m_mouseTile = eMouseTile::PICK;
                }
            }
        }

        int iGroup = event.getAddToSelGroupNumber();

        // holding shift & group number, so add group to the selected units
        if (iGroup > 0) {
            this->m_player->selectUnitsFromGroup(iGroup);
        }

        m_selectedUnits = m_player->getSelectedUnits();
    }
    else {
        // Do this within the "HOLD" event, because if we do it at Pressed event
        // we miss the fact that we hold SHIFT as well (see cKeyboard for reason).
        if (!event.isAction(eKeyAction::ATTACK_MODE)) {
            int iGroup = event.getGroupNumber();

            if (iGroup > 0) {
                // select all units for group
                m_player->deselectAllUnits();
                bool anyUnitSelected = m_player->selectUnitsFromGroup(iGroup);
                if (anyUnitSelected) {
                    m_selectedUnits = m_player->getSelectedUnits();
                }
                else {
                    // we get in a state where no units are selected,
                    // so get back into "select" state.
                    m_player->setContextMouseState(MOUSESTATE_SELECT);
                }
            }
        }
    }

    if (event.isAction(eKeyAction::SELECT_SAME_TYPE_ON_SCREEN)) {
        if (m_selectedUnits.size() == 1) {
            cUnit *pUnit = m_context->getObjects()->getUnit(m_selectedUnits[0]);
            selectSameUnitsOnScreen(pUnit->iType);
        }
    }

    if (event.isAction(eKeyAction::SELECT_SAME_TYPE_ON_MAP)) {
        if (m_selectedUnits.size() == 1) {
            cUnit *pUnit = m_context->getObjects()->getUnit(m_selectedUnits[0]);
            selectSameUnitsOnMap(pUnit->iType);
        }
    }

    if (event.isAction(eKeyAction::SELECT_INFANTRY_ON_MAP)) {
        const auto infantryUnits = m_player->getInfantryUnitsOnMap();
        m_player->selectUnits(infantryUnits);
        m_selectedUnits = m_player->getSelectedUnits();
    }

    if (event.isAction(eKeyAction::SELECT_INFANTRY_ON_SCREEN)) {
        const auto infantryUnits = m_player->getInfantryUnitsOnViewport(*m_context->getMapViewport());
        m_player->selectUnits(infantryUnits);
        m_selectedUnits = m_player->getSelectedUnits();
    }

    if (event.isAction(eKeyAction::SELECT_WHEELS_ON_MAP)) {
        const auto wheelUnits = m_player->getWheelUnitsOnMap();
        m_player->selectUnits(wheelUnits);
        m_selectedUnits = m_player->getSelectedUnits();
    }

    if (event.isAction(eKeyAction::SELECT_WHEELS_ON_SCREEN)) {
        const auto wheelUnits = m_player->getWheelUnitsOnViewport(*m_context->getMapViewport());
        m_player->selectUnits(wheelUnits);
        m_selectedUnits = m_player->getSelectedUnits();
    }

    if (event.isAction(eKeyAction::SELECT_TANKS_ON_MAP)) {
        const auto tankUnits = m_player->getTankUnitsOnMap();
        m_player->selectUnits(tankUnits);
        m_selectedUnits = m_player->getSelectedUnits();
    }

    if (event.isAction(eKeyAction::SELECT_TANKS_ON_SCREEN)) {
        const auto tankUnits = m_player->getTankUnitsOnViewport(*m_context->getMapViewport());
        m_player->selectUnits(tankUnits);
        m_selectedUnits = m_player->getSelectedUnits();
    }

    if (event.isAction(eKeyAction::SELECT_LAUNCHERS_ON_MAP)) {
        const auto launcherUnits = m_player->getLauncherUnitsOnMap();
        m_player->selectUnits(launcherUnits);
        m_selectedUnits = m_player->getSelectedUnits();
    }

    if (event.isAction(eKeyAction::SELECT_LAUNCHERS_ON_SCREEN)) {
        const auto launcherUnits = m_player->getLauncherUnitsOnViewport(*m_context->getMapViewport());
        m_player->selectUnits(launcherUnits);
        m_selectedUnits = m_player->getSelectedUnits();
    }

    if (event.isAction(eKeyAction::SELECT_HARVESTERS_ON_MAP)) {
        const auto harvesterUnits = m_player->getHarvesterUnitsOnMap();
        m_player->selectUnits(harvesterUnits);
        m_selectedUnits = m_player->getSelectedUnits();
    }

    if (event.isAction(eKeyAction::SELECT_HARVESTERS_ON_SCREEN)) {
        const auto harvesterUnits = m_player->getHarvesterUnitsOnViewport(*m_context->getMapViewport());
        m_player->selectUnits(harvesterUnits);
        m_selectedUnits = m_player->getSelectedUnits();
    }

    if (event.isAction(eKeyAction::SELECT_ATTACKING_ON_MAP)) {
        const auto attackingUnits = m_player->getAttackingUnitsOnMap();
        m_player->selectUnits(attackingUnits);
        m_selectedUnits = m_player->getSelectedUnits();
    }
}

void cMouseUnitsSelectedState::onKeyPressed(const cKeyboardEvent &event)
{
    // Releasing the key must always end the mode, even when another modifier is held at that
    // moment (e.g. Shift released while Alt is down), otherwise the mode stays stuck (#1009).
    if (event.involvesActionKey(eKeyAction::ATTACK_MODE)) {
        setState(SELECTED_STATE_ATTACK);
        evaluateMouseMoveState();
    }

    if (event.involvesActionKey(eKeyAction::ADD_TO_SELECTION)) {
        toPreviousState();
        evaluateMouseMoveState();
    }

    // go to repair state
    if (event.isAction(eKeyAction::REPAIR_UNIT)) {
        if (m_selectedUnits.empty()) {
            m_context->setMouseState(MOUSESTATE_REPAIR);
        } else {
            repairSelectedUnits();
        }
    }

    // order any selected harvester to return to refinery
    if (event.isAction(eKeyAction::SEND_TO_REFINERY)) {
        const std::vector<int> &selectedUnits = m_player->getSelectedUnits();
        for (auto &id : selectedUnits) {
            cUnit *pUnit = m_context->getObjects()->getUnit(id);
            if (pUnit->isHarvester() && pUnit->harvest()->canUnload()) {
                pUnit->giveOrder(n_UnloadSpice{});
            }
        }
        selfDestructSelectedDevastators();
    }

    if (event.isAction(eKeyAction::RETURN_TO_BASE)) {
        for (auto id: m_selectedUnits) {
            cUnit *pUnit = m_context->getObjects()->getUnit(id);
            pUnit->retreatToNearbyBase();
            pUnit->deselect();
        }
        m_selectedUnits.clear();
    }
}

void cMouseUnitsSelectedState::orderAttack()
{
    m_attackOrdered = true;
    m_mouseTile = eMouseTile::ATTACK;
    setState(SELECTED_STATE_ATTACK);
}

void cMouseUnitsSelectedState::cancelAttackOrder()
{
    m_attackOrdered = false;
}

void cMouseUnitsSelectedState::repairSelectedUnits()
{
    for (auto id: m_selectedUnits) {
        cUnit *pUnit = m_context->getObjects()->getUnit(id);
        if (pUnit->isEligibleForRepair()) {
            pUnit->findBestStructureCandidateAndHeadTowardsItOrWait(structureID::REPAIR, true, INTENT_REPAIR);
            pUnit->deselect();
        }
    }
    std::erase_if(m_selectedUnits, [&](auto id) {
        cUnit *pUnit = m_context->getObjects()->getUnit(id);
        return pUnit->isEligibleForRepair(); // remove from selection
    });
}

void cMouseUnitsSelectedState::selfDestructSelectedDevastators()
{
    for (auto id: m_player->getSelectedUnits()) {
        cUnit *pUnit = m_context->getObjects()->getUnit(id);
        if (pUnit->canGive(eUnitOrder::SelfDestruct)) {
            pUnit->die(true, false);
        }
    }
}

void cMouseUnitsSelectedState::toPreviousState()
{
    m_state = m_prevState;
}

void cMouseUnitsSelectedState::spawnParticle(const int type)
{
    int absoluteXCoordinate = m_context->getMapCamera()->getAbsMapMouseX(m_mouse->getX());
    int absoluteYCoordinate = m_context->getMapCamera()->getAbsMapMouseY(m_mouse->getY());
    cParticle::create(absoluteXCoordinate, absoluteYCoordinate, type, -1, -1, m_context->getObjects(), m_context->getInfos());
}

void cMouseUnitsSelectedState::onFocus()
{
    m_mouse->setTile(m_mouseTile);
}

void cMouseUnitsSelectedState::onBlur()
{
    m_mouse->resetBoxSelect();
    m_mouse->resetDragViewportInteraction();
}

void cMouseUnitsSelectedState::onMouseLeftButtonDoubleClicked()
{
    int hoverUnitId = m_context->getIdOfUnitWhereMouseHovers();
    if (hoverUnitId > -1) {
        cUnit *pUnit = m_context->getObjects()->getUnit(hoverUnitId);
        // the hovered id is only updated on mouse movement, the unit may have been removed since
        if (pUnit->isValid() && pUnit->getPlayer() == m_player) {
            selectSameUnitsOnScreen(pUnit->iType);
        }
    } else if (m_selectedUnits.size() == 1) {
        cUnit *pUnit = m_context->getObjects()->getUnit(m_selectedUnits[0]);
        if (pUnit->isValid()) {
            selectSameUnitsOnScreen(pUnit->iType);
        }
    }
}

void cMouseUnitsSelectedState::selectSameUnitsOnScreen(unitTypeID unitType)
{
    const std::vector<int> &ids = m_player->getAllMyUnitsWithinViewportRect(*m_context->getMapViewport());
    std::vector<int> sameUnits =std::vector<int>();
    for (int i : ids) {
        cUnit *pUnit = m_context->getObjects()->getUnit(i);
        if (pUnit->iType == unitType) {
            sameUnits.push_back(i);
        }
    }
    m_player->selectUnits(sameUnits);
    m_selectedUnits = m_player->getSelectedUnits();
}

void cMouseUnitsSelectedState::selectSameUnitsOnMap(unitTypeID unitType)
{
    const std::vector<int> &ids = m_player->getAllMyUnits();
    std::vector<int> sameUnits =std::vector<int>();
    for (int i : ids) {
        cUnit *pUnit = m_context->getObjects()->getUnit(i);
        if (pUnit->iType == unitType) {
            sameUnits.push_back(i);
        }
    }
    m_player->selectUnits(sameUnits);
    m_selectedUnits = m_player->getSelectedUnits();
}
