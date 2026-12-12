/**
 * @file cPlayer.cpp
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

#include "cPlayer.h"
#include "gameobjects/players/HouseID.hpp"
#include "gameobjects/structures/StructureID.hpp"

#include "building/cItemBuilder.h"
#include "game/cEventEmitter.h"
#include "game/cScreenFader.h"
#include "gameobjects/map/cMap.h"
#include "gameobjects/units/cReinforcements.h"
#include "gameobjects/structures/cStructureFactory.h"
#include "gameobjects/structures/cStructures.h"
#include "utils/common.h"
#include "utils/cStructureUtils.h"
#include "utils/Log.h"
#include "utils/texture_utils.h"
#include "gameobjects/players/cHousesInfo.h"
#include "utils/Graphics.hpp"
#include "include/Texture.hpp"
#include "utils/RNG.hpp"
#include "gameobjects/map/MapGeometry.hpp"
#include "gameobjects/map/ConcreteFootprint.hpp"
#include "gameobjects/structures/cOrderProcesser.h"
#include "controls/cGameControlsContext.h"
#include "gameobjects/players/cPlayerDifficultySettings.h"
#include "sidebar/cSideBar.h"
#include "gameobjects/units/cUnits.h"
#include "context/cInfoContext.h"
#include "utils/techtree/TechTree.hpp"
#include "context/cGameObjectContext.h"
#include "game/cGameSettings.h"
#include "include/sGameServices.h"
#include "context/GameContext.hpp"
#include "context/AudioContext.hpp"

#include <SDL3/SDL.h>
#include <format>
#include <iostream>

#include <algorithm>

#include "data/SoundPools.h"
#include "context/GraphicsContext.hpp"
#include "gameobjects/cSpecialInfos.h"
#include "gameobjects/units/UnitTypeID.hpp"

int cPlayer::groupIdToIndex(int groupId)
{
    if (groupId < 1 || groupId > MAX_UNIT_GROUPS) return -1;
    return groupId - 1;
}

cPlayer::cPlayer()
{
    m_settings = nullptr;
    m_infos = nullptr;
    m_objects = nullptr;
    m_eventEmitter = nullptr;
    m_gfxdata = nullptr;

    itemBuilder = nullptr;
    orderProcesser = nullptr;
    sidebar = nullptr;
    buildingListUpdater = nullptr;
    gameControlsContext = nullptr;
    bmp_flag = nullptr;
    bmp_flag_small = nullptr;
    brain_ = nullptr;
    m_autoSlabStructures = false;
}

void cPlayer::serviceInit(sGameServices* services)
{
    d2tm_assert(services != nullptr);

    m_settings = services->settings;
    d2tm_assert(m_settings != nullptr);
    m_infos = services->info;
    d2tm_assert(m_infos != nullptr);
    m_objects = services->objects;
    d2tm_assert(m_objects != nullptr);
    m_eventEmitter = services->eventEmitter;
    d2tm_assert(m_eventEmitter != nullptr);
    m_audioContext = services->ctx->getAudioContext();
    d2tm_assert(m_audioContext != nullptr);
    m_reportingSound = m_audioContext->indexOf("SOUND_REPORTING");
    m_yesSirSound = m_audioContext->indexOf("SOUND_YESSIR");
    m_screenFader = services->screenFader;
    d2tm_assert(m_screenFader != nullptr);
    m_structureUtils = services->structureUtils;
    d2tm_assert(m_structureUtils != nullptr);
    m_gfxdata = services->ctx->getGraphicsContext()->gfxdata.get();
    d2tm_assert(m_gfxdata != nullptr);
    m_surfBuildingFlagLarge = m_gfxdata->getSurfaceID("BUILDING_FLAG_LARGE");
    m_surfBuildingFlagSmall = m_gfxdata->getSurfaceID("BUILDING_FLAG_SMALL");
    m_renderer = services->ctx->getSDLDrawer();
    d2tm_assert(m_renderer != nullptr);
    if (difficultySettings) {
        difficultySettings->setInfoContext(m_infos);
    }
    Logger::info(COMP_PLAYER, "cPlayer", "MAX_STRUCTURETYPES=[{}], sizeof bmp_structure={}, sizeof(SDL_Surface *)={}",
                 MAX_STRUCTURETYPES, sizeof(bmp_structure), sizeof(SDL_Surface *));
}

cPlayer::~cPlayer()
{
    // if (itemBuilder) {
    //     delete itemBuilder;
    // }
    // if (orderProcesser) {
    //     delete orderProcesser;
    // }
    if (sidebar) {
        delete sidebar;
    }
    // if (buildingListUpdater) {
    //     delete buildingListUpdater;
    // }
    // if (gameControlsContext) {
    //     delete gameControlsContext;
    // }
    // if (brain_) {
    //     delete brain_;
    // }
}

void cPlayer::destroyAllegroBitmaps()
{
    // if (bmp_flag) {
    //     delete bmp_flag;
    // }
    // if (bmp_flag_small) {
    //     delete bmp_flag_small;
    // }
    clearStructureTypeBitmaps();
    clearUnitTypeBitmaps();
}

void cPlayer::clearStructureTypeBitmaps()
{
    for (auto &bitmap : bmp_structure) {
        bitmap.reset();
    }
    for (auto &bitmap : bmp_structure_flash) {
        bitmap.reset();
    }
}

void cPlayer::setFocusCell(int cll)
{
    this->focusCell_ = cll;
}

const HouseColors& cPlayer::getColors() const
{
    return m_HousesInfo->getColors(this->house);
}

void cPlayer::clearUnitTypeBitmaps()
{
    for (auto &bitmap : bmp_unit) {
        bitmap.reset();
    }
    for (auto &bitmap : bmp_unit_top) {
        bitmap.reset();
    }
}

void cPlayer::setSideBar(cSideBar *theSideBar)
{
    d2tm_assert(theSideBar);

    // delete old reference
    if (sidebar) {
        delete sidebar;
    }

    sidebar = theSideBar;
}

void cPlayer::setItemBuilder(std::unique_ptr<cItemBuilder> theItemBuilder)
{
    itemBuilder = std::move(theItemBuilder);
}

void cPlayer::setOrderProcesser(std::unique_ptr<cOrderProcesser> theOrderProcesser)
{
    orderProcesser = std::move(theOrderProcesser);
}

void cPlayer::setBuildingListUpdater(std::unique_ptr<cBuildingListUpdater> theBuildingListUpgrader)
{
    buildingListUpdater = std::move(theBuildingListUpgrader);
}

void cPlayer::setGameControlsContext(std::unique_ptr<cGameControlsContext> theGameControlsContext)
{
    gameControlsContext = std::move(theGameControlsContext);
}

void cPlayer::init(int id, std::unique_ptr<brains::cPlayerBrain> brain)
{
    if (id < 0 || id >= MAX_PLAYERS) {
        Logger::error(COMP_PLAYER, "cPlayer", "Error initializing player, id {} is not valid.", id);
    }
    d2tm_assert(id >= HUMAN);
    d2tm_assert(id < MAX_PLAYERS);
    this->id = id;
    this->selected_structure = -1;

    // by default we're alive
    alive = true;

    spiceQuota = 0;

    setBrain(std::move(brain));

    house = houseID::GENERALHOUSE;

    /**
     * Ok, so this is confusing.
     * There are also aiPlayer classes. They hold some 'brains' I guess. all other state is stored here.
     * So even though there are aiPlayer objects, they are complimentary to this class
     */
    m_Human = (id == HUMAN);

    difficultySettings = std::make_unique<cPlayerDifficultySettings>();
    if (m_infos) {
        difficultySettings->setInfoContext(m_infos);
    }

    // Reset structures amount
    iStructures.fill(0);
    iPrimaryBuilding.fill(-1);

    m_appliedUpgrades.fill(false);

    credits = 0;
    maxCredits_ = 1000;
    focusCell_ = 0;

    powerUsage_ = 0;
    powerProduce_ = 0;

    iTeam = -1;
}

/**
 * Sets house value , but also sets up difficulty settings + creates bitmaps for that corresponding house
 * @param iHouse
 */
void cPlayer::setHouse(houseID iHouse)
{
    houseID currentHouse = house;
    Logger::info(COMP_PLAYER, "cPlayer::setHouse", "Current house is [{}/{}], setting house to [{}/{}]",
                 currentHouse, getHouseNameForId(currentHouse), iHouse, getHouseNameForId(iHouse));
    house = iHouse; // use rules of this house

    if (m_HousesInfo) {
        difficultySettings = std::make_unique<cPlayerDifficultySettings>(m_HousesInfo->getDifficulty(iHouse));
    } else {
        difficultySettings = cPlayerDifficultySettings::createFromHouse(iHouse);
    }
    if (m_infos) {
        difficultySettings->setInfoContext(m_infos);
    }
    if (currentHouse != iHouse) {
        Logger::info(COMP_PLAYER, "cPlayer::setHouse", "Current house differs from iHouse, preparing palette.");

        // now set the different colors based upon house
        minimapColor = m_HousesInfo->getMinimapColor(house);
        emblemBackgroundColor = getEmblemBackgroundColorForHouse(house);

        destroyAllegroBitmaps();
        bmp_flag = createPlayerTextureFromIndexedSurfaceWithPalette(m_renderer, this, m_gfxdata->getSurface(m_surfBuildingFlagLarge),TransparentColorIndex);
        bmp_flag_small = createPlayerTextureFromIndexedSurfaceWithPalette(m_renderer, this, m_gfxdata->getSurface(m_surfBuildingFlagSmall),TransparentColorIndex);

        // now copy / set all structures for this player, with the correct color
        for (int i = 0; i < MAX_STRUCTURETYPES; i++) {
            const structureID type = toStructureID(i);
            s_StructureInfo &structureType = m_infos->getStructureInfo(type);

            if (!structureType.configured) continue;

            bmp_structure[type].reset(createPlayerTextureFromIndexedSurfaceWithPalette(m_renderer, this, structureType.bmp, TransparentColorIndex));
            if (!bmp_structure[type]) {
                std::cerr << "Could not create bmp structure bitmap!? - Imminent crash.\n";
            }

            if (structureType.flash) {
                SDL_Surface *bitmap = SDL_CreateSurface(structureType.bmp->w, structureType.bmp->h, SDL_PIXELFORMAT_RGBA32);
                if (!bitmap) {
                    std::cerr << "Could not create FLASH bmp structure bitmap!? - Imminent crash.\n";
                }
                bmp_structure_flash[type].reset(createPlayerTextureFromIndexedSurfaceWithPalette(m_renderer, this, structureType.flash, TransparentColorIndex));
            }

        }


        // same goes for units
        for (std::size_t i = 0; i < bmp_unit.size(); i++) {
            const unitTypeID unitType = toUnitTypeID(static_cast<int>(i));
            s_UnitInfo &unitInfo = m_infos->getUnitInfo(unitType);

            if (!unitInfo.configured) continue;

            bmp_unit[unitType].reset(createPlayerTextureFromIndexedSurfaceWithPalette(m_renderer, this, unitInfo.bmp, TransparentColorIndex));
            if (!bmp_unit[unitType]) {
                std::cerr << "Could not create bmp unit bitmap!? - Imminent crash.\n";
            }
            if (unitInfo.top) {

                bmp_unit_top[unitType].reset(createPlayerTextureFromIndexedSurfaceWithPalette(m_renderer, this, unitInfo.top, TransparentColorIndex));
            }
        }
    }
}

Color cPlayer::getEmblemBackgroundColorForHouse(houseID houseId)
{
    switch (houseId) {
        case houseID::ATREIDES:
            return Color{8, 12, 89,255};
        case houseID::HARKONNEN:
            return Color{60, 0, 0,255};
        case houseID::ORDOS:
            return Color{0, 32, 0,255};
        case houseID::SARDAUKAR:
            return Color{101, 12, 101,255};
        default:
            return Color{100, 255, 100,255};
    }
}

bool cPlayer::hasAlmostReachMaxSpiceStorageCapacity() const
{
    return !bEnoughSpiceCapacityToStoreCredits(250);
}

