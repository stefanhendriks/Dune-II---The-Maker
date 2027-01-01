/**
 * @file cIniUtils.cpp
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

#include "iniSections.h"
#include "gameobjects/players/HouseID.hpp"
#include "include/definitions.h"
#include "gameobjects/structures/StructureID.hpp"
#include "utils/common.h"

#include "utils/cIniUtils.h"
#include "utils/Log.h"

#include <format>
#include "gameobjects/units/UnitTypeID.hpp"

const std::unordered_map<std::string, eScenarioIniSection> cIniUtils::sectionMap = {
    {"UNITS", eScenarioIniSection::UNITS},
    {"SKIRMISH", eScenarioIniSection::SKIRMISH},
    {"STRUCTURES", eScenarioIniSection::STRUCTURES},
    {"REINFORCEMENTS", eScenarioIniSection::REINFORCEMENTS},
    {"MAP", eScenarioIniSection::MAP},
    {"BASIC", eScenarioIniSection::BASIC},
    {"Atreides", eScenarioIniSection::HOUSEATREIDES},
    {"Ordos", eScenarioIniSection::HOUSEORDOS},
    {"Harkonnen", eScenarioIniSection::HOUSEHARKONNEN},
    {"Sardaukar", eScenarioIniSection::HOUSESARDAUKAR},
    {"Fremen", eScenarioIniSection::HOUSEFREMEN},
    {"Mercenary", eScenarioIniSection::HOUSEMERCENARY}
};

const std::unordered_map<std::string, houseID> cIniUtils::houseMap = {
    {"Atreides", houseID::ATREIDES},
    {"Harkonnen", houseID::HARKONNEN},
    {"Ordos", houseID::ORDOS},
    {"Sardaukar", houseID::SARDAUKAR},
    {"Mercenary", houseID::MERCENARY},
    {"Fremen", houseID::FREMEN},
    {"Corrino", houseID::CORRINO},
    {"General", houseID::GENERALHOUSE}
};

const std::unordered_map<std::string, eScenarioIniSection> cIniUtils::sectionTypeMap = {
    {"MAP", eScenarioIniSection::MAP},
    {"SKIRMISH", eScenarioIniSection::SKIRMISH},
    {"DESCRIPTION", eScenarioIniSection::DESCRIPTION},
    {"SCEN", eScenarioIniSection::SCEN},
    {"BRIEFING", eScenarioIniSection::BRIEFING},
    {"WIN", eScenarioIniSection::WIN},
    {"LOSE", eScenarioIniSection::LOSE},
    {"ADVICE", eScenarioIniSection::ADVICE},
    {"UNITS", eScenarioIniSection::UNITS},
    {"STRUCTURES", eScenarioIniSection::STRUCTURES}
};

const std::unordered_map<std::string, std::string> cIniUtils::sceneFileMap = {
    {"HARVEST.WSA", "harvest"},
    {"IX.WSA", "ix"},
    {"SARDUKAR.WSA", "sardaukar"},
    {"PALACE.WSA", "palace"},
    {"REPAIR.WSA", "repair"},
    {"HVYFTRY.WSA", "hvyftry"},
    {"HEADQRTS.WSA", "headqrts"},
    {"QUAD.WSA", "quad"},
    {"LTANK.WSA", "ltank"}
};

const std::unordered_map<std::string, structureID> cIniUtils::structureMap = {
    {"WINDTRAP", structureID::WINDTRAP},
    {"PALACE", structureID::PALACE},
    {"HEAVYFACTORY", structureID::HEAVYFACTORY},
    {"LIGHTFACTORY", structureID::LIGHTFACTORY},
    {"CONSTYARD", structureID::CONSTYARD},
    {"SILO", structureID::SILO},
    {"HIGHTECH", structureID::HIGHTECH},
    {"IX", structureID::IX},
    {"REPAIR", structureID::REPAIR},
    {"RADAR", structureID::RADAR},
    {"REFINERY", structureID::REFINERY},
    {"WOR", structureID::WOR},
    {"BARRACKS", structureID::BARRACKS},
    {"STARPORT", structureID::STARPORT},
    {"TURRET", structureID::TURRET},
    {"ROCKETTURRET", structureID::RTURRET},
    {"SLAB", structureID::SLAB1},
    {"4SLAB", structureID::SLAB4},
    {"WALL", structureID::WALL}
};

const std::unordered_map<std::string, structureID> cIniUtils::structureNameMap = {
    {"Const Yard", structureID::CONSTYARD},
    {"Palace", structureID::PALACE},
    {"Heavy Fctry", structureID::HEAVYFACTORY},
    {"Light Fctry", structureID::LIGHTFACTORY},
    {"Windtrap", structureID::WINDTRAP},
    {"Spice Silo", structureID::SILO},
    {"Hi-Tech", structureID::HIGHTECH},
    {"IX", structureID::IX},
    {"Repair", structureID::REPAIR},
    {"Outpost", structureID::RADAR},
    {"Refinery", structureID::REFINERY},
    {"WOR", structureID::WOR},
    {"Barracks", structureID::BARRACKS},
    {"Starport", structureID::STARPORT},
    {"Turret", structureID::TURRET},
    {"R-Turret", structureID::RTURRET}
};

const std::unordered_map<std::string, unitTypeID> cIniUtils::unitNameMap = {
    {"Harvester", unitTypeID::HARVESTER},
    {"Tank", unitTypeID::TANK},
    {"COMBATTANK", unitTypeID::TANK},
    {"Siege Tank", unitTypeID::SIEGETANK},
    {"SIEGETANK", unitTypeID::SIEGETANK},
    {"Launcher", unitTypeID::LAUNCHER},
    {"Trooper", unitTypeID::TROOPER},
    {"Troopers", unitTypeID::TROOPERS},
    {"Sonic Tank", unitTypeID::SONICTANK},
    {"SONICTANK", unitTypeID::SONICTANK},
    {"Quad", unitTypeID::QUAD},
    {"Trike", unitTypeID::TRIKE},
    {"Raider Trike", unitTypeID::RAIDER},
    {"RAIDER", unitTypeID::RAIDER},
    {"Soldier", unitTypeID::SOLDIER},
    {"Infantry", unitTypeID::INFANTRY},
    {"Devastator", unitTypeID::DEVASTATOR},
    {"Deviator", unitTypeID::DEVIATOR},
    {"MCV", unitTypeID::MCV},
    {"Trike", unitTypeID::TRIKE},
    {"Soldier", unitTypeID::SOLDIER},
    {"CarryAll", unitTypeID::CARRYALL},
    {"Ornithopter", unitTypeID::ORNITHOPTER},
    {"Sandworm", unitTypeID::SANDWORM},
    {"Saboteur", unitTypeID::SABOTEUR},
    {"FREMENTROOPER", unitTypeID::FREMENTROOPER},
    {"FRIGATE", unitTypeID::FRIGATE},
    {"FREMENTROOPERS", unitTypeID::FREMENTROOPERS},
    {"FREMEN_SOLDIER", unitTypeID::FREMEN_SOLDIER},
    {"FREMEN_SOLDIERS", unitTypeID::FREMEN_SOLDIERS},
    {"SARDAUKAR", unitTypeID::SARDAUKAR},
    {"SARDAUKARS", unitTypeID::SARDAUKARS},
    {"HARKONNEN_TROOPER", unitTypeID::HARKONNEN_TROOPER},
    {"HARKONNEN_TROOPERS", unitTypeID::HARKONNEN_TROOPERS},
    {"HARKONNEN_GUNNER", unitTypeID::HARKONNEN_GUNNER},
    {"HARKONNEN_GUNNERS", unitTypeID::HARKONNEN_GUNNERS},
    {"DEVIANT", unitTypeID::DEVIANT},
    {"DEVIANTS", unitTypeID::DEVIANTS},
    {"RAIDERQUAD", unitTypeID::RAIDERQUAD},
    {"CIVILIAN", unitTypeID::CIVILIAN}
};

const std::unordered_map<houseID, char> cIniUtils::houseLetterMap = {
    {houseID::ATREIDES,   'a'},
    {houseID::HARKONNEN,  'h'},
    {houseID::ORDOS,      'o'},
    {houseID::SARDAUKAR,  's'},
    {houseID::MERCENARY,  'm'},
    {houseID::FREMEN,     'f'}
};

const std::unordered_map<std::string, upgradeTypeID> cIniUtils::upgradeNameMap = {
    {"CONSTYARD_SLAB4", upgradeTypeID::CONSTYARD_SLAB4},
    {"CONSTYARD_RTURRET", upgradeTypeID::CONSTYARD_RTURRET},
    {"LIGHTFCTRY_QUAD", upgradeTypeID::LIGHTFCTRY_QUAD},
    {"HEAVYFCTRY_MVC", upgradeTypeID::HEAVYFCTRY_MVC},
    {"HEAVYFCTRY_LAUNCHER", upgradeTypeID::HEAVYFCTRY_LAUNCHER},
    {"HEAVYFCTRY_SIEGETANK", upgradeTypeID::HEAVYFCTRY_SIEGETANK},
    {"HITECH_ORNI", upgradeTypeID::HITECH_ORNI},
    {"WOR_TROOPERS", upgradeTypeID::WOR_TROOPERS},
    {"BARRACKS_INFANTRY", upgradeTypeID::BARRACKS_INFANTRY},
    {"HEAVYFCTRY_SONICTANK", upgradeTypeID::HEAVYFCTRY_SONICTANK},
    {"HEAVYFCTRY_DEVIATOR", upgradeTypeID::HEAVYFCTRY_DEVIATOR},
    {"HEAVYFCTRY_DEVASTATOR", upgradeTypeID::HEAVYFCTRY_DEVASTATOR},
    {"WOR_SARDAUKARS", upgradeTypeID::WOR_SARDAUKARS},
    {"WOR_SARDAUKAR", upgradeTypeID::WOR_SARDAUKAR},
    {"WOR_HARKONNEN_TROOPERS", upgradeTypeID::WOR_HARKONNEN_TROOPERS},
    {"WOR_HARKONNEN_GUNNERS", upgradeTypeID::WOR_HARKONNEN_GUNNERS},
    {"BARRACKS_FREMEN_SOLDIER", upgradeTypeID::BARRACKS_FREMEN_SOLDIER},
    {"BARRACKS_FREMEN_SOLDIERS", upgradeTypeID::BARRACKS_FREMEN_SOLDIERS},
    {"LIGHTFCTRY_RAIDERQUAD", upgradeTypeID::LIGHTFCTRY_RAIDERQUAD},
    {"BARRACKS_DEVIANT", upgradeTypeID::BARRACKS_DEVIANT},
    {"BARRACKS_DEVIANTS", upgradeTypeID::BARRACKS_DEVIANTS}
};

const std::unordered_map<std::string, int> cIniUtils::bulletNameMap = {
    {"ROCKET_SMALL",  ROCKET_SMALL },
    {"ROCKET_NORMAL", ROCKET_NORMAL },
    {"ROCKET_BIG",ROCKET_BIG },
    {"BULLET_SMALL",  BULLET_SMALL },
    {"BULLET_TRIKE",  BULLET_TRIKE },
    {"BULLET_QUAD",   BULLET_QUAD },
    {"BULLET_TANK",   BULLET_TANK },
    {"BULLET_SIEGE",  BULLET_SIEGE },
    {"BULLET_DEVASTATOR", BULLET_DEVASTATOR },
    {"ROCKET_NORMAL_GAS",    ROCKET_NORMAL_GAS },
    {"BULLET_TURRET", BULLET_TURRET },
    {"BULLET_SHIMMER",BULLET_SHIMMER },
    {"ROCKET_SMALL_ORNI", ROCKET_SMALL_ORNI },
    {"ROCKET_RTURRET",ROCKET_RTURRET },
    {"ROCKET_SMALL_FREMEN", ROCKET_SMALL_FREMEN },
    {"ROCKET_SMALL_GAS", ROCKET_SMALL_GAS }
};

std::optional<structureID> cIniUtils::findStructureType(const std::string& structureName)
{
    for (const auto& [key, value] : structureMap) {
        if (caseInsCompare(structureName, key)) {
            return value;
        }
    }
    return std::nullopt;
}

std::optional<unitTypeID> cIniUtils::findUnitType(const std::string& unitName)
{
    for (const auto& [key, value] : unitNameMap) {
        if (caseInsCompare(unitName, key)) {
            return value;
        }
    }
    return std::nullopt;
}

upgradeTypeID cIniUtils::findUpgradeType(const std::string& upgradeName)
{
    for (const auto& [key, value] : upgradeNameMap) {
        if (caseInsCompare(upgradeName, key)) {
            return value;
        }
    }
    return upgradeTypeID::INVALID;
}

bool cIniUtils::caseInsCompare(const std::string& s1, const std::string& s2)
{
    if (s1.size() != s2.size()) return false;
    return std::equal(
        s1.begin(), s1.end(),
        s2.begin(),
        [](char a, char b) {
            return std::toupper(static_cast<unsigned char>(a)) == std::toupper(static_cast<unsigned char>(b));
        }
    );
}

std::string cIniUtils::getSceneFileToScene(const std::string& scenefile)
{
    // wsa / data
    for (const auto& [key, value] : sceneFileMap) {
        if (caseInsCompare(scenefile, key)) {
            return value;
        }
    }
    Logger::warn(COMP_INIT, "cIniUtils::getSceneFileToScene", "failed to map dune 2 scenefile [{}] to a d2tm scene file.", scenefile);
    return "unknown";
}

structureID cIniUtils::getStructureType(const std::string& structureName)
{
    for (const auto& [key, value] : structureMap) {
        if (caseInsCompare(structureName, key)){
            return value;
        }
    }
    Logger::warn(COMP_INIT, "cIniUtils::getStructureType", "could not find structure type for [{}]", structureName);
    return structureID::PALACE; // just in case some miracle happened, we need to go on and not crash everything.
}

// SCENxxxx.ini loader (for both DUNE II as for DUNE II - The Maker)
unitTypeID cIniUtils::getUnitTypeFromString(const std::string& chunk)
{
    for (const auto& [key, value] : unitNameMap) {
        if (caseInsCompare(chunk, key)) {
            return value;
        }
    }
    Logger::warn(COMP_INIT, "cIniUtils::getUnitTypeFromString", "could not determine what unit type '{}' is. Returning INVALID.", chunk);
    return unitTypeID::INVALID;
}

houseID cIniUtils::getHouseFromString(const std::string& chunk)
{
    for (const auto& [key, value] : houseMap) {
        if (caseInsCompare(chunk, key)) {
            return value;
        }
    }
    Logger::warn(COMP_INIT, "cIniUtils::getHouseFromString", "could not determine what house type '{}' is. Returning INVALID.", chunk);
    return houseID::INVALID;
}

/**
 * Returns a string, containing the relative path to the scenario file for
 * the given house and region id.
 * @param iHouse
 * @param iRegion
 * @return
 */
