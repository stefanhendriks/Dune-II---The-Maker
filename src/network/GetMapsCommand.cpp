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

#include "gameobjects/map/SkirmishMapText.hpp"

#include <utility>

void addGetMapsCommand(CommandTable &table, MapsAccess access)
{
    table.add("GET_MAPS", [access = std::move(access)](const CommandTable::Arguments &) {
        if (!access.isPlaying()) {
            return CommandReply{"ERROR GET_MAPS only works while a game is being played"};
        }
        const std::vector<const s_PreviewMap *> maps = access.maps();
        if (maps.empty()) {
            return CommandReply{"ERROR GET_MAPS has no map: the game being played is not a skirmish on a map file"};
        }
        CommandReply reply;
        for (const s_PreviewMap *map : maps) {
            std::string error;
            if (const auto text = skirmishMapToText(*map, error)) {
                reply.payload += *text;
            } else {
                reply.payload += "# skipped map " + map->name + ": " + error + "\n";
            }
        }
        return reply;
    });
}
