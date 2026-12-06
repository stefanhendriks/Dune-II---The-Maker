/**
 * @file cTellHouseState.h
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
#include "utils/AudioID.hpp"
#include "gameobjects/mentat/AbstractMentat.h"

#include <memory>

struct s_DataCampaign;
class cMouse;
class ScenarioLoader;
class AudioContext;
class cGameSettings;
class cPlayer;
class GameStateTransition;
class MissionFlow;

class cTellHouseState : public cGameState {
public:
    cTellHouseState(sGameServices* services, ScenarioLoader *scenarioLoader, s_DataCampaign* dataCampaign);
    ~cTellHouseState() override;

    void thinkFast() override;
    void draw() const override;

    void onNotifyMouseEvent(const s_MouseEvent &event) override;
    void onNotifyKeyboardEvent(const cKeyboardEvent &event) override;

    eGameStateType getType() override;
    void prepareMentat(houseID house);

private:
    std::unique_ptr<AbstractMentat> m_mentat;
    houseID m_house = houseID::INVALID;
    s_DataCampaign* m_dataCampaign = nullptr;
    cMouse* m_mouse = nullptr;
    ScenarioLoader* m_scenarioLoader = nullptr;
    AudioContext* m_audioContext = nullptr;
    audioID m_atreidesSound = audioID::invalid;
    audioID m_harkonnenSound = audioID::invalid;
    audioID m_ordosSound = audioID::invalid;
    cGameSettings* m_settings = nullptr;
    GameStateTransition* m_stateTransitions = nullptr;
    MissionFlow* m_missionFlow = nullptr;
    cPlayer* m_humanPlayer = nullptr;
};