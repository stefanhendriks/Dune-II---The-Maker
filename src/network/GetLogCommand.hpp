/**
 * @file GetLogCommand.hpp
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

#include "network/CommandTable.hpp"
#include "network/LogStream.hpp"

#include <cstdint>
#include <functional>
#include <memory>
#include <string>

// What GET_LOG needs from the game. The functions run on the game thread.
struct LogAccess {
    std::shared_ptr<LogBroadcaster> broadcaster; // new log lines are published here
    std::function<bool()> isInMenu;              // the backlog (the file so far) is only sent from the menu
    std::function<std::uint64_t()> flushAndGetSize; // flushes the log file and returns its size
    std::string path;                            // the log file
};

// GET_LOG: starts streaming log lines to the client that asked, one per line, until it disconnects.
// In the menu the lines already in the log file come first, in every other state only new lines are sent.
void addGetLogCommand(CommandTable &table, LogAccess access);
