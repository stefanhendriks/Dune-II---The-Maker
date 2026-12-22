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

// Reads an AI rule file, laid out like an INI file:
//   [Meta]                                      name = <text>
//   [StateVariables]                            <variable> = <value>, optional
//   [SquadTemplate: <name>]                     composition = <unit>:<count>, <unit>:<count>, ...
//   [Rule: <name>]                              one section per rule, without '=':
//   WHEN [NOT] <condition> [AND ...]            a condition is a function(), "<value> < <value>",
//                                               "<value> IS <value>" or (<condition> [AND ...]).
//                                               A function() is also a value: TRUE or FALSE
//   DO <function>()                             or DO SET <variable> <value>
//   PRIORITY <number>
//   COOLDOWN <brain ticks> [TO <brain ticks>]
//   THROTTLE <brain ticks>   (optional, ignored for a rule about a worm)
//   ONCE                                        optional: the rule is removed after it did its action one time
class AIRulesLoader {
public:
    // Returns false, and says why in errors, when the file or any of its sections can not be read
    bool load(const std::string& filename, brains::AIRuleSet& ruleSet, std::vector<std::string>& errors) const;
};
