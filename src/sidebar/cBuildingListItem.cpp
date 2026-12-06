/**
 * @file cBuildingListItem.cpp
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

#include <utility>
#include "cBuildingListItem.h"
#include "gameobjects/structures/StructureID.hpp"

#include "utils/Log.h"
#include "utils/common.h"
#include "sidebar/cBuildingList.h"
#include "context/cInfoContext.h"
#include "game/cGameSettings.h"
#include <format>
#include "include/cAssert.h"
#include "gameobjects/cSpecialInfos.h"
#include "gameobjects/cUpgradeInfo.h"
#include "gameobjects/structures/cStructureInfo.h"
#include "gameobjects/units/cUnitInfos.h"

cBuildingListItem::cBuildingListItem(eBuildType type, int buildId, int cost, TextureID icon, cBuildingList *list, int subList, bool queuable)
{
    d2tm_assert(buildId >= 0);
    m_icon = icon;
    m_buildId = buildId;
    m_type = type;
    m_cost = cost;
    m_state = AVAILABLE;
    m_progress = 0;
    m_buildFrameToDraw = 0;
    m_timesToBuild = 0;
    m_timesOrdered  = 0;
    m_slotId = -1; // is set later

    m_creditsPerProgressTime = 0;
    m_placeIt = false;
    m_waitingForUnitSlot = false;
    m_deployIt = false;
    m_queuable = queuable;

//    this->totalBuildTime = totalBuildTime;
    m_subList = subList;

    m_TIMER_progressFrame = 0.0f;
    m_TIMER_flashing = 500;

    m_timerCap = DefaultTimerCap;

    m_myList = list; // this can be nullptr! (it will be set from the outside by cBuildingList convenience methods)

    Logger::debug(COMP_STRUCTURES, "cBuildingListItem", "constructor [type={}, id={}], cost = {}", eBuildTypeString(m_type), m_buildId, m_cost);
}

cBuildingListItem::~cBuildingListItem()
{
    m_myList = nullptr;
}

void cBuildingListItem::serviceInit(cInfoContext* info, cGameSettings* settings)
{
    m_info = info;
    m_settings = settings;
    m_timerCap = m_settings->isCheatMode() ? DebugTimerCap : DefaultTimerCap;
    int totalBuildTime = getTotalBuildTime();
    if (m_cost > 0 && totalBuildTime > 0) {
        m_creditsPerProgressTime = static_cast<float>(m_cost) / static_cast<float>(totalBuildTime);
    }
}

/**
 * Constructor for Structures
 * @param theID
 * @param entry
 * @param list
 * @param subList
 */
cBuildingListItem::cBuildingListItem(structureID theID, s_StructureInfo entry, cBuildingList *list, int subList) :
    cBuildingListItem(STRUCTURE, std::to_underlying(theID), entry.cost, entry.icon, list, subList, entry.queuable)
{
}

/**
 * Constructor for Specials
 * @param theID
 * @param entry
 * @param list
 * @param subList
 */
cBuildingListItem::cBuildingListItem(int theID, s_SpecialInfo entry, cBuildingList *list, int subList) :
    cBuildingListItem(SPECIAL, theID, 0, entry.icon, list, subList, false)
{
}

/**
 * Constructor for Upgrades
 * @param theID
 * @param entry
 * @param list
 * @param subList
 */
cBuildingListItem::cBuildingListItem(int theID, s_UpgradeInfo entry, cBuildingList *list, int subList) :
    cBuildingListItem(UPGRADE, theID, entry.cost, entry.icon, list, subList, false)
{
}

cBuildingListItem::cBuildingListItem(structureID theID, s_StructureInfo entry, int subList) : cBuildingListItem(theID, entry, nullptr, subList)
{
}

cBuildingListItem::cBuildingListItem(int theID, s_SpecialInfo entry, int subList) : cBuildingListItem(theID, entry, nullptr, subList)
{
}

/**
 * Constructor for units
 * @param theID
 * @param entry
 * @param list
 * @param subList
 */
cBuildingListItem::cBuildingListItem(unitTypeID theID, s_UnitInfo entry, cBuildingList *list, int subList) :
    cBuildingListItem(UNIT, std::to_underlying(theID), entry.cost, entry.icon, list, subList, entry.queuable)
{
}

cBuildingListItem::cBuildingListItem(unitTypeID theID, s_UnitInfo entry, int subList) : cBuildingListItem(theID, entry, nullptr, subList)
{
}

cBuildingListItem::cBuildingListItem(int theID, s_UpgradeInfo entry) : cBuildingListItem(theID, entry, entry.providesTypeSubList)
{
}

cBuildingListItem::cBuildingListItem(int theID, s_UpgradeInfo entry, int subList) : cBuildingListItem(theID, entry, nullptr, subList)
{
}

/**
 * Return the amount of money the player gets back
 * @return
 */
float cBuildingListItem::getRefundAmount()
{
    float fProgress = m_progress;
    if (fProgress < 1.0F) {
        return 0.0F;
    }
    return (fProgress * m_creditsPerProgressTime);
}

