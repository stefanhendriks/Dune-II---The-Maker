/**
 * @file AIRulesLoader.hpp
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

#include "gameobjects/players/brains/AIRule.hpp"

#include <string>
#include <vector>

// Reads AI rules from an INI file, every section is one rule:
//   [name]
//   WHEN [NOT] <condition> [AND ...]            a condition is a function(), "<value> < <value>",
//                                               "<value> IS <value>" or (<condition> [AND ...]).
//                                               A function() is also a value: TRUE or FALSE
//   DO <function>()                             or DO SET <variable> <value>
//   PRIORITY <number>
//   COOLDOWN <brain ticks> [TO <brain ticks>]
class AIRulesLoader {
public:
    // Returns false, and says why in errors, when the file or any of its rules can not be read
    bool load(const std::string& filename, std::vector<brains::AIRule>& rules, std::vector<std::string>& errors) const;
};
