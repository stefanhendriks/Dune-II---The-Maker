/**
 * @file LineBuffer.cpp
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

#include "network/LineBuffer.hpp"

std::vector<std::string> LineBuffer::append(std::string_view data)
{
    std::vector<std::string> lines;
    for (const char c : data) {
        if (c == '\n') {
            if (!m_pending.empty() && m_pending.back() == '\r') {
                m_pending.pop_back();
            }
            lines.push_back(std::move(m_pending));
            m_pending.clear();
            continue;
        }
        m_pending.push_back(c);
        if (m_pending.size() > MAX_LINE_LENGTH) {
            m_overflowed = true;
            m_pending.clear();
        }
    }
    return lines;
}