bool cPlayer::bEnoughSpiceCapacityToStoreCredits() const
{
    return bEnoughSpiceCapacityToStoreCredits(0);
}

bool cPlayer::bEnoughSpiceCapacityToStoreCredits(int threshold) const
{
    return (maxCredits_ - threshold) > credits;
}

bool cPlayer::bEnoughPower() const
{
    if (!m_settings->isSkirmish()) {
        // AI cheats on power
        if (!m_Human) {
            // Dune 2 non-skirmish AI cheats; else it will be unplayable in some missions.
            // the Dune 2 AI basically has always enough power, to make it somewhat more 'fair' lets check for
            // ConstYard + Windtrap. If both destroyed we are out of power.
            return hasAtleastOneStructure(structureID::WINDTRAP) || hasAtleastOneStructure(structureID::CONSTYARD);
        }
    }

    return powerProduce_ >= powerUsage_;
}

bool cPlayer::hasRadarAndEnoughPower() const
{
    return getAmountOfStructuresForType(structureID::RADAR) > 0 && bEnoughPower();
}

std::string cPlayer::asString() const
{
    return std::format("Player [id={}, human={}, sidebar={:#x}]", this->id, this->m_Human, reinterpret_cast<std::uintptr_t>(this->sidebar));
}

/**
 * This function returns the amount for the given structure type. If structureType param is invalid, then it will
 * return -1
 * @param structureType
 * @return
 */
int cPlayer::getAmountOfStructuresForType(structureID structureType) const
{
    if (structureType > structureID::RTURRET) return -1;
    return iStructures[structureType];
}

/**
 * This function will return the amount of units for given type, but it is not (yet) optimized, so it will
 * loop over all units and count them. Use it with caution.
 * return -1
 * @param unitType
 * @return
 */
int cPlayer::getAmountOfUnitsForType(unitTypeID unitType) const
{
    if (unitType >= unitTypeID::COUNT) return -1;
    return getAllMyUnitsForType(unitType).size();
}

void cPlayer::markUnitsForGroup(const int groupId) const
{
    const int groupIndex = groupIdToIndex(groupId);
    if (groupIndex < 0) return;

    // go over all units, and mark units for this group if selected.
    // and unmark them for the group when not/no longer selected.
    for (auto &pUnit : *m_objects->getUnits()) {
        if (!pUnit.isValid()) continue;
        if (!pUnit.belongsTo(this)) continue;
        if (pUnit.isSelected()) {
            pUnit.iGroups[groupIndex] = true;
            continue;
        }

        // unit belongs to this group, but is not/no longer selected. So unmark it.
        if (pUnit.iGroups[groupIndex]) {
            pUnit.iGroups[groupIndex] = false;
        }
    }
}

std::vector<int> cPlayer::getAllMyUnitsForGroupNr(const int groupId) const
{
    const int groupIndex = groupIdToIndex(groupId);
    if (groupIndex < 0) return {};

    std::vector<int> ids = std::vector<int>();
    for (int i = 0; i < m_objects->getUnitsSize(); i++) {
        cUnit *pUnit = m_objects->getUnit(i);
        if (!pUnit->isAlive()) continue;
        if (!pUnit->belongsTo(this)) continue;
        if (pUnit->isMarkedForRemoval()) continue; // do not count marked for removal units

        if (pUnit->iGroups[groupIndex]) {
            ids.push_back(i);
        }
    }
    return ids;
}

std::vector<int> cPlayer::getAllMyUnitsWithinViewportRect(const cRectangle &rect) const
{
    std::vector<int> ids = std::vector<int>();
    for (int i = 0; i < m_objects->getUnitsSize(); i++) {
        cUnit *pUnit = m_objects->getUnit(i);
        if (!pUnit->isAlive()) continue;
        if (!pUnit->belongsTo(this)) continue;
        if (pUnit->isMarkedForRemoval()) continue; // do not count marked for removal units

        if (!rect.isPointWithin(pUnit->center_draw_x(), pUnit->center_draw_y())) {
            continue;
        }

        ids.push_back(i);
    }
    return ids;
}

std::vector<int> cPlayer::getInfantryUnitsOnViewport(const cRectangle &rect) const
{
    std::vector<int> ids = std::vector<int>();
    for (int i = 0; i < m_objects->getUnitsSize(); i++) {
        cUnit *pUnit = m_objects->getUnit(i);
        if (!pUnit->isAlive()) continue;
        if (!pUnit->belongsTo(this)) continue;
        if (pUnit->isMarkedForRemoval()) continue; // do not count marked for removal units
        if (!pUnit->isInfantryUnit()) continue;

        if (!rect.isPointWithin(pUnit->center_draw_x(), pUnit->center_draw_y())) {
            continue;
        }

        ids.push_back(i);
    }
    return ids;
}

std::vector<int> cPlayer::getWheelUnitsOnViewport(const cRectangle &rect) const
{
    std::vector<int> ids = std::vector<int>();
    for (int i = 0; i < m_objects->getUnitsSize(); i++) {
        cUnit *pUnit = m_objects->getUnit(i);
        if (!pUnit->isAlive()) continue;
        if (!pUnit->belongsTo(this)) continue;
        if (pUnit->isMarkedForRemoval()) continue; // do not count marked for removal units
        if (!pUnit->isWheelUnit()) continue;

        if (!rect.isPointWithin(pUnit->center_draw_x(), pUnit->center_draw_y())) {
            continue;
        }

        ids.push_back(i);
    }
    return ids;
}

std::vector<int> cPlayer::getTankUnitsOnViewport(const cRectangle &rect) const
{
    std::vector<int> ids = std::vector<int>();
    for (int i = 0; i < m_objects->getUnitsSize(); i++) {
        cUnit *pUnit = m_objects->getUnit(i);
        if (!pUnit->isAlive()) continue;
        if (!pUnit->belongsTo(this)) continue;
        if (pUnit->isMarkedForRemoval()) continue; // do not count marked for removal units
        if (!pUnit->isTankUnit()) continue;

        if (!rect.isPointWithin(pUnit->center_draw_x(), pUnit->center_draw_y())) {
            continue;
        }

        ids.push_back(i);
    }
    return ids;
}

std::vector<int> cPlayer::getLauncherUnitsOnViewport(const cRectangle &rect) const
{
    std::vector<int> ids = std::vector<int>();
    for (int i = 0; i < m_objects->getUnitsSize(); i++) {
        cUnit *pUnit = m_objects->getUnit(i);
        if (!pUnit->isAlive()) continue;
        if (!pUnit->belongsTo(this)) continue;
        if (pUnit->isMarkedForRemoval()) continue; // do not count marked for removal units
        if (!pUnit->isLauncherUnit()) continue;

        if (!rect.isPointWithin(pUnit->center_draw_x(), pUnit->center_draw_y())) {
            continue;
        }

        ids.push_back(i);
    }
    return ids;
}

std::vector<int> cPlayer::getHarvesterUnitsOnViewport(const cRectangle &rect) const
{
    std::vector<int> ids = std::vector<int>();
    for (int i = 0; i < m_objects->getUnitsSize(); i++) {
        cUnit *pUnit = m_objects->getUnit(i);
        if (!pUnit->isAlive()) continue;
        if (!pUnit->belongsTo(this)) continue;
        if (pUnit->isMarkedForRemoval()) continue; // do not count marked for removal units
        if (!pUnit->isHarvester()) continue;

        if (!rect.isPointWithin(pUnit->center_draw_x(), pUnit->center_draw_y())) {
            continue;
        }

        ids.push_back(i);
    }
    return ids;
}

/**
 * This function will return the amount of units for given type, but it is not (yet) optimized, so it will
 * loop over all units and count them. Use it with caution.
 * return -1
 * @param unitTypes (vector of all unitTypes to check)
 * @return
 */
int cPlayer::getAmountOfUnitsForType(const std::vector<unitTypeID> &unitTypes) const
{
    int count = 0;
    for (int i = 0; i < m_objects->getUnitsSize(); i++) {
        cUnit *cUnit = m_objects->getUnit(i);
        if (!cUnit->isValid()) continue;
        if (cUnit->iPlayer != this->getId()) continue;
        if (std::find(unitTypes.begin(), unitTypes.end(), cUnit->iType) != unitTypes.end()) {
            count++;
        }
    }
    return count;
}


/**
 * Returns the bitmap for structure type "index", this structure has been colorized beforehand for this player and is
 * in same color depth as bmp_screen.
 * @param index
 * @return
 */
Texture *cPlayer::getStructureBitmap(structureID structureType)
{
    if (structureType >= structureID::COUNT) {
        d2tm_assert(false && "getStructureBitmap called with invalid index");
        return nullptr;
    }

    return bmp_structure[structureType].get();
}

/**
 * Returns the flash bitmap for structure type "index", this structure has been colorized beforehand for this player and is
 * in same color depth as bmp_screen.
 * @param index
 * @return
 */
Texture *cPlayer::getStructureBitmapFlash(structureID structureType)
{
    if (structureType >= structureID::COUNT) {
        d2tm_assert(false && "getStructureBitmapFlash called with invalid structure type index");
        return nullptr;
    }

    return bmp_structure_flash[structureType].get();
}

Texture *cPlayer::getFlagBitmap()
{
    return bmp_flag;
}

Texture *cPlayer::getFlagSmallBitmap()
{
    return bmp_flag_small;
}

/**
 * Returns the bitmap for unit type "index", this unit has been colorized beforehand for this player and is
 * in same color depth as bmp_screen.
 * @param index
 * @return
 */
Texture *cPlayer::getUnitBitmap(unitTypeID index)
{
    if (index >= unitTypeID::COUNT) {
        d2tm_assert(false && "getUnitBitmap called with invalid index");
        return nullptr;
    }

    if (bmp_unit[index]) {
        return bmp_unit[index].get();
    }

    return nullptr;
}

/**
 * Returns the bitmap for unit top type "index", this top of unit has been colorized beforehand for this player and is
 * in same color depth as bmp_screen.
 * @param index
 * @return
 */
Texture *cPlayer::getUnitTopBitmap(unitTypeID index)
{
    if (index >= unitTypeID::COUNT) {
        d2tm_assert(false && "getUnitTopBitmap called with invalid index");
        return nullptr;
    }

    if (bmp_unit_top[index]) {
        return bmp_unit_top[index].get();
    }

    return nullptr;
}

Texture *cPlayer::getUnitShadowBitmap(unitTypeID index)
{
    if (index >= unitTypeID::COUNT) {
        d2tm_assert(false && "getUnitShadowBitmap called with invalid index");
        return nullptr;
    }

    if (m_infos->getUnitInfo(index).shadow) {
        return m_infos->getUnitInfo(index).shadow;
    }
    else
        return nullptr;
}

bool cPlayer::hasWor() const
{
    return iStructures[structureID::WOR] > 0;
}

bool cPlayer::hasBarracks() const
{
    return iStructures[structureID::BARRACKS] > 0;
}

bool cPlayer::hasAtleastOneStructure(structureID structureType) const
{
    if (structureType >= structureID::COUNT) return false;

    return iStructures[structureType] > 0;
}

bool cPlayer::hasEnoughCreditsFor(float requestedAmount) const
{
    return credits >= requestedAmount;
}

bool cPlayer::hasEnoughCreditsForUnit(unitTypeID unitType)
{
    if (unitType >= unitTypeID::COUNT) return false;
    return this->credits >= m_infos->getUnitInfo(unitType).cost;
}

bool cPlayer::hasEnoughCreditsForStructure(structureID structureType)
{
    if (structureType >= structureID::COUNT) return false;
    return this->credits >= m_infos->getStructureInfo(structureType).cost;
}

bool cPlayer::hasEnoughCreditsForUpgrade(upgradeTypeID upgradeType)
{
    if (upgradeType >= upgradeTypeID::COUNT) return false;
    return this->credits >= m_infos->getUpgradeInfo(upgradeType).cost;
}

