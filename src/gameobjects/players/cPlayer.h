/**
 * @file cPlayer.h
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
#include "gameobjects/players/HouseID.hpp"

#include "controls/mousestates/eMouseStates.h"
#include "utils/AudioID.hpp"
#include "definitions.h"
#include "gameobjects/structures/StructureID.hpp"
#include "observers/cScenarioObserver.h"
#include "gameobjects/players/brains/cPlayerBrain.h"
#include "include/enums/CombatEnums.h"
#include "include/enums/HouseFlags.h"
class cRectangle;
#include "utils/Color.hpp"
#include "utils/cEnumArray.h"


#include "gameobjects/cUpgradeInfo.h"
#include "gameobjects/units/cUnitInfos.h"
#include "utils/HouseColors.h"

#include <algorithm>
#include <set>
#include <string>
#include <vector>
#include <array>
#include <memory>
#include "gameobjects/units/UnitTypeID.hpp"

class cItemBuilder;
class cBuildingListItem;
struct CommonEvent;
class cBuildingListUpdater;
class cHousesInfo;
class Texture;
class cSideBar;
class cPlayerDifficultySettings;
class cOrderProcesser;
class cGameControlsContext;
class Graphics;
class SDLDrawer;


struct sEntityForDistance {
    int distance = 9999;
    int entityId = -1;

    bool operator<(const sEntityForDistance &rhs) const {
        return distance < rhs.distance;
    }
};

struct s_PlaceResult {
    bool success = false; // if true, all is ok

    bool onlyMyUnitsBlock = false;  // if true, then it means when success=false,
    // ONLY units block the placement, but they are the units of the requesting player.
    // which can be fixed (by AI) to move them away.

    // else, these are one of the reasons why it was not a success
    bool badTerrain = false; // not valid to place

    bool outOfBounds = false; // (one of the cells) is out of bounds

    // these units block it
    std::set<int> unitIds = std::set<int>();

    // these structures block it
    std::set<int> structureIds = std::set<int>();
};

struct sSelectedUnitTypes {
    bool hasInfantry = false;
    bool hasVehicles = false;
};

struct sGameServices;
class cGameSettings;
class cInfoContext;
class cGameObjectContext;
class cEventEmitter;
class AudioContext;
class cScreenFader;
class cStructureUtils;
class cLog;

class cPlayer : public cScenarioObserver {

public:
    cPlayer();

    ~cPlayer();

    /**
     * Injects services that weren't available at construction time.
     */
    void serviceInit(sGameServices* services);

    void init(int id, std::unique_ptr<brains::cPlayerBrain> brain);

    void setBrain(std::unique_ptr<brains::cPlayerBrain> brain);

    // how fast the repair facilities repair the units of this player, in percent; a new brain starts at 100
    int getRepairRatePercent() const { return m_repairRatePercent; }
    void setRepairRatePercent(int percent) { m_repairRatePercent = std::clamp(percent, 1, 1000); }

    // what the rules of the brain did in the last think(), empty without a brain or rules
    std::optional<brains::RunnerSnapshot> getBrainSnapshot() const;

    void setHousesInfo(cHousesInfo* housesInfo) {
        d2tm_assert(housesInfo != nullptr);
        m_HousesInfo = housesInfo;
    }

    void setAutoSlabStructures(bool value);

    bool bEnoughPower() const;

    bool bEnoughSpiceCapacityToStoreCredits() const;

    bool hasAlmostReachMaxSpiceStorageCapacity() const;

    bool bEnoughSpiceCapacityToStoreCredits(int threshold) const;

    // credits
    void substractCredits(float amount);
    void setCredits(int credits);
    void giveCredits(float amountToGive);
    int getCredits() const;


    // focus cell
    void setFocusCell(int cll);
    int getFocusCell() const {
        return focusCell_;
    }

    // house
    std::string getHouseName() const;
    houseID getHouse() const {
        return house;
    }
    bool isHouse(houseID houseId) const {
        return house == houseId;
    }
    void setHouse(houseID iHouse);

    // ---
    void setItemBuilder(std::unique_ptr<cItemBuilder> theItemBuilder);

    void setSideBar(cSideBar *theSideBar);

    void setBuildingListUpdater(std::unique_ptr<cBuildingListUpdater> theBuildingListUpgrader);

    void setTechLevel(int theTechLevel) {
        techLevel = theTechLevel;
    }

    void setOrderProcesser(std::unique_ptr<cOrderProcesser> theOrderProcesser);

    void setGameControlsContext(std::unique_ptr<cGameControlsContext> theGameControlsContext);

    // get
    cBuildingListUpdater *getBuildingListUpdater() const {
        return buildingListUpdater.get();
    }

    cPlayerDifficultySettings *getDifficultySettings() const {
        return difficultySettings.get();
    }

    cGameObjectContext *getObjects() const {
        return m_objects;
    }

    cInfoContext *getInfos() const {
        return m_infos;
    }

    cGameSettings *getSettings() const {
        return m_settings;
    }

    cEventEmitter *getEventEmitter() const {
        return m_eventEmitter;
    }

    cItemBuilder *getItemBuilder() const {
        return itemBuilder.get();
    }

    cSideBar *getSideBar() const {
        return sidebar;
    }

    cAbstractStructure *getSelectedStructure() const;

    eHouseBitFlag getHouseBitFlag();

    Color getHouseFadingColor() const;

    Color getErrorFadingColor() const;

    Color getPrimaryBuildingFadingColor() const;

    Color getSelectFadingColor() const;

    int getTechLevel() const {
        return techLevel;
    }

    int getId() const {
        return id;
    }

    cOrderProcesser *getOrderProcesser() const {
        return orderProcesser.get();
    }

    cGameControlsContext *getGameControlsContext() const {
        return gameControlsContext.get();
    }

    void setContextMouseState(eMouseState newState);

    bool isContextMouseState(eMouseState state);

    Color getMinimapColor() const {
        return minimapColor;
    }

    Color getEmblemBackgroundColor() const {
        return emblemBackgroundColor;
    }

    bool isHuman() const {
        return m_Human;
    }

    int getAmountOfUnitsForType(unitTypeID unitType) const;

    int getAmountOfStructuresForType(structureID structureType) const;

    int getAmountOfUnitsForType(const std::vector<unitTypeID> &unitTypes) const;

    bool hasRadarAndEnoughPower() const;

    std::string asString() const;

    Texture *getStructureBitmap(structureID structureType);

    Texture *getStructureBitmapFlash(structureID structureType);

    Texture *getFlagBitmap();

    Texture *getFlagSmallBitmap();

    Texture *getUnitBitmap(unitTypeID index);

    Texture *getUnitTopBitmap(unitTypeID index);

    Texture *getUnitShadowBitmap(unitTypeID index);

    void destroyAllegroBitmaps();

    bool hasWor() const;

    bool hasBarracks() const;

    bool hasAtleastOneStructure(structureID structureType) const;

    void decreaseStructureAmount(structureID structureType);

    void increaseStructureAmount(structureID structureType);

    bool hasEnoughPowerFor(structureID structureType) const;

    bool hasEnoughCreditsFor(float requestedAmount) const;

    bool hasEnoughCreditsForUnit(unitTypeID unitType);

    bool hasEnoughCreditsForStructure(structureID structureType);

    bool hasEnoughCreditsForUpgrade(upgradeTypeID upgradeType);

    bool isPrimaryStructureForStructureType(structureID structureType, int structureId) const {
        return getPrimaryStructureForStructureType(structureType) == structureId;
    }

    int getPrimaryStructureForStructureType(structureID structureType) const {
        return iPrimaryBuilding[structureType];
    }

    void setPrimaryBuildingForStructureType(structureID structureType, int structureIndex) {
        iPrimaryBuilding[structureType] = structureIndex;
    }

    bool isUpgradeApplied(upgradeTypeID upgradeType) const {
        if (upgradeType >= upgradeTypeID::COUNT) {
            return false;
        }
        return m_appliedUpgrades[upgradeType];
    }

    void setUpgradeApplied(upgradeTypeID upgradeType) {
        if (upgradeType >= upgradeTypeID::COUNT) {
            return;
        }
        m_appliedUpgrades[upgradeType] = true;
    }

    void setTeam(int value) {
        iTeam = value;
    }

    int getTeam() const {
        return iTeam;
    }


    /**
     * Returns all my units, but ordered by distance from cell param to unit location. (closest first)
     *
     * @param cell
     * @return
     */
    std::vector<sEntityForDistance> getAllMyUnitsOrderClosestToCell(int cell);

    /**
     * Returns all my structures, but ordered by distance from cell param to structure location. (closest first)
     *
     * @param cell
     * @return
     */
    std::vector<sEntityForDistance> getAllMyStructuresOrderClosestToCell(int cell);

    std::vector<int> getAllMyUnits();

    std::vector<int> getAllMyUnitsForType(unitTypeID unitType) const;

    std::vector<int> getInfantryUnitsOnMap() const;
    std::vector<int> getInfantryUnitsOnViewport(const cRectangle &rect) const;

    std::vector<int> getWheelUnitsOnMap() const;
    std::vector<int> getWheelUnitsOnViewport(const cRectangle &rect) const;

    std::vector<int> getTankUnitsOnMap() const;
    std::vector<int> getTankUnitsOnViewport(const cRectangle &rect) const;

    std::vector<int> getLauncherUnitsOnMap() const;
    std::vector<int> getLauncherUnitsOnViewport(const cRectangle &rect) const;

    std::vector<int> getHarvesterUnitsOnMap() const;
    std::vector<int> getHarvesterUnitsOnViewport(const cRectangle &rect) const;

    std::vector<int> getAttackingUnitsOnMap() const;

    std::vector<int> getAllMyUnitsWithinViewportRect(const cRectangle &rect) const;

    std::vector<int> getAllMyStructuresAsId();

    std::vector<int> getAllMyStructuresAsIdForType(structureID structureType);

    std::vector<int> getAllMyUnitsForGroupNr(const int groupId) const;

    std::vector<int> getSelectedUnits() const;

    // turns every selected unit with the deploy order into a Construction Yard, where there is room for one
    void deploySelectedUnits();

    bool isSameTeamAs(const cPlayer *pPlayer) const;

    void update();

    float getMaxCredits() const;

    int getPowerProduced() const;

    int getPowerUsage() const;

    void dumpCredits(int amount);

    void think();

    /**
     * Checks if the given unitType is available for producing; does not check if it is allowed to do so. Use
     * canBuildUnit for that.
     *
     * @param iUnitType
     * @return
     */
    bool canBuildUnitType(unitTypeID iUnitType) const;

    /**
     * Checks if the given iType is available for producing; does not check if it is allowed to do so. Use
     * canBuilSpecial for that.
     *
     * @param iType
     * @return
     */
    bool canBuildSpecialType(int iType) const;

    /**
     * Check if we can build unit of type. Returns a reason when it can't. If the reason is NONE it means it can be built.
     */
    eCantBuildReason canBuildUnit(unitTypeID iUnitType);

    /**
     * Returns true/false if this house could (ever) build this special type
     * @param iType
     * @return
     */
    bool couldBuildSpecial(int iType);

    eCantBuildReason canBuildSpecial(int iType);

    /**
     * Returns true if the unit can be bought, takes not money into account, but all other rules do apply
     * @param iUnitType
     * @return
     */
    bool canBuildUnitBool(unitTypeID iUnitType);

    eCantBuildReason canBuildUnit(unitTypeID iUnitType, bool checkIfAffordable);


    /**
     * Checks if the given structureType is available for producing (in list of constyard);
     * does not check if it is allowed to do so. Use canBuildStructure for that.
     *
     * @param iStructureType
     * @return
     */
    bool isStructureTypeAvailableForConstruction(structureID iStructureType) const;
    /**
     * Check if we can build structure of type. Returns a reason when it can't. If the reason is NONE it means it can be built.
     */
    eCantBuildReason canBuildStructure(structureID iStructureType);

    structureID getStructureTypeBeingBuilt() const;
    cBuildingListItem *getStructureBuildingListItemBeingBuilt() const;

    int  findCellToPlaceStructure(structureID iStructureType);

    /**
     * Returns true if anything is built from ConstYard
     */
    bool isBuildingStructureAwaitingPlacement() const;
    bool isSpecialAwaitingPlacement() const;
    cBuildingListItem *getSpecialAwaitingPlacement() const;

    cBuildingListItem *isUpgradeAvailableToGrantUnit(unitTypeID iUnitType) const;
    cBuildingListItem *isUpgradeAvailableToGrantStructure(structureID iStructureType) const;

    cBuildingListItem *isUpgradingList(eListType listType, int sublistId) const;
    cBuildingListItem *isUpgradingConstyard() const;
    cBuildingListItem *isBuildingStructure() const;
    bool isBuildingSomethingInSameListSubListAsUnitType(unitTypeID iUnitType) const;

    bool startBuildingUnit(unitTypeID iUnitType) const;
    bool startBuildingStructure(structureID iStructureType) const;
    bool startBuildingSpecial(int iSpecialType) const;
    bool startUpgrading(int iUpgradeType) const;

    bool startUpgradingForUnitIfPossible(unitTypeID iUpgradeType) const;

    int findRandomUnitTarget(int playerIndexToAttack);
    int findRandomStructureTarget(int iAttackPlayer);

    /**
     * Places structure (if allowed), source is building list item (ie something the gameobjects/players/AI built and wanted to place). Also
     * takes care of the buildingList management after placement. The buildingList management is applied regardless if
     * the structure got placed or not.
     *
     * @param destinationCell   where to put it
     * @param itemToPlace       which building list item to use? (used to derive which kind of structure, etc)
     * @return
     */
    cAbstractStructure *placeItem(int destinationCell, cBuildingListItem *itemToPlace);

    /**
     * Places structure, usually the source is somewhere else (a unit, MCV; or from map loading).
     * @param destinationCell   where to put it
     * @param iStructureTypeId structure type
     * @param healthPercentage 0-100
     * @return
     */
    cAbstractStructure *placeStructure(int destinationCell, structureID iStructureTypeId, int healthPercentage);

    void onNotifyGameEvent(const s_GameEvent &event);

    unitTypeID getScoutingUnitType();
    unitTypeID getSpecialUnitType();

    bool hasAnyUnitSelected();
    sSelectedUnitTypes getSelectedUnitTypes() const;

    static std::string getHouseNameForId(houseID house);

    void logStructures();

    void cancelBuildingListItem(cBuildingListItem *item);

    void cancelStructureBuildingListItemBeingBuilt();

    s_PlaceResult canPlaceStructureAt(int iCell, structureID iStructureType, int iUnitIDToIgnore);
    s_PlaceResult canPlaceStructureAt(int iCell, structureID iStructureType);
    s_PlaceResult canPlaceConcreteAt(int iCell);

    void log(const std::string &txt) const;

    void thinkFast();

    unitTypeID getSoldierType();

    unitTypeID getInfantryType();

    unitTypeID getSameOrSimilarUnitType(unitTypeID requestedUnitType);

    void setQuota(int value) {
        spiceQuota = value;
    }

    bool hasMetQuota();

    /**
     * Checks if player has anything, if so, it returns true.
     */
    bool evaluateStillAlive();

    bool isAlive() {
        return alive;
    }

    // properties (for now public, should become private)
    int selected_structure = -1;

    void deselectStructure();

    void deselectAllUnits();

    bool selectUnitsFromGroup(int groupId);

    void markUnitsForGroup(const int groupId) const;

    /**
     * Given this list of unit id's, select them. Also applies logic, to skip harvesters if non-harvesters
     * are within this list of ID's. Also plays sound effects (reporting!) depending on infantry/non-infantry unit.
     * @param ids
     */
    bool selectUnits(const std::vector<int> &ids) const;

    /**
     * Adds all non-airborn units in ids to the current selection without harvester filtering.
     * Used when SHIFT is held to add units to an existing selection.
     */
    void selectAdditionalUnits(const std::vector<int> &ids) const;

    void thinkSlow();

    void deselectUnit(const int &unitId);

    const HouseColors& getColors() const;

