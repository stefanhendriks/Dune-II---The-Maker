/**
 * @file cMousePlaceState.cpp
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

#include "cMousePlaceState.h"
#include "gameobjects/structures/StructureID.hpp"
#include "controls/eMouseTile.h"
#include "gameobjects/map/TerrainTypes.hpp"

#include "gameobjects/map/cMap.h"
#include "context/AudioContext.hpp"
#include "controls/cGameControlsContext.h"
#include "gameobjects/structures/cStructures.h"
#include "gameobjects/units/cUnits.h"
#include "utils/cStructureUtils.h"
#include "gameobjects/players/cPlayer.h"
#include "sidebar/cSideBar.h"
#include "utils/cSoundPlayer.h"
#include "gameobjects/map/MapGeometry.hpp"
#include "gameobjects/map/ConcreteFootprint.hpp"
#include "context/cInfoContext.h"
#include "context/cGameObjectContext.h"
#include "managers/cDrawManager.h"
#include <algorithm>
#include "include/cAssert.h"

#include "gameobjects/structures/cStructureFactory.h"

cMousePlaceState::cMousePlaceState(cPlayer *player, cGameControlsContext *context, cMouse *mouse) :
    cMouseState(player, context, mouse)
{
    d2tm_assert(player!=nullptr);
    d2tm_assert(context!=nullptr);
    d2tm_assert(mouse!=nullptr);
}

void cMousePlaceState::resolveSounds(const AudioContext *audioContext)
{
    m_placeSound = audioContext->indexOf("SOUND_PLACE");
}

void cMousePlaceState::onNotifyMouseEvent(const s_MouseEvent &event)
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
    if (m_context->isState(MOUSESTATE_PLACE)) { // if , required in case we switched state
        m_mouse->setTile(m_mouseTile);
    }
}

void cMousePlaceState::onMouseLeftButtonClicked()
{
    // this assumes the m_context has been updated beforehand...
    int mouseCell = m_context->getMouseCell();

    if (mouseCell < 0) {
        return;
    }

    cBuildingListItem *itemToPlace = m_player->getSideBar()->getList(eListType::LIST_CONSTYARD)->getItemToPlace();
    if (itemToPlace == nullptr) {
        return;
    }

    if (mayPlaceIt(itemToPlace, m_context->getMouseCell())) {
        if (m_context->getObjects()->getStructureFactory()->isStructureLimitReached() && !cStructureFactory::isModifyingTerrain(toStructureID(itemToPlace->getBuildId()))) {
            m_context->getDrawManager()->setMessage("Unable to create more.");
            return;
        }

        m_context->getAudioContext()->playSound(m_placeSound);
        m_player->placeItem(mouseCell, itemToPlace);
        m_context->toPreviousState();
    }
}

bool cMousePlaceState::mayPlaceIt(cBuildingListItem *itemToPlace, int mouseCell)
{
    // TODO: Maybe reduce logic here by combining it with player->canPlaceXXXXXX function(s)?
    if (mouseCell < 0) {
        return false;
    }

    structureID structureIdToPlace = toStructureID(itemToPlace->getBuildId());
    d2tm_assert(structureIdToPlace != structureID::INVALID);

    bool bWithinBuildDistance = false;

    int cellWidth = m_context->getStructureUtils()->getWidthOfStructureTypeInCells(structureIdToPlace);
    int cellHeight = m_context->getStructureUtils()->getHeightOfStructureTypeInCells(structureIdToPlace);

#define SCANWIDTH    1

    int iCellX = m_context->getObjects()->getMapGeometry()->getCellX(mouseCell);
    int iCellY = m_context->getObjects()->getMapGeometry()->getCellY(mouseCell);

    // check
    int iStartX = iCellX - SCANWIDTH;
    int iStartY = iCellY - SCANWIDTH;

    int iEndX = iCellX + SCANWIDTH + cellWidth;
    int iEndY = iCellY + SCANWIDTH + cellHeight;

    // Fix up the boundaries
    cPoint::split(iStartX, iStartY) = m_context->getObjects()->getMapGeometry()->fixCoordinatesToBeWithinMap(iStartX, iStartY);
    cPoint::split(iEndX, iEndY) = m_context->getObjects()->getMapGeometry()->fixCoordinatesToBeWithinMap(iEndX, iEndY);

    // Determine if structure to be placed is within build distance
    for (int iX = iStartX; iX < iEndX; iX++) {
        for (int iY = iStartY; iY < iEndY; iY++) {
            int iCll = m_context->getObjects()->getMapGeometry()->getCellWithMapDimensions(iX, iY);

            if (iCll > -1) {
                int idOfStructureAtCell = m_context->getObjects()->getMap()->getCellIdStructuresLayer(iCll);
                if (idOfStructureAtCell > -1) {
                    int iID = idOfStructureAtCell;

                    if (m_context->getObjects()->getStructures()[iID]->getOwner() == m_player->getId()) {
                        bWithinBuildDistance = true; // connection!
                        break;
                    }

                    // TODO: Allow placement nearby allies?

                    // structure owned by someone else: its foundation slab must not
                    // count as a build anchor, so skip the wall/slab check for this cell
                    continue;
                }

                if (m_context->getObjects()->getMap()->getCellType(iCll) == TERRAIN_WALL ||
                        m_context->getObjects()->getMap()->getCellType(iCll) == TERRAIN_SLAB) {
                    bWithinBuildDistance = true;
                    // TODO: here we should actually find out if the slab is ours or not??
                    break;
                }
            }
            else {
                return false;
            }
        }
    }

    if (!bWithinBuildDistance) {
        return false;
    }

    if (structureIdToPlace == structureID::SLAB4) {
        cMap *map = m_context->getObjects()->getMap();
        if (!ConcreteFootprint::hasValidTerrain(*m_context->getObjects()->getMapGeometry(), mouseCell, cellWidth, cellHeight, [map](int cell) { return map->isValidTerrainForStructureAtCell(cell); })) {
            return false;
        }
    }

    for (int iX = 0; iX < cellWidth; iX++) {
        for (int iY = 0; iY < cellHeight; iY++) {
            int cellX = iCellX + iX;
            int cellY = iCellY + iY;

            if (!m_context->getObjects()->getMapGeometry()->isWithinBoundaries(cellX, cellY)) {
                return false;
            }

            int iCll = m_context->getObjects()->getMapGeometry()->makeCell(cellX, cellY);

            // occupied by units or structures
            int idOfStructureAtCell = m_context->getObjects()->getMap()->getCellIdStructuresLayer(iCll);
            if (idOfStructureAtCell > -1) {
                // may not place when we're not placing a slab.. hack hack
                if (structureIdToPlace != structureID::SLAB4) {
                    return false;
                }
            }

            // non slab 'structures' can be blocked by units
            if (structureIdToPlace != structureID::SLAB4) {
                int unitIdOnMap = m_context->getObjects()->getMap()->getCellIdUnitLayer(iCll);
                if (unitIdOnMap > -1) {
                    // temporarily dead units do not block, but alive units (non-dead) do block placement
                    if (!m_context->getObjects()->getUnit(unitIdOnMap)->isDead()) {
                        return false;
                    }
                    // TODO: Allow placement, let units move aside when clicking before placement?
                }
            }
        }
    }

    return true;
}

void cMousePlaceState::onMouseRightButtonPressed()
{
    m_mouse->dragViewportInteraction();
}

void cMousePlaceState::onMouseRightButtonClicked()
{
    if (m_mouse->isMapScrolling()) {
        m_mouse->resetDragViewportInteraction();
    }
    else {
        m_context->toPreviousState();
    }
}

void cMousePlaceState::onMouseMovedTo()
{
    // TODO: update state for determining place result so that renderer does not need to do
    // that logic every frame (see cPlaceItDrawer)
}

void cMousePlaceState::onStateSet()
{
    m_mouseTile = eMouseTile::NORMAL;
    m_mouse->setTile(m_mouseTile);
}


void cMousePlaceState::onNotifyKeyboardEvent(const cKeyboardEvent &)
{
}

void cMousePlaceState::onFocus()
{
    m_mouse->setTile(m_mouseTile);
}

void cMousePlaceState::onBlur()
{
    m_mouse->resetBoxSelect();
    m_mouse->resetDragViewportInteraction();
}
