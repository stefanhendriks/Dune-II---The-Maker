/**
 * @file GetMapsCommand.cpp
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

#include "network/GetMapsCommand.hpp"

#include <utility>

void addGetMapsCommand(CommandTable &table, MapsAccess access)
{
    table.add("GET_MAPS", [access = std::move(access)](const CommandTable::Arguments &) {
        if (!access.isPlaying()) {
            return CommandReply{"ERROR GET_MAPS only works while a game is being played"};
        }
        const std::optional<std::string> text = access.playedMapText();
        if (!text) {
            return CommandReply{"ERROR GET_MAPS has no map preview for the game being played"};
        }
        CommandReply reply;
        reply.payload = *text;
        return reply;
    });
}
