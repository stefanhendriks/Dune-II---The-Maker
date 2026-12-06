/**
 * @file TechTreeLoader.cpp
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

#include "utils/techtree/TechTreeLoader.hpp"

#include <format>

#include "utils/techtree/TechTree.hpp"
#include "utils/Log.h"
#include "utils/cIniFile.h"
#include "utils/cIniUtils.h"

namespace {

constexpr std::string_view UPGRADE_PREFIX = "UPGRADE_";

std::string trim(const std::string &text)
{
    const std::string whitespace = " \t";
    const auto first = text.find_first_not_of(whitespace);
    if (first == std::string::npos) return "";
    return text.substr(first, text.find_last_not_of(whitespace) - first + 1);
}

// "IX, RADAR" becomes {"IX", "RADAR"}
std::vector<std::string> splitList(const std::string &text)
{
    std::vector<std::string> result;
    std::string rest = text;
    while (!rest.empty()) {
        const auto comma = rest.find(',');
        const std::string token = trim(rest.substr(0, comma));
        rest = comma == std::string::npos ? "" : rest.substr(comma + 1);
        if (!token.empty()) {
            result.push_back(token);
        }
    }
    return result;
}

bool startsWithUpgradePrefix(const std::string &name)
{
    return name.size() > UPGRADE_PREFIX.size() &&
           cIniUtils::caseInsCompare(name.substr(0, UPGRADE_PREFIX.size()), std::string(UPGRADE_PREFIX));
}

// Fills the node from the section. Returns false (and adds to errors) when the section can not be used.
bool readNode(const std::string &name, const cSection &section, TechNode &node, std::vector<std::string> &errors)
{
    node.id = name;

    if (startsWithUpgradePrefix(name)) {
        node.category = NodeCategory::UPGRADE;
        node.upgradeType = cIniUtils::findUpgradeType(name.substr(UPGRADE_PREFIX.size()));
        if (node.upgradeType == upgradeTypeID::INVALID) {
            errors.push_back(std::format("[{}] is not a known upgrade", name));
            return false;
        }
    } else if (const auto structure = cIniUtils::findStructureType(name)) {
        node.category = NodeCategory::STRUCTURE;
        node.structureType = *structure;
    } else if (const auto unit = cIniUtils::findUnitType(name)) {
        node.category = NodeCategory::UNIT;
        node.unitType = *unit;
    } else {
        errors.push_back(std::format("[{}] is not a known structure, unit or upgrade", name));
        return false;
    }

    if (!section.hasValue("Building")) {
        errors.push_back(std::format("[{}] has no Building", name));
        return false;
    }
    const auto building = cIniUtils::findStructureType(section.getStringValue("Building"));
    if (!building) {
        errors.push_back(std::format("[{}] Building [{}] is not a known structure", name, section.getStringValue("Building")));
        return false;
    }
    node.building = *building;

    for (const std::string &need : splitList(section.getStringValue("Needs", ""))) {
        const auto needed = cIniUtils::findStructureType(need);
        if (!needed) {
            errors.push_back(std::format("[{}] Needs [{}] is not a known structure", name, need));
            return false;
        }
        node.needs.push_back(*needed);
    }

    for (const std::string &upgradeName : splitList(section.getStringValue("Upgrade", ""))) {
        const upgradeTypeID upgrade = cIniUtils::findUpgradeType(upgradeName);
        if (upgrade == upgradeTypeID::INVALID) {
            errors.push_back(std::format("[{}] Upgrade [{}] is not a known upgrade", name, upgradeName));
            return false;
        }
        node.requiredUpgrades.push_back(upgrade);
    }

    node.techLevel = section.getInt("TechLevel", 1);
    return true;
}

} // namespace

bool TechTreeLoader::load(const std::string &filename, TechTree &tree, std::vector<std::string> &errors) const
{
    const cIniFile iniFile(filename);
    if (!iniFile.isLoadSuccess()) {
        errors.push_back(std::format("could not open [{}]", filename));
        return false;
    }

    const std::size_t errorsBefore = errors.size();
    for (const std::string &name : iniFile.getSectionNames()) {
        TechNode node;
        if (readNode(name, iniFile.getSection(name), node, errors)) {
            tree.addNode(std::move(node));
        }
    }
    tree.finalizeAndValidate(errors);

    for (std::size_t i = errorsBefore; i < errors.size(); i++) {
        Logger::error(COMP_GAMERULES, "TechTreeLoader::load", "{}: {}", filename, errors[i]);
    }
    return errors.size() == errorsBefore;
}