private:
    bool hasAliveStructure();
    bool hasAliveUnit();

    static int groupIdToIndex(int groupId);

    cBuildingListItem *isUpgradeAvailableToGrant(eBuildType providesType, int providesTypeId) const;

    void clearStructureTypeBitmaps();

    void clearUnitTypeBitmaps();

    Color getRGBColorForHouse(houseID houseId);

    Color getEmblemBackgroundColorForHouse(houseID houseId);

    bool isBuildingAnythingForListAndSublist(eListType listType, int subListId) const;

    bool startBuilding(cBuildingListItem *pItem);

    bool startBuilding(eBuildType buildType, int buildId);

    void onEntityDiscovered(const CommonEvent &event);

    void onMyUnitDestroyed(const CommonEvent &event);

    void onMyStructureDestroyed(const CommonEvent &event);

    bool m_Human = false;

    // TODO: in the end this should be redundant.. perhaps remove it now/soon anyway?
    // TODO: redundant? OBSOLETE. Since we're getting more properties for units and thereby
    // can/should create units specific for houses.
    std::unique_ptr<cPlayerDifficultySettings> difficultySettings;
    // these have all state, and need to be recreated for each mission.
    cSideBar *sidebar;            // each player has a sidebar (lists of what it can build)
    std::unique_ptr<cItemBuilder> itemBuilder; // each player can build items
    std::unique_ptr<cBuildingListUpdater> buildingListUpdater; // modifies list of sidebar on upgrades
    std::unique_ptr<cOrderProcesser> orderProcesser; // process orders for starport
    cHousesInfo* m_HousesInfo = nullptr;
    std::unique_ptr<cGameControlsContext> gameControlsContext;

    int techLevel = 0;        // technology level
    houseID house = houseID::GENERALHOUSE;
    Color minimapColor;            // color of this team on minimap;
    Color emblemBackgroundColor;    // color of the emblem background
    int id = -1;    // this id is the reference to the player array
    int iTeam = -1;

    cGameSettings *m_settings = nullptr;
    cInfoContext *m_infos = nullptr;
    cGameObjectContext *m_objects = nullptr;
    cEventEmitter *m_eventEmitter = nullptr;
    AudioContext *m_audioContext = nullptr;
    audioID m_reportingSound = audioID::invalid;
    audioID m_yesSirSound = audioID::invalid;
    cScreenFader *m_screenFader = nullptr;
    cStructureUtils *m_structureUtils = nullptr;
    cLog *m_log = nullptr;
    Graphics *m_gfxdata = nullptr;
    SDLDrawer *m_renderer = nullptr;

    EnumArray<std::unique_ptr<Texture>, structureID> bmp_structure;
    EnumArray<std::unique_ptr<Texture>, structureID> bmp_structure_flash;
    Texture *bmp_flag;
    Texture *bmp_flag_small;

    EnumArray<std::unique_ptr<Texture>, unitTypeID> bmp_unit; // the body of unit
    EnumArray<std::unique_ptr<Texture>, unitTypeID> bmp_unit_top; // optionally a 'top' of unit (barrel of tank, for example)

    EnumArray<int, structureID> iPrimaryBuilding {};    // remember the primary ID (structure id) of each structure type
    EnumArray<int, structureID> iStructures {}; // remember what is built for each type of structure
    EnumArray<bool, upgradeTypeID> m_appliedUpgrades {}; // tracks which independent upgrades have been applied

    int powerUsage_ = 0;      // total amount of power usage
    int powerProduce_ = 0;      // total amount of power generated

    float credits = 0;        // the credits this player has
    float maxCredits_ = 1000;    // max credits a player can have (influenced by silo's)

    int focusCell_ = 0;        // this is the cell that will be showed in the game centralized upon map loading

    std::unique_ptr<brains::cPlayerBrain> brain_;

    bool isBrainFrozen() const; // debug mode testing aid

    bool m_autoSlabStructures; // flag that will automatically place slabs beneath a structure when placed

    // A condition to win the mission
    int spiceQuota = 0;              // > 0 means this amount to harvest, (if win/lose flags set accordingly for game)

    bool alive = false;

    void reinforceHarvesterIfNeeded(int cell);
private:
    int m_repairRatePercent = 100;
    // graphics resolved once from the pack
    SurfaceID m_surfBuildingFlagLarge = SurfaceID::invalid;
    SurfaceID m_surfBuildingFlagSmall = SurfaceID::invalid;
};
