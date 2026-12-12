/**
 * @file LogStream.hpp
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

#include <catch2/catch_test_macros.hpp>

#include "utils/Log.h"

#include <filesystem>
#include <string>
#include <vector>

TEST_CASE("the log hands every line to the line sink and reports the size of the file", "[log]")
{
    const std::filesystem::path path = std::filesystem::temp_directory_path() / "d2tm_test_log.txt";
    std::filesystem::remove(path);

    std::vector<std::string> lines;
    {
        cLog log(path.string());
        log.setLineSink([&lines](const std::string &line) { lines.push_back(line); });

        log.info(COMP_NONE, "first", "{}", "one");
        REQUIRE(lines.empty()); // the line waits, an identical next line would be merged into it

        log.info(COMP_NONE, "second", "{}", "two");
        REQUIRE(lines.size() == 1);

        const std::uint64_t size = log.flushAndGetSize();
        REQUIRE(lines.size() == 2);
        REQUIRE(size == std::filesystem::file_size(path));
        REQUIRE(lines[0].ends_with("|INFO|NONE|first|one||"));
        REQUIRE(lines[1].ends_with("|INFO|NONE|second|two||"));
    }

    std::filesystem::remove(path);
}