/**
 * Returns house based fading/pulsating color
 * @return
 */
Color cPlayer::getHouseFadingColor() const
{
    Color color = Color::White; //{255, 255, 255,255};
    if (house == houseID::ATREIDES) {
        color = Color::Blue; //Color{0, 0, 255,255};
    }
    if (house == houseID::HARKONNEN) {
        color = Color::Red; //Color{255, 0, 0,255};
    }
    if (house == houseID::ORDOS) {
        color = Color::Green; //Color{0, 255, 0,255};
    }
    if (house == houseID::SARDAUKAR) {
        color = Color::Purple; //Color{255, 0, 255,255};
    }

    // TODO other m_houseInfo (Sardaukar, etc)
    return color;
}

/**
 * Returns the error fading color (red to black pulsating)
 * @return
 */
Color cPlayer::getErrorFadingColor() const
{
    return Color::Red; //{255,0,0,255};
}

/**
 * Returns the error fading color (red to black pulsating)
 * @return
 */
Color cPlayer::getPrimaryBuildingFadingColor() const
{
    return Color::Green; //{0,255,0,255};
}

/**
 * Returns the fading white color
 * @return
 */
Color cPlayer::getSelectFadingColor() const
{
    return m_screenFader->getColorFadeSelected(255, 255, 255);
}

eHouseBitFlag cPlayer::getHouseBitFlag()
{
    switch (house) {
        case houseID::ATREIDES:
            return eHouseBitFlag::Atreides;
        case houseID::HARKONNEN:
            return eHouseBitFlag::Harkonnen;
        case houseID::ORDOS:
            return eHouseBitFlag::Ordos;
        case houseID::SARDAUKAR:
            return eHouseBitFlag::Sardaukar;
        case houseID::FREMEN:
            return eHouseBitFlag::Fremen;
        default:
            return eHouseBitFlag::Unknown;
    }
}

void cPlayer::increaseStructureAmount(structureID structureType)
{
    if (structureType >= structureID::COUNT) return;
    iStructures[structureType]++;

    log(std::format("increaseStructureAmount result: iStructures[{}(={})]={}",
                    structureType, m_infos->getStructureInfo(structureType).name, iStructures[structureType]));
}

void cPlayer::decreaseStructureAmount(structureID structureType)
{
    if (structureType >= structureID::COUNT) return;

    iStructures[structureType]--;

    log(std::format("decreaseStructureAmount result: iStructures[{}(={})]={}",
                    structureType, m_infos->getStructureInfo(structureType).name, iStructures[structureType]));
}

std::string cPlayer::getHouseName() const
{
    return getHouseNameForId(house);
}

std::string cPlayer::getHouseNameForId(houseID house)
{
    if (house == houseID::ATREIDES) {
        return "Atreides";
    }
    else if (house == houseID::HARKONNEN) {
        return "Harkonnen";
    }
    else if (house == houseID::ORDOS) {
        return "Ordos";
    }
    else if (house == houseID::SARDAUKAR) {
        return "Sardaukar";
    }
    else if (house == houseID::FREMEN) {
        return "Fremen";
    }
    else if (house == houseID::MERCENARY) {
        return "Mercenary";
    }
    else if (house == houseID::GENERALHOUSE) {
        return "Generalhouse (none)";
    }
    else if (house == houseID::CORRINO) {
        return "Corrino / House for worms";
    }
    return "Unknown !?";
}

void cPlayer::giveCredits(float amountToGive)
{
    credits += amountToGive;
}

/**
 * Returns all structure ids belonging to player
 *
 * NOTE: This is a slow method, as it iterates though all possible unit ids
 *
 * TODO: This can be done smarter because we receive notifications when a structure gets created/destroyed!
 * @return
 */
std::vector<int> cPlayer::getAllMyStructuresAsId()
{
    return getAllMyStructuresAsIdForType(structureID::INVALID);
}

std::vector<int> cPlayer::getAllMyStructuresAsIdForType(structureID structureType)
{
    std::vector<int> ids = std::vector<int>();
    for (int i = 0; i < MAX_STRUCTURES; i++) {
        cAbstractStructure *abstractStructure = m_objects->getStructures()[i];
        if (!abstractStructure) continue;
        if (!abstractStructure->isValid()) continue;
        if (!abstractStructure->belongsTo(this)) continue;

        // should filter by structure type?
        if (structureType != structureID::INVALID) {
            if (abstractStructure->getType() != structureType) continue; // not the same? skip...
        }

        ids.push_back(i);
    }

    return ids;
}

bool cPlayer::isSameTeamAs(const cPlayer *pPlayer) const
{
    if (pPlayer == nullptr) return false;
    return pPlayer->iTeam == iTeam;
}

/**
 * Update player state
 */
void cPlayer::update()
{
    powerUsage_ = m_structureUtils->getTotalPowerUsageForPlayer(this);
    powerProduce_ = m_structureUtils->getTotalPowerOutForPlayer(this);
    // update spice capacity
    maxCredits_ = m_structureUtils->getTotalSpiceCapacityForPlayer(this);
}

int cPlayer::getCredits() const
{
    return credits;
}

void cPlayer::setCredits(int credits)
{
    this->credits = credits;
}

void cPlayer::substractCredits(float amount)
{
    credits -= amount;
}

float cPlayer::getMaxCredits() const
{
    return maxCredits_;
}

int cPlayer::getPowerProduced() const
{
    return powerProduce_;
}

int cPlayer::getPowerUsage() const
{
    return powerUsage_;
}

/**
 * Gives the player credits, but caps at max spice/credits capacity.
 * @param amount
 */
void cPlayer::dumpCredits(int amount)
{
    // only harvested spice needs storage; credits above capacity (ie starting credits) are kept
    float storageLeft = maxCredits_ - credits;
    if (storageLeft <= 0) return;
    giveCredits(std::min(static_cast<float>(amount), storageLeft));
}

/**
 * Think function, called every 100ms.
 */
void cPlayer::think()
{
    if (brain_ && !isBrainFrozen()) {
        brain_->think();
    }
}

/**
 * Think function, called every 5 ms.
 */
void cPlayer::thinkFast()
{
    if (sidebar) {
        sidebar->think();
    }

    if (brain_ && !isBrainFrozen()) {
        brain_->thinkFast();
    }
}


bool cPlayer::isBrainFrozen() const
{
    // sandworms keep moving
    return m_settings->isDebugMode() && m_settings->isAiFrozen() && getId() != AI_WORM;
}

void cPlayer::setBrain(std::unique_ptr<brains::cPlayerBrain> brain)
{
    brain_ = std::move(brain);
}

bool cPlayer::isStructureTypeAvailableForConstruction(structureID iStructureType) const
{
    cBuildingListItem *pItem = sidebar->getBuildingListItem(eListType::LIST_CONSTYARD, std::to_underlying(iStructureType));
    return pItem != nullptr;
}

bool cPlayer::canBuildUnitType(unitTypeID iUnitType) const
{
    eListType listType = m_infos->getUnitInfo(iUnitType).listType;
    cBuildingListItem *pItem = sidebar->getBuildingListItem(listType, std::to_underlying(iUnitType));
    bool result = pItem != nullptr;
    log(std::format("canBuildUnitType(unitType={}) -> {}", iUnitType, result ? "TRUE" : "FALSE"));
    return result;
}

bool cPlayer::canBuildSpecialType(int iType) const
{
    eListType listType = m_infos->getSpecialInfo(iType).listType;
    cBuildingListItem *pItem = sidebar->getBuildingListItem(listType, iType);

    bool result = pItem != nullptr;

    log(std::format("canBuildSpecialType(iType={}) -> {}", iType, result ? "TRUE" : "FALSE"));

    return result;
}

structureID cPlayer::getStructureTypeBeingBuilt() const
{
    cBuildingListItem *pItem = getStructureBuildingListItemBeingBuilt();
    if (pItem) {
        return toStructureID(pItem->getBuildId());
    }
    return structureID::INVALID;
}

cBuildingListItem *cPlayer::getStructureBuildingListItemBeingBuilt() const
{
    return itemBuilder->getListItemWhichIsBuilding(eListType::LIST_CONSTYARD, 0);
}

/**
 * Checks if anything is built in the list/sublist combination for this unitType. This could mean the unitType
 * itself is being built OR that another unit is built using the same list/sublist as this unitType. Example: A QUAD
 * and a TRIKE share the same list/sublist. If a QUAD is being built and you pass in the unitType TRIKE then this
 * function will return true.
 * @param iUnitType
 * @return
 */
bool cPlayer::isBuildingSomethingInSameListSubListAsUnitType(unitTypeID iUnitType) const
{
    s_UnitInfo &p = m_infos->getUnitInfo(iUnitType);
    eListType listType = p.listType;
    int subListId = p.subListId;

    return isBuildingAnythingForListAndSublist(listType, subListId);
}

bool cPlayer::isBuildingAnythingForListAndSublist(eListType listType,
        int subListId) const
{
    return itemBuilder->isAnythingBeingBuiltForListType(listType, subListId);
}


/**
 * Checks if the given structureType is available for upgrading. If so, returns the corresponding cBuildingListItem
 * which can be used later (ie, to execute an upgrade, or check other info)
 *
 * @param iStructureType
 * @return
 */
cBuildingListItem *cPlayer::isUpgradeAvailableToGrantStructure(structureID iStructureType) const
{
    return isUpgradeAvailableToGrant(STRUCTURE, std::to_underlying(iStructureType));
}


/**
 * Checks if the given unitType is available for upgrading. If so, returns the corresponding cBuildingListItem
 * which can be used later (ie, to execute an upgrade, or check other info)
 *
 * @param iUnitTYpe
 * @return
 */
cBuildingListItem *cPlayer::isUpgradeAvailableToGrantUnit(unitTypeID iUnitType) const
{
    return isUpgradeAvailableToGrant(UNIT, std::to_underlying(iUnitType));
}

/**
 * Checks if an upgrade exists for the 'providesType' (ie UNIT/STRUCTURE) and a specific kind of that type (providesTypeId), ie
 * a QUAD, or RTURRET, etc.
 *
 * @param providesType (UNIT/STRUCTURE)
 * @param providesTypeId (ex: QUAD, TANK, RTURRET, etc)
 * @return
 */
cBuildingListItem *cPlayer::isUpgradeAvailableToGrant(eBuildType providesType, int providesTypeId) const
{
    cBuildingList *pList = sidebar->getList(eListType::LIST_UPGRADES);
    for (int i = 0; i < MAX_ITEMS; i++) {
        cBuildingListItem *pItem = pList->getItem(i);
        if (pItem == nullptr) continue;
        const s_UpgradeInfo &theUpgrade = pItem->getUpgradeInfo();
        if (theUpgrade.providesType != providesType) continue;
        if (theUpgrade.providesTypeId == providesTypeId) {
            return pItem;
        }
    }
    return nullptr;
}


/**
 * Checks if any Upgrade is in progress for the given listType/sublistId
 *
 * @param listType
 * @param sublistId
 * @return
 */
cBuildingListItem *cPlayer::isUpgradingList(eListType listType, int sublistId) const
{
    int listId = eListTypeAsInt(listType);
    cBuildingList *upgradesList = sidebar->getList(eListType::LIST_UPGRADES);
    if (upgradesList == nullptr) {
        log(std::format("isUpgradingList for listType [{}] and sublistId [{}], could not find upgradesList!? - will return nullptr.",
                        listId, sublistId));
        d2tm_assert(false);
        return nullptr;
    }

    for (int i = 0; i < MAX_ITEMS; i++) {
        cBuildingListItem *pItem = upgradesList->getItem(i);
        if (pItem == nullptr) continue;
        const s_UpgradeInfo &theUpgrade = pItem->getUpgradeInfo();
        // is this upgrade applicable to the listType/sublistId we're interested in?
        if (theUpgrade.providesTypeList == listType && theUpgrade.providesTypeSubList == sublistId) {
            if (pItem->isBuilding()) {
                // it is in progress, so yes!
                return pItem;
            }
        }
    }
    return nullptr;
}

