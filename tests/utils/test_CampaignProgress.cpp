#include <catch2/catch_test_macros.hpp>

#include "game/CampaignProgress.hpp"
#include "gameobjects/players/HouseID.hpp"
#include "include/definitions.h"

#include <chrono>
#include <filesystem>
#include <fstream>
#include <string>

namespace {
class TemporaryDirectory {
public:
    TemporaryDirectory()
    {
        const auto timestamp = std::chrono::steady_clock::now().time_since_epoch().count();
        m_path = std::filesystem::temp_directory_path() / ("d2tm_campaign_progress_" + std::to_string(timestamp));
        std::filesystem::create_directories(m_path);
    }

    ~TemporaryDirectory()
    {
        std::filesystem::remove_all(m_path);
    }

    const std::filesystem::path& path() const
    {
        return m_path;
    }

private:
    std::filesystem::path m_path;
};
}

TEST_CASE("CampaignProgress tracks independent campaigns and persists unlocked missions", "[campaign]")
{
    TemporaryDirectory directory;
    const auto file = directory.path() / "progress.ini";
    CampaignProgress progress(file);

    std::string error;
    REQUIRE(progress.load(error) == CampaignProgressLoadResult::NotFound);
    REQUIRE(progress.nextMission(houseID::ATREIDES) == 0);
    REQUIRE(progress.nextMission(houseID::HARKONNEN) == 0);
    REQUIRE(progress.nextMission(houseID::ORDOS) == 0);

    REQUIRE(progress.markStarted(houseID::ATREIDES));
    REQUIRE(progress.recordMissionVictory(houseID::ATREIDES, 1));
    REQUIRE(progress.recordMissionVictory(houseID::ATREIDES, 2));
    REQUIRE(progress.markStarted(houseID::HARKONNEN));
    REQUIRE(progress.recordMissionVictory(houseID::HARKONNEN, 1));
    REQUIRE(progress.markStarted(houseID::ORDOS));

    REQUIRE(progress.nextMission(houseID::ATREIDES) == 3);
    REQUIRE(progress.highestUnlockedMission(houseID::ATREIDES) == 3);
    REQUIRE(progress.nextMission(houseID::HARKONNEN) == 2);
    REQUIRE(progress.highestUnlockedMission(houseID::HARKONNEN) == 2);
    REQUIRE(progress.nextMission(houseID::ORDOS) == 1);

    REQUIRE(progress.save(error));

    CampaignProgress loaded(file);
    REQUIRE(loaded.load(error) == CampaignProgressLoadResult::Loaded);
    REQUIRE(loaded.nextMission(houseID::ATREIDES) == 3);
    REQUIRE(loaded.nextMission(houseID::HARKONNEN) == 2);
    REQUIRE(loaded.nextMission(houseID::ORDOS) == 1);
}

TEST_CASE("CampaignProgress keeps unlocked missions when replaying an earlier mission", "[campaign]")
{
    TemporaryDirectory directory;
    CampaignProgress progress(directory.path() / "progress.ini");
    REQUIRE(progress.markStarted(houseID::ORDOS));
    REQUIRE(progress.recordMissionVictory(houseID::ORDOS, 3));

    REQUIRE_FALSE(progress.recordMissionVictory(houseID::ORDOS, 1));
    REQUIRE(progress.nextMission(houseID::ORDOS) == 4);
}

TEST_CASE("CampaignProgress reports which missions real progress has unlocked", "[campaign]")
{
    TemporaryDirectory directory;
    CampaignProgress progress(directory.path() / "progress.ini");

    REQUIRE(progress.isMissionUnlocked(houseID::ATREIDES, CampaignProgress::FIRST_MISSION));
    REQUIRE_FALSE(progress.isMissionUnlocked(houseID::ATREIDES, 2));

    REQUIRE(progress.recordMissionVictory(houseID::ATREIDES, 3));
    REQUIRE(progress.isMissionUnlocked(houseID::ATREIDES, 4));
    REQUIRE_FALSE(progress.isMissionUnlocked(houseID::ATREIDES, 5));
}

