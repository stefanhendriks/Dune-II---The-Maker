/**
 * @file cBuildingListUpdater.cpp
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

#include "cBuildingListUpdater.h"
#include "gameobjects/players/HouseID.hpp"
#include "gameobjects/structures/StructureID.hpp"
#include "gameobjects/UpgradeTypeID.hpp"
#include "building/cItemBuilder.h"
#include "gameobjects/players/cPlayer.h"
#include "utils/Log.h"
#include "sidebar/cSideBar.h"
#include "gameobjects/structures/cOrderProcesser.h"
#include "context/cInfoContext.h"
#include "game/cGameSettings.h"
#include "include/sGameServices.h"
#include "techtree/TechTree.hpp"

#include <format>
#include <optional>
#include "include/cAssert.h"
#include "gameobjects/structures/cStructureInfo.h"

cBuildingListUpdater::cBuildingListUpdater(cPlayer *thePlayer)
{
    d2tm_assert(thePlayer!=nullptr);
    m_player = thePlayer;
}

void cBuildingListUpdater::serviceInit(sGameServices* services)
{
    m_info = services->info;
    m_settings = services->settings;
}

void cBuildingListUpdater::onStructureCreated(structureID structureType)
{
    m_player->log("onStructureCreated - begin");

    if (m_player->isHuman()) {
        // always strict (skirmish) mode. Which means, do not cheat...
        onStructureCreatedSkirmishMode(structureType);
        evaluateUpgrades();
    }
    else {
        // AI m_players...

        if (m_settings->isSkirmish()) {
            // on skirmish mode use the 'strict' / no cheating mode (same as human m_players)
            onStructureCreatedSkirmishMode(structureType);
            evaluateUpgrades();
        }
        else {
            // but on campaign missions, the AI has to cheat in order to be more fun...
            onStructureCreatedCampaignMode(structureType);
            // AI does use upgrades at all...
        }
    }

    m_player->logStructures();
    m_player->log("onStructureCreated - end");
}

void cBuildingListUpdater::onStructureCreatedCampaignMode(structureID structureType) const
{

    // this is (should be) only called by the AI and in Campaign mode.
    // there the AI only re-builds things. The tech-tree used for m_players makes no sense if you compare it
    // with the AI. The AI can build anything, even with low power. For example, mission 9 has AI's with low
    // power (yet their turrets should work), but also they don't have all structures to have others (ie, there
    // is a PALACE, but AI m_players do not have the prerequisites for such a structure).
    //
    // long story short: we give the AI the ability to build *any* structure (and *any* unit, though that is
    // limited to techLevel so the AI can't build things that the m_player cant unit-wise).

    // activate/deactivate any lists if needed
    cSideBar *sideBar = m_player->getSideBar();
    cBuildingList *listConstYard = sideBar->getList(eListType::LIST_CONSTYARD);
    cBuildingList *listFootUnits = sideBar->getList(eListType::LIST_FOOT_UNITS);
    cBuildingList *listUnits = sideBar->getList(eListType::LIST_UNITS);

    houseID house = m_player->getHouse();
    int techLevel = m_player->getTechLevel();

    Logger::trace(COMP_STRUCTURES, "cBuildingListUpdater::onStructureCreatedCampaignMode", "For m_player [{}], structureType [{}], techlevel [{}], house [{}]", m_player->getId(), structureType, techLevel, house);

    d2tm_assert(listConstYard);
    d2tm_assert(listFootUnits);
    d2tm_assert(listConstYard);

    if (structureType == structureID::CONSTYARD) {
        // add items
        listConstYard->addStructureToList(structureID::SLAB1, 0);
        listConstYard->addStructureToList(structureID::SLAB4, 0);

        // we don't care about techlevel here - since we only rebuild bases anyway...
        listConstYard->addStructureToList(structureID::WALL, 0);
        listConstYard->addStructureToList(structureID::WINDTRAP, 0);
        listConstYard->addStructureToList(structureID::REFINERY, 0);
        listConstYard->addStructureToList(structureID::LIGHTFACTORY, 0);
        listConstYard->addStructureToList(structureID::BARRACKS, 0);
        listConstYard->addStructureToList(structureID::WOR, 0);
        listConstYard->addStructureToList(structureID::RADAR, 0);
        listConstYard->addStructureToList(structureID::SILO, 0);
        listConstYard->addStructureToList(structureID::PALACE, 0);
        listConstYard->addStructureToList(structureID::TURRET, 0);
        listConstYard->addStructureToList(structureID::RTURRET, 0);
        listConstYard->addStructureToList(structureID::IX, 0);
        listConstYard->addStructureToList(structureID::HEAVYFACTORY, 0);
        listConstYard->addStructureToList(structureID::HIGHTECH, 0);
        listConstYard->addStructureToList(structureID::REPAIR, 0);
        listConstYard->addStructureToList(structureID::STARPORT, 0);
    }

    if (structureType == structureID::LIGHTFACTORY) {
        if (house == houseID::ATREIDES) {
            listUnits->addUnitToList(TRIKE, SUBLIST_LIGHTFCTRY);
        }
        else if (house == houseID::ORDOS) {
            listUnits->addUnitToList(RAIDER, SUBLIST_LIGHTFCTRY);
        }
        else if (house == houseID::HARKONNEN) {
            listUnits->addUnitToList(QUAD, SUBLIST_LIGHTFCTRY);
        }

        if (techLevel >= 3) {
            listUnits->addUnitToList(QUAD, SUBLIST_LIGHTFCTRY);
        }
    }

    // Heavyfactory
    if (structureType == structureID::HEAVYFACTORY) {
        listUnits->addUnitToList(TANK, SUBLIST_HEAVYFCTRY);
        listUnits->addUnitToList(HARVESTER, SUBLIST_HEAVYFCTRY);
        if (house != houseID::ORDOS) {
            listUnits->addUnitToList(LAUNCHER, SUBLIST_HEAVYFCTRY);
        }
        listUnits->addUnitToList(SIEGETANK, SUBLIST_HEAVYFCTRY);
        listUnits->addUnitToList(MCV, SUBLIST_HEAVYFCTRY);
    }

    ///////////////////////////////////
    // ADJUSTMENTS TO INFANTRY LIST
    ///////////////////////////////////
    if (structureType == structureID::BARRACKS) {
        listFootUnits->addUnitToList(SOLDIER, SUBLIST_INFANTRY);
        if (techLevel >= 2) {
            listFootUnits->addUnitToList(INFANTRY, SUBLIST_INFANTRY);
        }
    }
    else if (structureType == structureID::WOR) {
        listFootUnits->addUnitToList(TROOPER, SUBLIST_TROOPERS);
        if (techLevel > 2) {
            listFootUnits->addUnitToList(TROOPERS, SUBLIST_TROOPERS);
        }
    }

    ///////////////////////////////////
    // ADJUSTMENTS TO HEAVY FACTORY LIST
    ///////////////////////////////////

    // Heavyfactory
    if (techLevel >= 7) {
        if (house == houseID::ATREIDES) {
            listUnits->addUnitToList(SONICTANK, SUBLIST_HEAVYFCTRY);
        }
        else if (house == houseID::HARKONNEN) {
            listUnits->addUnitToList(DEVASTATOR, SUBLIST_HEAVYFCTRY);
        }
        else if (house == houseID::ORDOS) {
            listUnits->addUnitToList(DEVIATOR, SUBLIST_HEAVYFCTRY);
        }
        else if (house == houseID::SARDAUKAR) {
            if (m_player->isUpgradeApplied(upgradeTypeID::HEAVYFCTRY_SAR_SONICTANK)) {
                listUnits->addUnitToList(SONICTANK, SUBLIST_HEAVYFCTRY);
            }
            if (m_player->isUpgradeApplied(upgradeTypeID::HEAVYFCTRY_SAR_DEVASTATOR)) {
                listUnits->addUnitToList(DEVASTATOR, SUBLIST_HEAVYFCTRY);
            }
            if (m_player->isUpgradeApplied(upgradeTypeID::HEAVYFCTRY_SAR_DEVIATOR)) {
                listUnits->addUnitToList(DEVIATOR, SUBLIST_HEAVYFCTRY);
            }
        }
    }

    if (structureType == structureID::HIGHTECH) {
        listUnits->addUnitToList(CARRYALL, SUBLIST_HIGHTECH);
        if (house != houseID::HARKONNEN) {
            listUnits->addUnitToList(ORNITHOPTER, SUBLIST_HIGHTECH);
        }
    }

    if (structureType == structureID::STARPORT) {
        cBuildingList *list = sideBar->getList(eListType::LIST_STARPORT);
        list->addUnitToList(INFANTRY, 0);
        list->addUnitToList(TROOPERS, 0);
        list->addUnitToList(TRIKE, 0);
        list->addUnitToList(QUAD, 0);
        list->addUnitToList(TANK, 0);
        list->addUnitToList(MCV, 0);
        list->addUnitToList(HARVESTER, 0);
        list->addUnitToList(LAUNCHER, 0);
		list->addUnitToList(CARRYALL, 0);

        if (techLevel > 6) {
            list->addUnitToList(SIEGETANK, 0);
        }

        if (techLevel > 7 && (house != houseID::HARKONNEN)) {
            list->addUnitToList(ORNITHOPTER, 0);
        }
    }

    if (structureType == structureID::PALACE) {
        cBuildingList *listPalace = sideBar->getList(eListType::LIST_PALACE);
        // special weapons
        switch (house) {
            case houseID::ATREIDES:
                listPalace->addSpecialToList(SPECIAL_FREMEN, 0);
                break;
            case houseID::HARKONNEN:
                listPalace->addSpecialToList(SPECIAL_DEATHHAND, 0);
                break;
            case houseID::SARDAUKAR:
                listPalace->addSpecialToList(SPECIAL_DEATHHAND, 0);
                break;
            case houseID::ORDOS:
                listPalace->addSpecialToList(SPECIAL_SABOTEUR, 0);
                break;
            default:
                break;
        }
    }
}

void cBuildingListUpdater::onStructureCreatedSkirmishMode(structureID structureType) const
{
    updateListsFromTechTree();

    if (structureType == structureID::CONSTYARD) {
        // a rebuilt ConstYard: re-add what the structures we still own make available
        for (int index = 0; index < MAX_STRUCTURETYPES; index++) {
            const structureID type = toStructureID(index);
            if (type == structureID::CONSTYARD) continue;
            if (!m_player->hasAtleastOneStructure(type)) continue;
            onStructureCreatedSpecials(type);
        }
    }

    onStructureCreatedSpecials(structureType);
}

// What is not (yet) part of the tech tree: the starport stock and the palace weapon.
void cBuildingListUpdater::onStructureCreatedSpecials(structureID structureType) const
{
    cSideBar *sideBar = m_player->getSideBar();
    houseID house = m_player->getHouse();
    int techLevel = m_player->getTechLevel();

    if (structureType == structureID::STARPORT) {
        cBuildingList *list = sideBar->getList(eListType::LIST_STARPORT);
        list->addUnitToList(INFANTRY, 0);
        list->addUnitToList(TROOPERS, 0);
        list->addUnitToList(TRIKE, 0);
        list->addUnitToList(QUAD, 0);
        list->addUnitToList(TANK, 0);
        list->addUnitToList(MCV, 0);
        list->addUnitToList(HARVESTER, 0);
        list->addUnitToList(LAUNCHER, 0);
        list->addUnitToList(CARRYALL, 0);

        if (techLevel > 6) {
            list->addUnitToList(SIEGETANK, 0);
        }

        if (techLevel > 7 && house != houseID::HARKONNEN) {
            list->addUnitToList(ORNITHOPTER, 0);
        }

        // TODO: use events for this
        m_player->getOrderProcesser()->updatePricesForStarport();
    }

    if (structureType == structureID::PALACE) {
        cBuildingList *listPalace = sideBar->getList(eListType::LIST_PALACE);
        // special weapons
        switch (house) {
            case houseID::ATREIDES:
                listPalace->addSpecialToList(SPECIAL_FREMEN, 0);
                break;
            case houseID::HARKONNEN:
                listPalace->addSpecialToList(SPECIAL_DEATHHAND, 0);
                break;
            case houseID::SARDAUKAR:
                listPalace->addSpecialToList(SPECIAL_DEATHHAND, 0);
                break;
            case houseID::ORDOS:
                listPalace->addSpecialToList(SPECIAL_SABOTEUR, 0);
                break;
            default:
                break;
        }
    }
}

// Which list and sublist show the units a building makes
struct sUnitList {
    eListType listType;
    int subList;
};

static std::optional<sUnitList> unitListOfBuilding(structureID building)
{
    switch (building) {
        case structureID::LIGHTFACTORY:
            return sUnitList{eListType::LIST_UNITS, SUBLIST_LIGHTFCTRY};
        case structureID::HEAVYFACTORY:
            return sUnitList{eListType::LIST_UNITS, SUBLIST_HEAVYFCTRY};
        case structureID::HIGHTECH:
            return sUnitList{eListType::LIST_UNITS, SUBLIST_HIGHTECH};
        case structureID::BARRACKS:
            return sUnitList{eListType::LIST_FOOT_UNITS, SUBLIST_INFANTRY};
        case structureID::WOR:
            return sUnitList{eListType::LIST_FOOT_UNITS, SUBLIST_TROOPERS};
        default:
            return std::nullopt;
    }
}

// What the player has, in the terms of the tech tree
PlayerTechState cBuildingListUpdater::createTechState() const
{
    PlayerTechState state;
    state.setTechLevel(m_player->getTechLevel());
    for (int index = 0; index < MAX_STRUCTURETYPES; index++) {
        const structureID type = toStructureID(index);
        if (m_player->hasAtleastOneStructure(type)) {
            state.onBuildingConstructed(type);
        }
    }
    for (int index = 0; index < std::to_underlying(upgradeTypeID::COUNT); index++) {
        const upgradeTypeID type = toUpgradeTypeID(index);
        if (m_player->isUpgradeApplied(type)) {
            state.onUpgradeCompleted(type);
        }
    }
    return state;
}

// Structures and units that the tech tree offers are added to the lists. A structure stays in the list
// once offered, a unit leaves it when the player no longer has what it needs (ie the House of IX).
void cBuildingListUpdater::updateListsFromTechTree() const
{
    const TechTree *techTree = m_info->getTechTree(m_player->getHouse());
    if (techTree == nullptr) return;

    cSideBar *sideBar = m_player->getSideBar();
    cItemBuilder *pItemBuilder = m_player->getItemBuilder();
    const PlayerTechState state = createTechState();

    for (const TechNode &node : techTree->getNodes()) {
        const bool canProduce = techTree->canProduce(node, state);

        if (node.category == NodeCategory::STRUCTURE) {
            if (!canProduce) continue;
            sideBar->getList(eListType::LIST_CONSTYARD)->addStructureToList(node.structureType, SUBLIST_CONSTYARD);
            m_player->log(std::format("updateListsFromTechTree - added {} to list", node.id));
        }
        else if (node.category == NodeCategory::UNIT) {
            const auto unitList = unitListOfBuilding(node.building);
            if (!unitList) continue;
            cBuildingList *list = sideBar->getList(unitList->listType);
            if (canProduce) {
                list->addUnitToList(node.unitType, unitList->subList);
            }
            else if (list->getItemByBuildId(node.unitType) != nullptr) {
                pItemBuilder->removeItemsByBuildId(UNIT, node.unitType);
                list->removeItemFromListByBuildId(node.unitType);
            }
        }
    }
}

/**
 * A structure of *structureType* got destroyed...
 *
 * This is called *after* the structure count has been updated. Ie you can use m_player->hasAtleastOneStructure() because
 * it already is updated to the new state.
 *
 * @param structureType
 */
