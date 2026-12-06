/**
 * @file cMouseRepairState.cpp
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

#include "cMouseRepairState.h"
#include "gameobjects/structures/StructureID.hpp"
#include "controls/eMouseTile.h"

#include "controls/eKeyAction.h"
#include "gameobjects/map/cMap.h"
#include "controls/cGameControlsContext.h"
#include "context/cInfoContext.h"
#include "context/cGameObjectContext.h"
#include "gameobjects/units/cUnits.h"
#include "utils/cStructureUtils.h"
#include "gameobjects/players/cPlayer.h"

#include <algorithm>
#include "include/cAssert.h"
#include "gameobjects/structures/cAbstractStructure.h"
#include "controls/sMouseEvent.h"
#include "controls/cKeyboardEvent.h"

cMouseRepairState::cMouseRepairState(cPlayer *player, cGameControlsContext *context, cMouse *mouse) :
    cMouseState(player, context, mouse)
{
    d2tm_assert(player!=nullptr);
    d2tm_assert(context!=nullptr);
    d2tm_assert(mouse!=nullptr);
}

void cMouseRepairState::onNotifyMouseEvent(const s_MouseEvent &event)
{
    // these methods can have a side-effect which changes m_mouseTile...
    switch (event.eventType) {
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
    if (m_context->isState(MOUSESTATE_REPAIR)) { // if , required in case we switched state
        m_mouse->setTile(m_mouseTile);
    }
}

void cMouseRepairState::onMouseLeftButtonClicked()
{
    int hoverUnitId = m_context->getIdOfUnitWhereMouseHovers();
    if (hoverUnitId > -1) {
        cUnit *pUnit = m_context->getObjects()->getUnit(hoverUnitId);
        if (pUnit->isValid() && pUnit->belongsTo(m_player) && pUnit->isEligibleForRepair()) {
            pUnit->findBestStructureCandidateAndHeadTowardsItOrWait(structureID::REPAIR, true, INTENT_REPAIR);
        }
    }

    cAbstractStructure *pStructure = m_context->getStructurePointerWhereMouseHovers();
    if (pStructure && pStructure->isValid()) {
        if (pStructure->belongsTo(m_player) && pStructure->isDamaged()) {
            pStructure->setRepairing(!pStructure->isRepairing());
        }
    }
}

void cMouseRepairState::onMouseRightButtonPressed()
{
    m_mouse->dragViewportInteraction();
}

void cMouseRepairState::onMouseRightButtonClicked()
{
    if (!m_mouse->isMapScrolling()) {
        m_context->toPreviousState();
    }

    m_mouse->resetDragViewportInteraction();
}

void cMouseRepairState::onMouseMovedTo()
{
    m_mouseTile = getMouseTileForRepairState();
}

void cMouseRepairState::onStateSet()
{
    m_mouseTile = getMouseTileForRepairState();
    m_mouse->setTile(m_mouseTile);
}


void cMouseRepairState::onNotifyKeyboardEvent(const cKeyboardEvent &event)
{
    if (event.isType(eKeyEventType::PRESSED) && event.isAction(eKeyAction::REPAIR_UNIT)) {
        m_context->toPreviousState();
    }
}

eMouseTile cMouseRepairState::getMouseTileForRepairState()
{
    int hoverUnitId = m_context->getIdOfUnitWhereMouseHovers();
    if (hoverUnitId > -1) {
        cUnit *pUnit = m_context->getObjects()->getUnit(hoverUnitId);
        if (pUnit->isValid() && pUnit->belongsTo(m_player) && pUnit->isEligibleForRepair()) {
            return eMouseTile::REPAIR;
        }
    }

    cAbstractStructure *pStructure = m_context->getStructurePointerWhereMouseHovers();
    if (pStructure && pStructure->isValid()) {
        if (pStructure->belongsTo(m_player) && pStructure->isDamaged()) {
            return eMouseTile::REPAIR;
        }
    }

    return eMouseTile::FORBIDDEN;
}

void cMouseRepairState::onFocus()
{
    m_mouse->setTile(m_mouseTile);
}

void cMouseRepairState::onBlur()
{
    m_mouse->resetBoxSelect();
    m_mouse->resetDragViewportInteraction();
}
