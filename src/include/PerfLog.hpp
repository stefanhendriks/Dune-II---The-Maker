/**
 * @file PerfLog.hpp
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

#include "utils/Log.h"

#include <algorithm>
#include <array>
#include <cctype>
#include <chrono>
#include <cstdint>
#include <ctime>
#include <filesystem>
#include <format>
#include <fstream>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <system_error>
#include <utility>
#include <vector>

// CPU time measurement of a skirmish: PerfScope times a piece of code, PerfLog adds the times up per player and part
// and adds a row once per whole second.
// All games of one setup share one CSV file: a game appends its rows when it stops, with the run (start time of the
// program), game number and result in the first columns.
// Player results and rule profiles go to files next to it, see addPlayerResult() and ruleProfile().
// A part that did not run in a second has no row. Only for the main thread. Nothing is recorded until start().
namespace perf {

enum class Part {
    BrainThink, BrainThinkFast, BrainSense, BrainDecide, ActBuild, ActProduce, ActAttack, ReactEvent,
    ThinkFast, ThinkNormal, ThinkSlow, UnitThink, StructureThink, Pathfinding, Draw,
    COUNT
};

inline constexpr std::array<const char *, static_cast<int>(Part::COUNT)> PART_NAMES = {
    "brain_think", "brain_think_fast", "brain_sense", "brain_decide", "act_build", "act_produce", "act_attack",
    "react_event", "think_fast", "think_normal", "think_slow", "unit_think", "structure_think", "pathfinding", "draw"
};

inline constexpr int GAME = -1; // a part of the whole game, not of a player
inline constexpr int PLAYER_OF_PARENT = -2; // the player of the scope this one is nested in
inline constexpr int PLAYERS = 8;

struct Context {
    int units = 0;
    int structures = 0;
};

// how a player stood when a game ended
struct PlayerResult {
    int player = 0;
    std::string house;
    bool alive = false;
    int credits = 0;
    int units = 0;
    int structures = 0;
    int harvesters = 0;
    int powerProduced = 0;
    int powerUsed = 0;
    int unitsBuilt = 0;
    int unitsLost = 0;
    int unitsKilled = 0;
    int structuresBuilt = 0;
    int structuresLost = 0;
    int structuresKilled = 0;
    int spiceHarvested = 0;
    std::map<std::string, int> unitsByType{};
    std::map<std::string, int> structuresByType{};
};

// "Quad:3;Trike:2", one CSV column
inline std::string formatCounts(const std::map<std::string, int> &counts) {
    std::string text;
    for (const auto &[name, count] : counts) {
        text += std::format("{}{}:{}", text.empty() ? "" : ";", name, count);
    }
    return text;
}

// what one rule of a rule file cost and did in a game
struct RuleProfile {
    std::uint64_t evalCount = 0; // WHEN tested
    std::uint64_t trueCount = 0; // WHEN true
    std::uint64_t fireCount = 0; // DO done
    std::uint64_t totalNs = 0; // of testing the WHEN
    std::uint64_t maxNs = 0; // the slowest single test
    std::uint64_t blockedByChannel = 0; // another rule took the channel (or the worm had its order)
    std::uint64_t blockedByQueue = 0; // due, but its building was busy: the WHEN was not tested

    void addEval(std::uint64_t ns, bool holds) {
        evalCount++;
        trueCount += holds ? 1 : 0;
        totalNs += ns;
        maxNs = std::max(maxNs, ns);
    }
};

class PerfLog {
public:
    using Clock = std::chrono::steady_clock;

    static PerfLog &instance() {
        static PerfLog log;
        return log;
    }

    PerfLog() {
        const std::time_t now = std::chrono::system_clock::to_time_t(std::chrono::system_clock::now());
        char stamp[32] = {};
        std::strftime(stamp, sizeof(stamp), "%Y%m%d-%H%M%S", std::localtime(&now));
        m_run = stamp;
    }

    ~PerfLog() { stop(); } // the game that was running when the program quit

    bool isActive() const { return m_active; }

    // what makes games comparable: the file name gets the map name, and a hash of the map name and the settings
    void setSetup(std::string_view mapName, std::string_view settings) {
        std::uint32_t hash = 2166136261u; // FNV-1a, the same on every platform
        for (const std::string_view text : {mapName, settings}) {
            for (const char c : text) {
                hash = (hash ^ static_cast<unsigned char>(c)) * 16777619u;
            }
        }
        std::string name(mapName);
        std::ranges::replace_if(name, [](unsigned char c) { return !std::isalnum(c); }, '-');
        m_setup = std::format("{}_{:08x}", name, hash);
    }

    void start(bool rulesBrain) {
        m_brain = rulesBrain ? "rules" : "old";
        m_path = std::format("perf_{}_{}{}.csv", m_brain, m_noDraw ? "nodraw_" : "", m_setup);
        m_game = m_gameNumber.value_or(m_game + 1);
        m_active = true;
        m_rows.clear();
        m_playerResults.clear();
        m_ruleProfiles.clear();
        m_entries = {};
        // game time starts at zero with the game, so every game of an auto-test has the same seconds
        m_start = m_intervalStart = m_gameTime ? Clock::time_point{} : clockNow();
    }

    // appends the rows of the game to the file of its setup
    void stop(const std::string &result = "") {
        if (!m_active) return;
        m_active = false;
        std::error_code error;
        const bool isNew = !std::filesystem::exists(m_path, error) || std::filesystem::file_size(m_path, error) == 0;
        std::ofstream file(m_path, std::ios::app);
        if (!file) {
            Logger::warn(COMP_GAME, "PerfLog", "Could not open {}, the rows of game {} are lost", m_path.string(), m_game);
        }
        if (isNew) {
            file << "run,game,result,elapsed_s,brain,player,part,calls,total_ms,self_ms,avg_ms,max_ms,units,structures\n";
        }
        for (const std::string &row : m_rows) {
            file << std::format("{},{},{},{}\n", m_run, m_game, result, row);
        }
        m_rows.clear();
        writePlayerResults(result);
        writeRuleProfiles(result);
    }

    // of the running game, goes to the rules file when it stops. nullptr without a game
    RuleProfile *ruleProfile(const std::string &ruleSet, const std::string &rule) {
        return m_active ? &m_ruleProfiles[{ruleSet, rule}] : nullptr;
    }

    // goes to the players file when the game stops
    void addPlayerResult(const PlayerResult &player, std::chrono::seconds gameTime) {
        if (m_active) m_playerResults.emplace_back(player, gameTime);
    }

    // for a simulation that runs faster than real time: the rows get this game number, and elapsed_s
    // and the intervals follow the game time set with setGameTime()
    void useGameTime(int gameNumber, bool noDraw) {
        m_gameNumber = gameNumber;
        m_noDraw = noDraw;
        m_gameTime = Clock::time_point{};
    }

    void setGameTime(std::chrono::milliseconds sinceStart) { m_gameTime = Clock::time_point{} + sinceStart; }

    void add(int player, Part part, double totalMs, double selfMs) {
        if (player < GAME || player >= PLAYERS) return;
        Entry &entry = m_entries[player + 1][static_cast<int>(part)];
        entry.calls++;
        entry.totalMs += totalMs;
        entry.selfMs += selfMs;
        entry.maxMs = std::max(entry.maxMs, totalMs);
    }

    bool isIntervalOver() const { return isActive() && clockNow() - m_intervalStart >= std::chrono::seconds(1); }

    // game: the counts of all players; players: the counts of each player
    void write(const Context &game, const std::array<Context, PLAYERS> &players) {
        const auto elapsed = std::chrono::floor<std::chrono::seconds>(clockNow() - m_start);
        for (int player = GAME; player < PLAYERS; player++) {
            const Context &context = player == GAME ? game : players[player];
            for (int part = 0; part < static_cast<int>(Part::COUNT); part++) {
                const Entry &entry = m_entries[player + 1][part];
                if (entry.calls == 0) continue;
                m_rows.push_back(std::format("{},{},{},{},{},{:.4f},{:.4f},{:.5f},{:.4f},{},{}", elapsed.count(), m_brain,
                                               player == GAME ? std::string() : std::to_string(player), PART_NAMES[part],
                                               entry.calls, entry.totalMs, entry.selfMs, entry.totalMs / entry.calls,
                                               entry.maxMs, context.units, context.structures));
            }
        }
        m_entries = {};
        m_intervalStart = m_start + elapsed; // the next row is for the next whole second
    }

private:
    // a file next to the timings, to append to; a new one gets the header
    std::ofstream openBeside(const char *suffix, const char *header) const {
        std::filesystem::path path = m_path;
        path.replace_filename(m_path.stem().string() + suffix);
        std::error_code error;
        const bool isNew = !std::filesystem::exists(path, error) || std::filesystem::file_size(path, error) == 0;
        std::ofstream file(path, std::ios::app);
        if (!file) {
            Logger::warn(COMP_GAME, "PerfLog", "Could not open {}, the rows of game {} are lost", path.string(), m_game);
        }
        if (isNew) {
            file << header << '\n';
        }
        return file;
    }

    // one row per rule per game, for all players with the same rules together
    void writeRuleProfiles(const std::string &result) {
        if (m_ruleProfiles.empty()) return;
        std::ofstream file = openBeside("_rules.csv", "run,game,result,brain,rule_set,rule,eval_count,true_count,"
                                        "fire_count,total_ns,max_ns,blocked_by_channel,blocked_by_queue");
        for (const auto &[key, p] : m_ruleProfiles) {
            file << std::format("{},{},{},{},\"{}\",\"{}\",{},{},{},{},{},{},{}\n", m_run, m_game, result, m_brain,
                                key.first, key.second, p.evalCount, p.trueCount, p.fireCount, p.totalNs, p.maxNs,
                                p.blockedByChannel, p.blockedByQueue);
        }
        m_ruleProfiles.clear();
    }

    // one row per player per game, in a file next to the timings
    void writePlayerResults(const std::string &result) {
        if (m_playerResults.empty()) return;
        std::ofstream file = openBeside("_players.csv", "run,game,result,game_time_s,brain,player,house,alive,winner,"
                                        "credits,units,buildings,harvesters,power_produced,power_used,units_built,"
                                        "units_lost,units_killed,buildings_built,buildings_lost,buildings_killed,"
                                        "spice_harvested,units_by_type,buildings_by_type");
        for (const auto &[p, gameTime] : m_playerResults) {
            const bool winner = result == std::format("p{}-won", p.player);
            file << std::format("{},{},{},{},{},{},{},{:d},{:d},{},{},{},{},{},{},{},{},{},{},{},{},{},{},{}\n",
                                m_run, m_game, result, gameTime.count(), m_brain, p.player, p.house, p.alive, winner,
                                p.credits, p.units, p.structures, p.harvesters, p.powerProduced, p.powerUsed,
                                p.unitsBuilt, p.unitsLost, p.unitsKilled, p.structuresBuilt, p.structuresLost,
                                p.structuresKilled, p.spiceHarvested, formatCounts(p.unitsByType),
                                formatCounts(p.structuresByType));
        }
        m_playerResults.clear();
    }

    Clock::time_point clockNow() const { return m_gameTime.value_or(Clock::now()); }

    struct Entry {
        int calls = 0;
        double totalMs = 0;
        double selfMs = 0;
        double maxMs = 0;
    };

    std::array<std::array<Entry, static_cast<int>(Part::COUNT)>, PLAYERS + 1> m_entries{};
    std::vector<std::string> m_rows; // of the running game, written when it stops
    std::vector<std::pair<PlayerResult, std::chrono::seconds>> m_playerResults; // same
    std::map<std::pair<std::string, std::string>, RuleProfile> m_ruleProfiles; // same, by rule set and rule name
    bool m_active = false;
    int m_game = 0;
    std::string m_run;
    std::string m_setup = "unknown";
    std::string m_brain;
    Clock::time_point m_start;
    Clock::time_point m_intervalStart;
    std::filesystem::path m_path;
    std::optional<int> m_gameNumber;
    bool m_noDraw = false;
    std::optional<Clock::time_point> m_gameTime;
};

class PerfScope {
public:
    explicit PerfScope(Part part, int player = GAME) : m_part(part), m_player(player), m_parent(s_current) {
        if (m_player == PLAYER_OF_PARENT) {
            m_player = m_parent ? m_parent->m_player : GAME;
        }
        s_current = this;
        m_start = PerfLog::Clock::now();
    }

    ~PerfScope() {
        const double totalMs = std::chrono::duration<double, std::milli>(PerfLog::Clock::now() - m_start).count();
        s_current = m_parent;
        if (m_parent) {
            m_parent->m_childMs += totalMs;
        }
        if (PerfLog::instance().isActive()) {
            PerfLog::instance().add(m_player, m_part, totalMs, totalMs - m_childMs);
        }
    }

    PerfScope(const PerfScope &) = delete;
    PerfScope &operator=(const PerfScope &) = delete;

private:
    inline static thread_local PerfScope *s_current = nullptr;

    Part m_part;
    int m_player;
    PerfScope *m_parent;
    double m_childMs = 0;
    PerfLog::Clock::time_point m_start;
};

}
