/**
 * @file SkirmishMapText.hpp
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

#include "gameobjects/map/PreviewMap.hpp"

#include <optional>
#include <string>

// The text of a skirmish map in the skirmish .ini format ([SKIRMISH] and [MAP] sections), as it is saved to
// skirmish/<name>.ini and as GET_MAPS sends it. Pure logic: no file, no SDL.
// Returns nothing, and says why in error, when the map has no complete or known terrain.
std::optional<std::string> skirmishMapToText(const s_PreviewMap &map, std::string &error);
