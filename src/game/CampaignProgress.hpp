/**
 * @file CampaignProgress.hpp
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

#include <array>
#include "gameobjects/players/HouseID.hpp"
#include <cstddef>
#include <filesystem>
#include <string>

enum class CampaignProgressLoadResult {
    NotFound,
    Loaded,
    Invalid
};

class CampaignProgress {
public:
    static constexpr int FIRST_MISSION = 1;
    static constexpr int LAST_MISSION = 9;
    static constexpr int COMPLETED = LAST_MISSION + 1;

    explicit CampaignProgress(std::filesystem::path filePath);

    CampaignProgressLoadResult load(std::string& error);
    bool save(std::string& error) const;

    int nextMission(houseID house) const;
    int highestUnlockedMission(houseID house) const;
    // True when real progress has reached this mission (the first one is always open)
    bool isMissionUnlocked(houseID house, int mission) const;
    static bool supportsHouse(houseID house);
    bool markStarted(houseID house);
    bool recordMissionVictory(houseID house, int mission);

private:
    static std::size_t houseIndex(houseID house);

    std::filesystem::path m_filePath;
    std::array<int, 4> m_nextMission{};
};
