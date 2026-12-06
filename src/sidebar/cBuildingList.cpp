/**
 * @file cBuildingList.cpp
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

#include "cBuildingList.h"
#include "gameobjects/structures/StructureID.hpp"
#include "context/cInfoContext.h"
#include "building/cItemBuilder.h"
#include "context/GameContext.hpp"
#include "game/cEventEmitter.h"
#include "game/cScreenFader.h"
#include "include/sGameServices.h"
#include "utils/common.h"
#include "utils/cRectangle.h"
#include "utils/Log.h"
#include "gameobjects/cSpecialInfos.h"
#include "gameobjects/cUpgradeInfo.h"
#include "gameobjects/structures/cStructureInfo.h"
#include "gameobjects/units/cUnitInfos.h"

#include <vector>
#include <algorithm>

cBuildingList::cBuildingList(eListType listType)
{
    m_TIMER_flashing = 0;
    m_lastClickedId = 0;
    m_buttonIconIdPressed = TextureID::invalid;	// the button to draw at the left of the list
    m_buttonDrawX = 0;
    m_buttonDrawY = 0;
    std::fill(std::begin(m_items), std::end(m_items), nullptr);
    m_listType = listType;
    m_maxItems = 0;
    m_itemBuilder = nullptr;
    m_selected = false;
}

cBuildingList::~cBuildingList()
{
    removeAllItems();
}

cBuildingListItem *cBuildingList::getItem(int i)
{
    if (i < 0) return nullptr;
    if (i >= MAX_ICONS) return nullptr;
    return m_items[i];
}

/**
 * Return a flee slot within the array to be used.
 *
 * @return
 */
int cBuildingList::getFreeSlot()
{
    for (int i = 0; i < MAX_ICONS; i++) {
        if (m_items[i] == nullptr) {
            return i; // return free slot
        }
    }

    return -1; // no free slot
}

void cBuildingList::removeAllItems()
{
    for (int i =0 ; i < MAX_ICONS; i++) {
        delete m_items[i];
        m_items[i] = nullptr;
    }
}

bool cBuildingList::isItemInList(cBuildingListItem *item)
{
    if (item == nullptr) return false;
    return getItemByBuildId(item->getBuildId()) != nullptr;
}

cBuildingListItem *cBuildingList::getItemByBuildId(int buildId)
{
    for (int i =0; i < MAX_ICONS; i++) {
        cBuildingListItem *itemInList = getItem(i);
        if (itemInList == nullptr) continue;

        // item already in list (same build id)
        if (buildId == itemInList->getBuildId()) {
            return itemInList;
        }
    }
    return nullptr;
}

void cBuildingList::addUpgradeToList(upgradeTypeID upgradeType)
{
    auto upgradeInfo = m_info->getUpgradeInfo(upgradeType);
    cBuildingListItem *item = new cBuildingListItem(
        std::to_underlying(upgradeType),
        upgradeInfo
    );

    if (!addItemToList(item)) {
        delete item;
    }
}

void cBuildingList::addStructureToList(structureID structureType, int subList)
{
    cBuildingListItem *item = new cBuildingListItem(structureType, m_info->getStructureInfo(structureType), subList);
    if (!addItemToList(item)) {
        delete item;
    }
}

void cBuildingList::addUnitToList(unitTypeID unitType, int subList)
{
    cBuildingListItem *item = new cBuildingListItem(unitType, m_info->getUnitInfo(unitType), subList);
    if (!addItemToList(item)) {
        delete item;
    }
}

void cBuildingList::addSpecialToList(int specialType, int subList)
{
    s_SpecialInfo &special = m_info->getSpecialInfo(specialType);
    cBuildingListItem *item = new cBuildingListItem(specialType, special, subList);
    if (!addItemToList(item)) {
        delete item;
    }
}

bool cBuildingList::addItemToList(cBuildingListItem *item)
{
    if (isItemInList(item)) {
        return false;
    }

    int slotId = getFreeSlot();
    if (slotId < 0 ) {
        Logger::warn(COMP_SIDEBAR, "cBuildingList", "Failed to add icon to cBuildingList, no free slot left in list");
        return false;
    }

    bool beforeAddingAvailable = isAvailable();

    // add
    m_items[slotId] = item;
    item->setSlotId(slotId);
    item->setList(this);
    item->serviceInit(m_info, m_settings);
    m_maxItems = slotId + 1;

    // notify game that the item just has been added!
    cPlayer *pPlayer = m_itemBuilder->getPlayer();
    int buildId = item->getBuildId();
    eBuildType buildType = item->getBuildType();
    const s_GameEvent event {
        .eventType = eGameEventType::GAME_EVENT_LIST_ITEM_ADDED,
        .data = BuildingEvent {
            .entityType = buildType,
            .player = pPlayer,
            .entitySpecificType = buildId,
            .buildingListItem = item
        }
    };
    m_eventEmitter->emit(event);

    if (isAvailable() != beforeAddingAvailable) {
        // emit another event that this list became available! (so that sidebar can animate things)
        const s_GameEvent event {
            .eventType = eGameEventType::GAME_EVENT_LIST_BECAME_AVAILABLE,
            .data = BuildingEvent {
                .entityType = buildType,
                .player = pPlayer,
                .entitySpecificType = buildId,
                .buildingListItem = item,
                .buildingList = this
            }
        };
        m_eventEmitter->emit(event);
    }

    startFlashing();
    return true;
}