void cBuildingListUpdater::onStructureDestroyed(structureID structureType)
{
    m_player->log("onStructureDestroyed - begin");

    // activate/deactivate any lists if needed
    cSideBar *sideBar = m_player->getSideBar();
    cItemBuilder *pItemBuilder = m_player->getItemBuilder();
    cBuildingList *listConstYard = sideBar->getList(eListType::LIST_CONSTYARD);

    if (structureType == structureID::STARPORT) {
        if (!m_player->hasAtleastOneStructure(structureID::STARPORT)) {
            listConstYard->removeItemFromListByBuildId(std::to_underlying(structureID::IX));
            cOrderProcesser *pProcesser = m_player->getOrderProcesser();
            pProcesser->clear();
            cBuildingList *listStarport = sideBar->getList(eListType::LIST_STARPORT);
            listStarport->clearList();
            if (sideBar->getSelectedListID() == eListTypeAsInt(eListType::LIST_STARPORT)) {
                sideBar->findFirstActiveListAndSelectIt();
            }
        }
    }

    if (!m_player->hasAtleastOneStructure(structureID::CONSTYARD)) {
        pItemBuilder->removeItemsFromListType(eListType::LIST_CONSTYARD, SUBLIST_CONSTYARD);
        listConstYard->removeAllSublistItems(SUBLIST_CONSTYARD);
    }

    if (m_player->isHuman()) {
        // always strict (skirmish) mode. Which means, do not cheat...
        onStructureDestroyedSkirmishMode();
        evaluateUpgrades();
    }
    else {
        // AI m_players...

        if (m_settings->isSkirmish()) {
            // on skirmish mode use the 'strict' / no cheating mode (same as human m_players)
            onStructureDestroyedSkirmishMode();
            evaluateUpgrades();
        }
        else {
            // but on campaign missions, the AI has to cheat in order to be more fun...
            onStructureDestroyedCampaignMode();
            // AI does use upgrades at all...
        }
    }

    m_player->logStructures();
    m_player->log("onStructureDestroyed - end");
}


