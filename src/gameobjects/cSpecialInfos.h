/**
 * @file cSpecialInfos.h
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
#include <string>

#include <array>
#include <cstddef>
#include <stdexcept>

#include "include/enums/BuildEnums.h"
#include "include/enums/ListEnums.h"

// SPECIALS (super weapons) stuff
#define MAX_SPECIALTYPES       10    // maximum of specialInfo



/**
 * Upgrades are tied to structures (ie this is used to upgrade a structure type). After
 * the upgrade is completed, the result is always an increased upgrade count.
 *
 * Then, also, this struct provides which item and what kind of item will be made available.
 */
struct s_SpecialInfo {
    TextureID icon;            // icon id
    std::string description; // ie: "Upgrade to 4slab"
    int buildTime;     // how long it takes to 'build' (ie wait before ready)
    eBuildType providesType;
    int providesTypeId;   // slot of type it points to (typeId)
    int units;   // amount of units to spawn at once
    eDeployFromType deployFrom; // for Fremen, deploys unit to random cell
    eDeployTargetType deployTargetType; // for ie DeathHand, how 'accurate' the deploy target will become
    /**
     * how accurate (for deployTargetType == INACCURATE), ie the amount of cells it can be off.
     * A 0 means 100% accurate (ie nothing to fudge), 1 means 1 cell off, etc.
     */
    int deployTargetPrecision;
    int spawnBorderDistance; // for AT_RANDOM_CELL: minimum distance in cells from the map border for the first spawn cell
    int spawnScatter; // for AT_RANDOM_CELL: each next unit spawns 1 up to this many cells away from the previous one
    unsigned char house; // which house(s) have access to this?
    bool autoBuild; // if true, then this item is built automatically
    structureID deployAtStructure; // if deployFrom == STRUCTURE, then this is the structure type to deploy at
    eListType listType;
    int subListId;
};



class cSpecialInfos {
public:
    cSpecialInfos()
    {}

    // accès
    s_SpecialInfo &operator[](std::size_t i) {
        if (i >= MAX_SPECIALTYPES) throw std::out_of_range("SpecialInfo index");
        return m_data[i];
    }

    const s_SpecialInfo &operator[](std::size_t i) const {
        if (i >= MAX_SPECIALTYPES) throw std::out_of_range("SpecialInfo index");
        return m_data[i];
    }

    // getter explicite
    s_SpecialInfo &get(std::size_t i) { return (*this)[i]; }
    const s_SpecialInfo &get(std::size_t i) const { return (*this)[i]; }

    // taille
    static constexpr std::size_t size() noexcept { return MAX_SPECIALTYPES; }

    // recherche/existence
    bool valid(std::size_t i) const noexcept { return i < MAX_SPECIALTYPES; }


    // itérateurs
    auto begin() noexcept { return m_data.begin(); }
    auto end() noexcept { return m_data.end(); }
    auto begin() const noexcept { return m_data.begin(); }
    auto end() const noexcept { return m_data.end(); }

private:
    std::array<s_SpecialInfo, MAX_SPECIALTYPES> m_data;
};
