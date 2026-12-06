/**
 * @file TechTreeLoader.hpp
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

#include <string>
#include <vector>

class TechTree;

// Reads the rules of one house from an ini file, for example techtree/Harkonnen.ini:
//
//   [SOLDIER]                    a unit or structure, the section name is the name used in units.ini / structures.ini
//   Building=BARRACKS            where it is built (required)
//   Needs=RADAR,IX               other structures the player must own (list, default none)
//   Upgrade=WOR_TROOPERS         upgrades that must be bought first (list, default none)
//   TechLevel=3                  tech level needed (default 1)
//
//   [UPGRADE_WOR_TROOPERS]       an upgrade: Building is the structure that is upgraded
//
// Sections or values it does not understand are described in errors, the section is then skipped.
class TechTreeLoader {
public:
    // Returns false when the file could not be opened or contains errors. All valid sections are in the tree.
    bool load(const std::string &filename, TechTree &tree, std::vector<std::string> &errors) const;
};
