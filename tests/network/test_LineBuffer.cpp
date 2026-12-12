/**
 * Dune 2 - The Maker
 *
 * @author Stefan Hendriks & the D2TM Team
 * @www http://www.dune2themaker.com
 * @copyright Copyright (c) 2002 - 2026 Stefan Hendriks and contributors
 * @license This software is released under the MIT License. See LICENSE.md.
 */

#include <catch2/catch_test_macros.hpp>

#include "network/LineBuffer.hpp"

#include <string>
#include <vector>

TEST_CASE("a line is returned once its newline arrived", "[network]")
{
    LineBuffer buffer;

    REQUIRE(buffer.append("HEL").empty());
    REQUIRE(buffer.append("LO\n") == std::vector<std::string>{"HELLO"});
}

TEST_CASE("several lines in one read come out in order", "[network]")
{
    LineBuffer buffer;

    REQUIRE(buffer.append("ONE\nTWO\nTH") == std::vector<std::string>{"ONE", "TWO"});
    REQUIRE(buffer.append("REE\n") == std::vector<std::string>{"THREE"});
}

TEST_CASE("a carriage return in front of the newline is dropped", "[network]")
{
    LineBuffer buffer;

    REQUIRE(buffer.append("HELLO\r\n") == std::vector<std::string>{"HELLO"});
}

TEST_CASE("an empty line is a line", "[network]")
{
    LineBuffer buffer;

    REQUIRE(buffer.append("\n") == std::vector<std::string>{""});
}

TEST_CASE("a line that never ends is dropped and reported", "[network]")
{
    LineBuffer buffer;

    REQUIRE_FALSE(buffer.overflowed());
    buffer.append(std::string(LineBuffer::MAX_LINE_LENGTH + 1, 'x'));
    REQUIRE(buffer.overflowed());
}

TEST_CASE("a line of exactly the maximum length is fine", "[network]")
{
    LineBuffer buffer;

    const auto lines = buffer.append(std::string(LineBuffer::MAX_LINE_LENGTH, 'x') + "\n");

    REQUIRE(lines.size() == 1);
    REQUIRE_FALSE(buffer.overflowed());
}
