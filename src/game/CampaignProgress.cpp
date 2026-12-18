/**
 * @file CampaignProgress.cpp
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

#include "game/CampaignProgress.hpp"
#include "gameobjects/players/HouseID.hpp"

#include "include/definitions.h"
#include "utils/cIniFile.h"
#include "utils/Log.h"

#include <algorithm>
#include <charconv>
#include <stdexcept>
#include <utility>

namespace {
constexpr std::size_t HOUSE_COUNT = 4;
constexpr std::array<const char*, HOUSE_COUNT> HOUSE_SECTIONS = {"Atreides", "Harkonnen", "Ordos", "Sardaukar"};
constexpr const char* MISSION_KEY = "mission";
constexpr const char* SIGNATURE_KEY = "signature";
constexpr const char* VERSION_KEY = "version";
constexpr int SAVE_VERSION = 1;
constexpr const char* SAVE_SIGNATURE = "D2TM_CAMPAIGN_PROGRESS";
constexpr const char* GENERAL_SECTION = "general";

// cIniFile expects UTF-8 file names, path::string() would give the ANSI code page on Windows
std::string utf8FileName(const std::filesystem::path& path)
{
    const std::u8string name = path.u8string();
    return std::string(name.begin(), name.end());
}
}

CampaignProgress::CampaignProgress(std::filesystem::path filePath) :
    m_filePath(std::move(filePath))
{
}

CampaignProgressLoadResult CampaignProgress::load(std::string& error)
{
    std::error_code filesystemError;
    const bool fileExists = std::filesystem::exists(m_filePath, filesystemError);
    if (filesystemError) {
        error = "Could not check campaign progress file: " + filesystemError.message();
        return CampaignProgressLoadResult::Invalid;
    }
    if (!fileExists) {
        m_nextMission.fill(0);
        return CampaignProgressLoadResult::NotFound;
    }

    cIniFile ini;
    if (!ini.load(utf8FileName(m_filePath))) {
        error = "Could not open campaign progress file";
        Logger::warn(COMP_GAMERULES, "CampaignProgress::load", "{}, it is left in place and the next save will overwrite it", m_filePath.string());
        return CampaignProgressLoadResult::Invalid;
    }

    // Keep the unusable file as .old so the next save does not overwrite it
    const auto rejectFile = [&](const std::string& reason) {
        error = reason;
        std::error_code renameError;
        std::filesystem::path backupPath = m_filePath;
        backupPath.replace_extension(".old");
        if (std::filesystem::exists(backupPath)) {
            Logger::warn(COMP_GAMERULES, "CampaignProgress::load", "{} already exists and will be replaced", backupPath.string());
        }
        std::filesystem::rename(m_filePath, backupPath, renameError);
        if (renameError) {
            error += " (could not rename it to " + backupPath.string() + ": " + renameError.message() + ")";
        } else {
            error += " (renamed to " + backupPath.string() + ")";
        }
        return CampaignProgressLoadResult::Invalid;
    };

    if (!ini.hasSection(GENERAL_SECTION)) {
        return rejectFile("Campaign progress file has no general section");
    }
    const cSection general = ini.getSection(GENERAL_SECTION);
    // files written before the keys became lower case used SAVE_SIGNATURE and SAVE_VERSION
    const bool legacyKeys = !general.hasValue(SIGNATURE_KEY);
    const std::string signature = general.getStringValue(legacyKeys ? "SAVE_SIGNATURE" : SIGNATURE_KEY);
    const int version = general.getInt(legacyKeys ? "SAVE_VERSION" : VERSION_KEY);
    if (signature != SAVE_SIGNATURE || version != SAVE_VERSION) {
        return rejectFile("Campaign progress file has an invalid signature or version");
    }

    // A missing section or key means no progress yet, so items can be added to the file later on
    std::array<int, HOUSE_COUNT> loadedProgress{};
    for (std::size_t i = 0; i < HOUSE_COUNT; i++) {
        if (!ini.hasSection(HOUSE_SECTIONS[i])) continue;
        const cSection section = ini.getSection(HOUSE_SECTIONS[i]);
        if (!section.getData().empty()) {
            Logger::warn(COMP_GAMERULES, "CampaignProgress::load", "Ignoring {} unrecognized line(s) in section {}, e.g. a key without a value",
                         section.getData().size(), HOUSE_SECTIONS[i]);
        }
        if (!section.hasValue(MISSION_KEY)) continue;

        const std::string value = section.getStringValue(MISSION_KEY);
        int mission = 0;
        const auto [end, ec] = std::from_chars(value.data(), value.data() + value.size(), mission);
        if (ec != std::errc() || end != value.data() + value.size() || mission < 0 || mission > COMPLETED) {
            return rejectFile("Campaign progress file contains an invalid mission number");
        }
        loadedProgress[i] = mission;
    }

    m_nextMission = loadedProgress;
    return CampaignProgressLoadResult::Loaded;
}

bool CampaignProgress::save(std::string& error) const
{
    std::error_code filesystemError;
    std::filesystem::create_directories(m_filePath.parent_path(), filesystemError);
    if (filesystemError) {
        error = "Could not create campaign progress directory: " + filesystemError.message();
        return false;
    }

    cIniFile ini;
    ini.setValue(GENERAL_SECTION, SIGNATURE_KEY, SAVE_SIGNATURE);
    ini.setValue(GENERAL_SECTION, VERSION_KEY, std::to_string(SAVE_VERSION));
    for (std::size_t i = 0; i < HOUSE_COUNT; i++) {
        ini.setValue(HOUSE_SECTIONS[i], MISSION_KEY, std::to_string(m_nextMission[i]));
    }

    // write to a temporary file first, so a crash while writing cannot leave a half written progress file
    std::filesystem::path tempPath = m_filePath;
    tempPath += ".tmp";
    if (!ini.save(utf8FileName(tempPath))) {
        error = "Could not write campaign progress file";
        return false;
    }
    std::filesystem::rename(tempPath, m_filePath, filesystemError);
    if (filesystemError) {
        error = "Could not replace campaign progress file: " + filesystemError.message();
        return false;
    }
    return true;
}

int CampaignProgress::nextMission(houseID house) const
{
    return m_nextMission[houseIndex(house)];
}

int CampaignProgress::highestUnlockedMission(houseID house) const
{
    const int next = nextMission(house);
    return std::min(next, LAST_MISSION);
}

bool CampaignProgress::isMissionUnlocked(houseID house, int mission) const
{
    return mission <= std::max(FIRST_MISSION, highestUnlockedMission(house));
}

bool CampaignProgress::supportsHouse(houseID house)
{
    return house == houseID::ATREIDES || house == houseID::HARKONNEN || house == houseID::ORDOS || house == houseID::SARDAUKAR;
}

bool CampaignProgress::markStarted(houseID house)
{
    int& next = m_nextMission[houseIndex(house)];
    if (next != 0) {
        return false;
    }

    next = FIRST_MISSION;
    return true;
}

bool CampaignProgress::recordMissionVictory(houseID house, int mission)
{
    if (mission < FIRST_MISSION || mission > LAST_MISSION) {
        throw std::invalid_argument("Campaign mission is outside the valid range");
    }

    int& next = m_nextMission[houseIndex(house)];
    const int nextAfterVictory = mission + 1;
    if (next >= nextAfterVictory) {
        return false;
    }

    next = nextAfterVictory;
    return true;
}

std::size_t CampaignProgress::houseIndex(houseID house)
{
    switch (house) {
        case houseID::ATREIDES:
            return 0;
        case houseID::HARKONNEN:
            return 1;
        case houseID::ORDOS:
            return 2;
        case houseID::SARDAUKAR:
            return 3;
        default:
            throw std::invalid_argument("Campaign progress is not supported for this house");
    }
}