void cBuildingListUpdater::evaluateUpgrades()
{
    m_player->log("evaluateUpgrades - start");
    cSideBar *sideBar = m_player->getSideBar();
    cBuildingList *listUpgrades = sideBar->getList(eListType::LIST_UPGRADES);
    const TechTree *techTree = m_info->getTechTree(m_player->getHouse());

    for (int i = 0; i < std::to_underlying(upgradeTypeID::COUNT); i++) {
        const upgradeTypeID upgradeType = toUpgradeTypeID(i);
        s_UpgradeInfo &upgradeInfo = m_info->getUpgradeInfo(upgradeType);
        if (!upgradeInfo.enabled) continue;

        // the tech tree of the house tells where the upgrade is, and what is needed for it
        const TechNode *node = techTree ? techTree->findUpgrade(upgradeType) : nullptr;
        if (node == nullptr) {
            // house specific upgradeInfo, m_player house does not match
            m_player->log(std::format("Upgrade [{}] is not part of the tech tree of this house.", upgradeInfo.description));
            continue;
        }

        // check techlevel (this is a non-changing value per mission, usually coupled with mission nr, ie
        // mission 1 = techlevel 1. Mission 9 = techlevel 9. Skirmish is usually techlevel 9.
        if (m_player->getTechLevel() < node->techLevel) continue;

        bool addToUpgradesList = true;

        // check if m_player has structure to upgrade
        bool hasRequiredStructureType = m_player->hasAtleastOneStructure(node->building);
        if (!hasRequiredStructureType) {
            addToUpgradesList = false;
            m_player->log(std::format("Upgrade [{}] has not required structureType [{}].",
                                    upgradeInfo.description, m_info->getStructureInfo(node->building).name));
        }

        // check if m_player has the additional structures (if required)
        for (const structureID needed : node->needs) {
            if (!m_player->hasAtleastOneStructure(needed)) {
                // do not overwrite: a missing node->building (ie the ConstYard) must stay missing
                hasRequiredStructureType = false;
                addToUpgradesList = false;
                m_player->log(std::format("Upgrade [{}] has not required additional structureType [{}].",
                                        upgradeInfo.description, m_info->getStructureInfo(needed).name));
            }
        }

        // check if the upgrade has been done already / is at the expected level
        if (upgradeInfo.dependsOnStructureLevel) {
            int structureUpgradeLevel = m_player->getStructureUpgradeLevel(node->building);

            if (structureUpgradeLevel != upgradeInfo.atUpgradeLevel) {
                // already at correct upgradeInfo level, no = comparison because that means it should be offered
                if (structureUpgradeLevel > upgradeInfo.atUpgradeLevel) {
                    // this upgradeInfo has been executed already, so apply again,
                    // but only if we have the required structure(s)
                    if (hasRequiredStructureType) {
                        applyUpgrade(upgradeInfo);
                        m_player->log(std::format(
                                        "Upgrade [{}] has already been achieved, so re-apply. StructureUpgradeLevel={} and upgradeInfo.atUpgradeLevel={}.",
                                        upgradeInfo.description, structureUpgradeLevel, upgradeInfo.atUpgradeLevel));
                    }
                    else {
                        m_player->log(std::format(
                                        "Upgrade [{}] has already been achieved, But will not be re-applied because required (additional) structure type is/are present.",
                                        upgradeInfo.description));
                    }
                }
                addToUpgradesList = false;
                m_player->log(std::format(
                                "Upgrade [{}] will not be offered because it has a different atUpgradeLevel. StructureUpgradeLevel={} and upgradeInfo.atUpgradeLevel={} not required additional structureType (upgradeInfo.needsStructureType).",
                                upgradeInfo.description, structureUpgradeLevel, upgradeInfo.atUpgradeLevel));
            }
        } else {
            if (m_player->isUpgradeApplied(upgradeType)) {
                if (hasRequiredStructureType) {
                    applyUpgrade(upgradeInfo);
                    m_player->log(std::format("Upgrade [{}] has already been applied independently, so re-apply.", upgradeInfo.description));
                }
                addToUpgradesList = false;
            }
        }

        if (addToUpgradesList) {
            listUpgrades->addUpgradeToList(upgradeType);
        }
        else {
            cBuildingListItem *item = listUpgrades->getItemByBuildId(i);

            if (item) {
                if (item->isBuilding() && !item->isDoneBuilding()) {
                    // DUPLICATION OF cSidebar::thinkInteraction, line ~ 195!
                    Logger::info(COMP_BUILDING_LIST_UPDATER, "Cancel upgrading", "Upgrade no longer available, aborted mid-way upgrading so refunding.");
                    // only give money back for item that is being built
                    if (item->isBuilding()) {
                        // calculate the amount of money back:
                        m_player->giveCredits(item->getRefundAmount());
                    }
                    item->cancelBuilding();
                    cItemBuilder *itemBuilder = m_player->getItemBuilder();
                    itemBuilder->removeItemFromList(item);
                }
            }

            // remove it
            listUpgrades->removeItemFromListByBuildId(i);
        }
    }

    m_player->log("evaluateUpgrades - end");
}

