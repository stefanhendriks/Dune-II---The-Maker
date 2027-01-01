/**
 * @file cItemBuilder.h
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

#include "definitions.h"
#include "include/enums/BuildEnums.h"
#include "include/enums/ListEnums.h"

#include "observers/cInputObserver.h"

class cBuildingListItem;
#include "sidebar/cBuildingListUpdater.h"

class cPlayer;
class cBuildingListUpdater;
class cEventEmitter;
class AudioContext;
struct sGameServices;

class cItemBuilder : cInputObserver {

public:
    cItemBuilder(cPlayer *thePlayer, cBuildingListUpdater *buildingListUpdater);
    virtual ~cItemBuilder();

    void serviceInit(sGameServices* services);

    // think about the progress being made, called every 5 ms
    void thinkFast();

    void onNotifyMouseEvent(const s_MouseEvent &event) override;
    void onNotifyKeyboardEvent(const cKeyboardEvent &event) override;

    cBuildingListItem *getItem(int position);  // return icon from list

    // add item to the list
    void addItemToList(cBuildingListItem *item);
    void removeItemsFromListType(eListType listType, int subListId);
    void removeItemFromList(int position);
    void removeItemsByBuildId(eBuildType buildType, int buildId);
    void removeAllItems();

    bool isBuildListItemTheFirstOfItsListType(cBuildingListItem *item);
    cBuildingListItem *findBuildingListItemOfSameListAs(cBuildingListItem *item);

    void removeItemFromList(cBuildingListItem *item);
    bool isAnotherBuildingListItemInTheSameListBeingBuilt(cBuildingListItem *item);

    bool isAnythingBeingBuiltForListType(eListType listType, int sublistType);
    bool isAnythingBeingBuiltForListIdAwaitingPlacement(eListType listType, int sublistType);
    bool isAnythingBeingBuiltForListIdAwaitingDeployment(eListType listType, int sublistType);

    cBuildingListItem *getListItemWhichIsBuilding(eListType listType, int sublistType);
    cBuildingListItem *getListItemWhichIsAwaitingPlacement(eListType listType, int sublistType);
    cBuildingListItem *getListItemWhichIsAwaitingDeployment(eListType listType, int sublistType);

    // modifier keys held, for clicks on the sidebar
    bool isShiftHeld() const {
        return m_buildItemMultiplierEnabled;
    }
    bool isCtrlHeld() const {
        return m_ctrlHeld;
    }

    cPlayer *getPlayer() {
        return m_player;
    }

private:
    cBuildingListItem *m_items[MAX_ITEMS];

    sGameServices* m_services = nullptr;
    cEventEmitter* m_eventEmitter = nullptr;
    AudioContext* m_audioContext = nullptr;
    cPlayer *m_player;  // the player context for this builder
    cBuildingListUpdater *m_buildingListUpdater;

    int m_timers[MAX_ITEMS];
    bool m_ctrlHeld = false;
    bool m_buildItemMultiplierEnabled;

    int getFreeSlot();

    int getTimerCap(cBuildingListItem *item);
    bool isItemInList(cBuildingListItem *item);

    void startBuilding(cBuildingListItem *item);

    cBuildingListItem *getBuildingListItem(eBuildType buildType, int iBuildId);

    void deployUnit(cBuildingListItem *item, int buildId) const;
    // sets a unit down at cell, or at the closest free cell when that one is blocked
    void deployUnitAtOrNearCell(int cell, unitTypeID unitType, int playerId) const;

    void itemIsDoneBuildingLogic(cBuildingListItem *item);

    void onKeyHold(const cKeyboardEvent &event);

    void onKeyPressed(const cKeyboardEvent &event);
};
