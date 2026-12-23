/**
 * @file test_PerfLog.cpp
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

#include "include/PerfLog.hpp"

#include <vector>

namespace {

// one game of one second with one measured part
void playGame(perf::PerfLog &log, int number, const std::string &result) {
    log.useGameTime(number, false);
    log.start(false);
    log.add(perf::GAME, perf::Part::Draw, 1.0, 1.0);
    log.setGameTime(std::chrono::seconds(1));
    log.write({}, {});
    log.stop(result);
}

std::vector<std::string> readLines(const std::filesystem::path &path) {
    std::ifstream file(path);
    std::vector<std::string> lines;
    for (std::string line; std::getline(file, line);) {
        lines.push_back(line);
    }
    return lines;
}

}

TEST_CASE("PerfLog: games of the same setup share one file", "[perflog]") {
    const auto previous = std::filesystem::current_path();
    const auto directory = std::filesystem::temp_directory_path() / "d2tm_test_perflog";
    std::filesystem::remove_all(directory);
    std::filesystem::create_directory(directory);
    std::filesystem::current_path(directory);

    for (const auto *settings : {"a", "a", "b"}) {
        perf::PerfLog log; // every run of the program has its own
        log.setSetup("My map!", settings);
        playGame(log, 1, "p1-won");
        playGame(log, 2, "timeout");
    }

    std::vector<std::filesystem::path> files;
    for (const auto &entry : std::filesystem::directory_iterator(directory)) {
        files.push_back(entry.path());
    }
    std::ranges::sort(files);
    REQUIRE(files.size() == 2);
    CHECK(files[0].filename().string().starts_with("perf_old_My-map-_"));

    const auto first = readLines(files[0]);
    const auto second = readLines(files[1]);
    const auto &shared = first.size() > second.size() ? first : second;
    REQUIRE(shared.size() == 5); // one header, two games of two runs
    CHECK(shared[0].starts_with("run,game,result,elapsed_s,"));
    CHECK(shared[1].find(",1,p1-won,1,old,,draw,") != std::string::npos);
    CHECK(shared[4].find(",2,timeout,1,old,,draw,") != std::string::npos);

    std::filesystem::current_path(previous);
    std::filesystem::remove_all(directory);
}

TEST_CASE("PerfLog: a game writes one row per player to a players file", "[perflog]") {
    const auto previous = std::filesystem::current_path();
    const auto directory = std::filesystem::temp_directory_path() / "d2tm_test_perflog_players";
    std::filesystem::remove_all(directory);
    std::filesystem::create_directory(directory);
    std::filesystem::current_path(directory);

    perf::PerfLog log;
    log.setSetup("Map", "a");
    for (int game = 1; game <= 2; game++) {
        log.useGameTime(game, false);
        log.start(true);
        log.addPlayerResult({.player = 1, .house = "Ordos", .alive = true, .credits = 500, .units = 3,
                             .unitsByType = {{"Trike", 2}, {"Quad", 1}}}, std::chrono::seconds(90));
        log.addPlayerResult({.player = 2, .house = "Atreides"}, std::chrono::seconds(90));
        log.stop("p1-won");
    }

    std::vector<std::filesystem::path> files;
    for (const auto &entry : std::filesystem::directory_iterator(directory)) {
        if (entry.path().filename().string().ends_with("_players.csv")) files.push_back(entry.path());
    }
    REQUIRE(files.size() == 1);
    const auto lines = readLines(files[0]);
    REQUIRE(lines.size() == 5); // one header, two players in two games
    CHECK(lines[0].starts_with("run,game,result,game_time_s,brain,player,house,alive,winner,credits,units,buildings,"));
    CHECK(lines[1].ends_with(",1,p1-won,90,rules,1,Ordos,1,1,500,3,0,0,0,0,0,0,0,0,0,0,0,Quad:1;Trike:2,"));
    CHECK(lines[2].find(",rules,2,Atreides,0,0,") != std::string::npos);

    std::filesystem::current_path(previous);
    std::filesystem::remove_all(directory);
}

TEST_CASE("PerfLog: a game writes one row per rule to a rules file", "[perflog]") {
    const auto previous = std::filesystem::current_path();
    const auto directory = std::filesystem::temp_directory_path() / "d2tm_test_perflog_rules";
    std::filesystem::remove_all(directory);
    std::filesystem::create_directory(directory);
    std::filesystem::current_path(directory);

    perf::PerfLog log;
    log.setSetup("Map", "a");
    CHECK(log.ruleProfile("set", "rule") == nullptr); // no game yet
    for (int game = 1; game <= 2; game++) {
        log.useGameTime(game, false);
        log.start(true);
        log.ruleProfile("Skirmish", "build, windtrap")->addEval(50, true);
        log.ruleProfile("Skirmish", "build, windtrap")->addEval(20, false);
        log.ruleProfile("Skirmish", "build, windtrap")->fireCount++;
        log.stop("timeout");
    }

    std::vector<std::filesystem::path> files;
    for (const auto &entry : std::filesystem::directory_iterator(directory)) {
        if (entry.path().filename().string().ends_with("_rules.csv")) files.push_back(entry.path());
    }
    REQUIRE(files.size() == 1);
    const auto lines = readLines(files[0]);
    REQUIRE(lines.size() == 3); // one header, one rule in two games: the counts start again each game
    CHECK(lines[0].starts_with("run,game,result,brain,rule_set,rule,eval_count,"));
    CHECK(lines[2].ends_with(",2,timeout,rules,\"Skirmish\",\"build, windtrap\",2,1,1,70,50,0,0"));

    std::filesystem::current_path(previous);
    std::filesystem::remove_all(directory);
}