/**
 * method called, when buildingListItem (the upgrade) has finished building.
 */
void cBuildingListUpdater::onUpgradeCompleted(cBuildingListItem *item)
{
    d2tm_assert(item);
    if (!item->isTypeUpgrade()) {
        m_player->log("ERROR ERROR ERROR! -> the provided item is NOT an upgrade type!");
        d2tm_assert(false && "the provided item is NOT an upgrade type!");
        return;
    }

    const s_UpgradeInfo &upgradeType = item->getUpgradeInfo();

    // Upgrade structure + provide any unit or structure
    if (upgradeType.dependsOnStructureLevel) {
        // the structure that is upgraded is the building of the upgrade in the tech tree
        const TechTree *techTree = m_info->getTechTree(m_player->getHouse());
        const TechNode *node = techTree ? techTree->findUpgrade(toUpgradeTypeID(item->getBuildId())) : nullptr;
        d2tm_assert(node != nullptr);
        m_player->increaseStructureUpgradeLevel(node->building);
    } else {
        m_player->setUpgradeApplied(toUpgradeTypeID(item->getBuildId()));
    }

    applyUpgrade(upgradeType);

    evaluateUpgrades();
}


/**
 * This function will 'apply' the given upgrade (build item must be upgrade type). This is executed when
 * an upgrade is completed OR when upgrades are re-evaluated after structure placement/destroying and thus
 * needs to be re-applied.
 * @param item
 */
