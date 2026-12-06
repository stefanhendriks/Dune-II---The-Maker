/**
 * @file cMentatState.cpp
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

#include "gamestates/cMentatState.h"
#include "gameobjects/players/HouseID.hpp"
#include "controls/eMouseTile.h"
#include "gameobjects/mentat/AtreidesMentat.h"
#include "gameobjects/mentat/HarkonnenMentat.h"
#include "gameobjects/mentat/OrdosMentat.h"
#include "gameobjects/mentat/BeneMentat.h"
#include "gameobjects/mentat/SardaukarMentat.h"
#include "context/GameContext.hpp"
#include "context/cGameObjectContext.h"
#include "game/cGameSettings.h"
#include "game/ScenarioFlow.hpp"
#include "game/MissionFlow.hpp"
#include "controls/cMouse.h"
#include "utils/ScenarioLoader.hpp"
#include "iniSections.h"
#include "utils/RNG.hpp"
#include "gameobjects/players/cPlayer.h"
#include "include/sDataCampaign.h"

#include "include/cAssert.h"
#include "include/sGameServices.h"

cMentatState::cMentatState(sGameServices* services, MentatMode mode, ScenarioLoader* scenarioLoader, s_DataCampaign* dataCampaign)
    : cGameState(services),
      m_dataCampaign(dataCampaign),
      m_settings(services->settings),
      m_scenarioFlow(services->scenarioFlow),
      m_stateTransitions(services->stateTransitions),
      m_mentatFlow(services->mentatFlow),
      m_missionFlow(services->missionFlow),
      m_mouse(services->mouse),
      m_objects(services->objects),
      m_reinforcements(services->reinforcements),
      m_scenarioLoader(scenarioLoader),
      m_mode(mode),
      m_house(dataCampaign->housePlayer),
      m_allowMissionSelect(false)
{
    d2tm_assert(services != nullptr);
    d2tm_assert(m_dataCampaign != nullptr);
    d2tm_assert(m_settings != nullptr);
    d2tm_assert(m_scenarioFlow != nullptr);
    d2tm_assert(m_stateTransitions != nullptr);
    d2tm_assert(m_mentatFlow != nullptr);
    d2tm_assert(m_missionFlow != nullptr);
    d2tm_assert(m_objects != nullptr);
    d2tm_assert(m_reinforcements != nullptr);
    d2tm_assert(m_scenarioLoader != nullptr);
    prepareMentat(m_house);
}

cMentatState::~cMentatState()
{}

eGameStateType cMentatState::getType()
{
    return eGameStateType::GAMESTATE_MENTAT;
}

void cMentatState::prepareMentat(houseID house)
{
    // this state is cached, so decide per use (not at construction) whether a skirmish game is active
    m_allowMissionSelect = !m_settings->isSkirmish();
    auto* humanPlayer = m_objects->getPlayer(HUMAN);
    house = (m_house > houseID::GENERALHOUSE) ? m_house : humanPlayer->getHouse();
    switch (m_mode) {
        case MentatMode::Briefing:
            if (house == houseID::ATREIDES)
                m_mentat = std::make_unique<AtreidesMentat>(m_ctx, m_settings, m_stateTransitions, m_mentatFlow, m_allowMissionSelect);
            else if (house == houseID::HARKONNEN)
                m_mentat = std::make_unique<HarkonnenMentat>(m_ctx, m_settings, m_stateTransitions, m_mentatFlow, m_allowMissionSelect);
            else if (house == houseID::ORDOS)
                m_mentat = std::make_unique<OrdosMentat>(m_ctx, m_settings, m_stateTransitions, m_mentatFlow, m_allowMissionSelect);
            else if (house == houseID::SARDAUKAR)
                m_mentat = std::make_unique<SardaukarMentat>(m_ctx, m_settings, m_stateTransitions, m_mentatFlow, m_allowMissionSelect);
            else 
                m_mentat = std::make_unique<BeneMentat>(m_ctx, m_settings, m_stateTransitions, m_missionFlow, humanPlayer, m_dataCampaign);
            m_missionFlow->init();
            m_scenarioFlow->setupPlayers();
            m_scenarioLoader->loadScenario(m_mentat.get(), m_reinforcements,m_dataCampaign);
            m_scenarioLoader->loadBriefing(house, m_dataCampaign->region, eScenarioIniSection::BRIEFING, m_mentat.get());
            break;
        case MentatMode::WinBrief:
            if (house == houseID::ATREIDES)
                m_mentat = std::make_unique<AtreidesMentat>(m_ctx, m_settings, m_stateTransitions, m_mentatFlow, m_allowMissionSelect);
            else if (house == houseID::HARKONNEN)
                m_mentat = std::make_unique<HarkonnenMentat>(m_ctx, m_settings, m_stateTransitions, m_mentatFlow, m_allowMissionSelect);
            else if (house == houseID::ORDOS) 
                m_mentat = std::make_unique<OrdosMentat>(m_ctx, m_settings, m_stateTransitions, m_mentatFlow, m_allowMissionSelect);
            else if (house == houseID::SARDAUKAR)
                m_mentat = std::make_unique<SardaukarMentat>(m_ctx, m_settings, m_stateTransitions, m_mentatFlow, m_allowMissionSelect);
            else 
                m_mentat = std::make_unique<BeneMentat>(m_ctx, m_settings, m_stateTransitions, m_missionFlow, humanPlayer, m_dataCampaign);
            
            if (RNG::rnd(100) < 50)
                m_mentat->loadScene("win01");
            else
                m_mentat->loadScene("win02");
            m_scenarioLoader->loadBriefing(house, m_dataCampaign->region, eScenarioIniSection::WIN, m_mentat.get());
            break;
        case MentatMode::LoseBrief:
            if (house == houseID::ATREIDES) 
                m_mentat = std::make_unique<AtreidesMentat>(m_ctx, m_settings, m_stateTransitions, m_mentatFlow, m_allowMissionSelect);
            else if (house == houseID::HARKONNEN)
                m_mentat = std::make_unique<HarkonnenMentat>(m_ctx, m_settings, m_stateTransitions, m_mentatFlow, m_allowMissionSelect);
            else if (house == houseID::ORDOS)
                m_mentat = std::make_unique<OrdosMentat>(m_ctx, m_settings, m_stateTransitions, m_mentatFlow, m_allowMissionSelect);
            else if (house == houseID::SARDAUKAR)
                m_mentat = std::make_unique<SardaukarMentat>(m_ctx, m_settings, m_stateTransitions, m_mentatFlow, m_allowMissionSelect);
            else 
                m_mentat = std::make_unique<BeneMentat>(m_ctx, m_settings, m_stateTransitions, m_missionFlow, humanPlayer, m_dataCampaign);
            
            if (RNG::rnd(100) < 50)
                m_mentat->loadScene("lose01");
            else
                m_mentat->loadScene("lose02");
            
            m_scenarioLoader->loadBriefing(house, m_dataCampaign->region, eScenarioIniSection::LOSE, m_mentat.get());
            break;
    }
    m_mentat->speak();
}

void cMentatState::thinkFast()
{
    if (m_mentat) m_mentat->think();
}

void cMentatState::draw() const
{
    m_mouse->setTile(eMouseTile::NORMAL);
    if (m_mentat) m_mentat->draw();
    m_mouse->draw();
}

void cMentatState::onNotifyMouseEvent(const s_MouseEvent &event)
{
    if (m_mentat) m_mentat->onNotifyMouseEvent(event);
}

void cMentatState::onNotifyKeyboardEvent(const cKeyboardEvent &event)
{
    if (m_mentat) m_mentat->onNotifyKeyboardEvent(event);
}

void cMentatState::loadScenario(cReinforcements *reinforcements)
{
    m_scenarioLoader->loadScenario(m_mentat.get(), reinforcements, m_dataCampaign);
}

void cMentatState::loadBriefing(int iScenarioFind, eScenarioIniSection iSectionFind)
{
    m_scenarioLoader->loadBriefing(m_dataCampaign->housePlayer, iScenarioFind, iSectionFind, m_mentat.get());
}