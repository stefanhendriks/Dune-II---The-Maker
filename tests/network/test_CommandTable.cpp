/**
 * Dune 2 - The Maker
 *
 * @author Stefan Hendriks & the D2TM Team
 * @www http://www.dune2themaker.com
 * @copyright Copyright (c) 2002 - 2026 Stefan Hendriks and contributors
 * @license This software is released under the MIT License. See LICENSE.md.
 */

#include <catch2/catch_test_macros.hpp>

#include "network/CommandTable.hpp"

TEST_CASE("HELLO answers the version and compile date, then closes", "[network]")
{
    const CommandTable table = makeDefaultCommandTable("1.2.3", "Dec 12 2026");

    const CommandReply reply = table.execute("HELLO");

    REQUIRE(reply.text == "D2TM 1.2.3 Dec 12 2026");
    REQUIRE(reply.closeConnection);
}

TEST_CASE("command names are not case sensitive and extra spaces are ignored", "[network]")
{
    const CommandTable table = makeDefaultCommandTable("v", "d");

    REQUIRE(table.execute("hello").text == "D2TM v d");
    REQUIRE(table.execute("  Hello   extra  ").text == "D2TM v d");
}

TEST_CASE("an unknown command gives one error line and closes", "[network]")
{
    const CommandTable table = makeDefaultCommandTable("v", "d");

    const CommandReply reply = table.execute("FLY away");

    REQUIRE(reply.text == "ERROR unknown command FLY");
    REQUIRE(reply.closeConnection);
}

TEST_CASE("an empty line gives an error and closes", "[network]")
{
    const CommandTable table = makeDefaultCommandTable("v", "d");

    REQUIRE(table.execute("").text == "ERROR empty command");
    REQUIRE(table.execute("   ").text == "ERROR empty command");
    REQUIRE(table.execute("   ").closeConnection);
}

TEST_CASE("a command added to the table gets its arguments", "[network]")
{
    CommandTable table;
    CommandTable::Arguments received;
    table.add("echo", [&received](const CommandTable::Arguments &arguments) {
        received = arguments;
        return CommandReply{"OK", false};
    });

    const CommandReply reply = table.execute("ECHO one two");

    REQUIRE(reply.text == "OK");
    REQUIRE_FALSE(reply.closeConnection);
    REQUIRE(received == CommandTable::Arguments{"one", "two"});
}
