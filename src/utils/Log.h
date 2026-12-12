/**
 * @file Log.h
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

//just have eLogLevel, eLogComponent in this file, to avoid circular dependencies with cLog

enum eLogLevel {
    LOG_INFO,
    LOG_TRACE,
    LOG_DEBUG,
    LOG_WARN,
    LOG_ERROR,
    LOG_FATAL
};

enum eLogComponent {
    COMP_UNITS,
    COMP_STRUCTURES,
    COMP_GAMERULES,
    COMP_SCENARIOINI,
    COMP_PARTICLE,
    COMP_BULLET,
    COMP_AI,
    COMP_UPGRADE_LIST,
    COMP_BUILDING_LIST_UPDATER,
    COMP_SIDEBAR,
    COMP_MAP,
    COMP_GAMEOBJECTS,
    COMP_GAME,
    COMP_NONE,
    COMP_INIT,
    COMP_SDL3,        /** Use for SDL3 specific calls **/
    COMP_SETUP,
    COMP_VERSION,		/** version specific loggin messages **/
    COMP_SKIRMISHSETUP, /** When skirmish game is being set up **/
    COMP_TEXT, 		/** Text rendering **/
    COMP_SOUND, 		/** Sound related **/
    COMP_REGIONINI,		/** Used for regions **/
    COMP_PLAYER,			/** Player related **/
    COMP_GAMESTATE,			/** Used for game state changes **/
    COMP_CHEATS,            /** Used for cheat related logs **/
    COMP_BUILDER
};

#include <format>
#include "gameobjects/players/HouseID.hpp"
#include <cstddef>
#include <cstdint>
#include <fstream>
#include <functional>
#include <string>
#include <string_view>
#include <chrono>

class cLog {
public:
    explicit cLog(std::string_view filename);
    ~cLog();

    cLog(const cLog &) = delete;
    cLog(cLog &&) = delete;
    cLog &operator=(const cLog &) = delete;
    cLog &operator=(cLog &&) = delete;

    void setDebug(bool debug);

    /** Called with every line (without line ending) at the moment it is written to the file. Called on the thread that logs (the game thread), so it must not block. Set it before other threads can log. */
    using LineSink = std::function<void(const std::string &)>;
    void setLineSink(LineSink sink);

    /** Writes the pending line, flushes the file and returns the size of the file in bytes */
    std::uint64_t flushAndGetSize();

    const std::string &filename() const { return m_filename; }

    void log(eLogLevel level, eLogComponent component, std::string_view event, std::string_view message, int playerId = -1, houseID houseId = houseID::INVALID);

    void print(eLogLevel level, eLogComponent component, std::string_view event, std::string_view message);

    /** Logs to the log file only, never echoes to stdout (for callers that already printed the message themselves) */
    void logFileOnly(eLogLevel level, eLogComponent component, std::string_view event, std::string_view message);

    template <typename... Args>
    void error(eLogComponent comp, std::string_view event, std::format_string<Args...> fmt, Args&&... args);

    template <typename... Args>
    void warn(eLogComponent comp, std::string_view event, std::format_string<Args...> fmt, Args&&... args);

    template <typename... Args>
    void trace(eLogComponent comp, std::string_view event, std::format_string<Args...> fmt, Args&&... args);

    template <typename... Args>
    void fatal(eLogComponent comp, std::string_view event, std::format_string<Args...> fmt, Args&&... args);

    template <typename... Args>
    void debug(eLogComponent comp, std::string_view event, std::format_string<Args...> fmt, Args&&... args);

    template <typename... Args>
    void info(eLogComponent comp, std::string_view event, std::format_string<Args...> fmt, Args&&... args);

    template <typename... Args>
    void log(eLogLevel level, eLogComponent component, std::string_view event, int playerId, houseID houseId, std::format_string<Args...> fmt, Args&&... args);

private:
    void doLog(eLogLevel level, eLogComponent comp, std::string_view event, std::string_view message, int playerId = -1, houseID houseId = houseID::INVALID, bool echoToStdout = true);
    void flushPendingLine(bool forceFlush);

    std::string m_filename;
    std::ofstream m_file;
    LineSink m_lineSink;
    std::chrono::steady_clock::time_point m_startTime;
    std::string m_pendingPayload;
    long long m_pendingTimestampMs = 0;
    std::size_t m_pendingCount = 0;
    bool m_hasPendingLine = false;
    bool m_debugMode = false;
};

// ============================================================================
// NAMESPACE GLOBAL DECLARATION (INTERFACE LOG)
// ============================================================================
namespace Logger {
    // Initialise le système avec l'instance de Log créée dans le main
    void init(cLog* instance);

