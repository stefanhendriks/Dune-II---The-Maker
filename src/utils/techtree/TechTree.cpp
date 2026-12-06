/**
 * @file TechTree.cpp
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

#include "utils/techtree/TechTree.hpp"

#include <algorithm>
#include <format>
#include <utility>

namespace {

bool isValid(structureID type)
{
    return std::to_underlying(type) < std::to_underlying(structureID::COUNT);
}

bool isValid(upgradeTypeID type)
{
    return std::to_underlying(type) < std::to_underlying(upgradeTypeID::COUNT);
}

} // namespace

PlayerTechState::PlayerTechState()
{
    m_buildingCount.fill(0);
    m_upgradeCompleted.fill(false);
}

void PlayerTechState::setTechLevel(int techLevel)
{
    m_techLevel = techLevel;
}

int PlayerTechState::getTechLevel() const
{
    return m_techLevel;
}

void PlayerTechState::onBuildingConstructed(structureID type)
{
    if (!isValid(type)) return;
    m_buildingCount[type]++;
}

void PlayerTechState::onBuildingDestroyed(structureID type)
{
    if (!isValid(type)) return;
    if (m_buildingCount[type] > 0) {
        m_buildingCount[type]--;
    }
}

bool PlayerTechState::hasBuilding(structureID type) const
{
    if (!isValid(type)) return false;
    return m_buildingCount[type] > 0;
}

void PlayerTechState::onUpgradeCompleted(upgradeTypeID type)
{
    if (!isValid(type)) return;
    m_upgradeCompleted[type] = true;
}

bool PlayerTechState::hasUpgrade(upgradeTypeID type) const
{
    if (!isValid(type)) return false;
    return m_upgradeCompleted[type];
}

void TechTree::addNode(TechNode node)
{
    m_nodes.push_back(std::move(node));
}

bool TechTree::finalizeAndValidate(std::vector<std::string> &errors)
{
    const auto isDefinedUpgrade = [this](upgradeTypeID type) {
        return std::ranges::any_of(m_nodes, [type](const TechNode &node) {
            return node.category == NodeCategory::UPGRADE && node.upgradeType == type;
        });
    };

    bool allOk = true;
    std::erase_if(m_nodes, [&](const TechNode &node) {
        for (const upgradeTypeID required : node.requiredUpgrades) {
            if (!isDefinedUpgrade(required)) {
                errors.push_back(std::format("[{}] requires upgrade {} which has no [UPGRADE_...] section", node.id, std::to_underlying(required)));
                allOk = false;
                return true;
            }
        }
        return false;
    });
    return allOk;
}

bool TechTree::canProduce(const TechNode &node, const PlayerTechState &state) const
{
    if (state.getTechLevel() < node.techLevel) return false;
    if (!state.hasBuilding(node.building)) return false;
    if (!std::ranges::all_of(node.needs, [&state](structureID need) { return state.hasBuilding(need); })) return false;
    return std::ranges::all_of(node.requiredUpgrades, [&state](upgradeTypeID upgrade) { return state.hasUpgrade(upgrade); });
}

std::vector<const TechNode *> TechTree::getAvailableOptionsForBuilding(structureID building, const PlayerTechState &state) const
{
    std::vector<const TechNode *> result;
    for (const TechNode &node : m_nodes) {
        if (node.building != building) continue;
        if (!canProduce(node, state)) continue;
        result.push_back(&node);
    }
    return result;
}

const TechNode *TechTree::findUpgrade(upgradeTypeID type) const
{
    for (const TechNode &node : m_nodes) {
        if (node.category == NodeCategory::UPGRADE && node.upgradeType == type) return &node;
    }
    return nullptr;
}

const TechNode *TechTree::findUnit(unitTypeID unitType) const
{
    for (const TechNode &node : m_nodes) {
        if (node.category == NodeCategory::UNIT && node.unitType == unitType) return &node;
    }
    return nullptr;
}
