/**
 * @file CommandTable.cpp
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

#include "network/CommandTable.hpp"

#include <cctype>
#include <sstream>
#include <utility>

namespace {
std::string toUpper(std::string text)
{
    for (char &c : text) {
        c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
    }
    return text;
}
}

void CommandTable::add(std::string name, Handler handler)
{
    m_handlers[toUpper(std::move(name))] = std::move(handler);
}

CommandReply CommandTable::execute(std::string_view line) const
{
    std::istringstream words{std::string(line)};
    std::string name;
    if (!(words >> name)) {
        return {"ERROR empty command", true};
    }

    Arguments arguments;
    for (std::string word; words >> word;) {
        arguments.push_back(word);
    }

    const auto handler = m_handlers.find(toUpper(name));
    if (handler == m_handlers.end()) {
        return {"ERROR unknown command " + name, true};
    }
    return handler->second(arguments);
}

CommandTable makeDefaultCommandTable(const std::string &version, const std::string &compileDate)
{
    CommandTable table;
    table.add("HELLO", [version, compileDate](const CommandTable::Arguments &) {
        return CommandReply{"D2TM " + version + " " + compileDate, true};
    });
    return table;
}
