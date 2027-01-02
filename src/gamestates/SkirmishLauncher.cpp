/**
 * @file SkirmishLauncher.cpp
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

#include "gamestates/SkirmishLauncher.hpp"
#include "include/PerfLog.hpp"
#include "gameobjects/players/HouseID.hpp"
#include "gameobjects/structures/StructureID.hpp"
#include "gameobjects/map/TerrainTypes.hpp"

#include "managers/cDrawManager.h"
#include "gameobjects/map/cMapCamera.h"
#include "gameobjects/map/cMapEditor.h"
#include "gameobjects/map/cPreviewMaps.h"
#include "gameobjects/map/SkirmishMapText.hpp"
#include "gameobjects/players/brains/cPlayerBrainSandworm.h"
#include "gameobjects/players/brains/cPlayerBrainSkirmish.h"
#include "gameobjects/players/brains/superweapon/cPlayerBrainFremenSuperWeapon.h"
#include "gameobjects/players/cPlayer.h"
#include "utils/Log.h"
#include "utils/RNG.hpp"
#include "context/AudioContext.hpp"
#include "context/cGameObjectContext.h"
#include "game/GameStateTransition.hpp"
#include "game/ScenarioFlow.hpp"
#include "game/cGameConditionChecker.h"
#include "include/sDataCampaign.h"
#include "gameobjects/units/cUnits.h"

#include <algorithm>
#include <format>
#include <utility>
#include <vector>
#include "include/cAssert.h"
#include "include/sGameServices.h"
#include "include/eGameState.h"
#include "game/cGameSettings.h"
#include "config.h"

SkirmishLauncher::SkirmishLauncher(sGameServices *services, AudioContext *audioContext, s_DataCampaign *dataCampaign, cPreviewMaps *previewMaps) :
    m_settings(services->settings),
    m_scenarioFlow(services->scenarioFlow),
    m_eventEmitter(services->eventEmitter),
    m_audioContext(audioContext),
    m_stateTransitions(services->stateTransitions),
    m_mapCamera(services->mapCamera),
    m_gameConditionChecker(services->gameConditionChecker),
    m_objects(services->objects),
    m_services(services),
    m_dataCampaign(dataCampaign),
    m_previewMaps(previewMaps)
{
    d2tm_assert(m_settings != nullptr);
    d2tm_assert(m_scenarioFlow != nullptr);
    d2tm_assert(m_eventEmitter != nullptr);
    d2tm_assert(m_audioContext != nullptr);
    d2tm_assert(m_stateTransitions != nullptr);
    d2tm_assert(m_mapCamera != nullptr);
    d2tm_assert(m_gameConditionChecker != nullptr);
    d2tm_assert(m_objects != nullptr);
    d2tm_assert(m_dataCampaign != nullptr);
}

std::vector<unitTypeID> SkirmishLauncher::getEligibleStartingUnitTypes(int forTechLevel) const
{
    // Minimum tech level required for each starting-unit type, matching the
    // structure prerequisites (cBuildingListUpdater) and unit upgrade tech
    // levels (cInfoContextCreator) that gate building these units in skirmish
    // mode. The random starting-unit draw uses unit types 0..11; keep in sync.
    static const struct { unitTypeID unitType; int minTechLevel; } eligibility[] = {
        { unitTypeID::SOLDIER,    2 },  // base infantry: BARRACKS (techLevel >= 2)
        { unitTypeID::TROOPER,    2 },  // base infantry: WOR (techLevel >= 2)
        { unitTypeID::INFANTRY,   3 },  // upgradeTypeID::BARRACKS_INFANTRY (techLevel 3)
        { unitTypeID::TROOPERS,   3 },  // upgradeTypeID::WOR_TROOPERS (techLevel 3)
        { unitTypeID::TRIKE,      3 },  // LIGHTFACTORY (techLevel >= 3)
        { unitTypeID::RAIDER,     3 },  // LIGHTFACTORY (techLevel >= 3)
        { unitTypeID::QUAD,       3 },  // upgradeTypeID::LIGHTFCTRY_QUAD (techLevel 3)
        { unitTypeID::TANK,       4 },  // HEAVYFACTORY (techLevel >= 4)
        { unitTypeID::LAUNCHER,   5 },  // upgradeTypeID::HEAVYFCTRY_LAUNCHER (techLevel 5)
        { unitTypeID::SIEGETANK,  6 },  // upgradeTypeID::HEAVYFCTRY_SIEGETANK (techLevel 6)
        { unitTypeID::DEVASTATOR, 7 },  // special heavy units (techLevel >= 7)
        { unitTypeID::DEVIATOR,   7 },  // special heavy units (techLevel >= 7)
    };

    std::vector<unitTypeID> eligible;
    for (const auto &entry : eligibility) {
        if (forTechLevel >= entry.minTechLevel) {
            eligible.push_back(entry.unitType);
        }
    }

    // Always guarantee at least one selectable type so the spawn loop can
    // terminate even at the lowest tech level.
    if (eligible.empty()) {
        eligible.push_back(unitTypeID::SOLDIER);
    }

    return eligible;
}

void SkirmishLauncher::launch(const SkirmishSetup &setup, int iSkirmishMap)
{
    s_PreviewMap *selectedMap = m_previewMaps->getMap(iSkirmishMap);
    std::string previewError;
    m_previewMaps->setPlayedMapText(skirmishMapToText(*selectedMap, previewError));
    if (!previewError.empty()) {
        Logger::warn(COMP_SKIRMISHSETUP, "SkirmishLauncher", "No map preview for GET_MAPS: {}", previewError);
    }

    // this needs to be before setupPlayers :/
    m_dataCampaign->mission = setup.techLevel;

    m_scenarioFlow->setupPlayers();

    // Starting skirmish mode
    m_settings->setSkirmish(true);
    m_settings->setSpectator(setup.spectator);

    /* set up starting positions */
    std::vector<int> iStartPositions;
    int startCellsOnSkirmishMap = 0;
    for (int s = 0; s < 5; s++) {
        int startPosition = selectedMap->iStartCell[s];
        if (startPosition < 0) continue;
        iStartPositions.push_back(startPosition);
    }

    startCellsOnSkirmishMap = iStartPositions.size();

    // REGENERATE MAP DATA FROM INFO
    m_objects->getMap()->init(selectedMap->width, selectedMap->height);

    auto mapEditor = cMapEditor(m_objects->getMap());
    for (int c = 0; c < m_objects->getMap()->getMaxCells(); c++) {
        mapEditor.createCell(c, selectedMap->terrainType[c], 0);
    }
    mapEditor.smoothMap();

    // converts a Bloom=/Field= value to a map cell: a raw index into the bordered map (like StartCell), or a random sand cell for RANDOM_CELL
    // returns -1 when there is no valid cell
    auto resolveCell = [&](int value) {
        if (value == RANDOM_CELL) {
            const std::vector<int> sandCells = m_objects->getMap()->getAllCellsOfType(TERRAIN_SAND);
            if (sandCells.empty()) {
                return -1;
            }
            return sandCells[RNG::rnd(static_cast<int>(sandCells.size()))];
        }
        return value;
    };

    for (int bloom : selectedMap->blooms) {
        int bloomCell = resolveCell(bloom);
        if (bloomCell < 0) continue;
        mapEditor.createCell(bloomCell, TERRAIN_BLOOM, 0);
    }

    for (int field : selectedMap->fields) {
        int fieldCell = resolveCell(field);
        if (fieldCell < 0) continue;
        mapEditor.createRandomField(fieldCell, TERRAIN_SPICE, 25 + (RNG::rnd(50)));
    }
    if (!selectedMap->fields.empty()) {
        mapEditor.smoothMap();
    }

    if (m_settings->isDebugMode()) {
        Logger::info(COMP_SKIRMISHSETUP, "SkirmishLauncher", "Starting positions before shuffling:");
        for (int i = 0; i < startCellsOnSkirmishMap; i++) {
            Logger::info(COMP_SKIRMISHSETUP, "SkirmishLauncher", "iStartPositions[{}] = [{}]", i, iStartPositions[i]);
        }
    }

    if (!m_settings->isAutoTest()) { // an auto-test keeps every player on the same start position
        Logger::info(COMP_SKIRMISHSETUP, "SkirmishLauncher", "Shuffling starting positions");
        std::shuffle(iStartPositions.begin(), iStartPositions.end(), RNG::getGenerator());
    }

    if (m_settings->isDebugMode()) {
        Logger::info(COMP_SKIRMISHSETUP, "SkirmishLauncher", "Starting positions after shuffling:");
        for (int i = 0; i < startCellsOnSkirmishMap; i++) {
            Logger::info(COMP_SKIRMISHSETUP, "SkirmishLauncher", "iStartPositions[{}] = [{}]", i, iStartPositions[i]);
        }
    }

    int maxThinkingAIs = MAX_PLAYERS;
    if (m_settings->isOneAi()) {
        maxThinkingAIs = 1;
    }

    if (m_settings->isDisableAI()) {
        maxThinkingAIs = 0;
    }

    // set up players
    for (int p = 0; p < MAX_PLAYERS; p++) {
        const s_SkirmishPlayer &sSkirmishPlayer = setup.players[p];

        houseID iHouse = sSkirmishPlayer.iHouse; // get house selected, which can be 0 for RANDOM

        // not playing.. do nothing (only for playable factions)
        bool playableFaction = p < AI_CPU5;

        if (playableFaction) {
            if (!sSkirmishPlayer.bPlaying) {
                // make sure it is a brain dead AI...
                cPlayer* cPlayer = m_objects->getPlayer(p);
                cPlayer->init(p, nullptr);
                continue;
            }

            // house = 0 means pick random house
            if (iHouse == houseID::GENERALHOUSE) {
                std::vector<houseID> available = {houseID::HARKONNEN, houseID::ATREIDES, houseID::ORDOS, houseID::SARDAUKAR};
                for (int pl = 0; pl < AI_WORM; pl++) {
                    houseID usedHouse = (setup.players[pl].iHouse != houseID::GENERALHOUSE)
                        ? setup.players[pl].iHouse
                        : m_objects->getPlayer(pl)->getHouse();
                    available.erase(
                        std::remove(available.begin(), available.end(), usedHouse),
                        available.end());
                }
                if (available.empty()) {
                    Logger::warn(COMP_SKIRMISHSETUP, "SkirmishLauncher",
                        "Player [{}] wanted a random house but all houses are taken — assigning duplicate. House setup: [0]={} [1]={} [2]={} [3]={} [4]={}",
                        p,
                        setup.players[0].iHouse, setup.players[1].iHouse,
                        setup.players[2].iHouse, setup.players[3].iHouse,
                        setup.players[4].iHouse);
                    available = {houseID::HARKONNEN, houseID::ATREIDES, houseID::ORDOS, houseID::SARDAUKAR};
                }
                iHouse = available[RNG::rnd(available.size())];
            }
        }
        else {
            if (p == AI_CPU5) {
                iHouse = houseID::FREMEN;
            }
            else {
                iHouse = houseID::GENERALHOUSE;
            }
        }

        cPlayer* pPlayer = m_objects->getPlayer(p);

        // TEAM Logic
        if (p == HUMAN) {
            pPlayer->init(p, nullptr);
        }
        else if (p == AI_CPU5) {
            auto brain = std::make_unique<brains::cPlayerBrainFremenSuperWeapon>(pPlayer);
            brain->serviceInit(m_services);
            pPlayer->init(p, std::move(brain));
        }
        else if (p == AI_CPU6) {
            auto brain = std::make_unique<brains::cPlayerBrainSandworm>(pPlayer);
            brain->serviceInit(m_services);
            pPlayer->init(p, std::move(brain));
        }
        else {
            if (maxThinkingAIs > 0) {
                auto brain = brains::createSkirmishBrain(pPlayer, m_settings->isNoRules());
                brain->serviceInit(m_services);
                pPlayer->init(p, std::move(brain));
                maxThinkingAIs--;
            }
            else {
                pPlayer->init(p, nullptr);
            }
        }

        pPlayer->setCredits((p == HUMAN && setup.spectator) ? 0 : sSkirmishPlayer.iCredits);
        pPlayer->setHouse(iHouse);

        // from here, ignore non playable factions
        if (!playableFaction) continue;

        // a watcher takes no start point: it only looks at the first one, and the CPUs move up
        pPlayer->setFocusCell(iStartPositions[(setup.spectator && p > HUMAN) ? p - 1 : p]);

        // Set map position
        if (p == HUMAN) {
            m_mapCamera->centerAndJumpViewPortToCell(pPlayer->getFocusCell());
        }

        // a watcher has no base, and sees the whole map
        if (p == HUMAN && setup.spectator) {
            for (int cell = 0; cell < m_objects->getMap()->getMaxCells(); cell++) {
                m_objects->getMap()->setVisibleFor(cell, HUMAN);
            }
            continue;
        }

        // create constyard
        const s_PlaceResult &result = pPlayer->canPlaceStructureAt(pPlayer->getFocusCell(), structureID::CONSTYARD);
        if (!result.success) {
            // when failure, create mcv instead
            cUnits::unitCreate(m_objects, m_services->info, m_eventEmitter, pPlayer->getFocusCell(), unitTypeID::MCV, p, true);
        }
        else {
            pPlayer->placeStructure(pPlayer->getFocusCell(), structureID::CONSTYARD, 100);
        }
    }

    // amount of units
    int u = 0;
    int maxAmountOfStartingUnits = 0;

    for (int p = 0; p < MAX_PLAYERS; p++) {
        const s_SkirmishPlayer &sSkirmishPlayer = setup.players[p];
        if (sSkirmishPlayer.startingUnits > maxAmountOfStartingUnits) {
            maxAmountOfStartingUnits = sSkirmishPlayer.startingUnits;
        }
    }

    // create units
    // restrict the random starting-unit pool to the selected tech level, so we
    // never spawn units the player could not have built at that tech level
    // (e.g. Devastators at tech level 3). See issue #1281.
    std::vector<unitTypeID> eligibleUnitTypes = getEligibleStartingUnitTypes(setup.techLevel);

    while (u < maxAmountOfStartingUnits) {
        // pick a random unit type from the tech-level-eligible pool
        unitTypeID iType = eligibleUnitTypes[RNG::rnd(eligibleUnitTypes.size())];

        for (int p = 0; p < MAX_PLAYERS; p++) {
            cPlayer* pPlayer = m_objects->getPlayer(p);
            const s_SkirmishPlayer &pSkirmishPlayer = setup.players[p];

            if (!pSkirmishPlayer.bPlaying || (p == HUMAN && setup.spectator)) continue; // skip non playing players and a watcher

            if (u >= pSkirmishPlayer.startingUnits) {
                continue; // skip this player
            }

            unitTypeID iPlayerUnitType = pPlayer->getSameOrSimilarUnitType(iType);

            int minRange = 3;
            int maxRange = 12;
            int cell = m_objects->getMap()->getRandomCellFromWithRandomDistanceValidForUnitType(pPlayer->getFocusCell(),
                       minRange,
                       maxRange,
                       iPlayerUnitType);

            cUnits::unitCreate(m_objects, m_services->info, m_eventEmitter, cell, iPlayerUnitType, p, true);

            Logger::trace(COMP_SKIRMISHSETUP, "Creating units",
                    "{} wants {} amount of units; amount created {}", 
                    pPlayer->getHouse(), pSkirmishPlayer.startingUnits, u);
        }

        u++;
    }

    // TEAM LOGIC here, so we can decide which is Atreides and thus should be allied with Fremen...
    for (int p = 0; p < MAX_PLAYERS; p++) {
        cPlayer* player = m_objects->getPlayer(p);
        const s_SkirmishPlayer &sSkirmishPlayer = setup.players[p];
        if (p == HUMAN) {
            player->setTeam(sSkirmishPlayer.team);
        }
        else if (p == AI_CPU5) {   // AI for fremen (super weapon)
            player->setTeam(AI_CPU5);
        }
        else if (p == AI_CPU6) {
            player->setTeam(AI_CPU6); // worm team is against everyone
        }
        else {
            // all other AI's are their own team (campaign == AI's are friends, here they are enemies)
            player->setTeam(sSkirmishPlayer.team);
        }
    }

    for (int p = 0; p < MAX_PLAYERS; p++) {
        cPlayer* player = m_objects->getPlayer(p);
        if (player->getHouse() == houseID::ATREIDES) {
            m_objects->getPlayer(AI_CPU5)->setTeam(player->getTeam());
        }
    }

    // default flags (destroy everyone but me/my team)
    m_gameConditionChecker->setWinFlags(setup.spectator ? 0 : 3);
    m_gameConditionChecker->setLoseFlags(setup.spectator ? 0 : 1);
    if (setup.spectator) {
        m_objects->getPlayer(HUMAN)->evaluateStillAlive(); // owns nothing: no "you have been defeated" later
    }

    m_audioContext->playMusicByType(eMusicType::PEACE, false, false, m_objects->getPlayer(HUMAN)->getHouse());

    m_objects->getMap()->setAutoSpawnSpiceBlooms(setup.spawnBlooms);
    m_objects->getMap()->setAutoDetonateSpiceBlooms(setup.detonateBlooms);
    m_objects->getMap()->setDesiredAmountOfWorms(setup.spawnWorms);

    // spawn requested amount of worms at start
    if (setup.spawnWorms > 0) {
        int worms = setup.spawnWorms;
        int minDistance = worms * 12; // so on 64x64 maps this still could work
        int maxDistance = worms * 32; // 128 / 4
        int wormCell = m_objects->getMapGeometry()->getRandomCell();
        int failures = 0;
        Logger::info(COMP_SKIRMISHSETUP, "SkirmishLauncher", "Skirmish game with {} sandworms, minDistance {}, maxDistance {}", worms, minDistance, maxDistance);
        while (worms > 0) {
            int cell = m_objects->getMap()->getRandomCellFromWithRandomDistanceValidForUnitType(wormCell, minDistance, maxDistance,
                       unitTypeID::SANDWORM);
            if (cell < 0) {
                // retry
                failures++;
                if (failures > 10) {
                    // too many failed attempts, just stop
                    Logger::warn(COMP_SKIRMISHSETUP, "SkirmishLauncher", "Failed too many times to find spot for sandworm, aborting!");
                    break;
                }
                continue;
            }
            Logger::info(COMP_SKIRMISHSETUP, "SkirmishLauncher", "Spawning sandworm at {}", cell);
            cUnits::unitCreate(m_objects, m_services->info, m_eventEmitter, cell, unitTypeID::SANDWORM, AI_WORM, true);
            wormCell = cell; // start from here to spawn new worm
            worms--;
            failures = 0; // reset failures
        }
    }
    else {
        Logger::info(COMP_SKIRMISHSETUP, "SkirmishLauncher", "Skirmish game without sandworms");
    }

    perf::PerfLog::instance().stop(); // ends the rows of the previous game
    // everything that makes games comparable, see PerfLog::setSetup()
    std::string perfSetup = std::format("{},{},{},{},{},{},{},{}", setup.techLevel, setup.spawnWorms, setup.spawnBlooms,
                                        setup.detonateBlooms, setup.spectator, m_settings->isOneAi(),
                                        m_settings->isDisableAI(),
                                        m_settings->isAutoTest() ? m_settings->getAutoTestMinutes() : 0);
    for (int p = 0; p < AI_CPU5; p++) {
        const s_SkirmishPlayer &player = setup.players[p];
        if (!player.bPlaying) continue;
        perfSetup += std::format(";{},{},{},{},{}", p, std::to_underlying(player.iHouse), player.iCredits,
                                 player.startingUnits, player.team);
    }
    for (const int terrain : selectedMap->terrainType) { // random maps all have the same name
        perfSetup += std::format(",{}", terrain);
    }
    perf::PerfLog::instance().setSetup(selectedMap->name, perfSetup);

    auto drawManager = m_services->drawManager;
    drawManager->missionInit();
    m_stateTransitions->setNextStateWithFade(eGameState::PLAYING);
}
