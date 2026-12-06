/**
 * @file TechTreeKind.hpp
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

// Which rules a player follows: the strict tech tree of human players (and skirmish AI), or the
// campaign tree of the computer players in a campaign mission, which only rebuild their base.
enum class TechTreeKind {
    PLAYER,
    CAMPAIGN
};