void cBuildingListUpdater::applyUpgrade(const s_UpgradeInfo &upgradeInfo)
{
    cSideBar *sideBar = m_player->getSideBar();
    eListType listType = upgradeInfo.providesTypeList;
    int subListType = upgradeInfo.providesTypeSubList;

    // when re-applying an earlier upgrade while the next upgrade of the same list is still in progress,
    // keep the list blocked until that upgrade is done (#1048). When the upgrade itself just completed,
    // cItemBuilder calls onUpgradeCompleted only after its progress reached the build time, so it counts as done.
    cBuildingListItem *upgradeInProgress = m_player->isUpgradingList(listType, subListType);
    if (upgradeInProgress == nullptr || upgradeInProgress->isDoneBuilding()) {
        cBuildingList *listBeingUpgraded = sideBar->getList(listType);
        listBeingUpgraded->setStatusAvailable(subListType);
    }

    d2tm_assert(upgradeInfo.providesTypeId > -1);

    cBuildingList *list = sideBar->getList(listType);
    if (upgradeInfo.providesType == UNIT) {
        list->addUnitToList(upgradeInfo.providesTypeId, subListType);
    }
    else if (upgradeInfo.providesType == STRUCTURE) {
        list->addStructureToList(toStructureID(upgradeInfo.providesTypeId), subListType);
    }
}