bool cBuildingList::removeItemFromList(cBuildingListItem *item)
{
    if (item == nullptr) return false;
    return removeItemFromList(item->getSlotId());
}

bool cBuildingList::removeItemFromListByBuildId(int buildId)
{
    cBuildingListItem *item = getItemByBuildId(buildId);
    return removeItemFromList(item);
}
/**
 * Remove item from list. Delete item object and set NULL in array. Makes sure to shift all items so that
 * there won't be gaps
 *
 * @param position
 */
bool cBuildingList::removeItemFromList(int position)
{
    if (position < 0) return false;
    if (position >= MAX_ICONS) return false;

    cBuildingListItem *item = getItem(position);
    if (item == nullptr) {
        // item can be null, in that case do nothing.
        return false;
    }

    if (m_itemBuilder) {
        // first remove this, before deleting it!
        m_itemBuilder->removeItemFromList(item);
    }

    bool beforeRemovingAvailable = isAvailable();

    delete item;
    m_items[position] = nullptr;

    // starting from 'position' which became NULL, make sure everything
    // after that slotIndex is moved. So we don't get gaps.
    for (int i = (position + 1); i < m_maxItems; i++) {
        m_items[i-1] = m_items[i];
        m_items[i-1]->setSlotId(i-1);

        // and clear it out, which in the next loop will be filled
        // if there is any other pointer. If not, the 'last' item is NULL now.
        m_items[i] = nullptr;
    }

    m_maxItems--; // now we can do this

    if (isAvailable() != beforeRemovingAvailable) {
        // emit another event that this list became un-available!
        const s_GameEvent event {
            .eventType = eGameEventType::GAME_EVENT_LIST_BECAME_UNAVAILABLE,
            .data = BuildingEvent {
                .entityType = eBuildType::UNIT,
                .player = this->m_itemBuilder->getPlayer(),
                .entitySpecificType = -1,
                .buildingList = this
            }
        };
        m_eventEmitter->emit(event);
    }
    return true;
}

/**
 * Return true when given X,Y is within the button area. Use this method to determine
 * if mouse is over the button.
 *
 * @param x
 * @param y
 * @return
 */
bool cBuildingList::isOverButton(int x, int y)
{
    return cRectangle::isWithin(x, y, getButtonDrawX(), getButtonDrawY(), 33, 27);
}

/**
 * Returns an array of id's of subLists of items being built. The array is 5 items big (ie, we assume we don't have
 * more than 5 sublists in a building list). When a value > -1 then it means something is being built for that subList.
 * Ie, the index in the array corresponds with the subList id. Meaning, result[1] = 5 means sublist 1 is building something
 * of ID 5. (depending on the TYPE, it is either a structure or a unit).
 *
 * @return std::array<int, 6>
 */
std::array<int, 6> cBuildingList::isBuildingItem()
{
    std::array<int, 6> subListIds;
    for (int i = 0; i < 6; i++) {
        subListIds[i] = -1;
    }
    for (int i = 0 ; i < MAX_ITEMS; i++) {
        cBuildingListItem *item = getItem(i);

        // valid pointer
        if (item) {
            // get isBuilding
            if (item->isBuilding() || item->shouldPlaceIt()) {
                subListIds[item->getSubList()] = item->getBuildId();
            }
        }
    }
    return subListIds;
}


// TODO: This should be set, not looked up. Ie, the item to place should be set somewhere (instead of setting
// placeIt = true, so that we *know* which item to place, and not have to retrospectively decide which item we where
// placing - this makes no sense. Especially when we are going to deploy stuff later as well... (and we assume
// that placement is ALWAYS from CONSTYARD; deployment from PALACE. Which may work, but is not flexible at all.
cBuildingListItem *cBuildingList::getItemToPlace()
{
    for (int i = 0 ; i < MAX_ITEMS; i++) {
        cBuildingListItem *item = getItem(i);
        // valid pointer
        if (item) {
            // get isBuilding
            if (item->shouldPlaceIt()) {
                return item;
            }
        }
    }
    return nullptr;
}

