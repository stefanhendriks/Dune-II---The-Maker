#include <catch2/catch_test_macros.hpp>

#include <chrono>
#include <filesystem>
#include <fstream>
#include <memory>
#include <string>

#include "definitions.h"
#include "gameobjects/players/HouseID.hpp"
#include "gameobjects/players/cHousesInfo.h"
#include "utils/cIniFile.h"
#include "utils/cIniUtils.h"

namespace {

std::shared_ptr<cIniFile> loadIni(const std::string& contents)
{
    const auto timestamp = std::chrono::steady_clock::now().time_since_epoch().count();
    const auto path = std::filesystem::temp_directory_path() / ("d2tm_test_houses_" + std::to_string(timestamp) + ".ini");
    {
        std::ofstream output(path);
        output << contents;
    }
    auto ini = std::make_shared<cIniFile>();
    REQUIRE(ini->load(path.string()));
    std::filesystem::remove(path);
    return ini;
}

using U = unitTypeID;
struct ExpectedUnits {
    houseID house;
    const char* section;
    unitTypeID scout;
    unitTypeID infantry;
    unitTypeID soldier;
    unitTypeID special;
};

constexpr ExpectedUnits legacyUnits[] = {
    {houseID::GENERALHOUSE, "GENERAL", U::TRIKE, U::INFANTRY, U::SOLDIER, U::TRIKE},
    {houseID::HARKONNEN, "HARKONNEN", U::QUAD, U::HARKONNEN_TROOPERS, U::HARKONNEN_TROOPER, U::DEVASTATOR},
    {houseID::ATREIDES, "ATREIDES", U::TRIKE, U::INFANTRY, U::SOLDIER, U::SONICTANK},
    {houseID::ORDOS, "ORDOS", U::RAIDER, U::INFANTRY, U::SOLDIER, U::DEVIATOR},
    {houseID::MERCENARY, "MERCENARY", U::TRIKE, U::INFANTRY, U::SOLDIER, U::TRIKE},
    {houseID::SARDAUKAR, "SARDAUKAR", U::QUAD, U::TROOPERS, U::TROOPER, U::DEVASTATOR},
    {houseID::FREMEN, "FREMEN", U::TRIKE, U::FREMENTROOPERS, U::FREMENTROOPER, U::TRIKE},
    {houseID::CORRINO, "CORRINO", U::TRIKE, U::INFANTRY, U::SOLDIER, U::TRIKE},
};

void checkUnits(const cHousesInfo& houses, const ExpectedUnits& expected)
{
    CAPTURE(expected.section);
    CHECK(houses.getScoutingUnitType(expected.house) == expected.scout);
    CHECK(houses.getInfantryType(expected.house) == expected.infantry);
    CHECK(houses.getSoldierType(expected.house) == expected.soldier);
    CHECK(houses.getSpecialUnitType(expected.house) == expected.special);
}

} // namespace

TEST_CASE("House difficulty factors are read from the house section")
{
    cHousesInfo houses;
    houses.installHouses(loadIni("[ORDOS]\nMoveSpeedFactor=0.5\nBuildSpeedFactor=0.6\nHarvestSpeedFactor=0.7\nDumpSpeedFactor=0.8\nInflictDamageFactor=0.9\n"));

    const auto& difficulty = houses.getDifficulty(houseID::ORDOS);
    CHECK(difficulty.getMoveSpeedFactor() == 0.5f);
    CHECK(difficulty.getBuildSpeedFactor() == 0.6f);
    CHECK(difficulty.getHarvestSpeedFactor() == 0.7f);
    CHECK(difficulty.getDumpSpeedFactor() == 0.8f);
    CHECK(difficulty.getInflictDamageFactor() == 0.9f);
}

TEST_CASE("House difficulty factors keep the old values for missing keys, sections and files")
{
    cHousesInfo houses;
    houses.installHouses(loadIni("[SARDAUKAR]\nBuildSpeedFactor=2.0\n[HARKONNEN]\nMINIMAPCOLOR = 255,0,0\n"));

    CHECK(houses.getDifficulty(houseID::SARDAUKAR).getBuildSpeedFactor() == 2.0f);
    CHECK(houses.getDifficulty(houseID::SARDAUKAR).getMoveSpeedFactor() == 1.2f);
    CHECK(houses.getDifficulty(houseID::SARDAUKAR).getInflictDamageFactor() == 1.25f);
    CHECK(houses.getDifficulty(houseID::HARKONNEN).getHarvestSpeedFactor() == 1.1f);
    CHECK(houses.getDifficulty(houseID::ORDOS).getMoveSpeedFactor() == 0.8f);
    CHECK(houses.getDifficulty(houseID::ATREIDES).getBuildSpeedFactor() == 1.0f);
    CHECK(houses.getDifficulty(houseID::FREMEN).getDumpSpeedFactor() == 1.0f);

    const cHousesInfo untouched;
    CHECK(untouched.getDifficulty(houseID::HARKONNEN).getMoveSpeedFactor() == 1.2f);
}

