/**
 * @file test_TechTreeFiles.cpp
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


// The shipped tech tree files (resources/bin/ini/techtree) must give every house the same build lists as the
// hard coded rules did. The oracle below is a copy of that old, event driven code (skirmish mode, which
// is also what a human player gets): it only adds items when a structure is created.

#include <catch2/catch_test_macros.hpp>

#include <map>
#include <memory>
#include <filesystem>
#include <set>
#include <string>
#include <vector>

#include "context/cInfoContext.h"
#include "definitions.h"
#include "gameobjects/players/HouseID.hpp"
#include "utils/techtree/TechTree.hpp"
#include "utils/techtree/TechTreeLoader.hpp"
#include "utils/cIniFile.h"
#include "utils/cIniUtils.h"
#include "gameobjects/units/UnitTypeID.hpp"

namespace {

using Items = std::set<std::string>;

struct HouseFile {
    houseID house;
    const char *file;
};

const std::vector<HouseFile> HOUSES = {
    {houseID::ATREIDES, "Atreides"},
    {houseID::HARKONNEN, "Harkonnen"},
    {houseID::ORDOS, "Ordos"},
    {houseID::SARDAUKAR, "Sardaukar"},
    {houseID::FREMEN, "Fremen"},
    {houseID::MERCENARY, "Mercenary"},
};

TechTree loadHouse(const std::string &file)
{
    TechTree tree;
    std::vector<std::string> errors;
    const auto path = std::filesystem::path(D2TM_SOURCE_DIR) / "resources" / "bin" / "ini" / "techtree" / (file + ".ini");
    TechTreeLoader().load(path.string(), tree, errors);
    INFO("errors in " << path.string() << ": " << errors.size() << (errors.empty() ? "" : " first: " + errors.front()));
    REQUIRE(errors.empty());
    return tree;
}

// The old rules, transliterated from cBuildingListUpdater::onStructureCreatedSkirmishMode
class LegacyRules {
public:
    LegacyRules(houseID house, int techLevel, bool sardaukarUpgrades)
        : m_house(house), m_techLevel(techLevel), m_sardaukarUpgrades(sardaukarUpgrades) {}

    void created(structureID type)
    {
        m_owned.insert(type);
        onCreated(type);
    }

    [[nodiscard]] const Items &items() const { return m_items; }

private:
    bool owns(structureID type) const { return m_owned.contains(type); }

    void onCreated(structureID type)
    {
        const houseID house = m_house;
        const int techLevel = m_techLevel;

        if (type == structureID::CONSTYARD) {
            m_items.insert("SLAB");
            if (techLevel >= 2) {
                if (house != houseID::HARKONNEN) m_items.insert("BARRACKS");
                if (house == houseID::HARKONNEN) m_items.insert("WOR");
            }
            if (techLevel >= 4) m_items.insert("WALL");
            m_items.insert("WINDTRAP");
            const std::set<structureID> owned = m_owned;
            for (const structureID other : owned) {
                if (other != structureID::CONSTYARD) onCreated(other);
            }
        }
        if (type == structureID::BARRACKS) {
            if (techLevel >= 4 && house == houseID::SARDAUKAR) m_items.insert("WOR");
        }
        if (type == structureID::WINDTRAP) m_items.insert("REFINERY");
        if (type == structureID::REFINERY) {
            if (techLevel >= 2) {
                m_items.insert("SILO");
                m_items.insert("RADAR");
                if (house == houseID::ATREIDES || house == houseID::ORDOS || house == houseID::FREMEN) {
                    m_items.insert("BARRACKS");
                    if (house == houseID::ORDOS && techLevel >= 4) m_items.insert("WOR");
                } else if (house == houseID::HARKONNEN || house == houseID::FREMEN || house == houseID::MERCENARY) {
                    m_items.insert("WOR");
                }
            }
            if (techLevel >= 3) m_items.insert("LIGHTFACTORY");
        }
        if (type == structureID::RADAR) {
            if (techLevel >= 5) m_items.insert("TURRET");
        }
        if (type == structureID::IX) m_items.insert("PALACE");
        if (type == structureID::STARPORT) {
            if (techLevel >= 7) m_items.insert("IX");
        }
        if (type == structureID::LIGHTFACTORY) {
            if (techLevel >= 4) m_items.insert("HEAVYFACTORY");
            if (techLevel >= 5) {
                m_items.insert("HIGHTECH");
                m_items.insert("REPAIR");
            }
            if (techLevel >= 6) m_items.insert("STARPORT");
            if (house == houseID::ATREIDES || house == houseID::SARDAUKAR) {
                m_items.insert("TRIKE");
            } else if (house == houseID::ORDOS) {
                m_items.insert("RAIDER");
            } else if (house == houseID::HARKONNEN) {
                m_items.insert("QUAD");
            } else {
                m_items.insert("TRIKE");
                m_items.insert("QUAD");
            }
        }
        if (type == structureID::HEAVYFACTORY) {
            m_items.insert("TANK");
            m_items.insert("HARVESTER");
        }
        if (type == structureID::BARRACKS) {
            m_items.insert("SOLDIER");
            // the Fremen have their own soldier next to it from the start (#2091)
            if (house == houseID::FREMEN) m_items.insert("FREMEN_SOLDIER");
        }
        else if (type == structureID::WOR) {
            // Harkonnen have their own infantry instead of the normal trooper (#1962)
            if (house == houseID::HARKONNEN) {
                m_items.insert("HARKONNEN_TROOPER");
            } else {
                m_items.insert("TROOPER");
            }
        }

        if (techLevel >= 7 && owns(structureID::HEAVYFACTORY) && owns(structureID::IX)) {
            if (house == houseID::ATREIDES) {
                m_items.insert("SONICTANK");
            } else if (house == houseID::HARKONNEN) {
                m_items.insert("DEVASTATOR");
            } else if (house == houseID::ORDOS) {
                m_items.insert("DEVIATOR");
            } else if (house == houseID::SARDAUKAR && m_sardaukarUpgrades) {
                m_items.insert("SONICTANK");
                m_items.insert("DEVASTATOR");
                m_items.insert("DEVIATOR");
            }
        }
        if (type == structureID::HIGHTECH) m_items.insert("CARRYALL");
    }

    houseID m_house;
    int m_techLevel;
    bool m_sardaukarUpgrades;
    std::set<structureID> m_owned;
    Items m_items;
};

// The order in which the test player builds, every structure gets built once.
const std::vector<structureID> BUILD_ORDER = {
    structureID::CONSTYARD, structureID::WINDTRAP, structureID::REFINERY, structureID::BARRACKS, structureID::WOR,
    structureID::RADAR, structureID::SILO, structureID::LIGHTFACTORY, structureID::HEAVYFACTORY, structureID::HIGHTECH,
    structureID::REPAIR, structureID::TURRET, structureID::STARPORT, structureID::IX, structureID::PALACE,
};

// What the tree offers: structures of the construction yard and units of every building
Items offeredByTree(const TechTree &tree, const PlayerTechState &state)
{
    Items result;
    for (const TechNode &node : tree.getNodes()) {
        if (node.category == NodeCategory::UPGRADE) continue;
        if (tree.canProduce(node, state)) result.insert(node.id);
    }
    return result;
}

} // namespace

TEST_CASE("the tech tree files offer every house what the hard coded rules did, at every tech level")
{
    for (const HouseFile &houseFile : HOUSES) {
        const TechTree tree = loadHouse(houseFile.file);

        for (int techLevel = 1; techLevel <= 9; techLevel++) {
            for (const bool upgrades : {false, true}) {
                INFO("house " << houseFile.file << " tech level " << techLevel << (upgrades ? " with upgrades" : ""));
                LegacyRules legacy(houseFile.house, techLevel, upgrades);
                PlayerTechState state;
                state.setTechLevel(techLevel);
                if (upgrades) {
                    state.onUpgradeCompleted(upgradeTypeID::HEAVYFCTRY_SONICTANK);
                    state.onUpgradeCompleted(upgradeTypeID::HEAVYFCTRY_DEVASTATOR);
                    state.onUpgradeCompleted(upgradeTypeID::HEAVYFCTRY_DEVIATOR);
                }

                // the old rules only add: what was offered once stays in the list
                Items offered;
                for (const structureID built : BUILD_ORDER) {
                    legacy.created(built);
                    state.onBuildingConstructed(built);
                    const Items now = offeredByTree(tree, state);
                    offered.insert(now.begin(), now.end());
                    CHECK(offered == legacy.items());
                }
            }
        }
    }
}

TEST_CASE("the tech tree files offer a rebuilt construction yard the same as the old rules")
{
    for (const HouseFile &houseFile : HOUSES) {
        const TechTree tree = loadHouse(houseFile.file);
        INFO("house " << houseFile.file);
        LegacyRules legacy(houseFile.house, 9, true);
        PlayerTechState state;
        state.setTechLevel(9);
        for (const structureID built : BUILD_ORDER) {
            if (built == structureID::CONSTYARD) continue;
            legacy.created(built);
            state.onBuildingConstructed(built);
        }
        // the construction yard arrives last: the old code re-adds what the other structures make available
        legacy.created(structureID::CONSTYARD);
        state.onBuildingConstructed(structureID::CONSTYARD);
        state.onUpgradeCompleted(upgradeTypeID::HEAVYFCTRY_SONICTANK);
        state.onUpgradeCompleted(upgradeTypeID::HEAVYFCTRY_DEVASTATOR);
        state.onUpgradeCompleted(upgradeTypeID::HEAVYFCTRY_DEVIATOR);
        CHECK(offeredByTree(tree, state) == legacy.items());
    }
}

TEST_CASE("the Fremen soldier and squad need their upgrades, which Atreides get at tech level 10")
{
    const TechTree atreides = loadHouse("Atreides");
    PlayerTechState state;
    state.setTechLevel(10);
    state.onBuildingConstructed(structureID::BARRACKS);

    REQUIRE(atreides.findUpgrade(upgradeTypeID::BARRACKS_FREMEN_SOLDIER) != nullptr);
    CHECK(atreides.findUpgrade(upgradeTypeID::BARRACKS_FREMEN_SOLDIER)->techLevel == 10);
    REQUIRE(atreides.findUpgrade(upgradeTypeID::BARRACKS_FREMEN_SOLDIERS) != nullptr);
    CHECK(atreides.findUpgrade(upgradeTypeID::BARRACKS_FREMEN_SOLDIERS)->techLevel == 10);
    CHECK_FALSE(offeredByTree(atreides, state).contains("FREMEN_SOLDIER"));

    state.onUpgradeCompleted(upgradeTypeID::BARRACKS_FREMEN_SOLDIER);
    CHECK(offeredByTree(atreides, state).contains("FREMEN_SOLDIER"));
    CHECK_FALSE(offeredByTree(atreides, state).contains("FREMEN_SOLDIERS"));

    state.onUpgradeCompleted(upgradeTypeID::BARRACKS_FREMEN_SOLDIERS);
    CHECK(offeredByTree(atreides, state).contains("FREMEN_SOLDIERS"));

    const TechTree fremen = loadHouse("Fremen");
    CHECK(fremen.findUpgrade(upgradeTypeID::BARRACKS_FREMEN_SOLDIER) == nullptr);
    REQUIRE(fremen.findUpgrade(upgradeTypeID::BARRACKS_FREMEN_SOLDIERS) != nullptr);
    CHECK(fremen.findUpgrade(upgradeTypeID::BARRACKS_FREMEN_SOLDIERS)->techLevel == 3);
}

TEST_CASE("the super tank of a house leaves the tech tree when the House of IX is lost")
{
    const TechTree tree = loadHouse("Atreides");
    PlayerTechState state;
    state.setTechLevel(9);
    for (const structureID built : BUILD_ORDER) {
        state.onBuildingConstructed(built);
    }
    CHECK(offeredByTree(tree, state).contains("SONICTANK"));
    state.onBuildingDestroyed(structureID::IX);
    CHECK_FALSE(offeredByTree(tree, state).contains("SONICTANK"));
}

TEST_CASE("every upgrade of upgrades.ini is in the tech tree of a house, and every upgrade node has an upgrade")
{
    cIniFile upgradesFile(std::string(D2TM_SOURCE_DIR) + "/resources/bin/ini/upgrades.ini.org");
    REQUIRE(upgradesFile.isLoadSuccess());

    std::set<upgradeTypeID> inTrees;
    for (const HouseFile &houseFile : HOUSES) {
        for (const TechNode &node : loadHouse(houseFile.file).getNodes()) {
            if (node.category == NodeCategory::UPGRADE) inTrees.insert(node.upgradeType);
        }
    }

    std::set<upgradeTypeID> inUpgradesIni;
    for (const std::string &name : upgradesFile.getSectionNames()) {
        INFO("upgrade " << name);
        const upgradeTypeID type = cIniUtils::findUpgradeType(name);
        REQUIRE(type != upgradeTypeID::INVALID);
        inUpgradesIni.insert(type);
    }

    // the Harkonnen Gunner is out of the game until he returns as a tech level 10 unit
    // TODO(#2091) - put his squad upgrade back in the Harkonnen tech tree
    inUpgradesIni.erase(upgradeTypeID::WOR_HARKONNEN_GUNNERS);

    CHECK(inTrees == inUpgradesIni);
}

TEST_CASE("TechTree finds the node of an upgrade")
{
    const TechTree tree = loadHouse("Harkonnen");
    const TechNode *node = tree.findUpgrade(upgradeTypeID::WOR_HARKONNEN_TROOPERS);
    REQUIRE(node != nullptr);
    CHECK(node->building == structureID::WOR);
    CHECK(tree.findUpgrade(upgradeTypeID::HEAVYFCTRY_SONICTANK) == nullptr);
}

namespace {

// The old campaign rules, transliterated from cBuildingListUpdater::onStructureCreatedCampaignMode,
// for a computer player that owns all the buildings of BUILD_ORDER. The campaign computer players buy no upgrades.
Items legacyCampaignItems(houseID house, int techLevel)
{
    Items items = {"SLAB", "4SLAB", "WALL", "WINDTRAP", "REFINERY", "LIGHTFACTORY", "BARRACKS", "WOR", "RADAR", "SILO",
                   "PALACE", "TURRET", "ROCKETTURRET", "IX", "HEAVYFACTORY", "HIGHTECH", "REPAIR", "STARPORT"};

    if (house == houseID::ATREIDES) items.insert("TRIKE");
    if (house == houseID::ORDOS) items.insert("RAIDER");
    if (house == houseID::HARKONNEN) items.insert("QUAD");
    if (techLevel >= 3) items.insert("QUAD");

    items.insert({"TANK", "HARVESTER", "SIEGETANK", "MCV"});
    if (house != houseID::ORDOS) items.insert("LAUNCHER");

    items.insert("SOLDIER");
    if (techLevel >= 2) items.insert("INFANTRY");
    items.insert("TROOPER");
    if (techLevel > 2) items.insert("TROOPERS");

    if (techLevel >= 7) {
        if (house == houseID::ATREIDES) items.insert("SONICTANK");
        if (house == houseID::HARKONNEN) items.insert("DEVASTATOR");
        if (house == houseID::ORDOS) items.insert("DEVIATOR");
    }

    items.insert("CARRYALL");
    if (house != houseID::HARKONNEN) items.insert("ORNITHOPTER");
    return items;
}

} // namespace

TEST_CASE("the campaign tech tree files offer the computer players what the hard coded campaign rules did")
{
    for (const HouseFile &houseFile : HOUSES) {
        const TechTree tree = loadHouse(std::string(houseFile.file) + "Campaign");

        for (int techLevel = 1; techLevel <= 9; techLevel++) {
            INFO("house " << houseFile.file << " tech level " << techLevel);
            PlayerTechState state;
            state.setTechLevel(techLevel);
            for (const structureID built : BUILD_ORDER) {
                state.onBuildingConstructed(built);
            }
            CHECK(offeredByTree(tree, state) == legacyCampaignItems(houseFile.house, techLevel));
        }
    }
}

TEST_CASE("the campaign computer player gets all structures from the construction yard, and no unit without its building")
{
    const TechTree tree = loadHouse("AtreidesCampaign");
    PlayerTechState state;
    state.setTechLevel(1);
    state.onBuildingConstructed(structureID::CONSTYARD);

    const Items offered = offeredByTree(tree, state);
    CHECK(offered.contains("PALACE"));
    CHECK(offered.contains("IX"));
    CHECK_FALSE(offered.contains("TANK"));
    CHECK_FALSE(offered.contains("SOLDIER"));
}

TEST_CASE("the tech tree tells which building makes a unit and what else is needed")
{
    const TechTree tree = loadHouse("Atreides");

    const TechNode *sonic = tree.findUnit(unitTypeID::SONICTANK);
    REQUIRE(sonic != nullptr);
    CHECK(sonic->building == structureID::HEAVYFACTORY);
    CHECK(sonic->needs == std::vector<structureID>{structureID::IX});

    const TechNode *trike = tree.findUnit(unitTypeID::TRIKE);
    REQUIRE(trike != nullptr);
    CHECK(trike->building == structureID::LIGHTFACTORY);
    CHECK(trike->needs.empty());

    CHECK(tree.findUnit(unitTypeID::DEVASTATOR) == nullptr);
}

TEST_CASE("a unit that only comes with an upgrade still has a building, from the campaign tree")
{
    cInfoContext infos;
    infos.setTechTree(houseID::ATREIDES, TechTreeKind::PLAYER, std::make_unique<TechTree>(loadHouse("Atreides")));
    infos.setTechTree(houseID::ATREIDES, TechTreeKind::CAMPAIGN, std::make_unique<TechTree>(loadHouse("AtreidesCampaign")));

    const TechNode *mcv = infos.findUnitNode(houseID::ATREIDES, unitTypeID::MCV);
    REQUIRE(mcv != nullptr);
    CHECK(mcv->building == structureID::HEAVYFACTORY);

    const TechNode *sonic = infos.findUnitNode(houseID::ATREIDES, unitTypeID::SONICTANK);
    REQUIRE(sonic != nullptr);
    CHECK(sonic->needs == std::vector<structureID>{structureID::IX});

    CHECK(infos.findUnitNode(houseID::ATREIDES, unitTypeID::DEVASTATOR) == nullptr);
}

namespace {

// The old way to chain upgrades: every structure type had one shared upgrade level, and an upgrade was offered
// when that level was the one of the upgrade. Ordos skipped the Launcher, so their Siege Tank was level 1.
int legacyUpgradeLevel(houseID house, upgradeTypeID type)
{
    switch (type) {
        case upgradeTypeID::CONSTYARD_RTURRET: return 1;
        case upgradeTypeID::HEAVYFCTRY_LAUNCHER: return 1;
        case upgradeTypeID::HEAVYFCTRY_SIEGETANK: return house == houseID::ORDOS ? 1 : 2;
        case upgradeTypeID::WOR_SARDAUKAR: return 1; // after WOR_TROOPERS
        case upgradeTypeID::WOR_SARDAUKARS: return 2;
        default: return 0;
    }
}

bool isLevelUpgrade(upgradeTypeID type)
{
    // the Harkonnen squad upgrades are both offered at once, so they are not part of a chain either
    return type != upgradeTypeID::HEAVYFCTRY_SONICTANK && type != upgradeTypeID::HEAVYFCTRY_DEVIATOR && type != upgradeTypeID::HEAVYFCTRY_DEVASTATOR
           && type != upgradeTypeID::WOR_HARKONNEN_TROOPERS && type != upgradeTypeID::WOR_HARKONNEN_GUNNERS;
}

} // namespace

TEST_CASE("the upgrades the tech tree offers follow the old upgrade levels, whatever order they are bought in")
{
    for (const HouseFile &houseFile : HOUSES) {
        const TechTree tree = loadHouse(houseFile.file);

        for (int techLevel = 1; techLevel <= 9; techLevel++) {
            for (const bool buyLast : {false, true}) {
                INFO("house " << houseFile.file << " tech level " << techLevel << (buyLast ? " buying the last offer first" : ""));
                PlayerTechState state;
                state.setTechLevel(techLevel);
                for (const structureID built : BUILD_ORDER) {
                    state.onBuildingConstructed(built);
                }

                std::map<structureID, int> structureLevel;
                std::set<upgradeTypeID> bought;

                for (int round = 0; round < 20; round++) {
                    std::vector<upgradeTypeID> legacyOffers;
                    std::vector<upgradeTypeID> treeOffers;
                    for (const TechNode &node : tree.getNodes()) {
                        if (node.category != NodeCategory::UPGRADE) continue;
                        if (bought.contains(node.upgradeType)) continue;
                        if (!tree.canProduce(node, state)) continue;
                        treeOffers.push_back(node.upgradeType);
                        // the old rules, for what canProduce does not say: the shared level of the structure
                        if (!isLevelUpgrade(node.upgradeType) || structureLevel[node.building] == legacyUpgradeLevel(houseFile.house, node.upgradeType)) {
                            legacyOffers.push_back(node.upgradeType);
                        }
                    }
                    REQUIRE(treeOffers == legacyOffers);
                    if (treeOffers.empty()) break;

                    const upgradeTypeID next = buyLast ? treeOffers.back() : treeOffers.front();
                    bought.insert(next);
                    state.onUpgradeCompleted(next);
                    if (isLevelUpgrade(next)) structureLevel[tree.findUpgrade(next)->building]++;
                }
            }
        }
    }
}
