/**
 * @file EventSensors.cpp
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


#include "EventSensors.hpp"

#include <algorithm>

namespace brains {

void EventSensors::setTimeout(std::string_view alarm, int ticks)
{
    m_timeouts.insert_or_assign(std::string(alarm), std::max(ticks, 1));
}

void EventSensors::raise(ScriptMemory &memory, std::string_view alarm, int threatCell)
{
    memory.setVar(THREAT_CELL, ScriptValue{threatCell});
    raise(memory, alarm);
}

void EventSensors::raise(ScriptMemory &memory, std::string_view alarm)
{
    memory.setVar(alarm, ScriptValue{1});
    m_ticksSince.insert_or_assign(std::string(alarm), 0);
    const auto timeout = m_timeouts.find(alarm);
    m_ticksLeft.insert_or_assign(std::string(alarm), timeout == m_timeouts.end() ? ALARM_TIMEOUT_TICKS : timeout->second);
}

int EventSensors::ticksSince(std::string_view alarm) const
{
    const auto found = m_ticksSince.find(alarm);
    return found == m_ticksSince.end() ? NEVER_RAISED : found->second;
}

int EventSensors::ticksLeft(const ScriptMemory &memory, std::string_view alarm) const
{
    const auto found = m_ticksLeft.find(alarm);
    if (found == m_ticksLeft.end()) return 0;
    const auto value = memory.getVar(alarm);
    if (!value || *value == ScriptValue{0}) return 0; // a rule handled it this tick
    return std::max(found->second, 0);
}

void EventSensors::think(ScriptMemory &memory)
{
    for (auto &[alarm, ticks] : m_ticksSince) {
        ticks = std::min(ticks + 1, NEVER_RAISED);
    }
    for (auto it = m_ticksLeft.begin(); it != m_ticksLeft.end();) {
        const auto value = memory.getVar(it->first);
        const bool handled = !value || *value == ScriptValue{0};
        if (!handled && --it->second <= 0) {
            memory.setVar(it->first, ScriptValue{0});
        }
        if (handled || it->second <= 0) {
            it = m_ticksLeft.erase(it);
        } else {
            ++it;
        }
    }
}

}
