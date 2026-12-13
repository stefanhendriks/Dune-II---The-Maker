/**
 * @file CampaignMapText.hpp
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

#include <optional>
#include <span>
#include <string>

// The text of the map of a campaign mission, in the skirmish .ini format (see skirmishMapToText), so a viewer can show it
// like a skirmish map. `terrain` holds the terrain type per cell of the map being played (width * height cells, row by row).
// Title is "campaign", author "D2TM" and the description names the mission. Pure logic: no file, no SDL.
// Returns nothing, and says why in error, when the terrain is incomplete or has an unknown value.
std::optional<std::string> campaignMapToText(int width, int height, std::span<const int> terrain, int mission, std::string &error);
