/**
 * @file test_UpgradeInfosLoader.cpp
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

#include "context/UpgradeInfosLoader.hpp"
#include "definitions.h"
#include "gameobjects/structures/StructureID.hpp"
#include "gameobjects/cUpgradeInfo.h"
#include "include/enums/HouseFlags.h"
#include "sidebar/cSideBar.h"
#include "gameobjects/units/UnitTypeID.hpp"

namespace {

std::filesystem::path writeTempFile(const std::string& contents)
{
    const auto timestamp = std::chrono::steady_clock::now().time_since_epoch().count();
    const auto path = std::filesystem::temp_directory_path() / ("d2tm_test_upgrades_" + std::to_string(timestamp) + ".ini");
    std::ofstream output(path);
    output << contents;
    return path;
}

UpgradeInfosLoader makeLoader(bool cheatMode = false)
{
    return UpgradeInfosLoader(
        [](std::string_view) { return TextureID::invalid; },
        [](structureID type) { return type == structureID::HEAVYFACTORY ? 600 : 400; },
        [](unitTypeID type) { return type == unitTypeID::SONICTANK ? 300 : 200; },
        cheatMode);
}

} // namespace

TEST_CASE("UpgradeInfosLoader reads the values of an upgrade section")
{
    const auto path = writeTempFile(
        "[HEAVYFCTRY_LAUNCHER]\nDescription=Rockets\nCost=123\n"
        "AtUpgradeLevel=1\nDependsOnStructureLevel=false\n"
        "ProvidesType=UNIT\nProvides=LAUNCHER\nList=UNITS\nSubList=HEAVYFCTRY\nBuildTime=77\n");
    cUpgradeInfos infos;

    REQUIRE(makeLoader().load(path.string(), infos));
    std::filesystem::remove(path);

    const s_UpgradeInfo& info = infos[upgradeTypeID::HEAVYFCTRY_LAUNCHER];
    CHECK(info.enabled);
    CHECK(info.description == "Rockets");
    CHECK(info.cost == 123);
    CHECK(info.providesType == eBuildType::UNIT);
    CHECK(info.providesTypeId == std::to_underlying(unitTypeID::LAUNCHER));
    CHECK(info.providesTypeList == eListType::LIST_UNITS);
    CHECK(info.providesTypeSubList == SUBLIST_HEAVYFCTRY);
    CHECK(info.buildTime == 77);
}

TEST_CASE("UpgradeInfosLoader derives the cost from a structure or unit")
{
    const auto path = writeTempFile(
        "[HEAVYFCTRY_MVC]\nCostOfStructure=HEAVYFACTORY\n"
        "[HEAVYFCTRY_SONICTANK]\nCostOfUnit=SONICTANK\nCostPercentage=10\n");
    cUpgradeInfos infos;

    REQUIRE(makeLoader().load(path.string(), infos));
    std::filesystem::remove(path);

    CHECK(infos[upgradeTypeID::HEAVYFCTRY_MVC].cost == 300);
    CHECK(infos[upgradeTypeID::HEAVYFCTRY_SONICTANK].cost == 30);
}

TEST_CASE("UpgradeInfosLoader uses BuildTimeCheatMode only in cheat mode")
{
    const auto path = writeTempFile("[WOR_TROOPERS]\nBuildTime=150\nBuildTimeCheatMode=5\n");
    cUpgradeInfos normal;
    cUpgradeInfos cheat;

    REQUIRE(makeLoader(false).load(path.string(), normal));
    REQUIRE(makeLoader(true).load(path.string(), cheat));
    std::filesystem::remove(path);

    CHECK(normal[upgradeTypeID::WOR_TROOPERS].buildTime == 150);
    CHECK(cheat[upgradeTypeID::WOR_TROOPERS].buildTime == 5);
}

TEST_CASE("UpgradeInfosLoader keeps defaults for missing sections, keys and file")
{
    const auto path = writeTempFile("[HITECH_ORNI]\nBuildTime=8\n[NOT_AN_UPGRADE]\nBuildTime=1\n");
    cUpgradeInfos infos;

    REQUIRE(makeLoader().load(path.string(), infos));
    std::filesystem::remove(path);

    CHECK(infos[upgradeTypeID::HITECH_ORNI].enabled);
    CHECK(infos[upgradeTypeID::HITECH_ORNI].cost == 100);
    CHECK(infos[upgradeTypeID::HITECH_ORNI].buildTime == 8);
    CHECK_FALSE(infos[upgradeTypeID::WOR_TROOPERS].enabled);

    cUpgradeInfos missing;
    CHECK_FALSE(makeLoader().load("does_not_exist_upgrades.ini", missing));
    CHECK_FALSE(missing[upgradeTypeID::HITECH_ORNI].enabled);
}

TEST_CASE("UpgradeInfosLoader knows the WOR_SARDAUKARS upgrade")
{
    const auto path = writeTempFile("[WOR_SARDAUKARS]\nBuildTime=77\n");
    cUpgradeInfos infos;

    REQUIRE(makeLoader().load(path.string(), infos));
    std::filesystem::remove(path);

    CHECK(infos[upgradeTypeID::WOR_SARDAUKARS].enabled);
    CHECK(infos[upgradeTypeID::WOR_SARDAUKARS].buildTime == 77);
}

TEST_CASE("UpgradeInfosLoader knows the WOR_SARDAUKAR upgrade")
{
    const auto path = writeTempFile("[WOR_SARDAUKAR]\nBuildTime=78\n");
    cUpgradeInfos infos;

    REQUIRE(makeLoader().load(path.string(), infos));
    std::filesystem::remove(path);

    CHECK(infos[upgradeTypeID::WOR_SARDAUKAR].enabled);
    CHECK(infos[upgradeTypeID::WOR_SARDAUKAR].buildTime == 78);
}

TEST_CASE("UpgradeInfosLoader knows the Harkonnen trooper and gunner squad upgrades")
{
    const auto path = writeTempFile("[WOR_HARKONNEN_TROOPERS]\nBuildTime=61\n[WOR_HARKONNEN_GUNNERS]\nBuildTime=62\n");
    cUpgradeInfos infos;

    REQUIRE(makeLoader().load(path.string(), infos));
    std::filesystem::remove(path);

    CHECK(infos[upgradeTypeID::WOR_HARKONNEN_TROOPERS].enabled);
    CHECK(infos[upgradeTypeID::WOR_HARKONNEN_TROOPERS].buildTime == 61);
    CHECK(infos[upgradeTypeID::WOR_HARKONNEN_GUNNERS].enabled);
    CHECK(infos[upgradeTypeID::WOR_HARKONNEN_GUNNERS].buildTime == 62);
}

TEST_CASE("The shipped upgrades.ini holds the old values")
{
    cUpgradeInfos infos;
    REQUIRE(makeLoader().load(std::string(D2TM_SOURCE_DIR) + "/resources/bin/ini/upgrades.ini.org", infos));


    const s_UpgradeInfo& slab = infos[upgradeTypeID::CONSTYARD_SLAB4];
    CHECK(slab.enabled);
    CHECK(slab.cost == 200);
    CHECK(slab.providesType == eBuildType::STRUCTURE);
    CHECK(slab.providesTypeId == std::to_underlying(structureID::SLAB4));
    CHECK(slab.providesTypeList == eListType::LIST_CONSTYARD);
    CHECK(slab.providesTypeSubList == SUBLIST_CONSTYARD);
    CHECK(slab.buildTime == 50);
    CHECK(slab.description == "Build 4 concrete slabs at once");

    const s_UpgradeInfo& turret = infos[upgradeTypeID::CONSTYARD_RTURRET];
    CHECK(turret.providesTypeId == std::to_underlying(structureID::RTURRET));
    CHECK(turret.buildTime == 150);

    const s_UpgradeInfo& quad = infos[upgradeTypeID::LIGHTFCTRY_QUAD];
    CHECK(quad.cost == 200); // half of the structure cost given by the test lookup (400)
    CHECK(quad.providesTypeId == std::to_underlying(unitTypeID::QUAD));
    CHECK(quad.providesTypeSubList == SUBLIST_LIGHTFCTRY);

    CHECK(infos[upgradeTypeID::HEAVYFCTRY_MVC].cost == 300);
    CHECK(infos[upgradeTypeID::HEAVYFCTRY_MVC].providesTypeId == std::to_underlying(unitTypeID::MCV));

    const s_UpgradeInfo& orni = infos[upgradeTypeID::HITECH_ORNI];
    CHECK(orni.providesTypeId == std::to_underlying(unitTypeID::ORNITHOPTER));
    CHECK(orni.providesTypeSubList == SUBLIST_HIGHTECH);

    const s_UpgradeInfo& troopers = infos[upgradeTypeID::WOR_TROOPERS];
    CHECK(troopers.providesTypeList == eListType::LIST_FOOT_UNITS);
    CHECK(troopers.providesTypeSubList == SUBLIST_TROOPERS);
    CHECK(troopers.buildTime == 150);
    CHECK(infos[upgradeTypeID::BARRACKS_INFANTRY].providesTypeSubList == SUBLIST_INFANTRY);

    const s_UpgradeInfo& sonic = infos[upgradeTypeID::HEAVYFCTRY_SONICTANK];
    CHECK(sonic.cost == 150);
    CHECK(sonic.providesTypeId == std::to_underlying(unitTypeID::SONICTANK));
    CHECK(infos[upgradeTypeID::HEAVYFCTRY_DEVIATOR].providesTypeId == std::to_underlying(unitTypeID::DEVIATOR));
    CHECK(infos[upgradeTypeID::HEAVYFCTRY_DEVASTATOR].providesTypeId == std::to_underlying(unitTypeID::DEVASTATOR));

    cUpgradeInfos cheatInfos;
    REQUIRE(makeLoader(true).load(std::string(D2TM_SOURCE_DIR) + "/resources/bin/ini/upgrades.ini.org", cheatInfos));
    CHECK(cheatInfos[upgradeTypeID::WOR_TROOPERS].buildTime == 5);
    CHECK(cheatInfos[upgradeTypeID::HEAVYFCTRY_DEVASTATOR].buildTime == 5);
    CHECK(cheatInfos[upgradeTypeID::CONSTYARD_SLAB4].buildTime == 50);
}

TEST_CASE("UpgradeInfosLoader keeps the defaults when a structure or unit name is unknown")
{
    const auto path = writeTempFile(
        "[HEAVYFCTRY_MVC]\nCostOfStructure=NOPE\n"
        "[HEAVYFCTRY_SONICTANK]\nCostOfUnit=NOPE\n");
    cUpgradeInfos infos;

    REQUIRE(makeLoader().load(path.string(), infos));
    std::filesystem::remove(path);

    CHECK(infos[upgradeTypeID::HEAVYFCTRY_MVC].cost == 100);
    CHECK(infos[upgradeTypeID::HEAVYFCTRY_SONICTANK].cost == 100);
}
