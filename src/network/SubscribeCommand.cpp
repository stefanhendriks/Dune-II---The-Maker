/**
 * @file SubscribeCommand.cpp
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

#include "network/SubscribeCommand.hpp"

#include <cctype>
#include <utility>

namespace {
bool isPositionsTopic(const CommandTable::Arguments &arguments)
{
    if (arguments.size() != 1) return false;
    std::string topic = arguments[0];
    for (char &c : topic) {
        c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
    }
    return topic == "POSITIONS";
}
}

void addSubscribeCommand(CommandTable &table, SubscribeAccess access)
{
    table.add("SUBSCRIBE", [access = std::move(access)](const CommandTable::Arguments &arguments) {
        if (!isPositionsTopic(arguments)) {
            return CommandReply{"ERROR SUBSCRIBE needs one topic: POSITIONS"};
        }
        if (!access.isPlaying()) {
            return CommandReply{"ERROR SUBSCRIBE only works while a game is being played"};
        }
        LogStreamStart stream;
        stream.viewer = access.positions->subscribe(access.maxQueuedLines);
        return CommandReply{
            "OK SUBSCRIBE POSITIONS version=1 width=" + std::to_string(access.mapWidth()) + " height=" + std::to_string(access.mapHeight()),
            false, std::move(stream)};
    });
}
