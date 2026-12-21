/**
 * @file EventSensors.hpp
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

#include "ScriptMemory.hpp"

#include <algorithm>
#include <array>
#include <map>
#include <string>
#include <string_view>

namespace brains {

// Alarms for the rules of a brain: variables that the brain code sets when something happens to the player, and that
// rules read in WHEN. Rules never see the game event itself. A rule that handled an alarm sets the variable back to 0;
// an alarm nobody handled is cleared after ALARM_TIMEOUT_TICKS, so it does not stay forever.
// To add a sensor: add its name below, call raise() where the event is seen, and list it in docs/ai-rules.md.
class EventSensors {
public:
    // brain ticks are 100 ms, so 30 seconds
    static constexpr int ALARM_TIMEOUT_TICKS = 300;

    // what ticksSince() says for an alarm that never happened: far above any number a rule compares with
    static constexpr int NEVER_RAISED = 1000000;

    static constexpr std::string_view BASE_ATTACKED = "base_attacked";
    static constexpr std::string_view HARVESTER_ATTACKED = "harvester_attacked";
    static constexpr std::string_view UNIT_ATTACKED = "unit_attacked";
    static constexpr std::string_view STRUCTURE_DECAYED = "structure_decayed";
    // raised besides base_attacked, when the structure that is hit is one of these
    static constexpr std::string_view CONSTYARD_ATTACKED = "constyard_attacked";
    static constexpr std::string_view REPAIR_ATTACKED = "repair_attacked";
    // an enemy unit is seen near the base, only raised for the skirmish rules
    static constexpr std::string_view ENEMY_NEAR_BASE = "enemy_near_base";
    // where the last alarm came from, a cell number; the timeout does not clear it
    static constexpr std::string_view THREAT_CELL = "threat_cell";

    // how long this alarm stays on when nobody handles it, in brain ticks (at least 1); alarms without one use
    // ALARM_TIMEOUT_TICKS
    void setTimeout(std::string_view alarm, int ticks);

    // the alarm becomes 1 (again, when it was handled) and its timeout starts over; the threat cell is the new one
    void raise(ScriptMemory &memory, std::string_view alarm, int threatCell);

    // an alarm without an attacker: the threat cell stays what it was
    void raise(ScriptMemory &memory, std::string_view alarm);

    // the alarms that have a timer: every alarm above except the threat cell. A new alarm is added here too.
    static constexpr std::array<std::string_view, 7> ALARMS = {BASE_ATTACKED,     HARVESTER_ATTACKED, UNIT_ATTACKED,
                                                           STRUCTURE_DECAYED, CONSTYARD_ATTACKED, REPAIR_ATTACKED,
                                                           ENEMY_NEAR_BASE};

    static bool isAlarm(std::string_view name) { return std::ranges::find(ALARMS, name) != ALARMS.end(); }

    // how many brain ticks the alarm stays on when nobody handles it; 0 when it is off or was handled
    int ticksLeft(const ScriptMemory &memory, std::string_view alarm) const;

    // brain ticks since the alarm was last raised. A rule that handled the alarm does not change it, and it goes on
    // after the alarm timed out. NEVER_RAISED when the alarm was not raised yet (and when it is over a million ticks ago).
    int ticksSince(std::string_view alarm) const;

    // call once every brain tick: forgets the alarms that a rule handled, clears the ones that timed out
    void think(ScriptMemory &memory);

private:
    std::map<std::string, int, std::less<>> m_timeouts; // per alarm, set by the rule file
    std::map<std::string, int, std::less<>> m_ticksSince; // of the alarms that were raised
    std::map<std::string, int, std::less<>> m_ticksLeft; // of the alarms that are on
};

}