TEST_CASE("CampaignProgress marks the campaign complete and unlocks every mission", "[campaign]")
{
    TemporaryDirectory directory;
    CampaignProgress progress(directory.path() / "progress.ini");

    REQUIRE(progress.recordMissionVictory(houseID::HARKONNEN, CampaignProgress::LAST_MISSION));
    REQUIRE(progress.nextMission(houseID::HARKONNEN) == CampaignProgress::COMPLETED);
    REQUIRE(progress.highestUnlockedMission(houseID::HARKONNEN) == CampaignProgress::LAST_MISSION);
}

TEST_CASE("CampaignProgress rejects invalid progress files without loading partial data", "[campaign]")
{
    TemporaryDirectory directory;
    const auto file = directory.path() / "progress.ini";
    {
        std::ofstream output(file);
        output << "[general]\nSAVE_SIGNATURE=D2TM_CAMPAIGN_PROGRESS\nSAVE_VERSION=1\n\n[Atreides]\nmission = 1\n\n[Harkonnen]\nmission = 99\n";
    }

    CampaignProgress progress(file);
    std::string error;
    REQUIRE(progress.load(error) == CampaignProgressLoadResult::Invalid);
    REQUIRE_FALSE(error.empty());
    REQUIRE(progress.nextMission(houseID::ATREIDES) == 0);
    REQUIRE(progress.nextMission(houseID::HARKONNEN) == 0);
    REQUIRE(progress.nextMission(houseID::ORDOS) == 0);

    REQUIRE_FALSE(std::filesystem::exists(file));
    REQUIRE(std::filesystem::exists(directory.path() / "progress.old"));
}

TEST_CASE("CampaignProgress tracks the Sardaukar campaign independently and persists it", "[campaign]")
{
    TemporaryDirectory directory;
    const auto file = directory.path() / "progress.ini";
    CampaignProgress progress(file);

    REQUIRE(CampaignProgress::supportsHouse(houseID::SARDAUKAR));
    REQUIRE(progress.markStarted(houseID::SARDAUKAR));
    REQUIRE(progress.recordMissionVictory(houseID::SARDAUKAR, 2));
    REQUIRE(progress.nextMission(houseID::SARDAUKAR) == 3);
    REQUIRE(progress.nextMission(houseID::ATREIDES) == 0);

    std::string error;
    REQUIRE(progress.save(error));
    CampaignProgress loaded(file);
    REQUIRE(loaded.load(error) == CampaignProgressLoadResult::Loaded);
    REQUIRE(loaded.nextMission(houseID::SARDAUKAR) == 3);
}

TEST_CASE("CampaignProgress saves one section per house", "[campaign]")
{
    TemporaryDirectory directory;
    const auto file = directory.path() / "progress.ini";
    CampaignProgress progress(file);
    REQUIRE(progress.markStarted(houseID::ATREIDES));

    std::string error;
    REQUIRE(progress.save(error));

    std::ifstream input(file);
    const std::string content((std::istreambuf_iterator<char>(input)), std::istreambuf_iterator<char>());
    REQUIRE(content.rfind("[general]\nsignature=D2TM_CAMPAIGN_PROGRESS\nversion=1\n\n[Atreides]", 0) == 0);
    REQUIRE(content.find("[Atreides]\nmission=1\n") != std::string::npos);
    REQUIRE(content.find("[Sardaukar]\nmission=0\n") != std::string::npos);
}

TEST_CASE("CampaignProgress still loads files with the upper case keys of earlier versions", "[campaign]")
{
    TemporaryDirectory directory;
    const auto file = directory.path() / "progress.ini";
    {
        std::ofstream output(file);
        output << "[general]\nSAVE_SIGNATURE=D2TM_CAMPAIGN_PROGRESS\nSAVE_VERSION=1\n\n[Ordos]\nmission=4\n";
    }

    CampaignProgress progress(file);
    std::string error;
    REQUIRE(progress.load(error) == CampaignProgressLoadResult::Loaded);
    REQUIRE(progress.nextMission(houseID::ORDOS) == 4);
}
