/**
 * @file cStructureInfo.h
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
#include <array>
#include <cstddef>
#include <stdexcept>
#include <string>

#include <SDL3/SDL.h>
class Texture;
#include <vector>

// STRUCTURES stuff: MAX_STRUCTURETYPES lives in definitions.h
#include "include/definitions.h"
#include "gameobjects/structures/StructureID.hpp"
#include "utils/cEnumArray.h"
#include "gameobjects/units/UnitTypeID.hpp"


struct s_FlagInfo {
    bool big = true; // big flag or not?
    int relX = 0;
    int relY = 0; // relative X, Y position compared to top-left of structure
};


// Structure types
struct s_StructureInfo {
    // Structures
    SDL_Surface *bmp;         // a pointer to the 8 bit bitmap
    Texture *shadow;	   // a pointer to the shadow bitmap
    SDL_Surface *flash;	   // a pointer to the flash bitmap (used to overlay when unit exits building for light/heavy fctry)

    std::vector<s_FlagInfo> flags;

    int bmp_width;       // width structure (in pixels)
    int bmp_height;      // height structure (in pixels)

    int list;            // list this structure has!

    int hp;              // max hp
    int fixhp;	   	   // how much you get for fixing (reparing) this thing

    int bullets;         // type of bullet

    int buildTime;      // how long it takes for building this structure

    int power_drain;       // the power that this building drains...
    int power_give;        // the power that this building gives...

    int sight;
    int range;

    int fadecol;         // Fading color (if needed), -1 is none, > -1 means starting color
    int fademax;         // Max fading color (assuming fadecol < fademax)

    TextureID icon;            // icon id

    int cost;            // price

    std::string name;    // name

    bool queuable;        // can this item be queued in the buildList? (default = false)

    bool configured;     // is this structure configured? (poor man solution)

    // Slab related
    bool hasConcrete;   // if true, then structure gets pavement (for AI) or needs pavement (impacts health), and can decay

    bool needPowerToWork; // if true, the structure is shown as low on power when its owner lacks power
    int lowPowerIconX;    // where the low power icon is drawn, relative to the structure top left (pixels)
    int lowPowerIconY;

    // Turret specific:
    bool canAttackAirUnits;
    bool canAttackGroundUnits;
    int fireRate;         // delay before firing
    int muzzleFlash = -1; // particle spawned when firing, -1 for none

    // amount of units to spawn when structure is destroyed
    int uponDestructionSpawnUnitAmountMin;
    int uponDestructionSpawnUnitAmountMax;
    unitTypeID uponDestructionSpawnUnitType;
};





class cStructureInfos {
public:
    cStructureInfos()
    {}

    // accès
    s_StructureInfo &operator[](structureID id) {
        if (!valid(id)) throw std::out_of_range("UpgradeInfo index");
        return m_data[id];
    }

    const s_StructureInfo &operator[](structureID id) const {
        if (!valid(id)) throw std::out_of_range("UpgradeInfo index");
        return m_data[id];
    }

    // getter explicite
    s_StructureInfo &get(structureID id) { return (*this)[id]; }
    const s_StructureInfo &get(structureID id) const { return (*this)[id]; }

    // taille
    static constexpr std::size_t size() noexcept { return MAX_STRUCTURETYPES; }

    // recherche/existence
    bool valid(structureID id) const noexcept { return id < structureID::COUNT; }


    // itérateurs
    auto begin() noexcept { return m_data.begin(); }
    auto end() noexcept { return m_data.end(); }
    auto begin() const noexcept { return m_data.begin(); }
    auto end() const noexcept { return m_data.end(); }

private:
    EnumArray<s_StructureInfo, structureID> m_data;
};
