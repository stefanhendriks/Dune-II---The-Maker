/**
 * @file cPlayerDifficultySettings.cpp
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

#include "cPlayerDifficultySettings.h"
#include "gameobjects/players/HouseID.hpp"
#include "context/cInfoContext.h"
#include "definitions.h"
#include "gameobjects/units/cUnitInfos.h"

#include <algorithm>
#include <cmath>

cPlayerDifficultySettings::cPlayerDifficultySettings() :
    m_moveSpeedFactor(1.0f),
    m_buildSpeedFactor(1.0f),
    m_harvestSpeedFactor(1.0f),
    m_dumpSpeedFactor(1.0f),
    m_inflictDamageFactor(1.0f)
{
    // generic constructor, with no influence
}
cPlayerDifficultySettings::cPlayerDifficultySettings(float moveSpeedFactor, float buildSpeedFactor,
        float harvestSpeedFactor, float dumpSpeedFactor,
        float inflictDamageFactor) :
    m_moveSpeedFactor(moveSpeedFactor),
    m_buildSpeedFactor(buildSpeedFactor),
    m_harvestSpeedFactor(harvestSpeedFactor),
    m_dumpSpeedFactor(dumpSpeedFactor),
    m_inflictDamageFactor(inflictDamageFactor)
{
    // nothing to do here
}

cPlayerDifficultySettings::~cPlayerDifficultySettings()
{

}

float cPlayerDifficultySettings::getMoveSpeed(unitTypeID iUnitType, int slowDown)
{
    return m_info->getUnitInfo(iUnitType).speed + slowDown * m_moveSpeedFactor;
}

float cPlayerDifficultySettings::getBuildSpeed(int iSpeed)
{
    return std::floor(iSpeed * m_buildSpeedFactor);
}

float cPlayerDifficultySettings::getHarvestSpeed(int iSpeed)
{
    return std::floor(iSpeed * m_harvestSpeedFactor);
}

float cPlayerDifficultySettings::getDumpSpeed(int iSpeed)
{
    return std::floor(iSpeed * m_dumpSpeedFactor);
}

float cPlayerDifficultySettings::getInflictDamage(int iDamageInflicted)
{
    float damage = std::floor(iDamageInflicted * m_inflictDamageFactor);
    // a weapon that does damage keeps doing damage, whatever the house factor
    if (iDamageInflicted > 0) return std::max(damage, 1.0f);
    return damage;
}

std::unique_ptr<cPlayerDifficultySettings> cPlayerDifficultySettings::createFromHouse(houseID house)
{
    switch (house) {
        case houseID::ATREIDES:
            return std::make_unique<cPlayerDifficultySettings>(); // atreides is boring
        case houseID::ORDOS:
            return std::make_unique<cPlayerDifficultySettings>(
                       0.8f,
                       0.8f,
                       0.9f,
                       0.9f,
                       0.8f
                   );
        case houseID::HARKONNEN:
            return std::make_unique<cPlayerDifficultySettings>(
                       1.2f,
                       1.2f,
                       1.1f,
                       1.1f,
                       1.2f
                   );
        case houseID::SARDAUKAR:
            return std::make_unique<cPlayerDifficultySettings>(
                       1.2f,
                       1.25f, // Sardaukar builds even slower than Harkonnen
                       1.1f,
                       1.1f,
                       1.25f // slightly more damage than Harkonnen
                   );
        default:
            break;
    }

    return std::make_unique<cPlayerDifficultySettings>();
}
