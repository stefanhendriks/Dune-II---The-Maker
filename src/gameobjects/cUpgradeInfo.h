/**
 * @file cUpgradeInfo.h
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

#include "utils/GraphicsID.hpp"
#include "gameobjects/structures/StructureID.hpp"
#include "gameobjects/UpgradeTypeID.hpp"
#include "utils/cEnumArray.h"
#include <string>

#include <array>
#include <cstddef>
#include <stdexcept>

#include "include/enums/BuildEnums.h"
#include "include/enums/ListEnums.h"

/**
 * Upgrades are tied to structures (ie this is used to upgrade a structure type). After
 * the upgrade is completed, the result is always an increased upgrade count.
 *
 * Then, also, this struct provides which item and what kind of item will be made available.
 */
struct s_UpgradeInfo {
    bool enabled;        // set to true to use this upgrade logic
    TextureID icon;            // icon id
    int cost;            // price
    std::string description; // ie: "Upgrade to 4slab"
    int buildTime;     // how long it takes to upgrade/build
    unsigned char house; // 8-bit-flag for which house this upgrade applies.
    int techLevel;      // the minimum techlevel required for this upgrade
    int atUpgradeLevel; // linear upgradeLevel per structure type, this is the nr where this upgrade is offered. (0 = start)
    bool dependsOnStructureLevel = true; // when true, uses the shared linear structureUpgradeLevel chain; when false, tracked individually per upgrade
    structureID structureType;  // if not invalid then increase upgradeLevel for structureType (this is the structureType being 'upgraded')
    structureID needsStructureType; // the upgrade is only available when this structure is available, this is additional to the structureType property
    // above, so if you require CONSTYARD *and* RADAR you set structureType=constYard and needsStructure=radar, keep invalid
    // if you don't require any additional structure
    eBuildType providesType;    // UNIT or STRUCTURE, etc
    int providesTypeId;   // upgrade results into getting this typeId (type depends on 'providesType') (points to s_Unit/s_Structure)
    eListType providesTypeList; // into which list will this type be made available?
    int providesTypeSubList; // and sublist
};




class cUpgradeInfos {
public:
    cUpgradeInfos()
    {}

    // accès
    s_UpgradeInfo &operator[](upgradeTypeID id) {
        if (!valid(id)) throw std::out_of_range("UpgradeInfo index");
        return m_data[id];
    }

    const s_UpgradeInfo &operator[](upgradeTypeID id) const {
        if (!valid(id)) throw std::out_of_range("UpgradeInfo index");
        return m_data[id];
    }

    // getter explicite
    s_UpgradeInfo &get(upgradeTypeID id) { return (*this)[id]; }
    const s_UpgradeInfo &get(upgradeTypeID id) const { return (*this)[id]; }

    // taille
    static constexpr std::size_t size() noexcept { return static_cast<std::size_t>(upgradeTypeID::COUNT); }

    // recherche/existence
    bool valid(upgradeTypeID id) const noexcept { return id < upgradeTypeID::COUNT; }


    // itérateurs
    auto begin() noexcept { return m_data.begin(); }
    auto end() noexcept { return m_data.end(); }
    auto begin() const noexcept { return m_data.begin(); }
    auto end() const noexcept { return m_data.end(); }

private:
    EnumArray<s_UpgradeInfo, upgradeTypeID> m_data;
};