void cBuildingListItem::increaseProgress(int byAmount)
{
    setProgress(getProgress() + byAmount);
}

/**
 * Returns the (total) build time of this item, which is the same as retrieving the buildTime property from the
 * appropriate *info struct.
 * @return
 */
int cBuildingListItem::getTotalBuildTime() const
{
    if (m_type == STRUCTURE) {
        return m_info->getStructureInfo(toStructureID(m_buildId)).buildTime;
    }
    if (m_type == UPGRADE) {
        return m_info->getUpgradeInfo(toUpgradeTypeID(m_buildId)).buildTime;
    }
    if (m_type == SPECIAL) {
        return m_info->getSpecialInfo(m_buildId).buildTime;
    }
    // assumes units by default
    return m_info->getUnitInfo(toUnitTypeID(m_buildId)).buildTime;
}

bool cBuildingListItem::isDoneBuilding()
{
    return getProgress() >= getTotalBuildTime();
}

bool cBuildingListItem::isTypeUpgrade()
{
    return isType(eBuildType::UPGRADE);
}

bool cBuildingListItem::isTypeStructure()
{
    return isType(eBuildType::STRUCTURE);
}

bool cBuildingListItem::isTypeUnit()
{
    return isType(eBuildType::UNIT);
}

bool cBuildingListItem::isTypeSpecial()
{
    return isType(eBuildType::SPECIAL);
}

bool cBuildingListItem::isType(eBuildType value)
{
    return getBuildType() == value;
}

s_UpgradeInfo &cBuildingListItem::getUpgradeInfo()
{
    int buildId = getBuildId();
    if (getBuildType() != eBuildType::UPGRADE) {
        Logger::error(COMP_STRUCTURES, "cBuildingListItem::getUpgradeInfo", "type is not UPGRADE - falling back to buildId 1 as safety");
        buildId = 1;
    }
    return m_info->getUpgradeInfo(toUpgradeTypeID(buildId));
}

s_SpecialInfo &cBuildingListItem::getSpecialInfo()
{
    int buildId = getBuildId();
    if (getBuildType() != eBuildType::SPECIAL) {
        Logger::error(COMP_STRUCTURES, "cBuildingListItem::getSpecialInfo", "type is not SPECIAL - falling back to buildId 1 as safety");
        buildId = 1;
    }
    return m_info->getSpecialInfo(buildId);
}

s_UnitInfo &cBuildingListItem::getUnitInfo()
{
    int buildId = getBuildId();
    if (getBuildType() != eBuildType::UNIT) {
        Logger::error(COMP_STRUCTURES, "cBuildingListItem::getUnitInfo", "type is not UNIT - falling back to buildId 1 as safety");
        buildId = 1;
    }
    return m_info->getUnitInfo(toUnitTypeID(buildId));
}

s_StructureInfo &cBuildingListItem::getStructureInfo()
{
    int buildId = getBuildId();
    if (getBuildType() != eBuildType::STRUCTURE) {
        Logger::error(COMP_STRUCTURES, "cBuildingListItem::getStructureInfo", "type is not STRUCTURE - falling back to buildId 1 as safety");
        buildId = 1;
    }
    return m_info->getStructureInfo(toStructureID(buildId));
}

void cBuildingListItem::resetTimesOrdered()
{
    m_timesOrdered = 0;
}

eListType cBuildingListItem::getListType()
{
    if (m_myList) {
        return m_myList->getType();
    }
    return eListType::LIST_NONE;
}

int cBuildingListItem::calculateBuildProgressFrameBasedOnBuildProgress()
{
    // frame to draw (for building in progress)
//    int iFrame = health_bar(31, m_progress, getTotalBuildTime());
    int iFrame = healthBar(31, m_progress, getTotalBuildTime());

    if (iFrame > 31) {
        iFrame = 31;
    }

    return iFrame;
}

void cBuildingListItem::decreaseProgressFrameTimer()
{
    m_TIMER_progressFrame--;
}

float cBuildingListItem::getProgressFrameTimer()
{
    return m_TIMER_progressFrame;
}

void cBuildingListItem::resetProgressFrameTimer()
{
    // total time to build is progress * 35 (time unit). (in ticks)
    // divide that by frames (31), and get the time between frames!
    int buildTimeInTicks = getTotalBuildTimeInTicks();
    if (buildTimeInTicks > 0) {
        m_TIMER_progressFrame = buildTimeInTicks / 31;
    }
    else {
        m_TIMER_progressFrame = 0;
    }
}

int cBuildingListItem::getTotalBuildTimeInTicks() const
{
    return getInTicks(getTotalBuildTime());
}

int cBuildingListItem::getInTicks(int getTimeInTicks) const
{
    return m_timerCap * getTimeInTicks;
}

void cBuildingListItem::setTimerCap(int value)
{
    m_timerCap = value;
}

