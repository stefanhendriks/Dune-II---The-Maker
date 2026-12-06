/**
 * @file cTellHouseState.cpp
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

#include "gamestates/cTellHouseState.h"
#include "gameobjects/players/HouseID.hpp"
#include "controls/eMouseTile.h"
#include "gameobjects/mentat/BeneMentat.h"
#include "utils/ScenarioLoader.hpp"
#include "controls/cMouse.h"
#include "iniSections.h"
#include "include/sDataCampaign.h"
#include "context/AudioContext.hpp"
#include "context/GameContext.hpp"
#include "context/cGameObjectContext.h"
#include "include/definitions.h"

#include "include/cAssert.h"
#include "utils/Log.h"
#include "game/MissionFlow.hpp"
#include "include/sGameServices.h"

cTellHouseState::cTellHouseState(sGameServices* services, ScenarioLoader *scenarioLoader, s_DataCampaign* dataCampaign)
    : cGameState(services),
    m_house(dataCampaign->housePlayer),
    m_dataCampaign(dataCampaign),
    m_scenarioLoader(scenarioLoader)
{
    d2tm_assert(services != nullptr);
    d2tm_assert(m_scenarioLoader != nullptr);
    d2tm_assert(dataCampaign != nullptr);
    m_mouse = services->mouse;
    d2tm_assert(m_mouse != nullptr);
    m_audioContext = services->ctx->getAudioContext();
    m_atreidesSound = m_audioContext->indexOf("SOUND_ATREIDES");
    m_harkonnenSound = m_audioContext->indexOf("SOUND_HARKONNEN");
    m_ordosSound = m_audioContext->indexOf("SOUND_ORDOS");
    m_settings = services->settings;
    m_stateTransitions = services->stateTransitions;
    d2tm_assert(m_stateTransitions != nullptr);
    m_missionFlow = services->missionFlow;
    d2tm_assert(m_missionFlow != nullptr);
    d2tm_assert(m_settings != nullptr);
    m_humanPlayer = services->objects->getPlayer(HUMAN);
    prepareMentat(m_house);
}

cTellHouseState::~cTellHouseState()
{}

eGameStateType cTellHouseState::getType()
{
     return eGameStateType::GAMESTATE_TELLHOUSE; 
}

void cTellHouseState::prepareMentat(houseID house)
{
    m_house = house;
    m_mentat = std::make_unique<BeneMentat>(m_ctx, m_settings, m_stateTransitions, m_missionFlow, m_humanPlayer, m_dataCampaign);
    m_mentat->setHouse(house);

    if (house == houseID::ATREIDES) {
        m_audioContext->playSound(m_atreidesSound);
        m_scenarioLoader->loadBriefing(houseID::ATREIDES, 0, eScenarioIniSection::DESCRIPTION, m_mentat.get());
        m_mentat->loadScene("platr");
    } else if (house == houseID::HARKONNEN) {
        m_audioContext->playSound(m_harkonnenSound);
        m_scenarioLoader->loadBriefing(houseID::HARKONNEN, 0, eScenarioIniSection::DESCRIPTION, m_mentat.get());
        m_mentat->loadScene("plhar");
    } else if (house == houseID::ORDOS) {
        m_audioContext->playSound(m_ordosSound);
        m_scenarioLoader->loadBriefing(houseID::ORDOS, 0, eScenarioIniSection::DESCRIPTION, m_mentat.get());
        m_mentat->loadScene("plord");
    } else if (house == houseID::SARDAUKAR) {
        //m_audioContext->playSound(SOUND_SARDAUKAR);
        m_scenarioLoader->loadBriefing(houseID::SARDAUKAR, 0, eScenarioIniSection::DESCRIPTION, m_mentat.get());
        //m_mentat->loadScene("plsar");
    } else {
        Logger::warn(COMP_GAMERULES, "cTellHouseState::prepareMentat", "called with an invalid house value: {}", house);
        m_mentat->setSentence(0, "Looks like you choose an unknown house");
    }
    m_mentat->speak();
}

void cTellHouseState::thinkFast()
{
    if (m_mentat) m_mentat->think();
}

void cTellHouseState::draw() const
{
    m_mouse->setTile(eMouseTile::NORMAL);
    if (m_mentat) m_mentat->draw();
    m_mouse->draw();
}

void cTellHouseState::onNotifyMouseEvent(const s_MouseEvent &event)
{
    if (m_mentat) m_mentat->onNotifyMouseEvent(event);
}

void cTellHouseState::onNotifyKeyboardEvent(const cKeyboardEvent &event)
{
    if (m_mentat) m_mentat->onNotifyKeyboardEvent(event);
}