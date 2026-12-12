/**
 * @file LineBuffer.hpp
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

#include <cstddef>
#include <string>
#include <string_view>
#include <vector>

// Cuts a stream of received bytes into lines. A line ends with '\n' (a '\r' in front of it is dropped).
// Pure logic, so it can be tested without a socket. One LineBuffer per client.
class LineBuffer {
public:
    static constexpr std::size_t MAX_LINE_LENGTH = 1024;

    // Adds received bytes, returns the lines that are complete now (without line ending).
    std::vector<std::string> append(std::string_view data);

    // true when a line grew longer than MAX_LINE_LENGTH without a line ending; that line is dropped
    bool overflowed() const { return m_overflowed; }

private:
    std::string m_pending;
    bool m_overflowed = false;
};
