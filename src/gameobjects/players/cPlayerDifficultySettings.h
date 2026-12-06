/**
 * @file cPlayerDifficultySettings.h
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

/*
 * cPlayerDifficultySettings.h
 *
 *  Created on: 1-aug-2010
 *      Author: Stefan
 */

#pragma once

#include <memory>
#include "gameobjects/players/HouseID.hpp"
#include "gameobjects/units/UnitTypeID.hpp"

class cInfoContext;

/**
 * This class holds properties for a player which have overall influence on the
 * player performance. Typically, these are characterized as house properties. For instance:
 * - overall harvesting speed
 * - overall move speed of units
 * - overall damage inflicted
 * - overall damage taken
 * etc.
 *
 * Example: A 'default' house takes 10 HP damage. But an easier house will take 80% of that.
 *
 * Each cPlayer class holds a reference to a cPlayerDifficultySettings
 *
 */
class cPlayerDifficultySettings {
public:
    cPlayerDifficultySettings();
    cPlayerDifficultySettings(float moveSpeedFactor, float buildSpeedFactor, float harvestSpeedFactor, float dumpSpeedFactor, float inflictDamageFactor);

    ~cPlayerDifficultySettings();

    void setInfoContext(cInfoContext* info) { m_info = info; }

    float getMoveSpeedFactor() const { return m_moveSpeedFactor; }
    float getBuildSpeedFactor() const { return m_buildSpeedFactor; }
    float getHarvestSpeedFactor() const { return m_harvestSpeedFactor; }
    float getDumpSpeedFactor() const { return m_dumpSpeedFactor; }
    float getInflictDamageFactor() const { return m_inflictDamageFactor; }

    // get move speed of a unit
    float getMoveSpeed(unitTypeID iUnitType, int slowDown);

    // get build speed
    float getBuildSpeed(int iSpeed);

    // get harvesting speed (or rather, the delay before harvesting one unit of spice)
    float getHarvestSpeed(int iSpeed);

    // get harvester 'dumping spice in refinery' speed (or rather, the delay before dumping credits)
    float getDumpSpeed(int iSpeed);

    // get damage inflicted by this house
    float getInflictDamage(int iDamageInflicted);

    /**
     * Factory method for constructing this based on House type (the original values, used as defaults for houses.ini)
     * @param house
     * @return
     */
    static std::unique_ptr<cPlayerDifficultySettings> createFromHouse(houseID house);

protected:

private:
    cInfoContext* m_info = nullptr;
    float m_moveSpeedFactor;
    float m_buildSpeedFactor;
    float m_harvestSpeedFactor;
    float m_dumpSpeedFactor;
    float m_inflictDamageFactor;

};
