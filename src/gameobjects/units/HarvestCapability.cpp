/**
 * @file HarvestCapability.cpp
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

#include "gameobjects/units/HarvestCapability.h"

HarvestCapability::HarvestCapability(int capacity, int harvestAmount)
    : m_capacity(capacity)
    , m_harvestAmount(harvestAmount)
{
}

int HarvestCapability::percentFull() const
{
    return (static_cast<float>(m_credits)/m_capacity)*100;
}

bool HarvestCapability::harvest(float harvestSpeed)
{
    if (isFull()) return false;

    m_timer.increment();
    if (m_timer.get() <= harvestSpeed) return false;

    m_timer.reset(1);
    m_credits += m_harvestAmount;
    return true;
}

bool HarvestCapability::isTimeToUnload(float dumpSpeed)
{
    m_timer.increment();
    if (m_timer.get() < dumpSpeed) return false;

    m_timer.zero();
    return true;
}

int HarvestCapability::unload()
{
    // cap at max, so no unit can cheat
    if (m_credits > m_capacity) {
        m_credits = m_capacity;
    }

    int amount = kUnloadAmount;
    if ((m_credits - amount) < 0) {
        amount = m_credits;
    }
    m_credits -= amount;
    return amount;
}

void HarvestCapability::empty()
{
    m_credits = 0;
    m_timer.zero();
}