TEST_CASE("The shipped houses.ini.org holds the old house difficulty factors")
{
    cHousesInfo shipped;
    cHousesInfo defaults;
    auto ini = std::make_shared<cIniFile>();
    REQUIRE(ini->load(std::string(D2TM_SOURCE_DIR) + "/resources/bin/ini/houses.ini.org"));
    shipped.installHouses(ini);

    for (const houseID house : {houseID::ATREIDES, houseID::ORDOS, houseID::HARKONNEN, houseID::SARDAUKAR}) {
        CHECK(shipped.getDifficulty(house).getMoveSpeedFactor() == defaults.getDifficulty(house).getMoveSpeedFactor());
        CHECK(shipped.getDifficulty(house).getBuildSpeedFactor() == defaults.getDifficulty(house).getBuildSpeedFactor());
        CHECK(shipped.getDifficulty(house).getHarvestSpeedFactor() == defaults.getDifficulty(house).getHarvestSpeedFactor());
        CHECK(shipped.getDifficulty(house).getDumpSpeedFactor() == defaults.getDifficulty(house).getDumpSpeedFactor());
        CHECK(shipped.getDifficulty(house).getInflictDamageFactor() == defaults.getDifficulty(house).getInflictDamageFactor());
    }
}

TEST_CASE("The house damage factor never turns a weapon's damage into 0")
{
    cPlayerDifficultySettings weak(1.0f, 1.0f, 1.0f, 1.0f, 0.8f);
    CHECK(weak.getInflictDamage(1) == 1.0f);
    CHECK(weak.getInflictDamage(12) == 9.0f);
    CHECK(weak.getInflictDamage(0) == 0.0f);

    cPlayerDifficultySettings harmless(1.0f, 1.0f, 1.0f, 1.0f, 0.0f);
    CHECK(harmless.getInflictDamage(50) == 1.0f);
}

TEST_CASE("House unit selections default to the original units without an INI file")
{
    const cHousesInfo houses;
    for (const auto& expected : legacyUnits) {
        checkUnits(houses, expected);
    }
}

TEST_CASE("A house can override all four units using case-insensitive names")
{
    cHousesInfo houses;
    houses.installHouses(loadIni("[ORDOS]\nScoutUnit=qUaD\nInfantryUnit=Troopers\n"
                                 "SoldierUnit=Trooper\nSpecialUnit=sOnIc TaNk\n"));
    checkUnits(houses, {houseID::ORDOS, "ORDOS", U::QUAD, U::TROOPERS, U::TROOPER, U::SONICTANK});
}

TEST_CASE("Missing, empty and unknown selections independently restore the original house units")
{
    cHousesInfo houses;
    houses.installHouses(loadIni("[HARKONNEN]\nScoutUnit=Trike\nInfantryUnit=Infantry\n"
                                 "SoldierUnit=Soldier\nSpecialUnit=Deviator\n[FREMEN]\nSpecialUnit=Tank\n"));
    auto partial = loadIni("[HARKONNEN]\nScoutUnit=Raider Trike\nSoldierUnit=Unknown\n");
    partial->setValue("HARKONNEN", "InfantryUnit", "");
    houses.installHouses(partial);
    checkUnits(houses, {houseID::HARKONNEN, "HARKONNEN", U::RAIDER, U::HARKONNEN_TROOPERS,
                       U::HARKONNEN_TROOPER, U::DEVASTATOR});
    checkUnits(houses, {houseID::FREMEN, "FREMEN", U::TRIKE, U::FREMENTROOPERS, U::FREMENTROOPER, U::TRIKE});
}

TEST_CASE("Both house profiles explicitly name every original unit selection")
{
    for (const auto* profile : {"houses.ini", "houses.ini.org"}) {
        CAPTURE(profile);
        auto ini = std::make_shared<cIniFile>();
        REQUIRE(ini->load(std::string(D2TM_SOURCE_DIR) + "/resources/bin/ini/" + profile));
        cHousesInfo houses;
        houses.installHouses(ini);
        for (const auto& expected : legacyUnits) {
            CAPTURE(expected.section);
            REQUIRE(ini->hasSection(expected.section));
            const auto section = ini->getSection(expected.section);
            auto checkKey = [&section](const char* key, unitTypeID unit) {
                CAPTURE(key);
                REQUIRE(section.hasValue(key));
                CHECK(cIniUtils::findUnitType(section.getStringValue(key)) == unit);
            };
            checkKey("ScoutUnit", expected.scout);
            checkKey("InfantryUnit", expected.infantry);
            checkKey("SoldierUnit", expected.soldier);
            checkKey("SpecialUnit", expected.special);
            checkUnits(houses, expected);
        }
    }
}
