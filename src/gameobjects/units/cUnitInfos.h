/**
 * @file cUnitInfos.h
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
#include "utils/cEnumArray.h"
#include "gameobjects/units/UnitTypeID.hpp"
#include "gameobjects/structures/StructureID.hpp"
#include <array>
#include "utils/AudioID.hpp"
#include <cstddef>
#include <stdexcept>
#include <string>

#include "include/enums/ListEnums.h"

#include <SDL3/SDL.h>
class Texture;

// UNITS stuff
// Unit properties
// the s_UnitInfo struct is holding all properties for a specific unit type.
// note: The unit properties are actually set in common.cpp
// note: Some values are now read via INI.CPP (GAME.INI reader).


struct s_UnitInfo {
    SDL_Surface  *bmp;         // each unit has a reference to his 8 bit bitmap.
    SDL_Surface  *top;         // top of unit
    Texture *shadow;      // shadow of unit (24 bit)
    int    shadowOffsetX; // shadow draw offset in pixels (unzoomed), ie for flying units
    int    shadowOffsetY;

    int    fixHp = 3;     // hit points a repair facility restores per step, for 1 credit
    int    bmp_width;     // width of each unit frame (in pixels).
    int    bmp_height;    // Height of the unit, for each animating frame.
    int    bmp_frames;
    int    bmp_startpixel; // The X axis starting pixel (i.e. for the harvester)

    int    hp;             // Amount of hitpoints at maximum
    int    speed;          // speed (0 being super fast, the higher the number, the slower).
    int    turnspeed;
    int    attack_frequency;  // timer for attacking
    int    next_attack_frequency;  // in case a second shot is fired, this is the delay used. (-1 by default, if
    // not specified, this will be 1/4th of attack_frequency)

    int    buildTime;        // how long it takes for building this thing
    int    bulletType;        // type of bullet to fire normally
    int    bulletTypeSecondary;   // type of bullet when enemy is within a close range
    int    muzzleFlash = -1;      // particle spawned when firing, -1 for none
    bool   mirrorMuzzleFlash = false; // mirrors the muzzle flash every other shot
    int    fireSecondaryWithinRange; // if specified, the secondary bullet type is fired when enemy is within this range
    int    max_bullets;       // Maximum of 'bullets' it can fire at a time
    int    sight;             // Sight of a unit (in radius)
    int    range;             // Range of a unit (in radius)
    TextureID icon;              // icon id (taken from gfxInter data file)
    int    cost;              // cost/price

    bool airborn;             // does this unit fly?
    bool infantry;            // legged unit? (infantry)
    bool houseColors;         // recoloured per player? false = looks the same for everybody
    bool free_roam;           // (airborn only) - does it free roam?
    bool fireTwice;           // can shoot 2 times?
    float fireTwiceHpThresholdFactor; // this threshold has to be met in order to have unit fire twice. Usually same as smokeHpFactor
    bool squish;              // can this unit squish infantry?
    bool canBeSquished;       // can this unit be squished (is this a squishable unit)
    int dieWhenLowerThanHP;   // A unit that 'dies'(disappears) when health < this value. By default this is 1;
    int appetite;     // Amount of units this can eat, before 'dying'
    audioID deathSound;   // pack index of the sound played when this unit dies (-1 = none)
    audioID eatSound;     // pack index of the sound played when this unit eats a unit (-1 = none)

    std::string name;         // name of unit
    structureID structureTypeItLeavesFrom; // the type of structure this unit will 'leave' from when it is built. (ie Quad from Light Factory, etc)
    bool queuable;        // can this item be queued in the buildList? (default = true for units)

    // UNIT : HARVESTER specific types
    int credit_capacity;      // max credits capacity
    int harvesting_speed;     // speed rate for harvesting (time)
    int harvesting_amount;    // value rate for harvesting (amount)

    // house specific rates

    // list related
    eListType listType;               // ie LIST_FOOT_UNITS or LIST_UNITS
    int subListId;            // ie SUBLIST_LIGHTFCTRY

    // attack related
    bool canAttackAirUnits;   // ie for rocket typed units
    bool canAttackUnits;   // a unit used for attacking other units? (ie, mvc or harvester is no)
    bool canDamageStructures; // can this unit's weapon harm structures? (the Deviator cannot)
    bool canEnterAndDamageStructure;  // can this unit enter a structure and damage it? (and eventually capture?)
    bool attackIsEnterStructure;      // unit attacks by entering a structure (eg saboteur)
    float damageOnEnterStructure;     // the damage inflicted to a structure when entered

    bool renderSmokeOnUnitWhenThresholdMet; // if yes, spawn smoke particle (and attach to unit) when hp factor met
    float smokeHpFactor; // 0.5 = 50% health, etc. When health is getting lower than this and unit is damaged, spawn smoke particle,
    bool canGuard; // if true, the unit has guarding behavior (will try to attack nearby enemy units)

    bool configured = false;
};





class cUnitInfos {
public:
    s_UnitInfo &operator[](unitTypeID type) {
        return m_data[type];
    }

    const s_UnitInfo &operator[](unitTypeID type) const {
        return m_data[type];
    }

    s_UnitInfo &get(unitTypeID type) { return m_data[type]; }
    const s_UnitInfo &get(unitTypeID type) const { return m_data[type]; }

    static constexpr std::size_t size() noexcept { return static_cast<std::size_t>(unitTypeID::COUNT); }

    auto begin() noexcept { return m_data.begin(); }
    auto end() noexcept { return m_data.end(); }
    auto begin() const noexcept { return m_data.begin(); }
    auto end() const noexcept { return m_data.end(); }

private:
    EnumArray<s_UnitInfo, unitTypeID> m_data;
};
