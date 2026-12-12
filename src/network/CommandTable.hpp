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

#include "network/LogStream.hpp"

#include <cstdint>
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

// A command that turns the connection into a log stream (GET_LOG): first the first backlogBytes of the log file
// (none when 0), then every line that arrives on the viewer queue.
struct LogStreamStart {
    std::shared_ptr<LogViewerQueue> viewer;
    std::string backlogPath;
    std::uint64_t backlogBytes = 0;
};

// What a command answers: one line of text (without line ending, nothing is sent when it is empty), whether the
// connection closes after it, whether the connection becomes a log stream, and a payload: more text, sent as it is
// after the line, in parts, as fast as the client takes it. The connection closes after the last part of it.
struct CommandReply {
    std::string text;
    bool closeConnection = true;
    std::optional<LogStreamStart> logStream = std::nullopt;
    std::string payload = {};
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