/**
 * Called when a BuildingLisItem is being started (to build), and it is of type
 * upgrade.
 *
 * This should influence the corresponding list/sublist.
 * @param pItem
 */
void cBuildingListUpdater::onUpgradeStarted(cBuildingListItem *pItem)
{
    d2tm_assert(pItem);
    d2tm_assert(pItem->isTypeUpgrade() && "Expected type upgrade");
    cSideBar *sideBar = m_player->getSideBar();

    // get the structure type it is upgrading
    const s_UpgradeInfo &upgrade = pItem->getUpgradeInfo();
    eListType listType = upgrade.providesTypeList;
    int subListType = upgrade.providesTypeSubList;

    cBuildingList *listBeingUpgraded = sideBar->getList(listType);
    listBeingUpgraded->setStatusPendingUpgrade(subListType);
}

/**
 * Called when a BuildingListItem is being cancelled (while building), and it is of type
 * upgrade.
 * @param pItem
 */
void cBuildingListUpdater::onUpgradeCancelled(cBuildingListItem *pItem)
{
    m_player->log("onUpgradeCancelled - start");
    d2tm_assert(pItem);
    d2tm_assert(pItem->isTypeUpgrade() && "Expected type Upgrade for onUpgradeCancelled");

    cSideBar *sideBar = m_player->getSideBar();

    // get the structure type it is upgrading
    const s_UpgradeInfo &upgrade = pItem->getUpgradeInfo();
    eListType listType = upgrade.providesTypeList;
    int subListType = upgrade.providesTypeSubList;

    cBuildingList *listBeingUpgraded = sideBar->getList(listType);
    listBeingUpgraded->setStatusAvailable(subListType);

    m_player->log("onUpgradeCancelled - end");
}