cBuildingListItem *cPlayer::isUpgradingConstyard() const
{
    return isUpgradingList(eListType::LIST_CONSTYARD, 0);
}

/**
 * Returns true if anything is built from ConstYard
 */
cBuildingListItem *cPlayer::isBuildingStructure() const
{
    return itemBuilder->getListItemWhichIsBuilding(eListType::LIST_CONSTYARD, 0);
}

bool cPlayer::startBuildingUnit(unitTypeID iUnitType) const
{
    s_UnitInfo &unitType = m_infos->getUnitInfo(iUnitType);
    eListType listType = unitType.listType;
    bool startedBuilding = sidebar->startBuildingItemIfOk(listType, std::to_underlying(iUnitType));

    if (m_settings->isDebugMode()) {
        const std::string result = startedBuilding ? "SUCCESS" : "FALSE";
        log(std::format("Wanting to build unit [{}] iUnitType = [{}], with listType[{}] - {}",
                        unitType.name, iUnitType, eListTypeAsInt(listType), result));
    }
    return startedBuilding;
}

bool cPlayer::startBuildingStructure(structureID iStructureType) const
{
    eListType listType = eListType::LIST_CONSTYARD;

    bool startedBuilding = sidebar->startBuildingItemIfOk(listType, std::to_underlying(iStructureType));

    if (m_settings->isDebugMode()) {
        const std::string result = startedBuilding ? "SUCCESS" : "FALSE";
        log(std::format("Wanting to build structure [{}] iStructureType = [{}], with listType[{}] - {}",
                        m_infos->getStructureInfo(iStructureType).name, iStructureType, eListTypeAsInt(listType), startedBuilding));
    }
    return startedBuilding;
}

bool cPlayer::startBuildingSpecial(int iSpecialType) const
{
    eListType listType = eListType::LIST_PALACE;

    bool startedBuilding = sidebar->startBuildingItemIfOk(listType, iSpecialType);

    if (m_settings->isDebugMode()) {
        const std::string result = startedBuilding ? "SUCCESS" : "FALSE";
        log(std::format("Wanting to build special [{}] iSpecialType = [{}], with listType[{}] - {}",
                        m_infos->getSpecialInfo(iSpecialType).description, iSpecialType, eListTypeAsInt(listType), result));
    }
    return startedBuilding;
}

bool cPlayer::startUpgrading(int iUpgradeType) const
{
    eListType listType = eListType::LIST_UPGRADES;
    bool startedBuilding = sidebar->startBuildingItemIfOk(listType, iUpgradeType);

    if (m_settings->isDebugMode()) {
        const std::string result = startedBuilding ? "SUCCESS" : "FALSE";
        log(std::format("Wanting to start upgrade [{}] iUpgradeType = [{}], with listType[{}] - {}",
                        m_infos->getUpgradeInfo(toUpgradeTypeID(iUpgradeType)).description, iUpgradeType, eListTypeAsInt(listType), result));
    }
    return startedBuilding;
}

/**
 * Returns true if anything is built and awaiting placement from ConstYard
 */
bool cPlayer::isBuildingStructureAwaitingPlacement() const
{
    return itemBuilder->isAnythingBeingBuiltForListIdAwaitingPlacement(eListType::LIST_CONSTYARD, 0);
}

/**
 * Returns true if anything is built & awaiting deployment from Palace
 */
bool cPlayer::isSpecialAwaitingPlacement() const
{
    return itemBuilder->isAnythingBeingBuiltForListIdAwaitingDeployment(eListType::LIST_PALACE, 0);
}

/**
 *
 * @return
 */
cBuildingListItem *cPlayer::getSpecialAwaitingPlacement() const
{
    return itemBuilder->getListItemWhichIsAwaitingDeployment(eListType::LIST_PALACE, 0);
}



/**
 * Evaluates where to place a structure. Returns a cell where structure can be placed. Will assume the area has
 * proper terrain, is not blocked by any other structure. If there are any friendly units there, it assumes
 * they can be moved away, and thus ignores them. However, enemy units will block placement.
 *
 * When no cell can be found, this function will return -1
 *
 * @param structureType
 * @return
 */
int cPlayer::findCellToPlaceStructure(structureID structureType)
{
    // find place (fast, if possible), where to place it
    // ignore any units (we can move them out of the way). But do take
    // terrain and other structures into consideration!

    const std::vector<int> &allMyStructuresAsId = getAllMyStructuresAsId();
    std::vector<int> potentialCells = std::vector<int>();

    int iWidth = m_infos->getStructureInfo(structureType).bmp_width / TILESIZE_WIDTH_PIXELS;
    int iHeight = m_infos->getStructureInfo(structureType).bmp_height / TILESIZE_HEIGHT_PIXELS;

    for (auto &id : allMyStructuresAsId) {
        cAbstractStructure *aStructure = m_objects->getStructures()[id];

        // go around any structure, and try to find a cell where we can place a structure.
        int iStartX = m_objects->getMapGeometry()->getCellX(aStructure->getCell());
        int iStartY = m_objects->getMapGeometry()->getCellY(aStructure->getCell());

        int iEndX = iStartX + aStructure->getWidth(); // not plus 1 because iStartX is 1st cell
        int iEndY = iStartY + aStructure->getHeight(); // not plus 1 because iStartY is 1st cell

        // start is topleft/above structure, but also take size of the structure to place
        // into acount. So ie, a structure of 2x2 will be attempted (at first) at y - 2.
        // attempt at 'top' first:
        int topLeftX = iStartX - iWidth;
        int topLeftY = iStartY - iHeight;

        // check: from top left to top right
        for (int sx = topLeftX; sx < iEndX; sx++) {
            int cell = m_objects->getMapGeometry()->getCellWithMapBorders(sx, topLeftY);
            if (cell < 0) continue;

            const s_PlaceResult &result = canPlaceStructureAt(cell, structureType);
            bool canPlaceStructureAt = result.success || result.onlyMyUnitsBlock;
            if (canPlaceStructureAt) {
                potentialCells.push_back(cell);
            }
        }

        int bottomLeftX = topLeftX;
        int bottomLeftY = iEndY;
        // check: from bottom left to bottom right
        for (int sx = bottomLeftX; sx < iEndX; sx++) {
            int cell = m_objects->getMapGeometry()->getCellWithMapBorders(sx, bottomLeftY);
            if (cell < 0) continue;

            const s_PlaceResult &result = canPlaceStructureAt(cell, structureType);
            bool canPlaceStructureAt = result.success || result.onlyMyUnitsBlock;
            if (canPlaceStructureAt) {
                potentialCells.push_back(cell);
            }
        }

        // left to structure (not from top!)
        int justLeftX = topLeftX;
        int justLeftY = iStartY - (iHeight - 1);
        for (int sy = justLeftY; sy < iEndY; sy++) {
            int cell = m_objects->getMapGeometry()->getCellWithMapBorders(justLeftX, sy);
            if (cell < 0) continue;

            const s_PlaceResult &result = canPlaceStructureAt(cell, structureType);
            bool canPlaceStructureAt = result.success || result.onlyMyUnitsBlock;
            if (canPlaceStructureAt) {
                potentialCells.push_back(cell);
            }
        }

        // right to structure (not top!)
        int justRightX = iEndX;
        int justRightY = iStartY - (iHeight - 1);
        for (int sy = justRightY; sy < iEndY; sy++) {
            int cell = m_objects->getMapGeometry()->getCellWithMapBorders(justRightX, sy);
            if (cell < 0) continue;

            const s_PlaceResult &result = canPlaceStructureAt(cell, structureType);
            bool canPlaceStructureAt = result.success || result.onlyMyUnitsBlock;
            if (canPlaceStructureAt) {
                potentialCells.push_back(cell);
            }
        }

        // if we have found any we randomly abort
        if (!potentialCells.empty()) {
            if (RNG::rnd(100) < 33) {
                break;
            }
        }
    }

    if (!potentialCells.empty()) {
        if (structureType == structureID::TURRET || structureType == structureID::RTURRET) {
//                // first shuffle, before going through the list
//                std::random_shuffle(potentialCells.begin(), potentialCells.end());
//
//                std::vector<int> potentialFurtherCells = std::vector<int>();
//                int found = 0;
//                double distance = 128; // arbitrary distance as 'border'
//                for (auto &potentialCell : potentialCells) {
//                    double dist = map.distance(centerOfBase, potentialCell);
//                    if (dist > distance) {
//                        potentialFurtherCells.push_back(potentialCell);
//                        found++;
//                        if (found > 5) {
//                            break;
//                        }
//                    }
//                }
//
//                if (!potentialFurtherCells.empty()) {
//                    // shuffle the 5 'furthest'
//                    std::random_shuffle(potentialFurtherCells.begin(), potentialFurtherCells.end());
//                }

            // for now pick random position, but in the future do something more smart
            std::shuffle(potentialCells.begin(), potentialCells.end(), RNG::getGenerator());
        }
        else {
            // found one, shuffle, and then return the first
            std::shuffle(potentialCells.begin(), potentialCells.end(),RNG::getGenerator());
        }
        return potentialCells.front();
    }

    return -1;
}

eCantBuildReason cPlayer::canBuildUnit(unitTypeID iUnitType, bool checkIfAffordable)
{
    // Once known, a check will be made to see if the AI has a structure to produce that
    // unit type. If not, it will return false.
    log(std::format("canBuildUnit: Wanting to build iUnitType = [{}(={})] allowed?...", iUnitType, m_infos->getUnitInfo(iUnitType).name));

    // a house without a tech tree node for this unit can never build it (the AI asks every house for all special units)
    const TechNode *node = m_infos->findUnitNode(getHouse(), iUnitType);
    if (node == nullptr) {
        log("canBuildUnit: FALSE, because this house does not have this unit");
        return eCantBuildReason::NOT_AVAILABLE;
    }

    // CHECK 1: Do we have the money?
    if (checkIfAffordable) {
        if (!hasEnoughCreditsForUnit(iUnitType)) {
            log(std::format("canBuildUnit: FALSE, because cost {} higher than credits {}", m_infos->getUnitInfo(iUnitType).cost, getCredits()));
            return eCantBuildReason::NOT_ENOUGH_MONEY; // NOPE
        }
    }

    // CHECK 2: Are we building this unit type?
    if (isBuildingSomethingInSameListSubListAsUnitType(iUnitType)) {
        log("canBuildUnit: FALSE, because already building unitType");
        return eCantBuildReason::ALREADY_BUILDING;
    }

    structureID iStrucType = m_structureUtils->getStructureTypeByUnitBuildId(std::to_underlying(iUnitType), getHouse());

    // Do the reality-check, do we have the building needed?
    if (!hasAtleastOneStructure(iStrucType)) {
        log(std::format("canBuildUnit: FALSE, because we do not own the required structure type [{}] for this unit: [{}]",
                        m_infos->getStructureInfo(iStrucType).name, m_infos->getUnitInfo(iUnitType).name));
        return eCantBuildReason::REQUIRES_STRUCTURE;
    }

    // the tech tree names the other structures that are needed (for example, the Ix for a super tank)
    for (const structureID needed : node->needs) {
        if (hasAtleastOneStructure(needed)) continue;
        log(std::format("canBuildUnit: FALSE, because we do not own the required ADDITIONAL structure type [{}] for this unit: [{}]",
                        m_infos->getStructureInfo(needed).name, m_infos->getUnitInfo(iUnitType).name));
        return eCantBuildReason::REQUIRES_ADDITIONAL_STRUCTURE;
    }

    if (!canBuildUnitType(iUnitType)) {
        // not available to build (not in list)
        // assume it requires an upgrade?
        log(std::format("canBuildUnit: REQUIRES_UPGRADE, because we can't find it in the expected list [{}] for this unit: [{}]",
                        eListTypeAsInt(m_infos->getUnitInfo(iUnitType).listType), m_infos->getUnitInfo(iUnitType).name));
        return eCantBuildReason::REQUIRES_UPGRADE;
    }

    if (m_objects->getUnits()->isUnitLimitReached()) {
        log("canBuildUnit: FALSE, reason UNIT_LIMIT_REACHED");
        return eCantBuildReason::UNIT_LIMIT_REACHED;
    }

    log("canBuildUnit: ALLOWED");

    return eCantBuildReason::NONE;
}