// TODO: This should be set, not looked up. Ie, the item to place should be set somewhere (instead of setting
// deployIt = true, so that we *know* which item to place, and not have to retrospectively decide which item we where
// deploying - this makes no sense.
cBuildingListItem *cBuildingList::getItemToDeploy()
{
    for (int i = 0 ; i < MAX_ITEMS; i++) {
        cBuildingListItem *item = getItem(i);
        // valid pointer
        if (item) {
            // get isBuilding
            if (item->shouldDeployIt()) {
                return item;
            }
        }
    }
    return nullptr;
}

void cBuildingList::setStatusPendingUpgrade(int subListId)
{
    for (int i = 0 ; i < MAX_ITEMS; i++) {
        cBuildingListItem *item = getItem(i);
        // valid pointer
        if (item) {
            if (item->isTypeUpgrade()) {
                // match the "provides" sublist id here!
                if (item->getUpgradeInfo().providesTypeSubList == subListId) {
                    item->setStatusPendingUpgrade();
                }
            }
            else {
                if (item->getSubList() == subListId) {
                    item->setStatusPendingUpgrade();
                }
            }
        }
    }
}

void cBuildingList::setStatusAvailable(int subListId)
{
    for (int i = 0 ; i < MAX_ITEMS; i++) {
        cBuildingListItem *item = getItem(i);
        // valid pointer
        if (item) {
            if (item->isTypeUpgrade()) {
                // match the "provides" sublist id here!
                if (item->getUpgradeInfo().providesTypeSubList == subListId) {
                    item->setStatusAvailable();
                }
            }
            else {
                if (item->getSubList() == subListId) {
                    item->setStatusAvailable();
                }
            }
        }
    }
}

void cBuildingList::setStatusPendingBuilding(int subListId)
{
    for (int i = 0 ; i < MAX_ITEMS; i++) {
        cBuildingListItem *item = getItem(i);
        // valid pointer
        if (item) {
            if (item->isTypeUpgrade()) {
                // match the "provides" sublist id here!
                if (item->getUpgradeInfo().providesTypeSubList == subListId) {
                    item->setStatusPendingBuilding();
                }
            }
            else {
                if (item->getSubList() == subListId) {
                    item->setStatusPendingBuilding();
                }
            }
        }
    }
}

void cBuildingList::removeAllSublistItems(int sublistId)
{
    std::vector<int> buildIdsToRemove;
    for (int i = 0; i < MAX_ITEMS; i++) {
        cBuildingListItem *pItem = getItem(i);
        if (pItem == nullptr) continue;
        if (pItem->getSubList() == sublistId) {
            buildIdsToRemove.push_back(pItem->getBuildId());
        }
    }

    for(int buildId : buildIdsToRemove) {
        removeItemFromListByBuildId(buildId);
    }
}

void cBuildingList::clearList()
{
    while (m_maxItems > 0) {
        removeItemFromList(m_maxItems - 1);
    }
}

void cBuildingList::resetTimesOrderedForAllItems()
{
    for (int i = 0; i < MAX_ITEMS; i++) {
        cBuildingListItem *pItem = getItem(i);
        if (pItem == nullptr) continue;
        pItem->resetTimesOrdered();
    }
}

cBuildingListItem *cBuildingList::getFirstItemInSubList(int sublistId)
{
    for (int i = 0; i < MAX_ITEMS; i++) {
        cBuildingListItem *pItem = getItem(i);
        if (pItem == nullptr) continue;
        if (pItem->getSubList() != sublistId) continue;
        return pItem;
    }
    return nullptr;
}

void cBuildingList::setItemBuilder(cItemBuilder *value)
{
    d2tm_assert(value && "cBuildingList::setItemBuilder - Expected to set to a non-null value");
    m_itemBuilder = value;
}

void cBuildingList::serviceInit(sGameServices* services)
{
    m_info = services->info;
    m_settings = services->settings;
    m_eventEmitter = services->eventEmitter;
    m_screenFader = services->screenFader;
}

Color cBuildingList::getFlashingColor()
{
    return m_screenFader->getColorFadeSelected(255, 209, 64);
}

void cBuildingList::think()
{
    if (m_TIMER_flashing > 0) {
        m_TIMER_flashing--;
    }
    for (int i = 0; i < MAX_ITEMS; i++) {
        cBuildingListItem *pItem = getItem(i);
        if (!pItem) continue;

        // stop flashing only when you are 'aware' of the list
        if (isSelected()) {
            pItem->decreaseFlashingTimer();
        }

        if (!pItem->isBuilding()) continue;

        int frameToBecome = pItem->calculateBuildProgressFrameBasedOnBuildProgress();

        if (pItem->getBuildProgressFrame() < frameToBecome) {
            pItem->decreaseProgressFrameTimer();
            if (pItem->getProgressFrameTimer() < 0) {
                pItem->increaseBuildProgressFrame();
                pItem->resetProgressFrameTimer();
            }
        }

    }
}

void cBuildingList::stopFlashing()
{
    m_TIMER_flashing = 0;
}

void cBuildingList::startFlashing()
{
    m_TIMER_flashing = 2500;
}