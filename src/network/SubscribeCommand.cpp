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
#include <optional>
#include <string>
#include <utility>

namespace {
std::string upperCase(std::string text)
{
    for (char &c : text) {
        c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
    }
    return text;
}

bool isPositionsTopic(const CommandTable::Arguments &arguments)
{
    return arguments.size() == 1 && upperCase(arguments[0]) == "POSITIONS";
}

// BRAIN <player>: a whole number, no sign
std::optional<int> brainPlayer(const CommandTable::Arguments &arguments)
{
    if (arguments.size() != 2 || upperCase(arguments[0]) != "BRAIN") return std::nullopt;
    const std::string &number = arguments[1];
    if (number.empty() || number.size() > 6) return std::nullopt;
    int player = 0;
    for (const char c : number) {
        if (c < '0' || c > '9') return std::nullopt;
        player = player * 10 + (c - '0');
    }
    return player;
}
}

void addSubscribeCommand(CommandTable &table, SubscribeAccess access)
{
    table.add("SUBSCRIBE", [access = std::move(access)](const CommandTable::Arguments &arguments) {
        const std::optional<int> brain = brainPlayer(arguments);
        if (!brain && !isPositionsTopic(arguments)) {
            return CommandReply{"ERROR SUBSCRIBE needs a topic: POSITIONS or BRAIN <player>"};
        }
        if (!access.isPlaying()) {
            return CommandReply{"ERROR SUBSCRIBE only works while a game is being played"};
        }
        if (brain) {
            const std::shared_ptr<LogBroadcaster> broadcaster = access.brain ? access.brain(*brain) : nullptr;
            if (!broadcaster) {
                return CommandReply{"ERROR SUBSCRIBE BRAIN: no player " + std::to_string(*brain) + " with a brain that has rules"};
            }
            LogStreamStart brainStream;
            brainStream.viewer = broadcaster->subscribe(access.maxQueuedLines);
            return CommandReply{"OK SUBSCRIBE BRAIN version=1", false, std::move(brainStream)};
        }
        LogStreamStart stream;
        stream.viewer = access.positions->subscribe(access.maxQueuedLines);
        return CommandReply{
            "OK SUBSCRIBE POSITIONS version=1 width=" + std::to_string(access.mapWidth()) + " height=" + std::to_string(access.mapHeight()),
            false, std::move(stream)};
    });
}