eCantBuildReason cPlayer::canBuildSpecial(int iType)
{
    // Once known, a check will be made to see if the AI has a structure to produce that
    // unit type. If not, it will return false.
    s_SpecialInfo &special = m_infos->getSpecialInfo(iType);
    log(std::format("canBuildSpecial: Wanting to build iType = [{}(={})] allowed?...", iType, special.description));

    // Do we have the building needed?
    structureID iStrucType = structureID::PALACE; // TODO: get from "special" data structure?
    if (!hasAtleastOneStructure(iStrucType)) {
        log(std::format("canBuildUnit: FALSE, because we do not own the required structure type [{}] for [{}]",
                        m_infos->getStructureInfo(iStrucType).name, special.description));
        return eCantBuildReason::REQUIRES_STRUCTURE;
    }

    // Are we building this thing already?
    if (isBuildingAnythingForListAndSublist(special.listType, special.subListId)) {
        log("canBuildSpecial: FALSE, because already building it");
        return eCantBuildReason::ALREADY_BUILDING;
    }

    if (!canBuildSpecialType(iType)) {
        // not available to build (not in list)
        // assume it requires an upgrade?
        log(std::format("canBuildUnit: REQUIRES_UPGRADE, because we can't find it in the expected list [{}] for this special: [{}]",
                        eListTypeAsInt(special.listType), special.description));
        return eCantBuildReason::REQUIRES_UPGRADE;
    }

    log("canBuildSpecial: ALLOWED");

    return eCantBuildReason::NONE;
}

eCantBuildReason cPlayer::canBuildUnit(unitTypeID iUnitType)
{
    return canBuildUnit(iUnitType, true);
}

bool cPlayer::canBuildUnitBool(unitTypeID iUnitType)
{
    // a full unit pool is temporary: the unit can be built (it waits for a free slot), so AI planning is not affected
    eCantBuildReason reason = canBuildUnit(iUnitType, false);
    return reason == eCantBuildReason::NONE || reason == eCantBuildReason::UNIT_LIMIT_REACHED;
}

int cPlayer::findRandomUnitTarget(int playerIndexToAttack)
{
    // Randomly assemble list, and then pick one
    int iTargets[100];
    std::fill(std::begin(iTargets), std::end(iTargets), -1);

    int maxTargets = 0;

    for (int i = 0; i < m_objects->getUnitsSize(); i++) {
        cUnit *cUnit = m_objects->getUnit(i);
        if (!cUnit->isValid()) continue;
        if (cUnit->iPlayer != playerIndexToAttack) continue;
        // unit belongs to player of the player we wish to attack

        bool isVisibleForPlayer = m_objects->getMap()->isVisible(cUnit->getCell(), this);

        if (m_settings->isDebugMode()) {
            log(std::format("Visible = {}", isVisibleForPlayer));
        }

        // HACK HACK: the AI player does not need to discover an enemy player yet
        if (isVisibleForPlayer || m_settings->isSkirmish()) {
            iTargets[maxTargets] = i;
            maxTargets++;

            if (maxTargets > 99)
                break;
        }
    }

    if (m_settings->isDebugMode()) {
        log(std::format("Targets {}", maxTargets));
    }

    return iTargets[RNG::rnd(maxTargets)];
}

int cPlayer::findRandomStructureTarget(int iAttackPlayer)
{
    // Randomly assemble list, and then pick one
    int iTargets[100];
    std::fill(std::begin(iTargets), std::end(iTargets), -1);

    int iT = 0;

    for (int i = 0; i < MAX_STRUCTURES; i++)
        if (m_objects->getStructures()[i])
            if (m_objects->getStructures()[i]->getOwner() == iAttackPlayer)
                if (m_objects->getMap()->isVisible(m_objects->getStructures()[i]->getCell(), this) ||
                        m_settings->isSkirmish()) {
                    iTargets[iT] = i;

                    iT++;

                    if (iT > 99)
                        break;
                }

    if (m_settings->isDebugMode()) {
        log(std::format("STR] Targets {}", iT));
    }

    return (iTargets[RNG::rnd(iT)]);
}

eCantBuildReason cPlayer::canBuildStructure(structureID iStructureType)
{
    log(std::format("canBuildStructure: Wanting to build iStructureType = [{}]", iStructureType));

    d2tm_assert(iStructureType != structureID::INVALID && "Structure type must be valid");
    d2tm_assert(iStructureType < structureID::COUNT && "Structure type must be < MAX_STRUCTURETYPES");

    // Once known, a check will be made to see if the AI has a structure to produce that
    // unit type. If not, it will return false.
    const s_StructureInfo &structureType = m_infos->getStructureInfo(iStructureType);
    log(std::format("canBuildStructure: Wanting to build iStructureType = [{}(={})], allowed?...",
                    iStructureType, structureType.name));

    // CHECK 1: Do we have the money?
    if (!hasEnoughCreditsForStructure(iStructureType)) {
        log(std::format("canBuildStructure: FALSE, reason NOT_ENOUGH_MONEY: because cost {} > credits {}",
                        structureType.cost, getCredits()));
        return eCantBuildReason::NOT_ENOUGH_MONEY; // NOPE
    }

    // Do the reality-check, do we have the building needed?
    if (!hasAtleastOneStructure(structureID::CONSTYARD)) {
        log(std::format("canBuildStructure: FALSE, reason REQUIRES_STRUCTURE: we do not own the required structure type [{}] for this structure: [{}]",
                        m_infos->getStructureInfo(structureID::CONSTYARD).name, structureType.name));
        return eCantBuildReason::REQUIRES_STRUCTURE;
    }

    // CHECK 2: Are we building another structure already?
    if (isBuildingStructure()) {
        log("canBuildStructure: FALSE, reason ALREADY_BUILDING");
        return eCantBuildReason::ALREADY_BUILDING;
    }

    if (!isStructureTypeAvailableForConstruction(iStructureType)) {
        // not available to build (not in list)
        // assume it requires an upgrade?
        log("canBuildStructure: FALSE, reason REQUIRES_UPGRADE: because we can't find structure in list");
        return eCantBuildReason::REQUIRES_UPGRADE;
    }

    if (m_objects->getStructureFactory()->isStructureLimitReached() && !cStructureFactory::isModifyingTerrain(iStructureType)) {
        log("canBuildStructure: FALSE, reason STRUCTURE_LIMIT_REACHED");
        return eCantBuildReason::STRUCTURE_LIMIT_REACHED;
    }

    log("canBuildStructure: ALLOWED");

    return eCantBuildReason::NONE;
}

cAbstractStructure *cPlayer::placeStructure(int destinationCell, structureID iStructureTypeId, int healthPercentage)
{
    cStructureFactory *pStructureFactory = m_objects->getStructureFactory();
    bool canPlace = canPlaceStructureAt(destinationCell, iStructureTypeId).success;
    if (!canPlace) {
        return nullptr;
    }

    if (pStructureFactory->isStructureLimitReached() && !cStructureFactory::isModifyingTerrain(iStructureTypeId)) {
        return nullptr;
    }

    if (m_autoSlabStructures && m_infos->getStructureInfo(iStructureTypeId).hasConcrete) {
        pStructureFactory->slabStructure(destinationCell, iStructureTypeId, getId());
    }

    return pStructureFactory->createStructure(destinationCell, iStructureTypeId, getId(), healthPercentage);
}

/**
 * Place building list item
 * @param destinationCell
 * @param itemToPlace
 * @return
 */
cAbstractStructure *cPlayer::placeItem(int destinationCell, cBuildingListItem *itemToPlace)
{
    structureID iStructureTypeId = toStructureID(itemToPlace->getBuildId());
    cStructureFactory *pStructureFactory = m_objects->getStructureFactory();

    bool canPlace = canPlaceStructureAt(destinationCell, iStructureTypeId).success;
    if (!canPlace) {
        return nullptr;
    }

    // keep the item in 'place it' mode (and the credits spent on it) until a structure slot frees up
    if (m_objects->getStructureFactory()->isStructureLimitReached() && !cStructureFactory::isModifyingTerrain(iStructureTypeId)) {
        return nullptr;
    }

    // terrain-modifying items (slab, wall) lay their own cells, only on valid terrain
    if (m_autoSlabStructures && !cStructureFactory::isModifyingTerrain(iStructureTypeId)) {
        pStructureFactory->slabStructure(destinationCell, iStructureTypeId, getId());
    }

    int healthPercentage = 100;

    if (m_infos->getStructureInfo(iStructureTypeId).hasConcrete) {
        int slabbed = pStructureFactory->getSlabStatus(destinationCell, iStructureTypeId);
        int height = m_infos->getStructureInfo(iStructureTypeId).bmp_height / TILESIZE_HEIGHT_PIXELS;
        int width = m_infos->getStructureInfo(iStructureTypeId).bmp_width / TILESIZE_WIDTH_PIXELS;
        int surface = width * height;
        healthPercentage = 50 + healthBar(50, slabbed, surface); // the minimum is 50% (with no slabs)
    }

    cAbstractStructure *pStructure = pStructureFactory->createStructure(destinationCell,
                                     iStructureTypeId,
                                     getId(),
                                     healthPercentage);

    buildingListUpdater->onBuildItemCompleted(itemToPlace);
    itemToPlace->decreaseTimesToBuild();
    itemToPlace->setPlaceIt(false);
    itemToPlace->cancelBuilding();
    if (itemToPlace->getTimesToBuild() < 1) {
        itemBuilder->removeItemFromList(itemToPlace);
    }

    return pStructure;
}