void cBuildingListUpdater::onBuildItemCancelled(cBuildingListItem *pItem)
{
    m_player->log("onBuildItemCancelled - start");
    if (pItem == nullptr) return;
    if (pItem->isTypeUpgrade()) {
        onUpgradeCancelled(pItem);
        return;
    }

    // it is a unit/structure/special
    cSideBar *sideBar = m_player->getSideBar();
    cBuildingList *listUpgrades = sideBar->getList(eListType::LIST_UPGRADES);
    listUpgrades->setStatusAvailable(pItem->getSubList());

    m_player->log("onBuildItemCancelled - end");
}

/**
 * Called when a buildItem is started to build/upgrade (by cItemBuilder).
 * @param pItem
 */
void cBuildingListUpdater::onBuildItemStarted(cBuildingListItem *pItem)
{
    if (pItem == nullptr) return;
    if (pItem->isTypeUpgrade()) {
        onUpgradeStarted(pItem);
        return;
    }

    if (pItem->isTypeSpecial()) {
        // do nothing
        return;
    }

    // it is a unit/structure/special
    cSideBar *sideBar = m_player->getSideBar();
    cBuildingList *listUpgrades = sideBar->getList(eListType::LIST_UPGRADES);
    listUpgrades->setStatusPendingBuilding(pItem->getSubList());
}

/**
 * A unit is done building; a super weapon is completed
 * @param pItem
 */
void cBuildingListUpdater::onBuildItemCompleted(cBuildingListItem *pItem)
{
    if (pItem == nullptr) return;
    if (pItem->isTypeUpgrade()) {
        // do nothing, this is normally called via OnUpgradeCompleted, see method above.
        m_player->log("Wrongfully called onBuildItemCompleted when OnUpgradeCompleted was expected.");
        return;
    }

    if (pItem->isTypeSpecial()) {
        // do stuff here for special item
        // const s_SpecialInfo &special = pItem->getSpecialInfo();
        return;
    }

    // it is a unit/structure/special
    cSideBar *sideBar = m_player->getSideBar();
    cBuildingList *listUpgrades = sideBar->getList(eListType::LIST_UPGRADES);
    listUpgrades->setStatusAvailable(pItem->getSubList());
}