    // Surcharges explicites si tu veux spécifier le composant et l'événement
    template <typename... Args>
    void print(eLogLevel level, eLogComponent comp, std::string_view event, std::format_string<Args...> fmt, Args&&... args);
    template <typename... Args>
    void info(eLogComponent comp, std::string_view event, std::format_string<Args...> fmt, Args&&... args);
    template <typename... Args>
    void trace(eLogComponent comp, std::string_view event, std::format_string<Args...> fmt, Args&&... args);
    template <typename... Args>
    void debug(eLogComponent comp, std::string_view event, std::format_string<Args...> fmt, Args&&... args);
    template <typename... Args>
    void warn(eLogComponent comp, std::string_view event, std::format_string<Args...> fmt, Args&&... args);
    template <typename... Args>
    void error(eLogComponent comp, std::string_view event, std::format_string<Args...> fmt, Args&&... args);
    template <typename... Args>
    void fatal(eLogComponent comp, std::string_view event, std::format_string<Args...> fmt, Args&&... args);
}


// ============================================================================
// ============================================================================
// TEMPLATES IMPLEMENTATION  (HEADER REQUIREMENT)
// ============================================================================
// ============================================================================
#include <utility>

// --- Methodes from Log class ---
template <typename... Args>
void cLog::error(eLogComponent comp, std::string_view event, std::format_string<Args...> fmt, Args&&... args) {
    doLog(LOG_ERROR, comp, event, std::format(fmt, std::forward<Args>(args)...));
}

template <typename... Args>
void cLog::warn(eLogComponent comp, std::string_view event, std::format_string<Args...> fmt, Args&&... args) {
    doLog(LOG_WARN, comp, event, std::format(fmt, std::forward<Args>(args)...));
}

template <typename... Args>
void cLog::trace(eLogComponent comp, std::string_view event, std::format_string<Args...> fmt, Args&&... args) {
    doLog(LOG_TRACE, comp, event, std::format(fmt, std::forward<Args>(args)...));
}

template <typename... Args>
void cLog::fatal(eLogComponent comp, std::string_view event, std::format_string<Args...> fmt, Args&&... args) {
    doLog(LOG_FATAL, comp, event, std::format(fmt, std::forward<Args>(args)...));
}

template <typename... Args>
void cLog::info(eLogComponent comp, std::string_view event, std::format_string<Args...> fmt, Args&&... args) {
    doLog(LOG_INFO, comp, event, std::format(fmt, std::forward<Args>(args)...));
}

template <typename... Args>
void cLog::debug(eLogComponent comp, std::string_view event, std::format_string<Args...> fmt, Args&&... args) {
    doLog(LOG_DEBUG, comp, event, std::format(fmt, std::forward<Args>(args)...));
}

// --- Globales fonctions from Namespace Logger ---
namespace Logger {
    // On indique au header que cette variable existe dans le .cpp
    extern cLog* g_loggerInstance;

    // Versions complètes avec Composant et Événement
    template <typename... Args>
    void print(eLogLevel level, eLogComponent comp, std::string_view event, std::format_string<Args...> fmt, Args&&... args) {
        if (g_loggerInstance) g_loggerInstance->print(level, comp, event, std::format(fmt, std::forward<Args>(args)...));
    }
    template <typename... Args>
    void info(eLogComponent comp, std::string_view event, std::format_string<Args...> fmt, Args&&... args) {
        if (g_loggerInstance) g_loggerInstance->info(comp, event, fmt, std::forward<Args>(args)...);
    }
    template <typename... Args>
    void trace(eLogComponent comp, std::string_view event, std::format_string<Args...> fmt, Args&&... args) {
        if (g_loggerInstance) g_loggerInstance->trace(comp, event, fmt, std::forward<Args>(args)...);
    }
    template <typename... Args>
    void debug(eLogComponent comp, std::string_view event, std::format_string<Args...> fmt, Args&&... args) {
        if (g_loggerInstance) g_loggerInstance->debug(comp, event, fmt, std::forward<Args>(args)...);
    }
    template <typename... Args>
    void warn(eLogComponent comp, std::string_view event, std::format_string<Args...> fmt, Args&&... args) {
        if (g_loggerInstance) g_loggerInstance->warn(comp, event, fmt, std::forward<Args>(args)...);
    }
    template <typename... Args>
    void error(eLogComponent comp, std::string_view event, std::format_string<Args...> fmt, Args&&... args) {
        if (g_loggerInstance) g_loggerInstance->error(comp, event, fmt, std::forward<Args>(args)...);
    }
    template <typename... Args>
    void fatal(eLogComponent comp, std::string_view event, std::format_string<Args...> fmt, Args&&... args) {
        if (g_loggerInstance) g_loggerInstance->fatal(comp, event, fmt, std::forward<Args>(args)...);
    }
    /** Fatal message into the log file only, no stdout echo */
    inline void fatalFileOnly(eLogComponent comp, std::string_view event, std::string_view message) {
        if (g_loggerInstance) g_loggerInstance->logFileOnly(LOG_FATAL, comp, event, message);
    }
}
