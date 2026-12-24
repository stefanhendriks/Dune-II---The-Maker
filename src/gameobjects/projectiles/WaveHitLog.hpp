/**
 * @file WaveHitLog.hpp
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

#include <algorithm>
#include <vector>

// Remembers what a sonic wave has already damaged while passing over it, so each object is hit at most once per wave.
class WaveHitLog
{
public:
    // True when the object should take damage from the wave now: not friendly and not hit before.
    // Friendly objects are never recorded, so they can never be hit later either.
    bool shouldDamage(int id, bool friendly)
    {
        if (friendly) return false;
        if (std::ranges::find(m_hit, id) != m_hit.end()) return false;
        m_hit.push_back(id);
        return true;
    }

    void clear() { m_hit.clear(); }

private:
    std::vector<int> m_hit;
};
