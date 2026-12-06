/**
 * @file UpgradeInfosLoader.cpp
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

#include "context/UpgradeInfosLoader.hpp"

#include <array>
#include <utility>

#include "definitions.h"
#include "gameobjects/structures/StructureID.hpp"
#include "gameobjects/cUpgradeInfo.h"
#include "sidebar/cSideBar.h"
#include "utils/Log.h"
#include "utils/cIniFile.h"
#include "utils/cIniUtils.h"

namespace {

struct NamedId {
    const char* name;
    int id;
};

constexpr std::array<NamedId, 6> kSubLists = {{
    {"CONSTYARD", SUBLIST_CONSTYARD},
    {"LIGHTFCTRY", SUBLIST_LIGHTFCTRY},
    {"HEAVYFCTRY", SUBLIST_HEAVYFCTRY},
    {"HIGHTECH", SUBLIST_HIGHTECH},
    {"INFANTRY", SUBLIST_INFANTRY},
    {"TROOPERS", SUBLIST_TROOPERS},
}};

int subListFromName(const std::string& name)
{
    for (const auto& subList : kSubLists) {
        if (cIniUtils::caseInsCompare(name, subList.name)) return subList.id;
    }
    Logger::error(COMP_GAMERULES, "UpgradeInfosLoader::load", "Unknown SubList [{}]", name);
    return -1;
}

eListType listFromName(const std::string& name)
{
    if (cIniUtils::caseInsCompare(name, "CONSTYARD")) return eListType::LIST_CONSTYARD;
    if (cIniUtils::caseInsCompare(name, "FOOT_UNITS")) return eListType::LIST_FOOT_UNITS;
    if (cIniUtils::caseInsCompare(name, "UNITS")) return eListType::LIST_UNITS;
    Logger::error(COMP_GAMERULES, "UpgradeInfosLoader::load", "Unknown List [{}]", name);
    return eListType::LIST_NONE;
}

// A structure name as used in structures.ini, structureID::INVALID when unknown (getStructureType falls back to the Palace)
structureID structureFromName(const std::string& name)
{
    const structureID id = cIniUtils::getStructureType(name);
    if (id == structureID::PALACE && !cIniUtils::caseInsCompare(name, "PALACE")) {
        Logger::error(COMP_GAMERULES, "UpgradeInfosLoader::load", "Unknown structure [{}]", name);
        return structureID::INVALID;
    }
    return id;
}


} // namespace

UpgradeInfosLoader::UpgradeInfosLoader(IconLookup iconLookup, StructureCostLookup structureCost, CostLookup unitCost, bool cheatMode)
    : m_iconLookup(std::move(iconLookup)), m_structureCost(std::move(structureCost)), m_unitCost(std::move(unitCost)), m_cheatMode(cheatMode)
{
}

bool UpgradeInfosLoader::load(const std::string& filename, cUpgradeInfos& upgradeInfos) const
{
    for (int i = 0; i < std::to_underlying(upgradeTypeID::COUNT); i++) {
        s_UpgradeInfo& info = upgradeInfos[toUpgradeTypeID(i)];
        info.enabled = false;
        info.icon = m_iconLookup("ICON_STR_PALACE");
        info.cost = 100;
        info.atUpgradeLevel = -1;
        info.dependsOnStructureLevel = true;
        info.providesTypeId = -1;
        info.providesType = STRUCTURE;
        info.providesTypeList = eListType::LIST_NONE;
        info.providesTypeSubList = -1;
        info.buildTime = 5;
        info.description = "Upgrade";
    }

    Logger::info(COMP_GAMERULES, "UpgradeInfosLoader::load", "Opening upgrade rules from : {}", filename);
    cIniFile file;
    if (!file.load(filename)) {
        Logger::error(COMP_GAMERULES, "UpgradeInfosLoader::load", "Could not open file [{}], no upgrades are available", filename);
        return false;
    }

    for (const auto& sectionName : file.getSectionNames()) {
        const upgradeTypeID id = cIniUtils::findUpgradeType(sectionName);
        if (id == upgradeTypeID::INVALID) {
            Logger::error(COMP_GAMERULES, "UpgradeInfosLoader::load", "[{}] Unknown upgrade section [{}], skipping it (expected e.g. [HEAVYFCTRY_MVC])", filename, sectionName);
            continue;
        }

        const cSection section = file.getSection(sectionName);
        s_UpgradeInfo& info = upgradeInfos[id];
        info.enabled = section.getBoolean("Enabled", true);
        info.description = section.getStringValue("Description", info.description);
        if (section.hasValue("Icon")) info.icon = m_iconLookup(section.getStringValue("Icon"));
        info.atUpgradeLevel = section.getInt("AtUpgradeLevel", info.atUpgradeLevel);
        info.dependsOnStructureLevel = section.getBoolean("DependsOnStructureLevel", info.dependsOnStructureLevel);

        // either a fixed Cost, or a percentage of the cost of a structure or unit
        info.cost = section.getInt("Cost", info.cost);
        const int percentage = section.getInt("CostPercentage", 50);
        if (section.hasValue("CostOfStructure")) {
            const structureID structure = structureFromName(section.getStringValue("CostOfStructure"));
            if (structure != structureID::INVALID) {
                info.cost = m_structureCost(structure) * percentage / 100;
            }
        } else if (section.hasValue("CostOfUnit")) {
            const int unit = cIniUtils::getUnitTypeFromString(section.getStringValue("CostOfUnit"));
            if (unit >= 0) {
                info.cost = m_unitCost(unit) * percentage / 100;
            } else {
                Logger::error(COMP_GAMERULES, "UpgradeInfosLoader::load", "[{}] Unknown unit in CostOfUnit, keeping cost {}", sectionName, info.cost);
            }
        }

        if (section.hasValue("ProvidesType")) {
            info.providesType = cIniUtils::caseInsCompare(section.getStringValue("ProvidesType"), "UNIT") ? eBuildType::UNIT : eBuildType::STRUCTURE;
        }
        if (section.hasValue("Provides")) {
            const std::string provides = section.getStringValue("Provides");
            if (info.providesType == eBuildType::UNIT) {
                info.providesTypeId = cIniUtils::getUnitTypeFromString(provides);
            } else {
                // providesTypeId is shared with units: an unknown structure name stays -1, as before
                const structureID provided = structureFromName(provides);
                info.providesTypeId = provided == structureID::INVALID ? -1 : std::to_underlying(provided);
            }
        }
        if (section.hasValue("List")) info.providesTypeList = listFromName(section.getStringValue("List"));
        if (section.hasValue("SubList")) info.providesTypeSubList = subListFromName(section.getStringValue("SubList"));

        info.buildTime = section.getInt("BuildTime", info.buildTime);
        if (m_cheatMode) info.buildTime = section.getInt("BuildTimeCheatMode", info.buildTime);
    }
    Logger::info(COMP_GAMERULES, "UpgradeInfosLoader::load", "[{}] Done", filename);
    return true;
}