std::string cIniUtils::getScenarioFileName(houseID iHouse, int iRegion)
{
    char cHouse = ' ';
    auto it = houseLetterMap.find(iHouse);
    if (it != houseLetterMap.end()) {
        cHouse = it->second;
    }
    return std::format("campaign/maps/scen{}{:03}.ini", cHouse, iRegion);
}

// Reads out section[], does a string compare and returns type id
eScenarioIniSection cIniUtils::getSectionType(const std::string& section, eScenarioIniSection last)
{
    for (const auto& [key, value] : sectionTypeMap) {
        if (cIniUtils::caseInsCompare(section, key)) {
            if (key == "STRUCTURES") {
                Logger::error(COMP_INIT, "cIniUtils::getSectionType", "Structure Section found: {}", section);
            }
            return value;
        }
    }
    Logger::error(COMP_INIT, "cIniUtils::getSectionType", "no SECTION id found: {}", section);
    return last;
}

// return ID of structure
structureID cIniUtils::getStructureTypeFromString(const std::string& structureStr)
{
    for (const auto& [key, value] : structureNameMap) {
        if (cIniUtils::caseInsCompare(structureStr, key)) {
            return value;
        }
    }
    Logger::warn(COMP_INIT, "cIniUtils::getStructureTypeFromString", "could not find structure: {}", structureStr);
    return structureID::CONSTYARD;
}


// return ID of bullet
int cIniUtils::getBulletTypeFromString(const std::string& chunk)
{
    for (const auto& [key, value] : bulletNameMap) {
        if (cIniUtils::caseInsCompare(chunk, key)) {
            return value;
        }
    }
    Logger::warn(COMP_INIT, "cIniUtils::getBulletTypeFromString", "could not find bullet: {}", chunk);
    return -1;
}

