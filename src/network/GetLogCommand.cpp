/**
 * @file GetLogCommand.cpp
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

#include "network/GetLogCommand.hpp"

#include <utility>

void addGetLogCommand(CommandTable &table, LogAccess access)
{
    table.add("GET_LOG", [access = std::move(access)](const CommandTable::Arguments &) {
        LogStreamStart stream;
        stream.backlogPath = access.path;
        if (access.isInMenu()) {
            // the size is taken before subscribing: the line that gets flushed now is part of the backlog, not of the live lines
            stream.backlogBytes = access.flushAndGetSize();
        }
        stream.viewer = access.broadcaster->subscribe();
        return CommandReply{"", false, std::move(stream)};
    });
}