/**
 * Assumes the itembuilder think is called every 5 ms. Meaning for every 1 second (1000ms), the think function
 * is called 200 times. Every tick is 5 ms, times 5 gives the total amount of ms.
 * @return
 */
int cBuildingListItem::getTotalBuildTimeInMs()
{
    return getTotalBuildTimeInTicks() * 5; // 5 = ms for every time we call the itemBuilder
}

/**
 * Assumes the itembuilder think is called every 5 ms. Meaning for every 1 second (1000ms), the think function
 * is called 200 times. Every tick is 5 ms, times 5 gives the total amount of ms.
 * @return
 */
int cBuildingListItem::getProgressBuildTimeInMs()
{
    return getInTicks(m_progress) * 5; // 5 = ms for every time we call the itemBuilder
}

int cBuildingListItem::getTotalBuildTimeInTicks(eBuildType type, int buildId, cInfoContext* info)
{
    int buildTime = 0;
    switch (type) {
        case UNIT:
            buildTime = info->getUnitInfo(toUnitTypeID(buildId)).buildTime;
            break;
        case STRUCTURE:
            buildTime = info->getStructureInfo(toStructureID(buildId)).buildTime;
            break;
        case SPECIAL:
            buildTime = info->getSpecialInfo(buildId).buildTime;
            break;
        case UPGRADE:
            buildTime = info->getUpgradeInfo(toUpgradeTypeID(buildId)).buildTime;
            break;
        case BULLET:
        default:
            buildTime = 0;
            break;
    }
    return buildTime * 35;
}

int cBuildingListItem::getListId(eBuildType type, int buildId, cInfoContext* info)
{
    switch (type) {
        case UNIT:
            return eListTypeAsInt(info->getUnitInfo(toUnitTypeID(buildId)).listType);
        case STRUCTURE:
            return info->getStructureInfo(toStructureID(buildId)).list;
        case SPECIAL:
            return eListTypeAsInt(info->getSpecialInfo(buildId).listType);
            break;
        case UPGRADE:
//            return info->getUpgradeInfo(buildId).;
            return eListTypeAsInt(eListType::LIST_UPGRADES);
            break;
        default:
            return -1;
    }
}

bool cBuildingListItem::isAutoBuild(eBuildType type, int buildId, cInfoContext* info)
{
    switch (type) {
        case SPECIAL:
            return info->getSpecialInfo(buildId).autoBuild;
        default:
            return false;
    }
}

bool cBuildingListItem::isAutoBuild()
{
    return cBuildingListItem::isAutoBuild(m_type, m_buildId, m_info);
}

std::string cBuildingListItem::getInfo()
{
    std::string msg;
    int seconds = getTotalBuildTimeInMs() / 1000;
    if (isBuilding()) {
        int secondsInProgress = getProgressBuildTimeInMs() / 1000;
        seconds -= secondsInProgress;
    }

    if (isTypeStructure()) {
        s_StructureInfo structureType = getStructureInfo();
        msg = std::format("${} | {} | {} Power | {} Secs", getBuildCost(), structureType.name, (structureType.power_give - structureType.power_drain), seconds);
    }
    else if (isTypeUnit()) {
        s_UnitInfo unitType = getUnitInfo();
        if (getBuildCost() > 0) {
            msg = std::format("${} | {} | {} Secs", getBuildCost(), unitType.name, seconds);
        }
        else {
            msg = std::format("{} | {} Secs", m_info->getUnitInfo(toUnitTypeID(getBuildId())).name, seconds);
        }
    }
    else if (isTypeUpgrade()) {
        s_UpgradeInfo upgrade = getUpgradeInfo();
        msg = std::format("UPGRADE: ${} | {} | {} Secs", getBuildCost(), upgrade.description, seconds);
    }
    else if (isTypeSpecial()) {
        s_SpecialInfo special = getSpecialInfo();
        msg = std::format("${} | {} | {} Secs", getBuildCost(), special.description, seconds);
    }
    else {
        msg = "ERROR: UNKNOWN BUILD TYPE";
    }
    return msg;
}

bool cBuildingListItem::isFlashing()
{
    return m_TIMER_flashing > 0;
}

void cBuildingListItem::decreaseFlashingTimer()
{
    if (m_TIMER_flashing > 0) m_TIMER_flashing--;
}

std::string cBuildingListItem::getTypeString()
{
    return std::string(eBuildTypeString(m_type));
}

std::string cBuildingListItem::getNameString()
{
    if (isTypeStructure()) {
        s_StructureInfo info = getStructureInfo();
        return std::string(info.name);
    }
    else if (isTypeUnit()) {
        s_UnitInfo &info = getUnitInfo();
        return std::string(info.name);
    }
    else if (isTypeUpgrade()) {
        s_UpgradeInfo upgrade = getUpgradeInfo();
        return std::string(upgrade.description);
    }
    else if (isTypeSpecial()) {
        s_SpecialInfo special = getSpecialInfo();
        return std::string(special.description);
    }

    return std::string("Unknown type.");
}
