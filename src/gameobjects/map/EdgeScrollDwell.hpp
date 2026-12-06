/**
 * @file EdgeScrollDwell.hpp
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

#include <cstdint>

// How long (in milliseconds) the mouse has to rest on a map edge before the map starts scrolling.
// Sweeping the mouse over the edge (for example from the map into the sidebar) must not scroll.
constexpr uint64_t EDGE_SCROLL_DWELL_MS = 200;

// Tracks how long the mouse has been on a map edge. Pure logic: the caller supplies the time.
class EdgeScrollDwell
{
public:
    // Call with the current state of the mouse (on an edge or not) and the current time.
    void update(bool onEdge, uint64_t nowMs)
    {
        if (!onEdge) {
            m_onEdge = false;
            return;
        }
        if (!m_onEdge) {
            m_onEdge = true;
            m_enteredAtMs = nowMs;
        }
        m_dwelled = nowMs - m_enteredAtMs >= EDGE_SCROLL_DWELL_MS;
    }

    // true when the mouse rested on an edge long enough to start scrolling
    bool isDwelling() const
    {
        return m_onEdge && m_dwelled;
    }

private:
    bool m_onEdge = false;
    bool m_dwelled = false;
    uint64_t m_enteredAtMs = 0;
};
