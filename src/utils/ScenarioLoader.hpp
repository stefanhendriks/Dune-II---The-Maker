/**
 * @file ScenarioLoader.hpp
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

#include <span>
#include <string>
#include "iniSections.h"
#include "gameobjects/players/HouseID.hpp"

class cRegion;
class cReinforcements;
class AbstractMentat;
class cSelectYourNextConquestState;
struct s_DataCampaign;
struct ScenarioData;

class cGameSettings;
class cGameObjectContext;
class cInfoContext;
class MissionFlow;
class cEventEmitter;
class cGameConditionChecker;
struct sGameServices;

// developer scenario (see resources/tools/zoomap), relative to bin/ in a checkout; not part of a release
inline constexpr const char* ZOO_MAP_FILE = "../resources/tools/zoomap/zoo.ini";

// Loads campaign scenarios, mentat briefings and region files into the game
class ScenarioLoader {
public:
    explicit ScenarioLoader(sGameServices* services);
    // Load original scenario ini file
    void loadScenario(AbstractMentat *pMentat, cReinforcements *reinforcements, s_DataCampaign *dataCampaign);
    // Load briefing for original scenario
    void loadBriefing(houseID iHouse, int iScenarioFind, eScenarioIniSection iSectionFind, AbstractMentat *pMentat);
    // Load regionfile for original scenario
    void loadRegionfile(std::span<cRegion> world, houseID iHouse, int iMission, cSelectYourNextConquestState *selectYourNextConquestState);

private:
    void populateScenario(const ScenarioData& data, AbstractMentat *pMentat, cReinforcements *reinforcements, houseID iHouse);
    int  findPlayerIdByHouse(houseID house) const;
    void INI_Scenario_SetupPlayers(int iHumanID, std::span<const int> iPl_credits, std::span<const houseID> iPl_house, std::span<const int> iPl_quota);

    cGameSettings* m_settings = nullptr;
    cGameObjectContext* m_objects = nullptr;
    cInfoContext* m_infos = nullptr;
    MissionFlow* m_missionFlow = nullptr;
    cEventEmitter* m_eventEmitter = nullptr;
    sGameServices* m_services = nullptr;
    cGameConditionChecker* m_gameConditionChecker = nullptr;
};
