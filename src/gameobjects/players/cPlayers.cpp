/**
 * @file cPlayers.cpp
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

#include "cPlayer.h"
#include "cPlayers.h"
#include "building/cItemBuilder.h"
#include "controls/cGameControlsContext.h"
#include "controls/cMouse.h"
#include "gameobjects/structures/cOrderProcesser.h"
#include "brains/cPlayerBrain.h"
#include "sidebar/cBuildingListUpdater.h"
#include "sidebar/cSideBar.h"
#include "sidebar/cSideBarFactory.h"
#include "brains/cPlayerBrainSkirmish.h"
#include "brains/cPlayerBrainRules.h"
#include "brains/superweapon/cPlayerBrainFremenSuperWeapon.h"
#include "brains/cPlayerBrainSandworm.h"
#include "game/cGameSettings.h"
#include "include/sGameServices.h"
#include "include/sDataCampaign.h"
#include "definitions.h"
#include "context/GameContext.hpp"

#include "cHousesInfo.h"
#include "include/sGameEvent.h"

cPlayers::cPlayers()
{
    for (int i = 0; i < MAX_PLAYERS_CAPACITY; i++) {
        m_players[i] = new cPlayer();
    }
}

void cPlayers::serviceInit(sGameServices* services)
{
    d2tm_assert(services != nullptr);

    for (int i = 0; i < MAX_PLAYERS_CAPACITY; i++) {
        m_players[i]->serviceInit(services);
    }
}

cPlayers::~cPlayers() {
    for (int i = 0; i < MAX_PLAYERS_CAPACITY; i++) {
        delete m_players[i];
        m_players[i] = nullptr;
    }
}

cPlayer* cPlayers::operator[](int index) {
    d2tm_assert(index >= 0 && index < MAX_PLAYERS_CAPACITY && "cPlayers::operator[] out of bounds");
    return m_players[index];
}

const cPlayer* cPlayers::operator[](int index) const {
    d2tm_assert(index >= 0 && index < MAX_PLAYERS_CAPACITY && "cPlayers::operator[] const out of bounds");
    return m_players[index];
}

cPlayer* cPlayers::getPlayer(int index) {
    d2tm_assert(index >= 0 && index < MAX_PLAYERS_CAPACITY && std::format("cPlayers::getPlayer out of bounds: {}\n\n", index).c_str());
    if (index < 0 || index >= MAX_PLAYERS_CAPACITY) {
        return nullptr;
    }
    return m_players[index];
}

const cPlayer* cPlayers::getPlayer(int index) const {
    d2tm_assert(index >= 0 && index < MAX_PLAYERS_CAPACITY && "cPlayers::getPlayer const out of bounds");
    if (index < 0 || index >= MAX_PLAYERS_CAPACITY) {
        return nullptr;
    }
    return m_players[index];
}

cPlayer* cPlayers::getHumanPlayer() {
    return m_players[0];  // HUMAN is typically player 0
}

const cPlayer* cPlayers::getHumanPlayer() const {
    return m_players[0];  // HUMAN is typically player 0
}

void cPlayers::setupPlayers(cHousesInfo* housesInfo)
{
    d2tm_assert(housesInfo != nullptr);
    for (int i = 0; i < MAX_PLAYERS_CAPACITY; i++) {
        m_players[i]->init(i, nullptr);
        m_players[i]->setHousesInfo(housesInfo);
    }
}

void cPlayers::setupRuntimePlayerComponents(cSideBarFactory* sideBarFactory, cMouse* mouse, int techLevel, sGameServices* services)
{
    d2tm_assert(sideBarFactory != nullptr);
    d2tm_assert(mouse != nullptr);
    d2tm_assert(services != nullptr);

    for (int i = HUMAN; i < MAX_PLAYERS_CAPACITY; i++) {
        cPlayer* player = m_players[i];

        auto buildingListUpdater = std::make_unique<cBuildingListUpdater>(player);
        buildingListUpdater->serviceInit(services);
        auto itemBuilder = std::make_unique<cItemBuilder>(player, buildingListUpdater.get());
        itemBuilder->serviceInit(services);
        player->setBuildingListUpdater(std::move(buildingListUpdater));
        player->setItemBuilder(std::move(itemBuilder));

        auto sidebar = sideBarFactory->createSideBar(player);
        sidebar->serviceInit(services);
        player->setSideBar(sidebar);

        auto orderProcesser = std::make_unique<cOrderProcesser>(player);
        orderProcesser->serviceInit(services);
        player->setOrderProcesser(std::move(orderProcesser));

        auto gameControlsContext = std::make_unique<cGameControlsContext>(player, mouse);
        gameControlsContext->serviceInit(services);
        player->setGameControlsContext(std::move(gameControlsContext));

        player->setTechLevel(techLevel);
    }
}

void cPlayers::onNotifyGameEvent(const s_GameEvent& event)
{
    for (auto& player : m_players) {
        player->onNotifyGameEvent(event);
    }
}

void cPlayers::evaluateStillAliveForAI()
{
    for (int i = 1; i < MAX_PLAYERS_CAPACITY; i++) {
        m_players[i]->evaluateStillAlive();
    }
}

void cPlayers::destroyAllegroBitmaps()
{
    for (auto& player : m_players) {
        player->destroyAllegroBitmaps();
    }
}

void cPlayers::initPlayers(bool rememberHouse, cGameSettings* gameSettings, s_DataCampaign* dataCampaign, sGameServices* services)
{
    int maxThinkingAIs = MAX_PLAYERS_CAPACITY;
    if (gameSettings->isOneAi()) {
        maxThinkingAIs = 1;
    }

    for (int i = 0; i < MAX_PLAYERS_CAPACITY; i++) {
        cPlayer* pPlayer = m_players[i];

        houseID h = pPlayer->getHouse();

        std::unique_ptr<brains::cPlayerBrain> brain;
        bool autoSlabStructures = false;

        if (i > HUMAN && i < AI_CPU5) {
            // TODO: playing attribute? (from ai player class?)
            if (!gameSettings->isDisableAI()) {
                if (maxThinkingAIs > 0) {
                    if (gameSettings->isSkirmish() && gameSettings->isSkirmishRules()) {
                        brain = std::make_unique<brains::cPlayerBrainRules>(pPlayer, brains::cPlayerBrainRules::Rules::SKIRMISH);
                    }
                    else if (gameSettings->isSkirmish()) {
                        brain = std::make_unique<brains::cPlayerBrainSkirmish>(pPlayer);
                    }
                    else {
                        brain = std::make_unique<brains::cPlayerBrainRules>(pPlayer, brains::cPlayerBrainRules::Rules::CAMPAIGN, dataCampaign);
                        autoSlabStructures = true;  // campaign based AI's autoslab structures...
                    }
                }
            }
            maxThinkingAIs--;
        }
        else if (i == AI_CPU5) {
            brain = std::make_unique<brains::cPlayerBrainFremenSuperWeapon>(pPlayer);
        }
        else if (i == AI_CPU6) {
            brain = std::make_unique<brains::cPlayerBrainSandworm>(pPlayer);
        }

        if (brain) {
            brain->serviceInit(services);
        }
        pPlayer->init(i, std::move(brain));
        pPlayer->setAutoSlabStructures(autoSlabStructures);
        if (rememberHouse) {
            pPlayer->setHouse(h);
        }

        if (gameSettings->isSkirmish()) {
            pPlayer->setCredits(2500);
        }
    }
}
