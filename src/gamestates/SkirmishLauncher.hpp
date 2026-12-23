/**
 * @file SkirmishLauncher.hpp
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

#include "definitions.h"
#include "gameobjects/players/HouseID.hpp"
#include "gameobjects/units/UnitTypeID.hpp"

#include <vector>

struct sGameServices;
struct s_DataCampaign;
class cPreviewMaps;
class cGameSettings;
class ScenarioFlow;
class cEventEmitter;
class AudioContext;
class GameStateTransition;
class cMapCamera;
class cGameConditionChecker;
class cGameObjectContext;

struct s_SkirmishPlayer {
    bool bHuman;
    bool bPlaying;
    int startingUnits;
    int iCredits;
    houseID iHouse;
    int team;
};

// Everything the skirmish setup screen chooses, handed to SkirmishLauncher
struct SkirmishSetup {
    s_SkirmishPlayer players[MAX_PLAYERS] = {};
    int techLevel = 9;
    bool spectator = false;
    int spawnWorms = 2;
    bool spawnBlooms = true;
    bool detonateBlooms = true;
};

// Sets up a skirmish game from a SkirmishSetup and moves on to the combat state. Needs no menu state.
class SkirmishLauncher {

public:
    SkirmishLauncher(sGameServices *services, AudioContext *audioContext, s_DataCampaign *dataCampaign, cPreviewMaps *previewMaps);

    // iSkirmishMap is the index of the map in the cPreviewMaps this launcher was given
    void launch(const SkirmishSetup &setup, int iSkirmishMap);

private:
    // Returns the starting-unit types that are allowed at the given tech level.
    std::vector<unitTypeID> getEligibleStartingUnitTypes(int forTechLevel) const;

    cGameSettings *m_settings = nullptr;
    ScenarioFlow *m_scenarioFlow = nullptr;
    cEventEmitter *m_eventEmitter = nullptr;
    AudioContext *m_audioContext = nullptr;
    GameStateTransition *m_stateTransitions = nullptr;
    cMapCamera *m_mapCamera = nullptr;
    cGameConditionChecker *m_gameConditionChecker = nullptr;
    cGameObjectContext *m_objects = nullptr;
    sGameServices *m_services = nullptr;
    s_DataCampaign *m_dataCampaign = nullptr;
    cPreviewMaps *m_previewMaps = nullptr;
};
