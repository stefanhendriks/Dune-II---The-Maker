/**
 * @file cMentatState.h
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

#include "cGameState.h"
#include "gameobjects/players/HouseID.hpp"
#include "gameobjects/mentat/AbstractMentat.h"
#include <memory>
#include "iniSections.h"

struct s_DataCampaign;
class cReinforcements;
class ScenarioFlow;
class GameStateTransition;
class MentatFlow;
class MissionFlow;
class cGameSettings;
class ScenarioLoader;
class cMouse;
class cGameObjectContext;

enum class MentatMode {
    Briefing,
    WinBrief,
    LoseBrief
};

class cMentatState : public cGameState {
public:
    cMentatState(sGameServices* services, MentatMode mode, ScenarioLoader* scenarioLoader, s_DataCampaign* dataCampaign);
    ~cMentatState() override;

    void thinkFast() override;
    void draw() const override;

    void onNotifyMouseEvent(const s_MouseEvent &event) override;
    void onNotifyKeyboardEvent(const cKeyboardEvent &event) override;

    eGameStateType getType() override;
    void loadScenario(cReinforcements *reinforcements);
    void loadBriefing(int iScenarioFind, eScenarioIniSection iSectionFind);
    void prepareMentat(houseID house);
private:
    std::unique_ptr<AbstractMentat> m_mentat;

    s_DataCampaign* m_dataCampaign = nullptr;
    cGameSettings* m_settings = nullptr;
    ScenarioFlow* m_scenarioFlow = nullptr;
    GameStateTransition* m_stateTransitions = nullptr;
    MentatFlow* m_mentatFlow = nullptr;
    MissionFlow* m_missionFlow = nullptr;
    cMouse* m_mouse = nullptr;
    cGameObjectContext* m_objects = nullptr;
    cReinforcements* m_reinforcements = nullptr;
    ScenarioLoader* m_scenarioLoader = nullptr;
    MentatMode m_mode;
    houseID m_house;
    bool m_allowMissionSelect;
};