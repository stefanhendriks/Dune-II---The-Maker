/**
 * @file sGameServices.h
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

class GameContext;
class cGameObjectContext;
class cInfoContext;
class cGameSettings;
class cLog;
class cMapCamera;
class cStructureUtils;
class cEventEmitter;
class cDrawManager;
class cRectangle;
class cReinforcements;
class cMouse;
class cMissionStatsCollector;
class cGameConditionChecker;
class cScreenShake;
class cScreenFader;
class CampaignProgress;
class Texture;
class GameStateTransition;
class MentatFlow;
class MissionFlow;
class ScenarioFlow;
class VideoFlow;
class UnitEffects;

struct sGameServices
{
    GameContext *ctx = nullptr;
    cGameObjectContext *objects = nullptr;
    cInfoContext *info = nullptr;
    cGameSettings *settings = nullptr;
    cMapCamera *mapCamera = nullptr;
    UnitEffects *unitEffects = nullptr;
    cStructureUtils *structureUtils = nullptr;
    cEventEmitter *eventEmitter = nullptr;
    cDrawManager *drawManager = nullptr;
    cRectangle *mapViewport = nullptr;
    cReinforcements *reinforcements = nullptr;
    cMouse *mouse = nullptr;
    cMissionStatsCollector *missionStatsCollector = nullptr;
    cGameConditionChecker *gameConditionChecker = nullptr;
    cScreenShake *screenShake = nullptr;
    cScreenFader *screenFader = nullptr;
    CampaignProgress *campaignProgress = nullptr;
    Texture *screenTexture = nullptr; // set in cGame::run(), before any state transition
    GameStateTransition *stateTransitions = nullptr;
    MentatFlow *mentatFlow = nullptr;
    MissionFlow *missionFlow = nullptr;
    ScenarioFlow *scenarioFlow = nullptr;
    VideoFlow *videoFlow = nullptr;
};
