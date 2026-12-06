/**
 * @file cBuildingList.h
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

#include "utils/GraphicsID.hpp"
#include "cSideBar.h"
#include "definitions.h"
#include "gameobjects/structures/StructureID.hpp"
#include "gameobjects/UpgradeTypeID.hpp"

#include "sidebar/cBuildingListItem.h"

#include <array>
#include "utils/Color.hpp"
#include "gameobjects/units/UnitTypeID.hpp"

class cItemBuilder;
class cInfoContext;
class cGameSettings;
class cEventEmitter;
class cScreenFader;
struct sGameServices;

/**
 *
 * This is a class, representing a list of icons that can be selected and built.
 *
 * Per list one item can be built at a time. Each list has therefore a timer.
 *
 * A list has also a corresponding icon the user can click on, in order to view the
 * lists contents. (these are the icons left to the building list). Each list has the
 * ID of the unpressed icon picture, and also the coordinates for this icon.
 *
 */
class cBuildingList {
public:
    explicit cBuildingList(eListType listType);

    ~cBuildingList();

    cBuildingListItem *getItem(int i);    // return building list item in array at position.
    cBuildingListItem *getFirstItemInSubList(int sublistId);
    cBuildingListItem *getItemToPlace();        // return building list item with placeIt = true.
    cBuildingListItem *getItemToDeploy();       // return building list item with deployIt = true.

    bool removeItemFromList(cBuildingListItem *item);

    bool removeItemFromList(int position);

    bool removeItemFromListByBuildId(int type);

    void addUpgradeToList(upgradeTypeID upgradeType);

    void addStructureToList(structureID structureType, int subList);

    void addSpecialToList(int specialType, int subList);

    void addUnitToList(unitTypeID unitType, int subList);

    bool addItemToList(cBuildingListItem *item);

    bool isOverButton(int x, int y);

    void removeAllItems();

    bool isItemInList(cBuildingListItem *item);

    // get
    bool isSelected() {
        return m_selected;
    }

    int getLastClickedId() {
        return m_lastClickedId;
    }

    TextureID getButtonIconIdPressed() {
        return m_buttonIconIdPressed;
    }

    TextureID getButtonIconIdUnpressed() {
        return m_buttonIconIdUnpressed;
    }

    int getButtonDrawX() {
        return m_buttonDrawX;
    }

    int getButtonDrawY() {
        return m_buttonDrawY;
    }

    bool isAvailable() {
        return m_maxItems > 0;
    }

    std::array<int, 6> isBuildingItem();

    cBuildingListItem *getItemByBuildId(int buildId);

    // set
    void setSelected(bool value) {
        m_selected = value;
    }

    void setStatusPendingUpgrade(int subListId);

    void setStatusPendingBuilding(int subListId);

    void setStatusAvailable(int subListId);

    void setButtonIconIdPressed(TextureID iconId) {
        m_buttonIconIdPressed = iconId;
    }

    void setButtonIconIdUnpressed(TextureID iconId) {
        m_buttonIconIdUnpressed = iconId;
    }

    void setButtonWidth(int value) {
        m_buttonWidth = value;
    }

    void setButtonHeight(int value) {
        m_buttonHeight = value;
    }

    void setButtonDrawX(int value) {
        m_buttonDrawX = value;
    }

    void setButtonDrawY(int value) {
        m_buttonDrawY = value;
    }

    void setLastClickedId(int value) {
        m_lastClickedId = value;
    }

    /**
    * type of list (see cSideBarFactory) , ie 0 = CONSTYARD, last is IX (sUpgradeInfo), etc.
    * @param value
    */
    eListType getType() {
        return m_listType;
    }

    [[nodiscard]] bool isType(const eListType type) const
    {
        return m_listType == type;
    }

    void removeAllSublistItems(int sublistId);

    void clearList();

    void resetTimesOrderedForAllItems();

    void setItemBuilder(cItemBuilder *value);
    void serviceInit(sGameServices* services);

    void startFlashing();

    bool isFlashing() {
        return m_TIMER_flashing > 0;
    }

    Color getFlashingColor();

    void think();

    void stopFlashing();

protected:
    // nothing

private:
    int m_lastClickedId;    // last clicked item id
    TextureID m_buttonIconIdPressed;    // the button to draw at the left of the list when pressed (selected)
    TextureID m_buttonIconIdUnpressed;    // the button to draw at the left of the list when unpressed
    int m_buttonDrawX;
    int m_buttonDrawY;
    int m_buttonWidth;
    int m_buttonHeight;

    int m_TIMER_flashing;

    int m_maxItems;         // how many items have been set in the list?

    bool m_selected;          // is this list selected at sidebar or not?

    // the list of icons
    cBuildingListItem *m_items[MAX_ITEMS];

    cItemBuilder *m_itemBuilder;
    cInfoContext* m_info = nullptr;
    cGameSettings* m_settings = nullptr;
    cEventEmitter* m_eventEmitter = nullptr;
    cScreenFader* m_screenFader = nullptr;

    int getFreeSlot();

    eListType m_listType;
};
