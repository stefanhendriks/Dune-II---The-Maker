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

#include <algorithm>
#include <array>
#include <chrono>
#include <ctime>
#include <filesystem>
#include <format>
#include <fstream>
#include <optional>
#include <string>
#include <system_error>

// CPU time measurement of a skirmish: PerfScope times a piece of code, PerfLog adds the times up per player and part
// and writes them to a CSV file once per whole second.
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

class PerfLog {
public:
    using Clock = std::chrono::steady_clock;

    static PerfLog &instance() {
        static PerfLog log;
        return log;
    }

    bool isActive() const { return m_file.is_open(); }

    // opens a new file, never one that exists already
    void start(bool rulesBrain) {
        m_brain = rulesBrain ? "rules" : "old";
        const std::time_t now = std::chrono::system_clock::to_time_t(std::chrono::system_clock::now());
        char stamp[32] = {};
        std::strftime(stamp, sizeof(stamp), "%Y%m%d-%H%M%S", std::localtime(&now));

        const std::string game = m_gameNumber ? std::format("{}game{}_", m_noDraw ? "nodraw_" : "", *m_gameNumber) : std::string();
        std::string path = std::format("perf_{}_{}{}.csv", m_brain, game, stamp);
        for (int i = 2; std::filesystem::exists(path); i++) {
            path = std::format("perf_{}_{}{}_{}.csv", m_brain, game, stamp, i);
        }
        m_file.open(path);
        m_path = path;
        m_file << "game,elapsed_s,brain,player,part,calls,total_ms,self_ms,avg_ms,max_ms,units,structures\n";
        m_entries = {};
        // game time starts at zero with the game, so every file of an auto-test has the same seconds
        m_start = m_intervalStart = m_gameTime ? Clock::time_point{} : clockNow();
    }

    void stop() { m_file.close(); }

    // as above, and appends how the game ended to the file name
    void stop(const std::string &result) {
        if (!isActive()) return;
        m_file.close();
        std::filesystem::path renamed = m_path;
        renamed.replace_filename(std::format("{}_{}.csv", m_path.stem().string(), result));
        std::error_code error; // keeps the old name when renaming fails
        std::filesystem::rename(m_path, renamed, error);
    }

    // for a simulation that runs faster than real time: the file name gets the game number, and elapsed_s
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
        const int gameNumber = m_gameNumber.value_or(1);
        for (int player = GAME; player < PLAYERS; player++) {
            const Context &context = player == GAME ? game : players[player];
            for (int part = 0; part < static_cast<int>(Part::COUNT); part++) {
                const Entry &entry = m_entries[player + 1][part];
                if (entry.calls == 0) continue;
                m_file << std::format("{},{},{},{},{},{},{:.4f},{:.4f},{:.5f},{:.4f},{},{}\n", gameNumber,
                                      elapsed.count(), m_brain,
                                      player == GAME ? std::string() : std::to_string(player), PART_NAMES[part],
                                      entry.calls, entry.totalMs, entry.selfMs, entry.totalMs / entry.calls,
                                      entry.maxMs, context.units, context.structures);
            }
        }
        m_file.flush();
        m_entries = {};
        m_intervalStart = m_start + elapsed; // the next row is for the next whole second
    }

private:
    Clock::time_point clockNow() const { return m_gameTime.value_or(Clock::now()); }

    struct Entry {
        int calls = 0;
        double totalMs = 0;
        double selfMs = 0;
        double maxMs = 0;
    };

    std::array<std::array<Entry, static_cast<int>(Part::COUNT)>, PLAYERS + 1> m_entries{};
    std::ofstream m_file;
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
