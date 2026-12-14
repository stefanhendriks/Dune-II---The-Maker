/**
 * @file ScriptMemory.hpp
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

#include <functional>
#include <map>
#include <optional>
#include <string>
#include <string_view>

namespace brains {

// a number; TRUE is 1 and FALSE is 0
enum class ScriptValue : int {};

// The variables of the rules of one brain
class ScriptMemory {
public:
    void setVar(std::string_view name, ScriptValue value);

    // empty when the variable was never set
    std::optional<ScriptValue> getVar(std::string_view name) const;

    void clearScriptVars();

    // all variables that were set, by name
    const std::map<std::string, ScriptValue, std::less<>> &vars() const { return m_vars; }

private:
    std::map<std::string, ScriptValue, std::less<>> m_vars;
};

}
