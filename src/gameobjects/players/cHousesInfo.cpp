/**
 * @file cHousesInfo.cpp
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

#include "cHousesInfo.h"
#include "gameobjects/players/HouseID.hpp"
#include "include/definitions.h"
#include "utils/cIniUtils.h"
#include "utils/Log.h"
#include "utils/cIniFile.h"
#include "gameobjects/players/cPlayerDifficultySettings.h"

namespace {
    using U = unitTypeID;
    struct HouseEntry {
        houseID house;
        const char* section;
        unitTypeID scout;
        unitTypeID infantry;
        unitTypeID soldier;
        unitTypeID special;

        void setDefaultUnits(s_HouseInfo& info) const {
            info.scoutUnit = scout;
            info.infantryUnit = infantry;
            info.soldierUnit = soldier;
            info.specialUnit = special;
        }
    };

    constexpr HouseEntry kHouses[] = {
        {houseID::GENERALHOUSE, "GENERAL", U::TRIKE, U::INFANTRY, U::SOLDIER, U::TRIKE},
        {houseID::HARKONNEN, "HARKONNEN", U::QUAD, U::HARKONNEN_TROOPERS, U::HARKONNEN_TROOPER, U::DEVASTATOR},
        {houseID::ATREIDES, "ATREIDES", U::TRIKE, U::INFANTRY, U::SOLDIER, U::SONICTANK},
        {houseID::ORDOS, "ORDOS", U::RAIDER, U::INFANTRY, U::SOLDIER, U::DEVIATOR},
        {houseID::SARDAUKAR, "SARDAUKAR", U::QUAD, U::TROOPERS, U::TROOPER, U::DEVASTATOR},
        {houseID::FREMEN, "FREMEN", U::TRIKE, U::FREMENTROOPERS, U::FREMENTROOPER, U::TRIKE},
        {houseID::MERCENARY, "MERCENARY", U::TRIKE, U::INFANTRY, U::SOLDIER, U::TRIKE},
        {houseID::CORRINO, "CORRINO", U::TRIKE, U::INFANTRY, U::SOLDIER, U::TRIKE},
    };
}

cHousesInfo::cHousesInfo()
{
    for (const auto& entry : kHouses) {
        auto& info = m_houseInfo[entry.house];
        entry.setDefaultUnits(info);
        info.difficulty = *cPlayerDifficultySettings::createFromHouse(entry.house);
    }

    m_houseInfo[houseID::GENERALHOUSE].minimap_color = Color(128,128,128);
    m_houseInfo[houseID::GENERALHOUSE].colors = {{{194, 194, 218}, {157, 157, 186}, {125, 125, 153},
                                    {93, 93, 121}, { 64, 64, 89}, { 40, 40, 60}, { 20, 20, 40}}};

    // Harkonnen
    m_houseInfo[houseID::HARKONNEN].minimap_color = Color(255,0,0);
    m_houseInfo[houseID::HARKONNEN].colors = {{{214, 0, 0}, {182, 0, 0}, {153, 0, 0},
                                    {125, 0, 0}, { 89, 0, 0}, { 60, 0, 0}, { 32, 0, 0}}};

    // Atreides
    m_houseInfo[houseID::ATREIDES].minimap_color = Color(0,0,255);
    m_houseInfo[houseID::ATREIDES].colors = {{{80, 121, 214}, {52, 85, 182}, {40, 60, 153},
                                    {24, 32, 125}, { 8, 12, 89}, { 4, 4, 60}, { 0, 0, 32}}};

    // Ordos
    m_houseInfo[houseID::ORDOS].minimap_color = Color(0,255,0);
    m_houseInfo[houseID::ORDOS].colors = {{{76, 214, 76}, {56, 182, 56}, {36, 153, 36},
                                    {24, 125, 24}, {12, 89, 12}, { 4, 60, 4}, { 0, 32, 0}}};

    // Mercenary
    m_houseInfo[houseID::MERCENARY].minimap_color = Color(214, 121, 16);
    m_houseInfo[houseID::MERCENARY].colors = {{{214, 121, 16}, {182, 97, 8}, {153, 76, 4},
                                    {121, 60, 4}, {93, 40, 0}, { 60, 24, 0}, { 32, 12, 0}}};

    // Sardaukar
    m_houseInfo[houseID::SARDAUKAR].minimap_color = Color(255,0,255);
    m_houseInfo[houseID::SARDAUKAR].colors = {{{242, 105, 242}, {206, 72, 206}, {170, 48, 170},
                                    {137, 24, 137}, {101, 12, 101}, { 64, 0, 64}, { 32, 0, 32}}};

    // Fremen
    m_houseInfo[houseID::FREMEN].minimap_color = Color(194,125,60);
    m_houseInfo[houseID::FREMEN].colors = {{{214, 149, 0}, {182, 125, 0}, {153, 105, 0},
                                 {125, 80, 0}, {89, 56, 0}, { 60, 36, 0}, { 32, 16, 0}}};

    // CORRINO
    m_houseInfo[houseID::CORRINO].minimap_color = Color(192,192,192);
    m_houseInfo[houseID::CORRINO].colors = {{{226, 182, 149}, {202, 161, 133}, {178, 141, 117},
                                    {153, 121, 101}, {129, 101, 85}, { 105, 80, 68}, { 80, 60, 52}}};    
}


void cHousesInfo::installHouses(std::shared_ptr<cIniFile> gameCfg)
{
    for (const auto& entry : kHouses) {
        const auto sectionName = entry.section;
        auto& info = m_houseInfo[entry.house];
        entry.setDefaultUnits(info);
        if (!gameCfg->hasSection(sectionName)) continue;
        const cSection& section = gameCfg->getSection(sectionName);
        auto readUnit = [&section](const char* key, unitTypeID fallback) {
            return cIniUtils::findUnitType(section.getStringValue(key, "")).value_or(fallback);
        };
        info.scoutUnit = readUnit("ScoutUnit", info.scoutUnit);
        info.infantryUnit = readUnit("InfantryUnit", info.infantryUnit);
        info.soldierUnit = readUnit("SoldierUnit", info.soldierUnit);
        info.specialUnit = readUnit("SpecialUnit", info.specialUnit);

        const cPlayerDifficultySettings& defaults = info.difficulty;
        info.difficulty = cPlayerDifficultySettings(
            static_cast<float>(section.getDouble("MoveSpeedFactor", defaults.getMoveSpeedFactor())),
            static_cast<float>(section.getDouble("BuildSpeedFactor", defaults.getBuildSpeedFactor())),
            static_cast<float>(section.getDouble("HarvestSpeedFactor", defaults.getHarvestSpeedFactor())),
            static_cast<float>(section.getDouble("DumpSpeedFactor", defaults.getDumpSpeedFactor())),
            static_cast<float>(section.getDouble("InflictDamageFactor", defaults.getInflictDamageFactor())));
        if (section.hasValue("MINIMAPCOLOR")) {
            info.minimap_color = cIniUtils::colorFromString(section.getStringValue("MINIMAPCOLOR"));
        }
        if (section.hasValue("TEAMCOLOR_0")) {
            for (size_t i = 0; i < info.colors.size(); i++) {
                std::string key = "TEAMCOLOR_" + std::to_string(i);
                if (section.hasValue(key)) {
                    info.colors[i] = cIniUtils::houseColorFromString(section.getStringValue(key));
                } else {
                    Logger::warn(COMP_GAMERULES, "cHousesInfo::installHouses", "Missing {} in section [{}], using default", key, sectionName);
                }
            }
        }
    }
}