void cPlayer::onNotifyGameEvent(const s_GameEvent &event)
{
    // notify building list updater if it was a structure of mine. So it gets removed from the building list.
    switch (event.eventType) {
        case eGameEventType::GAME_EVENT_PLAYER_DEFEATED:
            if (const auto *commonEvent = std::get_if<CommonEvent>(&event.data)) {
                auto msg = std::format("Player {} ({}) has been defeated.", commonEvent->player->getId(),
                                       commonEvent->player->getHouseName());
                if (commonEvent->player != this) {
                    break;
                }
                // addNotification(msg, eNotificationType::BAD);
                const s_GameEvent newEvent {
                    .eventType = eGameEventType::GAME_EVENT_NOTIFICATION,
                    .data = NotificationEvent {
                        .message = msg,
                        .type = eNotificationType::BAD,
                    }
                };                
                m_eventEmitter->emit(newEvent);
            } else {
                Logger::warn(COMP_PLAYER, "cPlayer::onNotifyGameEvent", "GAME_EVENT_PLAYER_DEFEATED did not carry a CommonEvent");
            }
            break;

        case eGameEventType::GAME_EVENT_SPECIAL_LAUNCHED:
            if (const auto *buildEvent = std::get_if<BuildingEvent>(&event.data)) {
                auto msg = std::format("{} launched!", buildEvent->buildingListItem->getNameString());
                // addNotification(msg, eNotificationType::BAD);
                const s_GameEvent newEvent {
                    .eventType = eGameEventType::GAME_EVENT_NOTIFICATION,
                    .data = NotificationEvent {
                        .message = msg,
                        .type = eNotificationType::BAD,
                    }
                };
                m_eventEmitter->emit(newEvent);
            } else {
                Logger::warn(COMP_PLAYER, "cPlayer::onNotifyGameEvent", "GAME_EVENT_SPECIAL_LAUNCHED did not carry a BuildingEvent");
            }
            break;

        case eGameEventType::GAME_EVENT_SPECIAL_SELECT_TARGET:
            if (const auto *buildEvent = std::get_if<BuildingEvent>(&event.data)) {
                if (buildEvent->player == this) {
                    auto msg = std::format("{} is ready for deployment.",
                                           buildEvent->buildingListItem->getNameString());
                    // addNotification(msg, eNotificationType::PRIORITY);
                    const s_GameEvent newEvent {
                        .eventType = eGameEventType::GAME_EVENT_NOTIFICATION,
                        .data = NotificationEvent {
                            .message = msg,
                            .type = eNotificationType::PRIORITY,
                        }
                    };
                    m_eventEmitter->emit(newEvent);
                }
            } else {
                Logger::warn(COMP_PLAYER, "cPlayer::onNotifyGameEvent", "GAME_EVENT_SPECIAL_SELECT_TARGET did not carry a BuildingEvent");
            }
            break;

        case eGameEventType::GAME_EVENT_DISCOVERED:
            if (const auto *commonEvent = std::get_if<CommonEvent>(&event.data)) {
                if (commonEvent->player == this) {
                    onEntityDiscovered(*commonEvent);
                }
            } else {
                Logger::warn(COMP_PLAYER, "cPlayer::onNotifyGameEvent", "GAME_EVENT_DISCOVERED did not carry a CommonEvent");
            }
            break;

        case eGameEventType::GAME_EVENT_DESTROYED:
            if (const auto *commonEvent = std::get_if<CommonEvent>(&event.data)) {
                if (commonEvent->player == this && commonEvent->entityType == eBuildType::STRUCTURE) {
                    onMyStructureDestroyed(*commonEvent);
                }
                if (commonEvent->player == this && commonEvent->entityType == eBuildType::UNIT) {
                    onMyUnitDestroyed(*commonEvent);
                }
            } else {
                Logger::warn(COMP_PLAYER, "cPlayer::onNotifyGameEvent", "GAME_EVENT_DESTROYED did not carry a CommonEvent");
            }
            break;

        case eGameEventType::GAME_EVENT_CREATED:
            if (const auto *commonEvent = std::get_if<CommonEvent>(&event.data)) {
                if (commonEvent->player == this && commonEvent->entityType == eBuildType::STRUCTURE) {
                    buildingListUpdater->onStructureCreated(toStructureID(commonEvent->entitySpecificType));
                    if (toStructureID(commonEvent->entitySpecificType) == structureID::CONSTYARD && selected_structure < 0) {
                        selected_structure = commonEvent->entityID;
                        getSideBar()->setSelectedListId(eListType::LIST_CONSTYARD);
                    }
                }
            } else {
                Logger::warn(COMP_PLAYER, "cPlayer::onNotifyGameEvent", "GAME_EVENT_CREATED did not carry a CommonEvent");
            }
            break;

        case eGameEventType::GAME_EVENT_LIST_ITEM_FINISHED:
            if (const auto *buildEvent = std::get_if<BuildingEvent>(&event.data)) {
                if (buildEvent->player == this && buildEvent->entityType == eBuildType::UPGRADE) {
                    auto msg = std::format("Upgrade: {} completed.", buildEvent->buildingListItem->getNameString());
                    //addNotification(msg, eNotificationType::PRIORITY);
                    const s_GameEvent newEvent {
                        .eventType = eGameEventType::GAME_EVENT_NOTIFICATION,
                        .data = NotificationEvent {
                            .message = msg,
                            .type = eNotificationType::PRIORITY,
                            .player = this,
                        }
                    };
                    m_eventEmitter->emit(newEvent);
                }
                if (buildEvent->player == this && cBuildingListItem::isAutoBuild(buildEvent->entityType, buildEvent->entitySpecificType, m_infos)) {
                    startBuilding(buildEvent->entityType, buildEvent->entitySpecificType);
                }
            } else {
                Logger::warn(COMP_PLAYER, "cPlayer::onNotifyGameEvent", "GAME_EVENT_LIST_ITEM_FINISHED did not carry a BuildingEvent");
            }
            break;

        case eGameEventType::GAME_EVENT_LIST_ITEM_ADDED:
        case eGameEventType::GAME_EVENT_LIST_ITEM_CANCELLED:
            if (const auto *buildEvent = std::get_if<BuildingEvent>(&event.data)) {
                if (buildEvent->player == this && cBuildingListItem::isAutoBuild(buildEvent->entityType, buildEvent->entitySpecificType, m_infos)) {
                    startBuilding(buildEvent->entityType, buildEvent->entitySpecificType);
                }
            } else {
                Logger::warn(COMP_PLAYER, "cPlayer::onNotifyGameEvent", "GAME_EVENT_LIST_ITEM_ADDED/CANCELLED did not carry a BuildingEvent");
            }
            break;
        default:
            break;
    }
    // pass event to brain
    if (brain_ && !isBrainFrozen()) {
        brain_->onNotifyGameEvent(event);
    }

    if (sidebar) {
        sidebar->onNotify(event);
    }
}

void cPlayer::setAutoSlabStructures(bool value)
{
    m_autoSlabStructures = value;
}

unitTypeID cPlayer::getScoutingUnitType()
{
    // TODO: make this configurable within house props
    switch (house) {
        case houseID::HARKONNEN:
            return unitTypeID::QUAD;
        case houseID::ATREIDES:
            return unitTypeID::TRIKE;
        case houseID::ORDOS:
            return unitTypeID::RAIDER;
        case houseID::SARDAUKAR:
            return unitTypeID::QUAD;
        case houseID::FREMEN:
            return unitTypeID::TRIKE;
        default:
            break;
    }

    return unitTypeID::TRIKE;
}


unitTypeID cPlayer::getInfantryType()
{
    // TODO: make this configurable within house props
    switch (house) {
        case houseID::HARKONNEN:
            return unitTypeID::TROOPERS;
        case houseID::ATREIDES:
            return unitTypeID::INFANTRY;
        case houseID::ORDOS:
            return unitTypeID::INFANTRY;
        case houseID::SARDAUKAR:
            return unitTypeID::TROOPERS;
        case houseID::FREMEN:
            return unitTypeID::FREMENTROOPERS;
        default:
            break;
    }

    return unitTypeID::INFANTRY;
}

unitTypeID cPlayer::getSoldierType()
{
    // TODO: make this configurable within house props
    switch (house) {
        case houseID::HARKONNEN:
            return unitTypeID::TROOPER;
        case houseID::ATREIDES:
            return unitTypeID::SOLDIER;
        case houseID::ORDOS:
            return unitTypeID::SOLDIER;
        case houseID::SARDAUKAR:
            return unitTypeID::TROOPER;
        case houseID::FREMEN:
            return unitTypeID::FREMENTROOPER;
        default:
            break;
    }

    return unitTypeID::SOLDIER;
}

unitTypeID cPlayer::getSpecialUnitType()
{
    // TODO: make this configurable within house props
    switch (house) {
        case houseID::HARKONNEN:
            return unitTypeID::DEVASTATOR;
        case houseID::ATREIDES:
            return unitTypeID::SONICTANK;
        case houseID::ORDOS:
            return unitTypeID::DEVIATOR;
        case houseID::SARDAUKAR:
            return unitTypeID::DEVASTATOR;
        case houseID::FREMEN:
            return unitTypeID::TRIKE;
        default:
            break;
    }

    return unitTypeID::TRIKE;
}

bool cPlayer::hasAnyUnitSelected() {
    for (int i = 0; i < m_objects->getUnitsSize(); i++) {
        cUnit *pUnit = m_objects->getUnit(i);
        if (!pUnit->isValid()) continue;
        if (pUnit->isDead()) continue;
        if (!pUnit->belongsTo(this)) continue;
        if (pUnit->isMarkedForRemoval()) continue; // do not count marked for removal units
        if (pUnit->isSelected()) {
            return true;
        }
    }
    return false;
}

sSelectedUnitTypes cPlayer::getSelectedUnitTypes() const
{
    sSelectedUnitTypes result;
    for (int i = 0; i < m_objects->getUnitsSize(); i++) {
        if (result.hasInfantry && result.hasVehicles) break;
        cUnit *pUnit = m_objects->getUnit(i);
        if (!pUnit || !pUnit->isValid()) continue;
        if (!pUnit->belongsTo(this)) continue;
        if (!pUnit->isSelected()) continue;
        if (pUnit->isInfantryUnit()) {
            result.hasInfantry = true;
        } else {
            result.hasVehicles = true;
        }
    }
    return result;
}

bool cPlayer::hasEnoughPowerFor(structureID structureType) const
{
    d2tm_assert(structureType != structureID::INVALID && "hasEnoughPowerFor called with an invalid structureType!");
    d2tm_assert(structureType < structureID::COUNT && "hasEnoughPowerFor called with structureType >= MAX_STRUCTURETYPES!");
    int powerLeft = powerProduce_ - powerUsage_;
    return m_infos->getStructureInfo(structureType).power_drain <= powerLeft;
}

void cPlayer::logStructures()
{
    log("cPlayer::logStructures() START");
    for (int i = 0; i < MAX_STRUCTURETYPES; i++) {
        log(std::format("[{}] amount [{}]", m_infos->getStructureInfo(toStructureID(i)).name, iStructures[toStructureID(i)]));
    }
    log("cPlayer::logStructures() END");
}

void cPlayer::cancelBuildingListItem(cBuildingListItem *item)
{
    this->sidebar->cancelBuildingListItem(item);
}

void cPlayer::cancelStructureBuildingListItemBeingBuilt()
{
    cBuildingListItem *pItem = getStructureBuildingListItemBeingBuilt();
    if (pItem) {
        cancelBuildingListItem(pItem);
    }
}

/**
<p>
	This function will check if at iCell (the upper left corner of a structure) a structure
	can be placed of type "iStructureType". This is calling  canPlaceStructureAt without any
    unitID to ignore. Meaning, any unit, structure, or invalid terrain type will make this function return false.
 </p>
 <p>
 <b>Returns:</b><br>
 <ul>
 <li>result object</li>
 <ul>
 </p>

 * @param iCell
 * @param iStructureType
 * @param iUnitIDToIgnore
 * @return
 */
s_PlaceResult cPlayer::canPlaceStructureAt(int iCell, structureID iStructureType)
{
    if (iStructureType != structureID::SLAB4) {
        return canPlaceStructureAt(iCell, iStructureType, -1);
    }
    // SLAB4 logic is a bit different
    return canPlaceConcreteAt(iCell);
}


/**
<p>
	This function will check if at iCell (the upper left corner of a structure) a structure
	can be placed of type "iStructureType". If iUnitIDTOIgnore is > -1, then if any unit is
	supposedly 'blocking' this structure from placing, it will be ignored.
 </p>
<p>
	Ie, you will use the iUnitIDToIgnore value when you want to create a Const Yard on the
	location of an MCV.
</p>
 <p>
	If you know the structure can be placed, you can use getSlabStatus to get the amount of 'slabs' are covering
    the structure dimensions in order to calculate the structure health upon placement.
</p>
 <p>
 <b>Returns:</b><br>
 <ul>
 <li>s_PlaceResult = if success there is nothing in the way to place structure</li>
 <ul>
 </p>

 * @param iCell
 * @param iStructureType
 * @param iUnitIDToIgnore
 * @return
 */