void cBuildingListUpdater::onStructureDestroyedSkirmishMode() const
{
    cSideBar *sideBar = m_player->getSideBar();
    cItemBuilder *pItemBuilder = m_player->getItemBuilder();
    cBuildingList *listUnits = sideBar->getList(eListType::LIST_UNITS);
    cBuildingList *listFootUnits = sideBar->getList(eListType::LIST_FOOT_UNITS);

    // units that need more than their own building (ie the super tanks need the House of IX)
    updateListsFromTechTree();

    if (!m_player->hasAtleastOneStructure(structureID::HIGHTECH)) {
        pItemBuilder->removeItemsFromListType(eListType::LIST_UNITS, SUBLIST_HIGHTECH);
        listUnits->removeAllSublistItems(SUBLIST_HIGHTECH);
    }

    if (!m_player->hasAtleastOneStructure(structureID::WOR)) {
        pItemBuilder->removeItemsFromListType(eListType::LIST_FOOT_UNITS, SUBLIST_TROOPERS);
        listFootUnits->removeAllSublistItems(SUBLIST_TROOPERS);
    }

    if (!m_player->hasAtleastOneStructure(structureID::BARRACKS)) {
        pItemBuilder->removeItemsFromListType(eListType::LIST_FOOT_UNITS, SUBLIST_INFANTRY);
        listFootUnits->removeAllSublistItems(SUBLIST_INFANTRY);
    }

    if (!m_player->hasAtleastOneStructure(structureID::LIGHTFACTORY)) {
        pItemBuilder->removeItemsFromListType(eListType::LIST_UNITS, SUBLIST_LIGHTFCTRY);
        listUnits->removeAllSublistItems(SUBLIST_LIGHTFCTRY);
    }

    if (!m_player->hasAtleastOneStructure(structureID::HEAVYFACTORY)) {
        pItemBuilder->removeItemsFromListType(eListType::LIST_UNITS, SUBLIST_HEAVYFCTRY);
        listUnits->removeAllSublistItems(SUBLIST_HEAVYFCTRY);
    }

    if (!m_player->hasAtleastOneStructure(structureID::PALACE)) {
        cBuildingList *listPalace = sideBar->getList(eListType::LIST_PALACE);
        pItemBuilder->removeItemsFromListType(eListType::LIST_PALACE, 0);
        listPalace->removeAllSublistItems(0);
    }
}

void cBuildingListUpdater::onStructureDestroyedCampaignMode() const
{
    cSideBar *sideBar = m_player->getSideBar();
    cItemBuilder *pItemBuilder = m_player->getItemBuilder();
    cBuildingList *listUnits = sideBar->getList(eListType::LIST_UNITS);

    if (!m_player->hasAtleastOneStructure(structureID::HIGHTECH)) {
        pItemBuilder->removeItemsFromListType(eListType::LIST_UNITS, SUBLIST_HIGHTECH);
        listUnits->removeAllSublistItems(SUBLIST_HIGHTECH);
    }

    if (!m_player->hasAtleastOneStructure(structureID::LIGHTFACTORY)) {
        pItemBuilder->removeItemsFromListType(eListType::LIST_UNITS, SUBLIST_LIGHTFCTRY);
        listUnits->removeAllSublistItems(SUBLIST_LIGHTFCTRY);
    }

    if (!m_player->hasAtleastOneStructure(structureID::HEAVYFACTORY)) {
        pItemBuilder->removeItemsFromListType(eListType::LIST_UNITS, SUBLIST_HEAVYFCTRY);
        listUnits->removeAllSublistItems(SUBLIST_HEAVYFCTRY);
    }

    if (!m_player->hasAtleastOneStructure(structureID::PALACE)) {
        cBuildingList *listPalace = sideBar->getList(eListType::LIST_PALACE);
        pItemBuilder->removeItemsFromListType(eListType::LIST_PALACE, 0);
        listPalace->removeAllSublistItems(0);
    }

}
