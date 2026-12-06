/**
 * @file TechTree.hpp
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

#include <string>
#include <vector>

#include "gameobjects/UpgradeTypeID.hpp"
#include "gameobjects/structures/StructureID.hpp"
#include "utils/cEnumArray.h"
#include "gameobjects/units/UnitTypeID.hpp"

enum class NodeCategory {
    STRUCTURE, // built by the construction yard
    UNIT,
    UPGRADE
};

// One item of the tech tree: a structure, a unit or an upgrade, and what a player needs before it is available.
struct TechNode {
    std::string id; // the section name in the ini file
    NodeCategory category = NodeCategory::STRUCTURE;
    structureID structureType = structureID::INVALID; // set when category is STRUCTURE
    unitTypeID unitType = unitTypeID::INVALID; // set when category is UNIT
    upgradeTypeID upgradeType = upgradeTypeID::INVALID; // set when category is UPGRADE
    structureID building = structureID::INVALID; // where it is built (for an upgrade: what is upgraded)
    std::vector<structureID> needs; // other structures the player must own
    std::vector<upgradeTypeID> requiredUpgrades; // upgrades that must be bought first
    int techLevel = 1; // tech level (mission) needed
};

// What a player has, as far as the tech tree cares: tech level, owned structures and bought upgrades.
class PlayerTechState {
public:
    PlayerTechState();

    void setTechLevel(int techLevel);
    [[nodiscard]] int getTechLevel() const;

    void onBuildingConstructed(structureID type);
    void onBuildingDestroyed(structureID type);
    [[nodiscard]] bool hasBuilding(structureID type) const;

    void onUpgradeCompleted(upgradeTypeID type);
    [[nodiscard]] bool hasUpgrade(upgradeTypeID type) const;

private:
    int m_techLevel = 1;
    EnumArray<int, structureID> m_buildingCount;
    EnumArray<bool, upgradeTypeID> m_upgradeCompleted;
};

// The rules of one house: which building makes which item, and what is needed to get it.
class TechTree {
public:
    void addNode(TechNode node);

    // Checks the nodes against each other (is an upgrade that a node requires defined?).
    // A node with a problem is removed and described in errors. Returns true when there were no problems.
    bool finalizeAndValidate(std::vector<std::string> &errors);

    [[nodiscard]] const std::vector<TechNode> &getNodes() const {
        return m_nodes;
    }

    // The node of an upgrade, nullptr when this house has no such upgrade.
    [[nodiscard]] const TechNode *findUpgrade(upgradeTypeID type) const;

    // The node of a unit type, nullptr when this house can not build it.
    [[nodiscard]] const TechNode *findUnit(unitTypeID unitType) const;

    [[nodiscard]] bool canProduce(const TechNode &node, const PlayerTechState &state) const;

    // The nodes the player can get right now from the given building, in the order of the ini file.
    [[nodiscard]] std::vector<const TechNode *> getAvailableOptionsForBuilding(structureID building, const PlayerTechState &state) const;

private:
    std::vector<TechNode> m_nodes;
};
