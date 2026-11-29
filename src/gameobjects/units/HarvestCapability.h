/**
 * @file HarvestCapability.h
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

#include "gameobjects/units/cTimer.h"

// The capability to harvest spice, given to units that can carry spice (MaxCredits in units.ini, the harvester).
// The harvester collects spice on a spice cell until it is full, then a refinery takes it out a few credits at a time.
// It remembers the last spice cell it worked on, so it goes back there first.
class HarvestCapability {
public:
    HarvestCapability(int capacity, int harvestAmount);

    int credits() const { return m_credits; }
    int capacity() const { return m_capacity; }
    bool isFull() const { return m_credits >= m_capacity; }
    bool canUnload() const { return m_credits > 0; }
    int percentFull() const;

    // one tick on a spice cell; returns true when it took in the harvest amount this tick (not when still busy or full)
    bool harvest(float harvestSpeed);

    // one tick inside a refinery; returns true when it is time to unload the next credits
    bool isTimeToUnload(float dumpSpeed);
    // takes the next few credits out (never more than it carries); returns how many
    int unload();

    // leaving a structure (refinery, repair facility): whatever is left is gone
    void empty();

    int spiceCellMemory() const { return m_spiceCellMemory; }
    void rememberSpiceCell(int cell) { m_spiceCellMemory = cell; }

    // ordered by the player to stop at a cell: it does not look for spice by itself there
    bool staysAtGoalCell() const { return m_stayAtGoalCell; }
    void stayAtGoalCell(bool stay) { m_stayAtGoalCell = stay; }

private:
    static constexpr int kUnloadAmount = 5;

    int m_capacity;
    int m_harvestAmount;
    int m_credits = 0;
    int m_spiceCellMemory = -1;
    bool m_stayAtGoalCell = false;
    cTimer m_timer;     // harvesting on spice, unloading in a refinery
};
