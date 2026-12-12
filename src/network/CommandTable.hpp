/**
 * @file CommandTable.hpp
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

#include <functional>
#include <map>
#include <string>
#include <string_view>
#include <vector>

// What a command answers: one line of text (without line ending), and whether the connection closes after it.
struct CommandReply {
    std::string text;
    bool closeConnection = true;
};

// Command name (upper case) -> handler. Handlers run on the game thread only, so they may read and change game state.
// The socket code knows nothing about the commands: a new command is one add() call.
class CommandTable {
public:
    using Arguments = std::vector<std::string>;
    using Handler = std::function<CommandReply(const Arguments &)>;

    void add(std::string name, Handler handler);

    // Runs one received line: the first word is the command (not case sensitive), the other words are its arguments.
    CommandReply execute(std::string_view line) const;

private:
    std::map<std::string, Handler> m_handlers;
};

// The table with all commands the game knows. HELLO answers "D2TM <version> <compile date>".
CommandTable makeDefaultCommandTable(const std::string &version, const std::string &compileDate);
