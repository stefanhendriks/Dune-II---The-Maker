/**
 * @file ScriptMemory.cpp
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

#include "ScriptMemory.hpp"

namespace brains {

void ScriptMemory::setVar(std::string_view name, ScriptValue value)
{
    m_vars.insert_or_assign(std::string(name), value);
}

std::optional<ScriptValue> ScriptMemory::getVar(std::string_view name) const
{
    const auto found = m_vars.find(name);
    if (found == m_vars.end()) return std::nullopt;
    return found->second;
}

void ScriptMemory::clearScriptVars()
{
    m_vars.clear();
}

}
