/**
 * @file cHousesInfo.h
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

#include <memory>
class cIniFile;
#include <SDL3/SDL.h>
#include "utils/Color.hpp"
#include "gameobjects/players/HouseID.hpp"
#include "gameobjects/units/UnitTypeID.hpp"
#include "utils/HouseColors.h"
#include "gameobjects/players/cPlayerDifficultySettings.h"
#include "utils/cEnumArray.h"

// House properties
struct s_HouseInfo {
    Color minimap_color;      // rgb value on minimap
    HouseColors colors;         // 7 RGB entries used to recolor sprites
    cPlayerDifficultySettings difficulty; // speed and damage factors of the house
    unitTypeID scoutUnit = unitTypeID::TRIKE;
    unitTypeID infantryUnit = unitTypeID::INFANTRY;
    unitTypeID soldierUnit = unitTypeID::SOLDIER;
    unitTypeID specialUnit = unitTypeID::TRIKE;
};

class cHousesInfo {
public:
    cHousesInfo();

    ~cHousesInfo() = default;

    const HouseColors& getColors(houseID house) const {
        return m_houseInfo[house].colors;
    }

    Color getMinimapColor(houseID house) const {
        return m_houseInfo[house].minimap_color;
    }

    const cPlayerDifficultySettings& getDifficulty(houseID house) const {
        return m_houseInfo[house].difficulty;
    }

    unitTypeID getScoutingUnitType(houseID house) const {
        return unitInfo(house).scoutUnit;
    }

    unitTypeID getInfantryType(houseID house) const {
        return unitInfo(house).infantryUnit;
    }

    unitTypeID getSoldierType(houseID house) const {
        return unitInfo(house).soldierUnit;
    }

    unitTypeID getSpecialUnitType(houseID house) const {
        return unitInfo(house).specialUnit;
    }

    void installHouses(std::shared_ptr<cIniFile> gameCfg);

private:
    const s_HouseInfo& unitInfo(houseID house) const {
        if (house < houseID::COUNT) return m_houseInfo[house];
        static const s_HouseInfo defaults{};
        return defaults;
    }

    EnumArray<s_HouseInfo, houseID> m_houseInfo;
};