s_PlaceResult cPlayer::canPlaceStructureAt(int iCell, structureID iStructureType, int iUnitIDToIgnore)
{
    s_PlaceResult result;

    if (!m_objects->getMapGeometry()->isValidCell(iCell)) {
        result.outOfBounds = true;
        return result;
    }

    // checks if this structure can be placed on this cell
    int w = m_infos->getStructureInfo(iStructureType).bmp_width / TILESIZE_WIDTH_PIXELS;
    int h = m_infos->getStructureInfo(iStructureType).bmp_height / TILESIZE_HEIGHT_PIXELS;

    int x = m_objects->getMapGeometry()->getCellX(iCell);
    int y = m_objects->getMapGeometry()->getCellY(iCell);

    bool foundUnitFromOtherPlayerThanMe = false;

    for (int cx = 0; cx < w; cx++) {
        for (int cy = 0; cy < h; cy++) {
            int cll = m_objects->getMapGeometry()->getCellWithMapBorders(cx + x, cy + y);

            if (!result.badTerrain && !m_objects->getMap()->isValidTerrainForStructureAtCell(cll)) {
                result.badTerrain = true;
            }

            // another structure found on this location, "blocked"
            int structureId = m_objects->getMap()->getCellIdStructuresLayer(cll);
            if (structureId > -1) {
                result.structureIds.insert(structureId);
            }

            int idOfUnitAtCell = m_objects->getMap()->getCellIdUnitLayer(cll);
            if (idOfUnitAtCell > -1) {
                if (m_objects->getUnit(idOfUnitAtCell)->isValid() && m_objects->getUnit(idOfUnitAtCell)->getPlayer() != this) {
                    foundUnitFromOtherPlayerThanMe = true;
                }
                if (iUnitIDToIgnore > -1) {
                    if (idOfUnitAtCell != iUnitIDToIgnore) {
                        result.unitIds.insert(idOfUnitAtCell);
                    }
                }
                else {
                    result.unitIds.insert(idOfUnitAtCell);
                }
            }
        }
    }

    result.success = (result.badTerrain == false && result.unitIds.empty() && result.structureIds.empty());
    result.onlyMyUnitsBlock = (result.badTerrain == false && !foundUnitFromOtherPlayerThanMe && result.structureIds.empty());

    return result;
}

void cPlayer::log(const std::string &txt) const
{
    if (m_settings->isDebugMode()) {
        Logger::info(COMP_PLAYER, "cPlayer", "PLAYER [{}(={})] : {}", getId(), getHouseName(), txt);
    }
}

bool cPlayer::startUpgradingForUnitIfPossible(unitTypeID iUpgradeType) const
{
    cBuildingListItem *upgrade = isUpgradeAvailableToGrantUnit(iUpgradeType);
    if(upgrade && upgrade->isAvailable() && !upgrade->isBuilding()) {
        return startUpgrading(upgrade->getBuildId());
    }
    return false;
}

bool cPlayer::startBuilding(cBuildingListItem *pItem)
{
    if (!pItem) {
        log("startBuilding: Cannot start building null item!");
        return false;
    }

    return startBuilding(pItem->getBuildType(), pItem->getBuildId());
}

void cPlayer::onEntityDiscovered(const CommonEvent &event)
{
//    if (!event.player->isHuman()) { // todo == interacting player? (have a gameobjects/mentat/sound thing that listens to events??)
//        // do nothing
//        return;
//    }

    if (m_settings->getMusicType() != eMusicType::PEACE) {
        // nothing to do here music-wise
        return;
    }

    bool discoveringPlayerIsSameTeamAsThisPlayer = isSameTeamAs(event.player);

    const SoundPool *voice = nullptr;

    // when state of music is not attacking, do attacking stuff and say "Warning enemy unit approaching
    bool triggerMusic = false;
    if (event.entityType == eBuildType::UNIT) {
        cUnit *pUnit = m_objects->getUnit(event.entityID);
        bool detectedEntityIsHuman = pUnit->getPlayer()->isHuman();

        // unit discovered is NOT the same team, so enemy detected / music trigger
//        if (detectedEntityIsHuman || (isHuman() && !detectedEntityIsHuman)) {
        if (detectedEntityIsHuman || isHuman()) {
            if (discoveringPlayerIsSameTeamAsThisPlayer && !isSameTeamAs(pUnit->getPlayer())) {
                triggerMusic = true;
                if (pUnit->iType == unitTypeID::SANDWORM) {
                    voice = &soundpools::voice10; // wormsign
                }
                else {
                    voice = &soundpools::voice09; // enemy unit approaching
                }
            }
        }
        else {
            // this entity, nor I am human. So do not care about music stuff.
            return;
        }
    }
    else if (event.entityType == eBuildType::STRUCTURE) {
        cAbstractStructure *pStructure = m_objects->getStructures()[event.entityID];
        bool detectedEntityIsHuman = pStructure->getPlayer()->isHuman();

        // structure discovered is NOT the same team, so enemy detected / music trigger
//        if (detectedEntityIsHuman || (isHuman() && !detectedEntityIsHuman)) {
        if (detectedEntityIsHuman || isHuman()) {
            if (discoveringPlayerIsSameTeamAsThisPlayer && !isSameTeamAs(pStructure->getPlayer())) {
                // only things that can harm us will trigger attack music?
                if (toStructureID(event.entitySpecificType) == structureID::RTURRET || toStructureID(event.entitySpecificType) == structureID::TURRET) {
                    triggerMusic = true;
                }
            }
        }
        else {
            // this entity, nor I am human. So do not care about music stuff.
            return;
        }
    }

    bool hasVoiceToPlay = isHuman() && voice != nullptr; // don't warn when already in "attack music mode"

    bool mayPlayVoice = true;
    if (triggerMusic) {
        if (m_settings->getMusicType() != eMusicType::ATTACK) {
            // music is only triggered for the human player
            mayPlayVoice = isHuman() && m_audioContext->playMusicByType(eMusicType::ATTACK, hasVoiceToPlay, true, getHouse());
        }
        else {
            mayPlayVoice = false;
        }
    }

    if (mayPlayVoice && hasVoiceToPlay) {
        m_audioContext->playVoice(*voice, getHouse());
    }
}

bool cPlayer::startBuilding(eBuildType buildType, int buildId)
{
    switch (buildType) {
        case SPECIAL:
            return startBuildingSpecial(buildId);
        case STRUCTURE:
            return startBuildingStructure(toStructureID(buildId));
        case UNIT:
            return startBuildingUnit(toUnitTypeID(buildId));
        case UPGRADE:
            return startUpgrading(buildId);
        default:
            d2tm_assert(false && "startBuilding: Unknown buildType !?");
    }
    return false;
}

bool cPlayer::couldBuildSpecial(int iType)
{
    s_SpecialInfo &special = m_infos->getSpecialInfo(iType);
    if (special.house & getHouseBitFlag()) {
        // it is applicable for this house
        return true;
    }
    return false;
}

/**
 * Checks if 'requestedUnitType' is a unit Type this house can build. If not, it will return house specific
 * alternatives. Returns requestedUnitType if the type is allowed for house.
 *
 * @param requestedUnitType
 * @return
 */
unitTypeID cPlayer::getSameOrSimilarUnitType(unitTypeID requestedUnitType)
{
    // correct type for specific player type
    if (requestedUnitType == unitTypeID::DEVASTATOR || requestedUnitType == unitTypeID::DEVIATOR || requestedUnitType == unitTypeID::SONICTANK) {
        return getSpecialUnitType();
    }

    if (requestedUnitType == unitTypeID::SOLDIER || requestedUnitType == unitTypeID::TROOPER) {
        return getSoldierType();
    }

    if (requestedUnitType == unitTypeID::INFANTRY || requestedUnitType == unitTypeID::TROOPERS) {
        return getInfantryType();
    }

    if (requestedUnitType == unitTypeID::QUAD || requestedUnitType == unitTypeID::TRIKE || requestedUnitType == unitTypeID::RAIDER) {
        return getScoutingUnitType();
    }
    return requestedUnitType;
}

/**
 * Concrete slabs logic
 * @param iCell
 * @return
 */
s_PlaceResult cPlayer::canPlaceConcreteAt(int iCell)
{
    s_PlaceResult result;

    if (!m_objects->getMapGeometry()->isValidCell(iCell)) {
        result.outOfBounds = true;
        return result;
    }

    const auto &info = m_infos->getStructureInfo(structureID::SLAB4);
    const int w = info.bmp_width / TILESIZE_WIDTH_PIXELS;
    const int h = info.bmp_height / TILESIZE_HEIGHT_PIXELS;
    cMap *map = m_objects->getMap();
    if (!ConcreteFootprint::hasValidTerrain(*m_objects->getMapGeometry(), iCell, w, h, [map](int cell) { return map->isValidTerrainForStructureAtCell(cell); })) {
        result.badTerrain = true;
        return result;
    }

    result.success = true;
    result.onlyMyUnitsBlock = false;

    return result;
}

void cPlayer::onMyUnitDestroyed(const CommonEvent &event)
{
    cUnit *pUnit = m_objects->getUnit(event.entityID);

    // If a harvester died, and it is the last. And we have atleast one REFINERY; then send a Harvester to that
    // player
    if (pUnit->isHarvester()) { // a harvester died
        // addNotification("You've lost a Harvester.", eNotificationType::PRIORITY);
        const s_GameEvent newEvent {
            .eventType = eGameEventType::GAME_EVENT_NOTIFICATION,
            .data = NotificationEvent {
                .message = "You've lost a Harvester",
                .type = eNotificationType::PRIORITY,
                .player = this,
            }
        };
        m_eventEmitter->emit(newEvent);
        const std::vector<int> &refineries = getAllMyStructuresAsIdForType(structureID::REFINERY);

        int harvesters = getAmountOfUnitsForType(unitTypeID::HARVESTER);

        // if 1, or less
        if (harvesters == 1) {
            //addNotification("You have one Harvester left.", eNotificationType::NEUTRAL);
            const s_GameEvent newEvent {
                .eventType = eGameEventType::GAME_EVENT_NOTIFICATION,
                .data = NotificationEvent {
                    .message = "You have one Harvester left",
                    .type = eNotificationType::NEUTRAL,
                    .player = this,
                }
            };
            m_eventEmitter->emit(newEvent);
        }

        if (!refineries.empty()) { // and its player still has a refinery
            reinforceHarvesterIfNeeded(pUnit->getCell());

            for (auto &structureId: refineries) {
                cAbstractStructure *pStructure = m_objects->getStructures()[structureId];
                pStructure->unitIsNoLongerInteractingWithStructure(event.entityID);
            }
        }
        else {
            if (harvesters < 1) {
                // addNotification("No harvesters and refineries left!", eNotificationType::BAD);
                const s_GameEvent newEvent {
                    .eventType = eGameEventType::GAME_EVENT_NOTIFICATION,
                    .data = NotificationEvent {
                        .message = "No harvesters and refineries left!",
                        .type = eNotificationType::BAD,
                        .player = this,
                    }
                };
                m_eventEmitter->emit(newEvent);
            }
        }
    }
    else if (pUnit->isType(unitTypeID::CARRYALL)) {
        if (pUnit->iNewUnitType == unitTypeID::HARVESTER) { // was bringing new harvester...
            reinforceHarvesterIfNeeded(pUnit->getCell());
        }
    }
}

void cPlayer::reinforceHarvesterIfNeeded(int cell)
{
    const std::vector<int> &refineries = getAllMyStructuresAsIdForType(structureID::REFINERY);
    int harvesters = getAmountOfUnitsForType(unitTypeID::HARVESTER);

    if (!refineries.empty()) { // and its player still has a refinery
        // check if the player has any harvester left

        // No harvester found, deliver one
        if (harvesters < 1) {
            //addNotification("No more Harvester left, reinforcing...", BAD);
            const s_GameEvent event {
                .eventType = eGameEventType::GAME_EVENT_NOTIFICATION,
                .data = NotificationEvent {
                    .message = "No more Harvester left, reinforcing...",
                    .type = eNotificationType::BAD,
                    .player = this,
                }
            };
            m_eventEmitter->emit(event);
            // deliver
            cAbstractStructure *refinery = m_objects->getMap()->findClosestStructureType(cell, structureID::REFINERY, this);

            // found a refinery, deliver harvester to that
            if (refinery) {
                REINFORCE(m_objects, m_infos, m_eventEmitter, id, unitTypeID::HARVESTER, refinery->getCell(), -1);
            }
        }
    }
}

/**
 * Same as getAllMyUnits, but returns units ordered by distance (closest first)
 * @param cell
 * @return
 */
std::vector<sEntityForDistance> cPlayer::getAllMyUnitsOrderClosestToCell(int cell)
{
    const std::vector<int> &ids = getAllMyUnitsForType(unitTypeID::INVALID);
    std::vector<sEntityForDistance> result = std::vector<sEntityForDistance>(0);

    for (auto &unitId : ids) {
        cUnit *aUnit = m_objects->getUnit(unitId);
        double dist = m_objects->getMapGeometry()->distance(aUnit->getCell(), cell);
        const sEntityForDistance &entry = sEntityForDistance{
            .distance = static_cast<int>(dist),
            .entityId = unitId
        };
        result.push_back(entry);
    }

    std::sort(result.begin(), result.end());
    return result;
}

