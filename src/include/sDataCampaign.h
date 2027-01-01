/**
 * @file sDataCampaign.h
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

#include "gameobjects/players/HouseID.hpp"

static constexpr int LAST_CAMPAIGN_MISSION = 9;

struct s_DataCampaign {
    houseID housePlayer = houseID::INVALID;
    int region;                   // what region is selected?
    int mission;		            // what mission are we playing?
    bool zooMap = false;            // load the developer zoo map instead of the scenario of the region
};