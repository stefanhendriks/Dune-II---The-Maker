/**
 * @file cBuildingListUpdater.h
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

#include "cBuildingListItem.h"
#include "include/definitions.h"
#include "gameobjects/structures/StructureID.hpp"
#include "utils/techtree/TechTree.hpp"
#include "utils/techtree/TechTreeKind.hpp"

class cPlayer;
class cInfoContext;
class cGameSettings;
struct sGameServices;

class cBuildingListUpdater {
public:
    explicit cBuildingListUpdater(cPlayer *thePlayer);
    void serviceInit(sGameServices* services);

    // update methods are event based. Ie, when structure is created,
    // when structure is destroyed, etc

    // structure created and placed (ie, building windtrap, gives refinery in list, etc)
    void onStructureCreated(structureID structureType);

    // structure destroyed..
    void onStructureDestroyed(structureID structureType);

    // upgrade completed, like add 4slab
    void onUpgradeCompleted(cBuildingListItem *item);

    void evaluateUpgrades();

    void onUpgradeStarted(cBuildingListItem *pItem);

    void onUpgradeCancelled(cBuildingListItem *pItem);

    void onBuildItemCancelled(cBuildingListItem *pItem);

    void onBuildItemStarted(cBuildingListItem *pItem);

    void onBuildItemCompleted(cBuildingListItem *pItem);

private:
    // this player will be used to read state from
    // in order to know what to update
    cPlayer *m_player;
    cInfoContext* m_info = nullptr;
    cGameSettings* m_settings = nullptr;

    void applyUpgrade(const s_UpgradeInfo &upgradeType);

    void onStructureCreatedSkirmishMode(structureID structureType) const;

    void onStructureCreatedCampaignMode(structureID structureType) const;

    // starport stock and palace weapon, not part of the tech tree
    void onStructureCreatedSpecials(structureID structureType, bool updateStarportPrices) const;

    // adds what the tech tree offers the player to the lists, removes the units it no longer offers
    void updateListsFromTechTree(TechTreeKind kind) const;

    PlayerTechState createTechState() const;

    void onStructureDestroyedSkirmishMode() const;

    void onStructureDestroyedCampaignMode() const;

};