std::vector<sEntityForDistance> cPlayer::getAllMyStructuresOrderClosestToCell(int cell)
{
    const std::vector<int> &ids = getAllMyStructuresAsId();
    std::vector<sEntityForDistance> result = std::vector<sEntityForDistance>(0);

    for (auto &structureId : ids) {
        cAbstractStructure *pStructure = m_objects->getStructures()[structureId];
        double dist = m_objects->getMapGeometry()->distance(pStructure->getCell(), cell);
        const sEntityForDistance &entry = sEntityForDistance{
            .distance = static_cast<int>(dist),
            .entityId = structureId
        };
        result.push_back(entry);
    }

    std::sort(result.begin(), result.end());
    return result;
}

/**
 * Returns all unit ids belonging to player
 *
 * NOTE: This is a slow method, as it iterates though all possible unit ids
 *
 * TODO: This could be done smarter once we receive notifications when a unit gets created/destroyed!
 * @return
 */
std::vector<int> cPlayer::getAllMyUnits()
{
    return getAllMyUnitsForType(unitTypeID::INVALID);
}

/**
 * Returns a vector of all unit ID's for unit type
 *
 * @param unitType
 * @return
 */
std::vector<int> cPlayer::getAllMyUnitsForType(unitTypeID unitType) const
{
    std::vector<int> ids = std::vector<int>();
    for (int i = 0; i < m_objects->getUnitsSize(); i++) {
        cUnit *pUnit = m_objects->getUnit(i);
        if (!pUnit->isValid()) continue;
        if (pUnit->isDead()) continue;
        if (!pUnit->belongsTo(this)) continue;
        if (pUnit->isMarkedForRemoval()) continue; // do not count marked for removal units

        // check for unit type?
        if (unitType != unitTypeID::INVALID) {
            // TODO: what about units in a carry-all being transferred?
            if (pUnit->iType != unitType) continue; // not the same type? skip
        }

        ids.push_back(i);
    }
    return ids;
}

std::vector<int> cPlayer::getInfantryUnitsOnMap() const
{
    std::vector<int> ids = std::vector<int>();
    for (int i = 0; i < m_objects->getUnitsSize(); i++) {
        cUnit *pUnit = m_objects->getUnit(i);
        if (!pUnit->isValid()) continue;
        if (pUnit->isDead()) continue;
        if (!pUnit->belongsTo(this)) continue;
        if (pUnit->isMarkedForRemoval()) continue; // do not count marked for removal units
        if (!pUnit->isInfantryUnit()) continue;

        ids.push_back(i);
    }
    return ids;
}

std::vector<int> cPlayer::getWheelUnitsOnMap() const
{
    std::vector<int> ids = std::vector<int>();
    for (int i = 0; i < m_objects->getUnitsSize(); i++) {
        cUnit *pUnit = m_objects->getUnit(i);
        if (!pUnit->isValid()) continue;
        if (pUnit->isDead()) continue;
        if (!pUnit->belongsTo(this)) continue;
        if (pUnit->isMarkedForRemoval()) continue; // do not count marked for removal units
        if (!pUnit->isWheelUnit()) continue;

        ids.push_back(i);
    }
    return ids;
}

std::vector<int> cPlayer::getTankUnitsOnMap() const
{
    std::vector<int> ids = std::vector<int>();
    for (int i = 0; i < m_objects->getUnitsSize(); i++) {
        cUnit *pUnit = m_objects->getUnit(i);
        if (!pUnit->isValid()) continue;
        if (pUnit->isDead()) continue;
        if (!pUnit->belongsTo(this)) continue;
        if (pUnit->isMarkedForRemoval()) continue; // do not count marked for removal units
        if (!pUnit->isTankUnit()) continue;

        ids.push_back(i);
    }
    return ids;
}

std::vector<int> cPlayer::getLauncherUnitsOnMap() const
{
    std::vector<int> ids = std::vector<int>();
    for (int i = 0; i < m_objects->getUnitsSize(); i++) {
        cUnit *pUnit = m_objects->getUnit(i);
        if (!pUnit->isValid()) continue;
        if (pUnit->isDead()) continue;
        if (!pUnit->belongsTo(this)) continue;
        if (pUnit->isMarkedForRemoval()) continue; // do not count marked for removal units
        if (!pUnit->isLauncherUnit()) continue;

        ids.push_back(i);
    }
    return ids;
}

std::vector<int> cPlayer::getHarvesterUnitsOnMap() const
{
    std::vector<int> ids = std::vector<int>();
    for (int i = 0; i < m_objects->getUnitsSize(); i++) {
        cUnit *pUnit = m_objects->getUnit(i);
        if (!pUnit->isValid()) continue;
        if (pUnit->isDead()) continue;
        if (!pUnit->belongsTo(this)) continue;
        if (pUnit->isMarkedForRemoval()) continue; // do not count marked for removal units
        if (!pUnit->isHarvester()) continue;

        ids.push_back(i);
    }
    return ids;
}

bool cPlayer::hasMetQuota()
{
    return spiceQuota > 0 && hasEnoughCreditsFor(spiceQuota);
}

std::vector<int> cPlayer::getAttackingUnitsOnMap() const
{
    std::vector<int> ids = std::vector<int>();
    for (int i = 0; i < m_objects->getUnitsSize(); i++) {
        cUnit *pUnit = m_objects->getUnit(i);
        if (!pUnit->isValid()) continue;
        if (pUnit->isDead()) continue;
        if (!pUnit->belongsTo(this)) continue;
        if (pUnit->isMarkedForRemoval()) continue; // do not count marked for removal units
        if (!pUnit->isAttackingUnit()) continue;

        ids.push_back(i);
    }
    return ids;
}

bool cPlayer::hasAliveStructure() {
    for (int i = 0; i < MAX_STRUCTURES; i++) {
        cAbstractStructure *abstractStructure = m_objects->getStructures()[i];
        if (!abstractStructure) continue;
        if (!abstractStructure->isValid()) continue;
        if (!abstractStructure->belongsTo(this)) continue;
        return true;
    }
    return false;
}

bool cPlayer::hasAliveUnit() {
    for (int i = 0; i < m_objects->getUnitsSize(); i++) {
        cUnit *pUnit = m_objects->getUnit(i);
        if (!pUnit->isValid()) continue;
        if (pUnit->isAirbornUnit()) continue; // do not count airborn units
        if (pUnit->isDead()) continue;
        if (!pUnit->belongsTo(this)) continue;
        if (pUnit->isCarried() && !m_objects->getUnit(pUnit->carryAllId())->isValid()) continue; // its carry-all is gone (#1837)
        return true;
    }
    return false;
}

bool cPlayer::evaluateStillAlive()
{
    alive = hasAliveStructure() || hasAliveUnit();
    return alive;
}

cAbstractStructure *cPlayer::getSelectedStructure() const
{
    if (selected_structure < 0) return nullptr;
    return m_objects->getStructures()[selected_structure];
}

void cPlayer::deselectStructure()
{
    selected_structure = -1;
}

std::vector<int> cPlayer::getSelectedUnits() const
{
    std::vector<int> ids = std::vector<int>();
    for (int i = 0; i < m_objects->getUnitsSize(); i++) {
        cUnit *cUnit = m_objects->getUnit(i);
        if (!cUnit->isValid()) continue;
        if (!cUnit->belongsTo(this)) continue;
        if (cUnit->isSelected()) {
            ids.push_back(i);
        }
    }
    return ids;
}

void cPlayer::deploySelectedUnits()
{
    for (int id : getSelectedUnits()) {
        cUnit *pUnit = m_objects->getUnit(id);
        if (!pUnit->canGive(eUnitOrder::Deploy)) continue;
        if (!canPlaceStructureAt(pUnit->getCell(), structureID::CONSTYARD, pUnit->iID).success) continue;

        // at the structure cap the Construction Yard can't be created; keep the unit (and any other selected ones)
        if (m_objects->getStructureFactory()->isStructureLimitReached()) {
            m_eventEmitter->emit(s_GameEvent{
                .eventType = eGameEventType::GAME_EVENT_NOTIFICATION,
                .data = NotificationEvent{
                    .message = "Cannot deploy: maximum number of structures reached.",
                    .type = eNotificationType::BAD,
                }
            });
            break;
        }
        int cell = pUnit->getCell();
        pUnit->die(false, false);
        placeStructure(cell, structureID::CONSTYARD, 100);
    }
}

void cPlayer::deselectAllUnits()
{
    const std::vector<int> &ids = getAllMyUnits();
    for (const auto &i : ids) {
        deselectUnit(i);
    }
}

bool cPlayer::selectUnitsFromGroup(int groupId)
{
    const std::vector<int> &ids = getAllMyUnitsForGroupNr(groupId);
    return selectUnits(ids);
}

bool cPlayer::selectUnits(const std::vector<int> &ids) const
{
    bool infantrySelected = false;
    bool unitSelected = false;

    // check if there is a harvester in this group
    auto position = std::find_if(ids.begin(), ids.end(), [&](const int &id) {
        return m_objects->getUnit(id)->isHarvester();
    });
    bool hasHarvesterSelected = position != ids.end();

    position = std::find_if(ids.begin(), ids.end(),
    [&](const int &id) {
        return !m_objects->getUnit(id)->isHarvester() && !m_objects->getUnit(id)->isAirbornUnit();
    });
    bool nonAirbornNonHarvesterUnitSelected = position != ids.end();

    if (hasHarvesterSelected && !nonAirbornNonHarvesterUnitSelected) {
        // select all the harvester units, skip airborn
        for (auto id: ids) {
            cUnit *pUnit = m_objects->getUnit(id);
            if (pUnit->isAirbornUnit()) continue;
            if (!pUnit->isHarvester()) continue;
            // only check if it has not been selected, so we only play sound when we truly select a new unit.
            if (!pUnit->isSelected()) {
                pUnit->select();
                unitSelected = true; // do it here, instead of iterating again
            }
        }
    }
    else {
        // select all the non-harvester, non-airborn units
        for (auto id: ids) {
            cUnit *pUnit = m_objects->getUnit(id);
            if (pUnit->isAirbornUnit()) continue;
            if (pUnit->isHarvester()) continue;
            // only check if it has not been selected, so we only play sound when we truly select a new unit.
            if (!pUnit->isSelected()) {
                pUnit->select();
                if (pUnit->isInfantryUnit()) {
                    infantrySelected = true;
                }
                else {
                    unitSelected = true;
                }
            }
        }
    }

    if (unitSelected) {
        m_audioContext->playSound(m_reportingSound);
    }

    if (infantrySelected) {
        m_audioContext->playSound(m_yesSirSound);
    }

    // return true if we selected any unit
    return unitSelected || infantrySelected;
}

void cPlayer::selectAdditionalUnits(const std::vector<int> &ids) const
{
    for (auto id : ids) {
        cUnit *pUnit = m_objects->getUnit(id);
        if (pUnit->isAirbornUnit()) continue;
        pUnit->select();
    }
}

void cPlayer::setContextMouseState(eMouseState newState)
{
    gameControlsContext->setMouseState(newState);
}

bool cPlayer::isContextMouseState(eMouseState state)
{
    return gameControlsContext->isState(state);
}

void cPlayer::thinkSlow()
{
    if (orderProcesser) {
        orderProcesser->think();
    }
}

void cPlayer::deselectUnit(const int &unitId)
{
    m_objects->getUnit(unitId)->deselect();
}

void cPlayer::onMyStructureDestroyed(const CommonEvent &event)
{
    buildingListUpdater->onStructureDestroyed(toStructureID(event.entitySpecificType));

    if (toStructureID(event.entitySpecificType) == structureID::REFINERY) {
        reinforceHarvesterIfNeeded(event.atCell);
    }
}
