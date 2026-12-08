/**
 * @file cSideBar.h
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

/*
 * cSideBar.h
 *
 * The sidebar consists out of several parts:
 * - buildLists (the icons that represent them, and a list of icons of the
 *   selected list)
 * - a minimap
 * - capacity indicators
 *
 *  Created on: Aug 1, 2009
 *      Author: Stefan
 */

#pragma once

#include "cBuildingList.h"
#include "utils/AudioID.hpp"
#include "cBuildingListItem.h"
#include "sGameEvent.h"
#include "controls/sMouseEvent.h"

class cPlayer;
class cDrawManager;
class cGameSettings;
class AudioContext;
class cEventEmitter;
struct sGameServices;

//// List ID's corresponding buttons
//#define LIST_NONE        0
//#define LIST_CONSTYARD    1
//#define LIST_FOOT_UNITS    2 // infantry, soldier, trooper, troopers, etc.
//#define LIST_UNITS        3 // quad, trike, tanks, air units
//#define LIST_STARPORT    4 // special list to order stuff
//#define LIST_PALACE        5 // REMOVE? (ie super weapon icon should always show top left/right?)
//#define LIST_UPGRADES    6 // possible upgrades
//#define LIST_MAX        7 // max amount of lists

inline constexpr int SUBLIST_CONSTYARD = 0;  // structures
inline constexpr int SUBLIST_LIGHTFCTRY = 1; // quad, trike, etc
inline constexpr int SUBLIST_HEAVYFCTRY = 2; // tanks
inline constexpr int SUBLIST_HIGHTECH = 3; // orni, carry-all

inline constexpr int SUBLIST_INFANTRY = 4; // soldier, infantry
inline constexpr int SUBLIST_TROOPERS = 5; // trooper, troopers

/**
 * Basically a container:
 * - building lists
 * - minimap
 * - capacities (max spice, max power)
 *
 * NOTE: Use the cSideBarFactory to construct a cSideBar class.
 *
 */
class cSideBar {

public:
    explicit cSideBar(cPlayer *thePlayer);

    ~cSideBar();

    cBuildingList *getList(int listId) {
        return m_lists[listId];
    }

    cBuildingList *getList(eListType listType) {
        return getList(eListTypeAsInt(listType));
    }

    bool startBuildingItemIfOk(eListType listType, int buildId) const;

    void setList(eListType listType, cBuildingList *list);

    int getSelectedListID() {
        return m_selectedListID;
    }
    cBuildingListItem *getBuildingListItem(eListType listType, int buildId) const;

    void think();    // timer based

    // set
    // no set Player, re-create Sidebar object instead if needed
    void setSelectedListId(eListType value);

    static const int LIST_MAX = 7;

    static const int VerticalCandyBarWidth = 24;
    static const int SidebarWidthWithoutCandyBar = 200;
    static const int SidebarWidth = SidebarWidthWithoutCandyBar + VerticalCandyBarWidth; // including vertical candy bar
    static constexpr int TopBarHeight = 42;
    static const int HeightOfMinimap = 200 + 8;
    static const int WidthOfMinimap = 200;
    static const int PowerBarMarginHeight = 32; // for a power icon

    // Horizontal candybar is below minimap
    static const int HorizontalCandyBarHeight = 12;

    static const int HeightOfListButton = 34;

    static const int TotalHeightBeforePowerBarStarts =
        TopBarHeight + HeightOfMinimap + HorizontalCandyBarHeight + PowerBarMarginHeight;

    void serviceInit(sGameServices* services);

    void onNotifyMouseEvent(const s_MouseEvent &event);

    void cancelBuildingListItem(cBuildingListItem *item, int amount = 1);

    void onNotify(const s_GameEvent &event);

    void findFirstActiveListAndSelectIt();

private:
    void onMouseAt(const s_MouseEvent &event);
    void onMouseClickedLeft(const s_MouseEvent &event);
    void onMouseClickedRight(const s_MouseEvent &event);
    void buildForever(cBuildingListItem *item);
    void cancelOneOfBuildingListItem(cBuildingListItem *item);

    // the lists:
    cBuildingList *m_lists[LIST_MAX];
    cPlayer *m_player;
    cDrawManager* m_drawManager = nullptr;
    cGameSettings* m_settings = nullptr;
    AudioContext* m_audioContext = nullptr;
    audioID m_buttonSound = audioID::invalid;
    cEventEmitter* m_eventEmitter = nullptr;

    bool m_isMouseOverSidebarValue;

    int m_selectedListID;

    bool startBuildingItemIfOk(cBuildingListItem *item) const;

    void drawMessageBarWithItemInfo(cBuildingListItem *item) const;

    void thinkProgressAnimation();

    cBuildingList *getSelectedList() const;

    void onListBecameUnavailableEvent(const BuildingEvent *event);

    void onListBecameAvailableEvent(const BuildingEvent *event);

    void onSpecialReadyToDeployEvent(const BuildingEvent *event) const;

    void onListItemReadyToPlaceEvent(const BuildingEvent *event) const;
};
