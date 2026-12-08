/**
 * @file BuildQueueCount.hpp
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

// How many times a sidebar item still has to be built. "Forever" keeps one queued, whatever is added or built.
class BuildQueueCount {
public:
    int get() const { return m_count; }
    bool isForever() const { return m_forever; }

    void add(int amount) {
        if (!m_forever) m_count += amount;
    }

    void takeOne() {
        if (!m_forever) m_count--;
    }

    void setForever() {
        m_forever = true;
        m_count = 1;
    }

    // the one still queued remains, and can be cancelled like any other
    void stopForever() { m_forever = false; }

private:
    int m_count = 0;
    bool m_forever = false;
};
