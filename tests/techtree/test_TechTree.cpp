/**
 * @file test_TechTree.cpp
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


#include <catch2/catch_test_macros.hpp>

#include <chrono>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

#include "definitions.h"
#include "utils/techtree/TechTree.hpp"
#include "utils/techtree/TechTreeLoader.hpp"
#include "gameobjects/units/UnitTypeID.hpp"

namespace {

std::filesystem::path writeTempFile(const std::string &contents)
{
    const auto timestamp = std::chrono::steady_clock::now().time_since_epoch().count();
    const auto path = std::filesystem::temp_directory_path() / ("d2tm_test_techtree_" + std::to_string(timestamp) + ".ini");
    std::ofstream output(path);
    output << contents;
    return path;
}

// Loads the text into a tree, errors are returned in the out parameter
TechTree loadTree(const std::string &contents, std::vector<std::string> &errors)
{
    const auto path = writeTempFile(contents);
    TechTree tree;
    TechTreeLoader().load(path.string(), tree, errors);
    std::filesystem::remove(path);
    return tree;
}

const TechNode *find(const TechTree &tree, const std::string &id)
{
    for (const TechNode &node : tree.getNodes()) {
        if (node.id == id) return &node;
    }
    return nullptr;
}

} // namespace

TEST_CASE("TechTreeLoader reads a unit, a structure and an upgrade")
{
    std::vector<std::string> errors;
    const TechTree tree = loadTree(
        "[DEVASTATOR]\nBuilding=HEAVYFACTORY\nNeeds=IX, RADAR\nTechLevel=7\n"
        "[WALL]\nBuilding=CONSTYARD\nTechLevel=4\n"
        "[UPGRADE_WOR_TROOPERS]\nBuilding=WOR\nTechLevel=3\n"
        "[TROOPERS]\nBuilding=WOR\nUpgrade=WOR_TROOPERS\n", errors);

    CHECK(errors.empty());
    REQUIRE(tree.getNodes().size() == 4);

    const TechNode *devastator = find(tree, "DEVASTATOR");
    REQUIRE(devastator != nullptr);
    CHECK(devastator->category == NodeCategory::UNIT);
    CHECK(devastator->unitType == unitTypeID::DEVASTATOR);
    CHECK(devastator->building == structureID::HEAVYFACTORY);
    CHECK(devastator->needs == std::vector<structureID>{structureID::IX, structureID::RADAR});
    CHECK(devastator->techLevel == 7);

    const TechNode *wall = find(tree, "WALL");
    REQUIRE(wall != nullptr);
    CHECK(wall->category == NodeCategory::STRUCTURE);
    CHECK(wall->structureType == structureID::WALL);

    const TechNode *upgrade = find(tree, "UPGRADE_WOR_TROOPERS");
    REQUIRE(upgrade != nullptr);
    CHECK(upgrade->category == NodeCategory::UPGRADE);
    CHECK(upgrade->upgradeType == upgradeTypeID::WOR_TROOPERS);
    CHECK(upgrade->building == structureID::WOR);

    const TechNode *troopers = find(tree, "TROOPERS");
    REQUIRE(troopers != nullptr);
    CHECK(troopers->requiredUpgrades == std::vector<upgradeTypeID>{upgradeTypeID::WOR_TROOPERS});
    CHECK(troopers->techLevel == 1); // default
}

TEST_CASE("TechTreeLoader reports typos and skips only the bad section")
{
    std::vector<std::string> errors;
    const TechTree tree = loadTree(
        "[SOLDIER]\nBuilding=BARRACKS\n"
        "[NOSUCHTHING]\nBuilding=BARRACKS\n"
        "[TRIKE]\nBuilding=LIGHTFACTRY\n"
        "[QUAD]\nBuilding=LIGHTFACTORY\nNeeds=RADR\n"
        "[TANK]\nTechLevel=2\n"
        "[MCV]\nBuilding=HEAVYFACTORY\nUpgrade=HEAVYFCTRY_MVC\n", errors);

    CHECK(errors.size() == 5);
    REQUIRE(tree.getNodes().size() == 1);
    CHECK(tree.getNodes()[0].id == "SOLDIER");
}

TEST_CASE("TechTreeLoader reports a file that does not exist")
{
    std::vector<std::string> errors;
    TechTree tree;
    CHECK_FALSE(TechTreeLoader().load("does/not/exist.ini", tree, errors));
    CHECK(errors.size() == 1);
}

TEST_CASE("TechTree follows buildings, tech level and upgrades of a player")
{
    std::vector<std::string> errors;
    const TechTree tree = loadTree(
        "[UPGRADE_WOR_TROOPERS]\nBuilding=WOR\nTechLevel=3\n"
        "[TROOPER]\nBuilding=WOR\n"
        "[TROOPERS]\nBuilding=WOR\nUpgrade=WOR_TROOPERS\n", errors);
    REQUIRE(errors.empty());

    PlayerTechState state;
    state.setTechLevel(3);
    const TechNode &trooper = *find(tree, "TROOPER");
    const TechNode &troopers = *find(tree, "TROOPERS");

    CHECK_FALSE(tree.canProduce(trooper, state)); // no WOR yet

    state.onBuildingConstructed(structureID::WOR);
    CHECK(tree.canProduce(trooper, state));
    CHECK_FALSE(tree.canProduce(troopers, state)); // upgrade not bought

    state.onUpgradeCompleted(upgradeTypeID::WOR_TROOPERS);
    CHECK(tree.canProduce(troopers, state));

    state.onBuildingDestroyed(structureID::WOR);
    CHECK_FALSE(tree.canProduce(trooper, state));
    CHECK_FALSE(tree.canProduce(troopers, state));
}

TEST_CASE("TechTree needs the tech level and the other structures")
{
    std::vector<std::string> errors;
    const TechTree tree = loadTree("[SONICTANK]\nBuilding=HEAVYFACTORY\nNeeds=IX\nTechLevel=7\n", errors);
    const TechNode &sonic = *find(tree, "SONICTANK");

    PlayerTechState state;
    state.onBuildingConstructed(structureID::HEAVYFACTORY);
    state.setTechLevel(7);
    CHECK_FALSE(tree.canProduce(sonic, state));

    state.onBuildingConstructed(structureID::IX);
    CHECK(tree.canProduce(sonic, state));

    state.setTechLevel(6);
    CHECK_FALSE(tree.canProduce(sonic, state));
}

TEST_CASE("TechTree lists the options of one building")
{
    std::vector<std::string> errors;
    const TechTree tree = loadTree(
        "[SOLDIER]\nBuilding=BARRACKS\n[INFANTRY]\nBuilding=BARRACKS\nTechLevel=3\n[TROOPER]\nBuilding=WOR\n", errors);

    PlayerTechState state;
    state.onBuildingConstructed(structureID::BARRACKS);
    state.onBuildingConstructed(structureID::WOR);
    state.setTechLevel(2);

    const auto options = tree.getAvailableOptionsForBuilding(structureID::BARRACKS, state);
    REQUIRE(options.size() == 1);
    CHECK(options[0]->id == "SOLDIER");
}

TEST_CASE("TechTree validation removes a node that requires an upgrade that is not defined")
{
    TechTree tree;
    TechNode node;
    node.id = "TROOPERS";
    node.building = structureID::WOR;
    node.requiredUpgrades.push_back(upgradeTypeID::WOR_TROOPERS);
    tree.addNode(node);

    std::vector<std::string> errors;
    CHECK_FALSE(tree.finalizeAndValidate(errors));
    CHECK(errors.size() == 1);
    CHECK(tree.getNodes().empty());
}

TEST_CASE("TechTreeLoader knows the Deviant, Deviants and Raider Quad units and their upgrades")
{
    std::vector<std::string> errors;
    const TechTree tree = loadTree(
        "[UPGRADE_BARRACKS_DEVIANT]\nBuilding=BARRACKS\nTechLevel=3\n"
        "[UPGRADE_BARRACKS_DEVIANTS]\nBuilding=BARRACKS\nTechLevel=4\n"
        "[UPGRADE_LIGHTFCTRY_RAIDERQUAD]\nBuilding=LIGHTFACTORY\nTechLevel=3\n"
        "[DEVIANT]\nBuilding=BARRACKS\nUpgrade=BARRACKS_DEVIANT\n"
        "[DEVIANTS]\nBuilding=BARRACKS\nUpgrade=BARRACKS_DEVIANTS\n"
        "[RAIDERQUAD]\nBuilding=LIGHTFACTORY\nUpgrade=LIGHTFCTRY_RAIDERQUAD\n", errors);

    CHECK(errors.empty());
    CHECK(tree.getNodes().size() == 6);

    const TechNode *deviant = find(tree, "DEVIANT");
    REQUIRE(deviant != nullptr);
    CHECK(deviant->unitType == unitTypeID::DEVIANT);
    CHECK(deviant->requiredUpgrades == std::vector<upgradeTypeID>{upgradeTypeID::BARRACKS_DEVIANT});

    const TechNode *deviants = find(tree, "DEVIANTS");
    REQUIRE(deviants != nullptr);
    CHECK(deviants->unitType == unitTypeID::DEVIANTS);

    const TechNode *raiderQuad = find(tree, "RAIDERQUAD");
    REQUIRE(raiderQuad != nullptr);
    CHECK(raiderQuad->unitType == unitTypeID::RAIDERQUAD);
    CHECK(raiderQuad->requiredUpgrades == std::vector<upgradeTypeID>{upgradeTypeID::LIGHTFCTRY_RAIDERQUAD});
}
