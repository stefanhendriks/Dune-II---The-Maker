/**
 * @file cGame_logic.cpp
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

#include "include/PerfLog.hpp"
#include "building/cItemBuilder.h"
#include "gameobjects/players/HouseID.hpp"
#include "controls/eMouseTile.h"
#include "config.h"
#include "context/AudioContext.hpp"
#include "context/ContextCreator.hpp"
#include "context/GameContext.hpp"
#include "context/cGameObjectContextCreator.h"
#include "game/cGame.h"
#include "gameobjects/map/CampaignMapText.hpp"
#include "network/GetLogCommand.hpp"
#include "network/GetMapsCommand.hpp"
#include "network/SubscribeCommand.hpp"
#include "network/TcpNetworkServer.hpp"
#include "game/GameStateMachine.hpp"
#include "game/GameStateTransition.hpp"
#include "game/MentatFlow.hpp"
#include "game/MissionFlow.hpp"
#include "game/ScenarioFlow.hpp"
#include "game/VideoFlow.hpp"
#include "game/CampaignProgress.hpp"
#include "game/PreferencesPath.hpp"
#include "drawers/SDLDrawer.hpp"
#include "include/eGameState.h"

#include "game/cGameConditionChecker.h"
#include "game/cMissionStatsCollector.h"
#include "game/cEventEmitter.h"
#include "game/cScreenFader.h"
#include "game/cSDLSystem.h"
#include "game/cScreenShake.h"
#include "game/cScreenShotSaver.h"
#include "game/cTimeCounter.h"
#include "utils/cStructureUtils.h"

#include "gameobjects/projectiles/bullet.h"
#include "gameobjects/units/cReinforcements.h"
#include "gameobjects/structures/cStructureInfo.h"
#include "gameobjects/particles/cParticles.h"
#include "gameobjects/structures/cStructures.h"
#include "gameobjects/projectiles/cBullets.h"

#include "gamestates/cChooseHouseState.h"
#include "gamestates/cCreditsState.h"
#include "gamestates/cEditorState.h"
#include "gamestates/cGamePlaying.h"
#include "gamestates/cMainMenuState.h"
#include "gamestates/cMentatState.h"
#include "gamestates/cNewMapEditorState.h"
#include "gamestates/cOptionsState.h"
#include "gamestates/cSelectMissionState.h"
#include "gamestates/cSelectYourNextConquestState.h"
#include "gamestates/cSetupSkirmishState.h"
#include "gamestates/cTellHouseState.h"
#include "gamestates/cWinLoseState.h"
#include "gamestates/cVideoState.h"

#include "gui/GuiConsole.h"

#include "include/sDataCampaign.h"
#include "managers/cDrawManager.h"
#include "gameobjects/map/cPreviewMaps.h"
#include "gameobjects/map/MapGeometry.hpp"
#include "gameobjects/map/cMap.h"
#include "gameobjects/players/cHousesInfo.h"
#include "gameobjects/players/cPlayer.h"
#include "gameobjects/players/cPlayers.h"
#include "sidebar/cBuildingListFactory.h"
#include "sidebar/cSideBarFactory.h"
#include "gameobjects/units/cUnits.h"

#include "utils/cFileValidator.h"
#include "utils/cFocusManager.h"
#include "utils/cIniFile.h"
#include "utils/Log.h"
#include "utils/Color.hpp"
#include "utils/cSoundPlayer.h"
#include "utils/d2tm_math.h"
#include "utils/InitialGameSettings.hpp"
#include "game/cGameSettings.h"
#include "utils/Graphics.hpp"
#include "utils/common.h"
#include "utils/ScenarioLoader.hpp"

#include "controls/cGameControlsContext.h"
#include "controls/eKeyAction.h"
#include "gameobjects/map/cMapCamera.h"
#include "game/cTimeManager.h"
#include "context/cInfoContext.h"
#include "context/cGameObjectContext.h"

#include <format>
#include <algorithm>
#include <map>
#include <random>
#include <vector>
#include <ctime>
#include <iomanip>
#include <iostream>
#include <filesystem>
#include <string_view>

#include "data/SoundPools.h"
#include "include/sGameServices.h"
#include "game/cNotificationArea.h"
#include "gamestates/cCreatorState.h"
#include "context/TextContext.hpp"
#include "drawers/cMouseDrawer.h"
#include "context/cInfoContextCreator.h"
#include "context/GraphicsContext.hpp"
#include "gameobjects/units/UnitTypeID.hpp"

namespace {
bool isConsoleToggleKey(const cKeyboardEvent &event) {
    return event.isType(eKeyEventType::PRESSED) && event.hasKey(SDL_SCANCODE_GRAVE);
}

bool isConsoleToggleTextInput(const cKeyboardEvent &event) {
    if (!event.hasTextInput()) {
        return false;
    }

    const std::string &textInput = event.getTextInput();
    return textInput == "`" || textInput == "~" || textInput == "²";
    }
}

bool cGame::shouldCaptureTextInput() const
{
    if (m_guiConsole && m_guiConsole->isKeyboardCaptured()) {
        return true;
    }

    return m_stateMachine->getCurrentState() && m_stateMachine->getCurrentState()->isKeyboardCapturedByUi();
}

void cGame::syncTextInputState() const
{
    if (shouldCaptureTextInput()) {
        SDL_StartTextInput(window);
    } else {
        SDL_StopTextInput(window);
    }
}

cGame::cGame()
{
    m_nextState.reset();

    m_windowed = false;
    m_scalingMode = eScalingMode::INTEGER_SCALE;
    context = nullptr;
    ctx = nullptr;
    m_pauseWhenLosingFocus = false;

    m_mapCamera = nullptr;
    m_drawManager = nullptr;

    m_cameraDragMoveSpeed=0.5f;
    m_cameraBorderOrKeyMoveSpeed=0.5;
    m_cameraEdgeMove = true;

    m_notificationArea = std::make_unique<cNotificationArea>();

    m_structureUtils = std::make_unique<cStructureUtils>();

    // create GameContext
    ctx = std::make_unique<GameContext>();
    // create TimeManager
    std::unique_ptr<cTimeManager> timeManager = std::make_unique<cTimeManager>(this);
    // local usage
    m_timeManager = timeManager.get();
    // send to GameContext
    ctx->setTimeManager(std::move(timeManager));
    // focus manager
    m_focusManager = std::make_unique<cFocusManager>(m_timeManager);

    m_infoContext = std::make_unique<cInfoContext>();
    
    m_screenShake = std::make_unique<cScreenShake>();

    m_dataCampaign = std::make_unique<s_DataCampaign>();

    m_cScreenFader = std::make_unique<cScreenFader>();

    m_gameSettings = std::make_unique<cGameSettings>();

    m_gameSettings->m_playMusic = true;
    m_gameSettings->m_drawFps = false;
    m_gameSettings->m_drawTime = false;
    m_gameSettings->m_allowRepeatingReinforcements = false;

    m_gameObjectsContext = cGameObjectsContextCreator::create();
    m_players = m_gameObjectsContext->getPlayers();
    d2tm_assert(m_players != nullptr);

    m_gameConditionChecker = std::make_unique<cGameConditionChecker>(m_gameObjectsContext.get());
    m_missionStatsCollector = std::make_unique<cMissionStatsCollector>(m_gameObjectsContext.get());

    m_eventEmitter = std::make_unique<cEventEmitter>(
        [this](const s_GameEvent &event) {
            dispatchGameEvent(event);
        }
    );
    m_stateTransitions = std::make_unique<GameStateTransition>(
        [this](eGameState state) {
            setNextStateToTransitionTo(state);
        },
        [this](eGameState state) {
            setNextStateToTransitionTo(state);
            initiateFadingOut();
        },
        [this]() {
            initiateFadingOut();
        },
        [this]() {
            return m_stateMachine->getState();
        }
    );
    m_mentatFlow = std::make_unique<MentatFlow>(
        [this](houseID house) {
            prepareMentatToTellAboutHouse(house);
        },
        [this]() {
            prepareMentatForPlayer();
        },
        [this]() {
            changeStateFromMentat();
        },
        [this]() {
            startZooMap();
        }
    );
    m_videoFlow = std::make_unique<VideoFlow>(
        [this](const std::string &filename) {
            m_creatorState->createVideoState(filename);
            setNextStateToTransitionTo(eGameState::VIDEO);
        }
    );
    m_missionFlow = std::make_unique<MissionFlow>(
        [this]() {
            missionInit();
        },
        [this]() {
            setMissionWon();
        },
        [this]() {
            setMissionLost();
        },
        [this]() {
            checkMissionWinOrFail();
        },
        [this](int missionNr) {
            jumpToSelectYourNextConquestMission(missionNr);
        },
        [this](eGameState winOrLoseBrief) {
            goingToWinLoseBrief(winOrLoseBrief);
        }
    );
    m_scenarioFlow = std::make_unique<ScenarioFlow>(
        [this]() {
            setupPlayers();
        },
        [this]() {
            loadScenario();
        },
        [this](int iSkirmishMap) {
            loadMapFromEditor(iSkirmishMap);
        },
        [this](cPlayer* player) {
            setPlayerToInteractFor(player);
        }
    );

    m_services = std::make_unique<sGameServices>();
    m_services->ctx = ctx.get();
    m_services->objects = m_gameObjectsContext.get();
    m_services->info = m_infoContext.get();
    m_services->settings = m_gameSettings.get();
    m_services->structureUtils = m_structureUtils.get();
    m_services->eventEmitter = m_eventEmitter.get();
    m_services->missionStatsCollector = m_missionStatsCollector.get();
    m_services->gameConditionChecker = m_gameConditionChecker.get();
    m_services->screenShake = m_screenShake.get();
    m_services->screenFader = m_cScreenFader.get();
    m_services->stateTransitions = m_stateTransitions.get();
    m_services->mentatFlow = m_mentatFlow.get();
    m_services->missionFlow = m_missionFlow.get();
    m_services->scenarioFlow = m_scenarioFlow.get();
    m_services->videoFlow = m_videoFlow.get();

    m_buildingListFactory = std::make_unique<cBuildingListFactory>(m_gameSettings.get());
    m_sideBarFactory = std::make_unique<cSideBarFactory>(m_buildingListFactory.get(), m_services.get());

    m_scenarioLoader = std::make_unique<ScenarioLoader>(m_services.get());

    m_creatorState = std::make_unique<cCreatorState>(m_services.get(), m_scenarioLoader.get(), m_dataCampaign.get());
    IStateCallbacks &stateCallbacks = *this; // cGame inherits it privately
    m_stateMachine = std::make_unique<GameStateMachine>(*m_creatorState, stateCallbacks);
}

void cGame::applySettings(std::unique_ptr<InitialGameSettings> gs)
{
    m_gameSettings->m_screenW = gs->screenW;

    m_gameSettings->m_screenH = gs->screenH;

    m_cameraDragMoveSpeed = gs->cameraDragMoveSpeed;
    m_cameraBorderOrKeyMoveSpeed = gs->cameraBorderOrKeyMoveSpeed;
    m_cameraEdgeMove = gs->cameraEdgeMove;
    m_gamepadCursorSpeed = gs->gamepadCursorSpeed;
    m_gamepadDeadzone = gs->gamepadDeadzone;
    m_gamepadCursorCurve = gs->gamepadCursorCurve;
    m_gamepadScrollThreshold = gs->gamepadScrollThreshold;
    m_windowed = gs->windowed;
    m_scalingMode = gs->scalingMode;
    m_gameSettings->m_cursorShadowOffset = gs->cursorShadowOffset;
    m_gameSettings->m_cursorShadowOffsetMountain = gs->cursorShadowOffsetMountain;

    m_gameSettings->m_allowRepeatingReinforcements = gs->allowRepeatingReinforcements;
    m_gameSettings->setTurretsDownOnLowPower(gs->turretsDownOnLowPower);
    m_gameSettings->setRocketTurretsDownOnLowPower(gs->rocketTurretsDownOnLowPower);
    m_gameSettings->setShowLowPowerIcon(gs->showLowPowerIcon);

    m_gameSettings->m_playMusic = gs->playMusic;
    m_gameSettings->m_customMusic = gs->customMusic;

    m_gameSettings->m_debugMode = gs->debugMode;
    m_gameSettings->m_consoleEnabled = gs->console;

    m_gameSettings->m_drawUnitDebug = gs->drawUnitDebug;
    m_pauseWhenLosingFocus = gs->pauseWhenLosingFocus;

    m_gameSettings->m_disableAI = gs->disableAI;

    m_gameSettings->m_oneAi = gs->oneAi;
    m_gameSettings->m_disableWormAi = gs->disableWormAi;

    m_gameSettings->m_disableReinforcements = gs->disableReinforcements;
    m_gameSettings->m_noAiRest = gs->noAiRest;
    m_gameSettings->m_noRules = gs->noRules;
    m_gameSettings->m_autoTest = gs->autoTest;
    m_gameSettings->m_autoTestMinutes = gs->autoTestMinutes;
    m_gameSettings->m_autoTestGames = gs->autoTestGames;
    m_gameSettings->m_autoTestNoDraw = gs->autoTestNoDraw;
    m_gameSettings->m_drawUsages = gs->drawUsages;
    m_gameSettings->m_fogOfWarEnabled = gs->fogOfWarEnabled;
    m_gameSettings->m_playCreditsSound = gs->playCreditsSound;
    m_rulesDirectory = gs->rulesDirectory;

    // save settings for later use
    m_initialGameSettings = std::move(gs);
}


InitialGameSettings cGame::currentSettings() const
{
    InitialGameSettings gs;
    gs.screenW = m_gameSettings->m_screenW;
    gs.screenH = m_gameSettings->m_screenH;
    gs.cameraDragMoveSpeed = m_cameraDragMoveSpeed;
    gs.cameraBorderOrKeyMoveSpeed = m_cameraBorderOrKeyMoveSpeed;
    gs.cameraEdgeMove = m_cameraEdgeMove;
    gs.gamepadCursorSpeed = m_gamepadCursorSpeed;
    gs.gamepadDeadzone = m_gamepadDeadzone;
    gs.gamepadCursorCurve = m_gamepadCursorCurve;
    gs.gamepadScrollThreshold = m_gamepadScrollThreshold;
    gs.windowed = m_windowed;
    gs.scalingMode = m_scalingMode;
    gs.cursorShadowOffset = m_gameSettings->getCursorShadowOffset();
    gs.cursorShadowOffsetMountain = m_gameSettings->getCursorShadowOffsetMountain();
    gs.allowRepeatingReinforcements = m_gameSettings->m_allowRepeatingReinforcements;
    gs.turretsDownOnLowPower = m_gameSettings->isTurretsDownOnLowPower();
    gs.rocketTurretsDownOnLowPower = m_gameSettings->isRocketTurretsDownOnLowPower();
    gs.showLowPowerIcon = m_gameSettings->isShowLowPowerIcon();
    gs.playMusic = m_gameSettings->m_playMusic;
    gs.customMusic = m_gameSettings->m_customMusic;
    gs.playSound = m_audioContext->getSoundPlayer()->getSoundEnabled();
    gs.debugMode = m_gameSettings->m_debugMode;
    gs.console = m_gameSettings->m_consoleEnabled;
    gs.drawUnitDebug = m_gameSettings->m_drawUnitDebug;
    gs.disableAI = m_gameSettings->m_disableAI;
    gs.oneAi = m_gameSettings->m_oneAi;
    gs.disableWormAi = m_gameSettings->m_disableWormAi;
    gs.disableReinforcements = m_gameSettings->m_disableReinforcements;
    gs.noAiRest = m_gameSettings->m_noAiRest;
    gs.noRules = m_gameSettings->m_noRules;
    gs.drawUsages = m_gameSettings->m_drawUsages;
    gs.fogOfWarEnabled = m_gameSettings->m_fogOfWarEnabled;
    gs.pauseWhenLosingFocus = m_pauseWhenLosingFocus;
    gs.rulesDirectory = m_rulesDirectory;
    return gs;
}


void cGame::init()
{
    m_infoContext->initializeDefaultInfos();

    auto map = m_gameObjectsContext->getMap();
    map->setTerrainInfo(m_infoContext->getTerrainInfo());

    m_gameSettings->m_drawFps = false;
    m_nextState.reset();
    m_missionWasWon = false;
    m_stateMachine->clearCurrentState();
    m_gameSettings->m_playing = true;
    m_gameSettings->m_skirmish = false;
    m_notificationArea->clear();

    setState(eGameState::INITIALIZE);

    m_cScreenFader->inititialize();

    m_dataCampaign->housePlayer = houseID::INVALID;
    m_dataCampaign->mission = 0;
    m_dataCampaign->region = 1;

    m_screenShake->reset();

    m_gameSettings->m_musicType = std::nullopt;

    map->init(64, 64);

    m_players->initPlayers(false, m_gameSettings.get(), m_dataCampaign.get(), m_services.get());

    for (int i = 0; i < m_gameObjectsContext->getUnits()->size(); i++) {
        m_gameObjectsContext->getUnit(i)->init(i);
    }

    for (auto& particle : m_gameObjectsContext->getParticles()) {
        particle.init();
    }

    for (auto& bullet : m_gameObjectsContext->getBullets()) {
        bullet.init();
    }

    // Initialize InfoContext with empty objects, cInfoContextCreator::installInfos() populates them in setupGame()
    m_infoContext->initializeDefaultInfos();

    // Units & Structures are already initialized in map.init()
}

// TODO: Bad smell (duplicate code)
// initialize for missions
void cGame::missionInit()
{
    perf::PerfLog::instance().stop(); // ends the rows of the previous game
    m_mapCamera->resetZoom();
    m_mapCamera->resetViewportBookmarks();

    m_gameConditionChecker->missionInit();

    m_cScreenFader->inititialize();

    m_screenShake->reset();

    m_gameObjectsContext->getMap()->init(64, 64);
    // @mira: while cMap is created beforce all, need to set up terrain before loading scenario, so we can use it in GameRulesLoader::installGame() when loading map.
    m_gameObjectsContext->getMap()->setTerrainInfo(m_infoContext->getTerrainInfo());

    for (int i = 0; i < m_gameObjectsContext->getUnits()->size(); i++) {
        m_gameObjectsContext->getUnit(i)->init(i);
    }

    for (auto& particle : m_gameObjectsContext->getParticles()) {
        particle.init();
    }

    for (auto& bullet : m_gameObjectsContext->getBullets()) {
        bullet.init();
    }

    m_players->initPlayers(true, m_gameSettings.get(), m_dataCampaign.get(), m_services.get());

    m_drawManager->missionInit();
}


void cGame::saveCampaignProgress()
{
    std::string error;
    if (!m_campaignProgress->save(error)) {
        Logger::error(COMP_GAME, "Campaign progress", "Could not save campaign progress: {}", error);
    }
}

void cGame::setMissionWon()
{
    m_missionWasWon = true;
    if (!m_gameSettings->isSkirmish() && m_campaignProgress &&
        CampaignProgress::supportsHouse(m_dataCampaign->housePlayer) &&
        // a mission only reachable through the unlock cheat does not count as progress
        (!m_gameSettings->isAllMissionsUnlocked() ||
         m_campaignProgress->isMissionUnlocked(m_dataCampaign->housePlayer, m_dataCampaign->mission)) &&
        m_campaignProgress->recordMissionVictory(m_dataCampaign->housePlayer, m_dataCampaign->mission)) {
        saveCampaignProgress();
    }
    setState(eGameState::WINNING);

    m_screenShake->reset();
    m_mouse->setTile(eMouseTile::NORMAL);

    m_audioContext->playVoice(soundpools::voice07, m_gameObjectsContext->getPlayer(HUMAN)->getHouse());

    playMusicByType(eMusicType::WIN);

    const MissionStats stats = m_missionStatsCollector->snapshot(m_timeManager->getElapsedSeconds());
    Logger::info(COMP_GAME, "cGame::setMissionWon", "Mission stats: elapsedSeconds={}", stats.elapsedSeconds);
    for (int playerId = 0; playerId < MAX_PLAYERS; playerId++) {
        const PlayerMissionStats &playerStats = stats.players[playerId];
        Logger::info(COMP_GAME, "cGame::setMissionWon", "Player {} stats: unitsBuilt={} unitsLost={} structuresBuilt={} structuresLost={}",
            playerId, playerStats.unitsBuilt, playerStats.unitsLost, playerStats.structuresBuilt, playerStats.structuresLost);
    }

    takeBackGroundScreen();
}

void cGame::setMissionLost()
{
    m_missionWasWon = false;
    setState(eGameState::LOSING);

    m_screenShake->reset();
    m_mouse->setTile(eMouseTile::NORMAL);

    m_audioContext->playVoice(soundpools::voice08, m_gameObjectsContext->getPlayer(HUMAN)->getHouse());

    playMusicByType(eMusicType::LOSE);

    takeBackGroundScreen();
}


// think function belongs to combat state (tbd)
void cGame::thinkFast_audio()
{
    m_audioContext->thinkFast();
}

void cGame::updateMouseAndKeyboardState()
{
    m_gamepad->update();
    m_gamepadCursor.update(*m_gamepad, *m_mouse, m_gameSettings->getScreenW(), m_gameSettings->getScreenH(), m_gamepadCursorSpeed, m_gamepadCursorCurve);
    m_gamepadKeys.update(*m_gamepad, *m_keyboard);
    m_mouse->updateState(); // calls observers that are interested in mouse input
    m_keyboard->updateState(); // calls observers that are interested in keyboard input
}

// void cGame::loadSkirmishMaps() const
// {
//     m_gameObjectsContext->getPreviewMaps()->loadSkirmishMaps();
// }

void cGame::shakeScreenAndBlitBuffer()
{
    m_screenShake->update(m_stateMachine->getState(), eGameState::PLAYING, m_mapCamera.get());
    fadeOutOrBlitScreenBuffer();
}

void cGame::fadeOutOrBlitScreenBuffer() const
{
    if (m_cScreenFader->getAction() == eFadeAction::None) {
        return;
    }
}

void cGame::drawState()
{
    if (m_cScreenFader->getAction() == eFadeAction::FadeOut) {
        if (screenTexture) {
            m_sdlDrawer->renderSprite(screenTexture,0,0,m_cScreenFader->getAlpha());
        }
        return;
    }

    // this makes fade-in happen after fade-out automatically
    if (m_cScreenFader->getAction()  == eFadeAction::None) {
        m_cScreenFader->startFadeIn();
    }
    if (m_cScreenFader->getAction()  == eFadeAction::FadeIn && m_cScreenFader->getAlpha()>Uint8(250)) {
       m_cScreenFader->startFadeNone();
    }

    m_stateMachine->getCurrentState()->draw();
    m_notificationArea->draw(m_textDrawer, 14, m_gameSettings->getScreenH() - 64);
    m_guiConsole->draw();
}

/**
	Main game loop
*/
void cGame::run()
{
    actualRenderer = m_sdlDrawer->createRenderTargetTexture(m_gameSettings->m_screenW, m_gameSettings->m_screenH);
    screenTexture = m_sdlDrawer->createRenderTargetTexture(m_gameSettings->m_screenW, m_gameSettings->m_screenH);
    m_services->screenTexture = screenTexture;
    startNetworkIfRequested();
    SDL_Event event;
    while (m_gameSettings->m_playing) {
        if (m_focusManager->isGameWindowActive()) {
            m_timeManager->processTime();
        }
        while (SDL_PollEvent(&event)) {
            switch (event.type) {
                case SDL_EVENT_QUIT:
                    m_gameSettings->m_playing = false;
                    break;
                case SDL_EVENT_WINDOW_FOCUS_LOST:
                case SDL_EVENT_WINDOW_MINIMIZED:
                    m_focusManager->onWindowFocusLost();
                    break;
                case SDL_EVENT_WINDOW_FOCUS_GAINED:
                case SDL_EVENT_WINDOW_RESTORED:
                    m_focusManager->onWindowFocusGained();
                    // macOS only hides the cursor while the window actually holds key focus, so if
                    // focus wasn't granted at boot (e.g. the mouse moved during window creation), the
                    // initial SDL_HideCursor() call in setupGame() is a no-op until focus is regained.
                    SDL_HideCursor();
                    break;
                case SDL_EVENT_WINDOW_PIXEL_SIZE_CHANGED:
                    m_Screen->onPixelSizeChanged();
                    break;
                case SDL_EVENT_KEY_DOWN:
                case SDL_EVENT_KEY_UP:
                case SDL_EVENT_TEXT_INPUT:
                    m_keyboard->handleEvent(event);
                    break;

                case SDL_EVENT_MOUSE_BUTTON_DOWN:
                case SDL_EVENT_MOUSE_BUTTON_UP:
                case SDL_EVENT_MOUSE_MOTION:
                case SDL_EVENT_MOUSE_WHEEL:
                    m_mouse->handleEvent(event);
                    break;

                case SDL_EVENT_GAMEPAD_ADDED:
                case SDL_EVENT_GAMEPAD_REMOVED:
                    m_gamepad->handleEvent(event);
                    break;
                default:
                    break;
            }
        }

        if (!m_focusManager->isGameWindowActive()) {
            m_timeManager->waitForCPU(); // wait for CPU to catch up, so we don't run too fast
            continue; // skip the rest of the loop when we don't have focus
        }

        updateMouseAndKeyboardState();
        m_stateMachine->getCurrentState()->update();
        //Logger::print(LOG_INFO , COMP_NONE, "m_currentState", "m_currentState {}", gameStateToString(m_stateMachine->getCurrentState()->getType()));

        m_sdlDrawer->beginDrawingToTexture(actualRenderer);
        m_sdlDrawer->renderClearToColor();
        drawState(); // run game state, includes interaction + drawing
        transitionStateIfRequired();

        // the auto-test takes over as soon as the player has started a skirmish
        if (m_gameSettings->isAutoTest() && m_gameSettings->isSkirmish() &&
                m_stateMachine->getState() == eGameState::PLAYING) {
            m_sdlDrawer->endDrawingToTexture();
            auto *setup = dynamic_cast<cSetupSkirmishState *>(m_creatorState->getState(eGameState::SETUPSKIRMISH));
            runAutoTest(*setup);
            return;
        }
        shakeScreenAndBlitBuffer();

        m_sdlDrawer->endDrawingToTexture();
        m_sdlDrawer->renderClearToColor();  // SDL3 persists its intermediate texture between frames; clear before composite
        m_sdlDrawer->renderSprite(actualRenderer, m_screenShake->getX(), m_screenShake->getY());
        SDL_RenderPresent(renderer);
        m_timeManager->waitForCPU(); // wait for CPU to catch up, so we don't run too fast
    }
}

/**
 * Plays the skirmish that was just started again and again, as fast as the machine can: every frame advances the game
 * time as far as a frame at 60 FPS does. The frames are drawn, as game logic may depend on that, but never shown,
 * so there is no waiting for vsync or the clock.
 */
void cGame::runAutoTest(cSetupSkirmishState &setup)
{
    const int games = m_gameSettings->getAutoTestGames();
    static constexpr uint64_t FRAME_MS = 16;
    const uint64_t timeLimitMs = m_gameSettings->getAutoTestMinutes() * 60ULL * 1000; // game time

    perf::PerfLog &perfLog = perf::PerfLog::instance();
    uint64_t now = SDL_GetTicks();
    m_timeManager->setGlobalSpeed(5);

    for (int game = 1; game <= games && m_gameSettings->m_playing; game++) {
        // every game, also the first, starts from the menu so that all of them begin the same way. The setup screen
        // is kept, with the configuration the player made
        setState(eGameState::MENU);
        missionInit();
        perfLog.useGameTime(game, m_gameSettings->isAutoTestNoDraw());
        setup.startAgain();
        transitionStateIfRequired();

        // on the console, to follow a long test while it runs
        const auto printToConsole = [](const std::string &text) {
            const std::time_t wallClock = std::time(nullptr);
            std::cout << std::put_time(std::localtime(&wallClock), "%H:%M") << ' ' << text << std::endl;
        };
        printToConsole(std::format("game {}", game));

        const uint64_t start = now;
        std::string result = "aborted";
        std::string ending = result; // as printed on the console
        while (m_gameSettings->m_playing) {
            SDL_Event event;
            while (SDL_PollEvent(&event)) {
                if (event.type == SDL_EVENT_QUIT) m_gameSettings->m_playing = false;
            }

            now += FRAME_MS;
            perfLog.setGameTime(std::chrono::milliseconds(now - start));
            m_timeManager->processTime(now);
            m_stateMachine->getCurrentState()->update();

            if (m_gameSettings->isAutoTestNoDraw()) {
                transitionStateIfRequired();
            } else {
                m_sdlDrawer->beginDrawingToTexture(actualRenderer);
                m_sdlDrawer->renderClearToColor();
                drawState();
                transitionStateIfRequired();
                shakeScreenAndBlitBuffer();
                m_sdlDrawer->endDrawingToTexture();
                SDL_FlushRenderer(renderer);
            }

            // AI players only, the human is a spectator
            int alive = 0;
            std::string winner = "nobody";
            int winnerNumber = 0;
            for (int p = 1; p < AI_CPU5; p++) {
                cPlayer *player = m_gameObjectsContext->getPlayer(p);
                if (player->isAlive()) {
                    alive++;
                    winner = std::format("p{}", p);
                    winnerNumber = p;
                }
            }
            if (alive <= 1) {
                result = winner + "-won";
                ending = alive == 1 ? std::format("player {}", winnerNumber) : winner;
                break;
            }
            if (now - start >= timeLimitMs) {
                result = "timeout";
                ending = result;
                break;
            }
        }
        Logger::info(COMP_GAME, "runAutoTest", "Game {} ended: {} after {} s game time{}", game, result, (now - start) / 1000,
                     m_gameSettings->isAutoTestNoDraw() ? " (nodraw)" : "");
        printToConsole("end : " + ending);
        addPlayerResults(std::chrono::seconds((now - start) / 1000));
        perfLog.stop(result);
    }
}

/**
 * Hands the state of every computer player of the game that just ended to the PerfLog
 */
void cGame::addPlayerResults(std::chrono::seconds gameTime)
{
    // the statistics have the house from the start of the game, a defeated player loses it
    const MissionStats stats = m_missionStatsCollector->snapshot(gameTime.count());
    for (int p = 1; p < AI_CPU5; p++) {
        const PlayerMissionStats &playerStats = stats.players[p];
        if (playerStats.house == houseID::GENERALHOUSE) continue; // did not play

        cPlayer *player = m_gameObjectsContext->getPlayer(p);
        perf::PlayerResult result{
            .player = p,
            .house = cPlayer::getHouseNameForId(playerStats.house),
            .alive = player->isAlive(),
            .credits = player->getCredits(),
            .powerProduced = player->getPowerProduced(),
            .powerUsed = player->getPowerUsage(),
            .unitsBuilt = playerStats.unitsBuilt,
            .unitsLost = playerStats.unitsLost,
            .unitsKilled = playerStats.unitsDestroyed,
            .structuresBuilt = playerStats.structuresBuilt,
            .structuresLost = playerStats.structuresLost,
            .structuresKilled = playerStats.structuresDestroyed,
            .spiceHarvested = playerStats.spiceHarvested,
        };
        for (const int id : player->getAllMyUnits()) {
            const unitTypeID type = m_gameObjectsContext->getUnit(id)->iType;
            result.units++;
            if (type == unitTypeID::HARVESTER) result.harvesters++;
            result.unitsByType[m_infoContext->getUnitInfo(type).name]++;
        }
        for (const int id : player->getAllMyStructuresAsId()) {
            const structureID type = m_gameObjectsContext->getStructure(id)->getType();
            result.structures++;
            result.structuresByType[m_infoContext->getStructureInfo(type).name]++;
        }
        perf::PerfLog::instance().addPlayerResult(result, gameTime);
    }
}

/**
	Shutdown the game
*/
void cGame::shutdown()
{
    if (Logger::g_loggerInstance) {
        Logger::g_loggerInstance->setLineSink({});
    }
    m_networkServer = std::make_unique<NullNetworkServer>(); // stops the network thread, thinkFast stays safe to call
    m_positionsFeed = std::make_unique<NullPositionsFeed>();
    m_gameObjectsContext->getParticles().reset();
    Logger::info(COMP_NONE, "cGame::shutdown", "=== SHUTDOWN ===");

    m_stateMachine->clearCurrentState();
    m_creatorState->destroyAllStates();

    m_mapViewport.reset();

    m_drawManager.reset();

    m_mapCamera.reset();

    m_players->destroyAllegroBitmaps();

    m_mouse.reset();
    m_keyboard.reset();

    // Release all Graphics/Texture objects now, while the renderer is still valid.
    // ~cSDLSystem() calls SDL_Quit() later (when cGame itself is destroyed),
    // but some Graphics shared_ptrs may still be alive at that point and their
    // ~Graphics() would call SDL_DestroyTexture with an already-dead renderer.
    ctx.reset();
    context.reset();

    Logger::info(COMP_NONE, "cGame::shutdown", "Graphics and texture contexts released.");
}


/**
	Setup the game

	Should not be called twice.
*/
bool cGame::setupGame()
{
    Logger::g_loggerInstance->setDebug(m_gameSettings->m_debugMode);

    // SETTINGS.INI
    std::shared_ptr<cIniFile> settings = std::make_shared<cIniFile>("ini/settings.ini");
    std::shared_ptr<cIniFile> gamesCfg = std::make_shared<cIniFile>((std::filesystem::path(m_rulesDirectory) / "ini" / "houses.ini").string());

    m_reinforcements = std::make_unique<cReinforcements>();
    m_reinforcements->serviceInit(m_services.get());
    m_gameObjectsContext->getMap()->setReinforcements(m_reinforcements.get());
    m_services->reinforcements = m_reinforcements.get();

    init(); // Must be first! (loads ini file at the end, which is required before going on...)
    const std::string &gameDir = settings->getStringValue("SETTINGS", "GameDir");
    std::unique_ptr<cFileValidator> settingsValidator = std::make_unique<cFileValidator>(gameDir);
    {
        std::map<eGameDirFileName, std::string> m_transfertMap;
        m_transfertMap[eGameDirFileName::ARRAKEEN] = settings->getStringValue("FONT", "ARRAKEEN");
        m_transfertMap[eGameDirFileName::BENEGESS] = settings->getStringValue("FONT", "BENEGESS");
        m_transfertMap[eGameDirFileName::SMALL] = settings->getStringValue("FONT", "SMALL");

        m_transfertMap[eGameDirFileName::GFXDATA] = settings->getStringValue("DATAFILE", "GFXDATA");
        m_transfertMap[eGameDirFileName::GFXINTER] = settings->getStringValue("DATAFILE", "GFXINTER");
        m_transfertMap[eGameDirFileName::GFXWORLD] = settings->getStringValue("DATAFILE", "GFXWORLD");
        m_transfertMap[eGameDirFileName::GFXMENTAT] = settings->getStringValue("DATAFILE", "GFXMENTAT");
        m_transfertMap[eGameDirFileName::GFXAUDIO] = settings->getStringValue("DATAFILE", "GFXAUDIO");
        m_transfertMap[eGameDirFileName::GFXEDITOR] = settings->getStringValue("DATAFILE", "GFXEDITOR");
        settingsValidator->addResources(std::move(m_transfertMap));
    }

    if (!settingsValidator->fileExists()) {
        Logger::info(COMP_INIT, "Loading settings.ini", "Validation of files within settings.ini failed");
        std::cerr << "One or more validations failed with resources defined in settings.ini" << std::endl;
        return false;
    }

    // INI
    const auto title = std::format("Dune II - The Maker [{}] - (by Stefan Hendriks)", D2TM_VERSION);

    m_keyboard = std::make_unique<cKeyboard>();
    Logger::info(COMP_INIT, "Initializing Keyboard", "install_keyboard()");

    if (settings->hasSection("KEYS")) {
        const cSection keysSection = settings->getSection("KEYS");
        m_keyboard->loadKeyBindings(&keysSection);
    } else {
        m_keyboard->loadKeyBindings();
    }
    Logger::info(COMP_INIT, "Initializing Key Bindings", "Loaded from [KEYS] section");

    PadBindings padBindings;
    padBindings.loadDefaults();
    if (settings->hasSection("PAD")) {
        padBindings.loadFromSection(settings->getSection("PAD"));
    }
    m_gamepadKeys.setBindings(padBindings);
    m_gamepadKeys.setScrollThreshold(m_gamepadScrollThreshold);

    m_Screen = std::make_unique<cSDLSystem>(m_gameSettings->m_screenW, m_gameSettings->m_screenH, title, m_windowed, m_scalingMode);
    // after SDL init (cSDLSystem), so pads that are already plugged in are found
    m_gamepad = std::make_unique<Gamepad>(m_gamepadDeadzone);
    if (!m_windowed) {
        m_Screen->setFullScreenMode();
    }

    const auto progressFile = PreferencesPath::file("campaign-progress.ini");
    if (!progressFile) {
        Logger::warn(COMP_INIT, "Campaign progress", "Could not get the user data directory, campaign progress is not remembered");
    } else {
        m_campaignProgress = std::make_unique<CampaignProgress>(*progressFile);
        m_services->campaignProgress = m_campaignProgress.get();
        std::string progressError;
        const CampaignProgressLoadResult progressLoadResult = m_campaignProgress->load(progressError);
        if (progressLoadResult == CampaignProgressLoadResult::Invalid) {
            Logger::warn(COMP_INIT, "Campaign progress", "Ignoring invalid progress file: {}", progressError);
        }
    }

    m_gameSettings->m_screenW = m_Screen->Width();
    m_gameSettings->m_screenH = m_Screen->Height();
    window = m_Screen->getWindows();
    renderer = m_Screen->getRenderer();

    // create ressources from scratch
    context = std::make_unique<ContextCreator>(renderer, settingsValidator.get());
    // share Graphics to all class what use ctx !
    ctx->setGraphicsContext(context->createGraphicsContext());
    // creation SDLDrawer and send it to GameContext, so it can be used by all classes that have access to GameContext
    std::unique_ptr<SDLDrawer> sdlDrawer = std::make_unique<SDLDrawer>(renderer);
    m_sdlDrawer = sdlDrawer.get();
    ctx->setSDLDrawer(std::move(sdlDrawer));
    // share Text to all class what use ctx !
    ctx->setTextContext(context->createTextContext(m_gameSettings.get(), m_sdlDrawer));
    //m_gameObjectsContext->getMap()->setGameContext(ctx.get());

    m_textDrawer = ctx->getTextContext()->getGameTextDrawer();

    std::unique_ptr<cSoundPlayer> soundPlayer = std::make_unique<cSoundPlayer>(settingsValidator->getFullName(eGameDirFileName::GFXAUDIO));
    auto audioContext = std::make_unique<AudioContext>(std::move(soundPlayer), m_gameSettings.get());
    m_audioContext = audioContext.get();
    ctx->setAudioContext(std::move(audioContext));
    if (!m_initialGameSettings->playSound) {
        m_audioContext->getSoundPlayer()->setSoundEnabled(false);
    }
    if (!m_gameSettings->m_playMusic) {
        m_audioContext->getSoundPlayer()->setMusicEnabled(false);
    }

    m_notificationArea->setDrawer(m_sdlDrawer);
    m_guiConsole = std::make_unique<GuiConsole>(
        m_sdlDrawer,
        m_textDrawer,
        m_notificationArea.get(),
        m_gameSettings->getScreenW(),
        m_gameSettings->getScreenH());

    auto previewMaps = m_gameObjectsContext->getPreviewMaps();
    previewMaps->setSDLDrawer(m_sdlDrawer); // inject render drawer into cPreviewMaps that is part of game objects context, so it can be used to create textures for map previews
    previewMaps->loadSkirmishMaps(); // load skirmish maps, so they are ready when we need them in the skirmish setup state

    // do it here, because it depends on fonts to be loaded
    m_mouse = std::make_unique<cMouse>(ctx.get());
    m_mouse->setSettings(m_gameSettings.get());
    m_services->mouse = m_mouse.get();

    /***
     * Viewport(s)
     */
    m_mapViewport = std::make_unique<cRectangle>(0, cSideBar::TopBarHeight, m_gameSettings->getScreenW() - cSideBar::SidebarWidth, m_gameSettings->getScreenH() - cSideBar::TopBarHeight);

    Logger::info(COMP_INIT, "cGame::setupGame", "Color conversion method set");

    Logger::info(COMP_INIT, "cGame::setupGame", "MOUSE: Mouse speed set");

    Logger::info(COMP_INIT, "cGame::setupGame", "=== GAME ===");

    // randomize timer
    auto t = static_cast<unsigned int>(time(nullptr));
    Logger::info(COMP_INIT, "cGame::setupGame", "Seed is {}", t);
    srand(t);

    m_gameSettings->m_playing = true;
    m_stateMachine->resetState();

    Logger::info(COMP_INIT, "cGame::setupGame", "Setup:  HOUSES");
    m_Houses = std::make_unique<cHousesInfo>();
    m_Houses->installHouses(gamesCfg);
    // A few messages for the player
    Logger::info(COMP_INIT, "cGame::setupGame", "Initializing:  PLAYERS");
    m_players->setupPlayers(m_Houses.get());
    cInfoContextCreator infoCreator(ctx->getGraphicsContext(), m_audioContext, m_rulesDirectory);
    infoCreator.installInfos(*m_infoContext);

    m_mapCamera.reset();

    m_mapCamera = std::make_unique<cMapCamera>(m_gameObjectsContext->getMap(), m_cameraDragMoveSpeed, m_cameraBorderOrKeyMoveSpeed, m_cameraEdgeMove, m_gameSettings.get(), m_mouse.get());
    m_services->mapCamera = m_mapCamera.get();
    m_structureUtils->serviceInit(m_services.get());

    // Now we are ready for the menu state
    setState(eGameState::MENU);

    m_focusManager->setEnabled(m_pauseWhenLosingFocus);

    // do install_upgrades after init, because init loads the INI file and then has the very latest
    // unit/structures catalog loaded - which the install_upgrades depends on.
    m_infoContext->setUpgradeInfos(infoCreator.createUpgradeInfos(m_infoContext.get(), m_gameSettings.get()));
    cPlayer *humanPlayer = m_gameObjectsContext->getPlayer(HUMAN);

    m_services->mapViewport = m_mapViewport.get();
    m_drawManager = std::make_unique<cDrawManager>(ctx.get(), humanPlayer, m_services.get());
    m_services->drawManager = m_drawManager.get();

    setupPlayers();

    playMusicByTypeForStateTransition(eMusicType::MENU);

    m_mouse->setMouseObserver(this);
    m_keyboard->setKeyboardObserver(this);

    // I need m_sdlDrawer to create cPreviewMaps
    // m_PreviewMaps = std::make_shared<cPreviewMaps>();

    // m_gameObjectsContext->getMap()->setGameContext(ctx.get());
    // Injection of services
    m_gameObjectsContext->serviceInit(m_services.get());

    // all has installed well. Let's rock and roll.
    SDL_HideCursor();
    return true;
}

/**
 * Set up players
 * (Elegible for combat state object initialization)
 */
void cGame::setupPlayers()
{
    m_players->setupRuntimePlayerComponents(m_sideBarFactory.get(), m_mouse.get(), m_dataCampaign->mission, m_services.get());
    setPlayerToInteractFor(m_gameObjectsContext->getPlayer(0));
}

bool cGame::isState(eGameState thisState) const
{
    return (m_stateMachine->getState() == thisState);
}

void cGame::jumpToSelectYourNextConquestMission(int missionNr)
{
    if (missionNr == CampaignProgress::FIRST_MISSION) {
        m_dataCampaign->mission = CampaignProgress::FIRST_MISSION;
        m_dataCampaign->region = 1;
        return;
    }

    cGameState *state = m_creatorState->getOrCreateState(eGameState::REGION, true);
    auto *pState = dynamic_cast<cSelectYourNextConquestState *>(state);
    if (!pState) {
        Logger::error(COMP_GAME, "cGame::jumpToSelectYourNextConquestMission", "Failed to create cSelectYourNextConquestState for mission {}. Aborting.", missionNr);
        return;
    }

    pState->calculateOffset();
    pState->installWorld();

    cPlayer *humanPlayer = m_gameObjectsContext->getPlayer(HUMAN);
    int missionZeroBased = missionNr - 1;
    m_dataCampaign->mission = missionZeroBased;

    // a 'missionX.ini' file is from 1 til (including) 8
    // to play mission 2 (passed as missionNr param), we have to load up mission1.ini
    // meaning we have to use the 'zero based' value here
    pState->fastForwardUntilMission(missionZeroBased, humanPlayer->getHouse());
    pState->regionSetupNextMission(missionZeroBased, humanPlayer->getHouse());
}

void cGame::setState(eGameState newState)
{
    m_stateMachine->transitionTo(newState);
}

void cGame::onTransitionStarting(eGameState from, eGameState to)
{
    if (to == eGameState::BRIEFING && from == eGameState::TELLHOUSE && m_campaignProgress &&
        CampaignProgress::supportsHouse(m_dataCampaign->housePlayer) &&
        m_campaignProgress->markStarted(m_dataCampaign->housePlayer)) {
        saveCampaignProgress();
    }
}

void cGame::playMusic(eMusicType musicType)
{
    playMusicByTypeForStateTransition(musicType);
}

void cGame::setCheatMode(bool enabled)
{
    m_gameSettings->m_cheatMode = enabled;
}

void cGame::setMouseNormal()
{
    m_mouse->setTile(eMouseTile::NORMAL);
}

void cGame::takeBackgroundScreen()
{
    takeBackGroundScreen();
}

void cGame::onTransitionToPlaying(cGameState *, bool isNew)
{
    if (isNew) {
        m_dataCampaign->housePlayer = m_gameObjectsContext->getPlayer(HUMAN)->getHouse();
    }

    m_drawManager->reset();
    if (!isNew) {
        m_drawManager->missionInit();
    }
    // evaluate all players, so we have initial 'alive' values set properly
    m_players->evaluateStillAliveForAI();
    m_gameObjectsContext->getParticles().reset();
    // in-between solution until we have a proper combat state object
    m_drawManager->init();

    // handle update
    s_GameEvent event {
        .eventType = eGameEventType::GAME_EVENT_ABOUT_TO_BEGIN,
    };
    // the game is about to begin!
    onNotifyGameEvent(event);
    m_timeManager->startTimer();
}

void cGame::onTransitionToPlayingFromOptions()
{
    m_timeManager->restartTimer();
    takeBackGroundScreen();
    m_gameObjectsContext->getPlayer(HUMAN)->getGameControlsContext()->onFocusMouseStateEvent();
}

void cGame::onTransitionToOptions(bool fromPlaying)
{
    if (fromPlaying) {
        // so we don't draw mouse cursor
        m_drawManager->drawCombatState();
        m_timeManager->pauseTimer();
    }
    // else we fall back what was on screen, (which includes mouse cursor for now)
}

void cGame::onTransitionToOptionsExisting(cGameState *state, eGameState from)
{
    // This feels awkward. For now, I'll keep it (if it works), but this will change
    // once we have a proper game playing state and we need to transition properly between states
    auto *pState = dynamic_cast<cOptionsState *>(state);
    // you cannot 'go back' to mission select
    if (from != eGameState::MISSIONSELECT) {
        pState->setPrevState(from);
    }
    else {
        pState->refresh(); // rebuilds UI windows, but keeps background
    }
}

void cGame::onTransitionToRegionNew(cGameState *state)
{
    auto *pState = dynamic_cast<cSelectYourNextConquestState *>(state);
    pState->calculateOffset();
    Logger::info(COMP_INIT, "cGame::loadScenario", "Setup:  WORLD");
    pState->installWorld();
    if (m_dataCampaign->mission > 1) {
        pState->conquerRegions();
    }
    // first creation
    pState->regionSetupNextMission(m_dataCampaign->mission, m_gameObjectsContext->getPlayer(HUMAN)->getHouse());
}

void cGame::onTransitionToRegionExisting(cGameState *state, bool fromWinLoseBrief)
{
    // came from a win/lose brief state, so make sure to set up the next state
    if (!fromWinLoseBrief) {
        return;
    }
    auto *pState = dynamic_cast<cSelectYourNextConquestState *>(state);

    // always reset: a cached state left in REGSTATE_FADEOUT would never accept clicks (losing mission 2)
    pState->conquerRegions();

    if (m_missionWasWon) {
        // we won
        pState->regionSetupNextMission(m_dataCampaign->mission, m_gameObjectsContext->getPlayer(HUMAN)->getHouse());
    }
    else {
        // OR: did not win
        pState->regionSetupLostMission();
    }
}

void cGame::onTransitionToSkirmish()
{
    m_players->initPlayers(false, m_gameSettings.get(), m_dataCampaign.get(), m_services.get());
}

void cGame::onEnteringTellHouse()
{
    m_dataCampaign->housePlayer = m_gameObjectsContext->getPlayer(HUMAN)->getHouse();
}

void cGame::onEnteringLoseBrief()
{
    // the defeated human player is reset to GENERALHOUSE, so use the remembered campaign house
    m_audioContext->playMusicByTypeForStateTransition(eMusicType::BRIEFING, m_dataCampaign->housePlayer);
}

void cGame::thinkFast_fading()
{
    m_cScreenFader->update();
}

cGame::~cGame()
{
}

void cGame::prepareMentatForPlayer()
{
    if (m_stateMachine->getState() == eGameState::BRIEFING) {
        missionInit();
        setupPlayers();
        auto *pState = dynamic_cast<cMentatState *>(m_creatorState->getState(eGameState::BRIEFING));
        pState->prepareMentat(m_dataCampaign->housePlayer);
    }
    else if (m_stateMachine->getState() == eGameState::WINBRIEF) {
        auto *pState = dynamic_cast<cMentatState *>(m_creatorState->getState(eGameState::WINBRIEF));
        pState->prepareMentat(m_dataCampaign->housePlayer);
    }
    else if (m_stateMachine->getState() == eGameState::LOSEBRIEF) {
        auto *pState = dynamic_cast<cMentatState *>(m_creatorState->getState(eGameState::LOSEBRIEF));
        pState->prepareMentat(m_dataCampaign->housePlayer);
    }
}

// starts the developer zoo map like the first Atreides mission, without touching the campaign progress
void cGame::startZooMap()
{
    if (!std::filesystem::exists(ZOO_MAP_FILE)) {
        Logger::warn(COMP_INIT, "Zoo map", "{} not found", ZOO_MAP_FILE);
        return;
    }

    m_gameObjectsContext->getPlayer(HUMAN)->setHouse(houseID::ATREIDES);
    m_dataCampaign->housePlayer = houseID::ATREIDES;
    m_dataCampaign->zooMap = true;
    m_dataCampaign->mission = CampaignProgress::FIRST_MISSION;
    m_dataCampaign->region = 1;
    setNextStateToTransitionTo(eGameState::BRIEFING);
    initiateFadingOut();
}

void cGame::prepareMentatToTellAboutHouse(houseID house)
{
    m_gameObjectsContext->getPlayer(HUMAN)->setHouse(house);
    m_dataCampaign->housePlayer = house;
    m_dataCampaign->zooMap = false;
    const int nextMission = m_campaignProgress && CampaignProgress::supportsHouse(house)
        ? m_campaignProgress->nextMission(house)
        : 0;
    if (nextMission >= CampaignProgress::FIRST_MISSION + 1 ||
        (m_gameSettings->isAllMissionsUnlocked() && CampaignProgress::supportsHouse(house))) {
        setNextStateToTransitionTo(eGameState::MISSIONSELECT);
        initiateFadingOut();
        return;
    }
    if (nextMission == CampaignProgress::FIRST_MISSION) {
        m_dataCampaign->mission = CampaignProgress::FIRST_MISSION;
        m_dataCampaign->region = 1;
        setNextStateToTransitionTo(eGameState::BRIEFING);
        initiateFadingOut();
        return;
    }

    bool stateAlreadyExisted = m_creatorState->hasState(eGameState::TELLHOUSE);
    auto *pState = dynamic_cast<cTellHouseState *>(m_creatorState->getState(eGameState::TELLHOUSE));
    if (!stateAlreadyExisted) {
        playMusicByTypeForStateTransition(eMusicType::BRIEFING);
    }
    pState->prepareMentat(house);
    setNextStateToTransitionTo(eGameState::TELLHOUSE);
    initiateFadingOut();
}

void cGame::loadScenario()
{
    if (!m_creatorState->hasState(eGameState::BRIEFING)) {
        // creating the state loads the scenario (see cMentatState constructor), loading again would duplicate it
        m_creatorState->getState(eGameState::BRIEFING);
        return;
    }

    auto *pState = dynamic_cast<cMentatState *>(m_creatorState->getState(eGameState::BRIEFING));
    if (!pState) return; // state not yet created; prepareMentat() in the constructor will load the scenario
    pState->loadScenario(m_reinforcements.get());
}

void cGame::storeCampaignMapPreview()
{
    const MapGeometry *geometry = m_gameObjectsContext->getMapGeometry();
    cMap *map = m_gameObjectsContext->getMap();
    std::vector<int> terrain;
    terrain.reserve(geometry->getMaxCells());
    for (int cell = 0; cell < geometry->getMaxCells(); cell++) {
        terrain.push_back(map->getCellType(cell));
    }

    std::string error;
    m_gameObjectsContext->getPreviewMaps()->setPlayedMapText(
        campaignMapToText(geometry->getWidth(), geometry->getHeight(), terrain, m_dataCampaign->mission, error));
    if (!error.empty()) {
        Logger::warn(COMP_MAP, "cGame", "No map preview for GET_MAPS: {}", error);
    }
}

void cGame::goingToWinLoseBrief(eGameState value)
{
    setState(value);
    prepareMentatForPlayer();

}

void cGame::changeStateFromMentat()
{
    if (isState(eGameState::BRIEFING)) {
        // proceed, play mission (it is already loaded before we got here)
        setNextStateToTransitionTo(eGameState::PLAYING);
        m_drawManager->missionInit();
        storeCampaignMapPreview();

        // CENTER MOUSE
        setMousePosition(m_gameSettings->getScreenW() / 2, m_gameSettings->getScreenH() / 2);

        initiateFadingOut();

        playMusicByType(eMusicType::PEACE);
        return;
    }

    if (m_gameSettings->isSkirmish()) {
        if (isState(eGameState::WINBRIEF) || isState(eGameState::LOSEBRIEF)) {
            // regardless of drawStateWinning or drawStateLosing, always go back to main menu
            setNextStateToTransitionTo(eGameState::SETUPSKIRMISH);
            missionInit();
            initiateFadingOut();
        }
        else {
            Logger::warn(COMP_GAME, "cProceedButtonCommand", "pressed in skirmish mode but state is not WINBRIEF nor LOSEBRIEF");
        }
        return;
    }

    // NOT a skirmish game
    Logger::info(COMP_GAME, "cGame::changeStateFromMentat", "state {}, campaign mission {}, region {}", gameStateToString(m_stateMachine->getState()), m_dataCampaign->mission, m_dataCampaign->region);

    // won the last mission, nothing left to conquer: show the credits (they lead back to the main menu)
    if (isState(eGameState::WINBRIEF) && m_dataCampaign->mission >= LAST_CAMPAIGN_MISSION) {
        setNextStateToTransitionTo(eGameState::CREDITS);

        initiateFadingOut();
        return;
    }

    // won mission, transition to region selection (Select your next Conquest)
    if (isState(eGameState::WINBRIEF)) {
        setNextStateToTransitionTo(eGameState::REGION);

        initiateFadingOut();
        return;
    }

    // lost mission
    if (isState(eGameState::LOSEBRIEF)) {
        missionInit();
        // lost mission > 1, so we go back to region select
        if (m_dataCampaign->mission > 1)   {
            setNextStateToTransitionTo(eGameState::REGION);

            m_dataCampaign->mission--; // we did not win
        }
        else {
            // mission 1 failed, really?..., back to mentat with briefing
            setNextStateToTransitionTo(eGameState::BRIEFING);
            prepareMentatForPlayer();
            playMusicByType(eMusicType::BRIEFING);
        }

        initiateFadingOut();
        return;
    }
}

void cGame::startNetworkIfRequested()
{
    if (!m_initialGameSettings->useNetwork) return;

    CommandTable commands = makeDefaultCommandTable(D2TM_VERSION, __DATE__);
    auto logBroadcaster = std::make_shared<LogBroadcaster>();
    cLog *log = Logger::g_loggerInstance;
    if (log) {
        addGetLogCommand(commands, {
            logBroadcaster,
            [this] { return m_stateMachine->getState() == eGameState::MENU; },
            [log] { return log->flushAndGetSize(); },
            log->filename()
        });
    }

    addGetMapsCommand(commands, {
        [this] { return m_stateMachine->getState() == eGameState::PLAYING; },
        [this] { return m_gameObjectsContext->getPreviewMaps()->getPlayedMapText(); }
    });

    auto positions = std::make_shared<LogBroadcaster>();
    auto brainFeed = std::make_shared<BroadcastBrainFeed>(MAX_PLAYERS, [this](int player) { return collectBrain(player); });
    addSubscribeCommand(commands, {
        positions,
        BroadcastPositionsFeed::MAX_QUEUED_LINES,
        [this] { return m_stateMachine->getState() == eGameState::PLAYING; },
        [this] { return m_gameObjectsContext->getMapGeometry()->getWidth(); },
        [this] { return m_gameObjectsContext->getMapGeometry()->getHeight(); },
        [brainFeed](int player) { return brainFeed->broadcasterFor(player); }
    });

    auto server = std::make_unique<TcpNetworkServer>(std::move(commands));
    std::string error;
    if (server->start(error)) {
        if (log) {
            log->setLineSink([logBroadcaster](const std::string &line) { logBroadcaster->publish(line); });
        }
        Logger::info(COMP_NONE, "Network", "Listening for commands on TCP port {}", TcpNetworkServer::DEFAULT_PORT);
        m_networkServer = std::move(server);
        m_positionsFeed = std::make_unique<BroadcastPositionsFeed>(positions, [this] { return collectPositions(); });
        m_brainFeed = std::move(brainFeed);
    } else {
        Logger::error(COMP_NONE, "Network", "Could not listen on TCP port {}: {}", TcpNetworkServer::DEFAULT_PORT, error);
    }
}

std::optional<BrainSnapshot> cGame::collectBrain(int playerIndex)
{
    if (m_stateMachine->getState() != eGameState::PLAYING) return std::nullopt;

    const cPlayer *player = m_players->getPlayer(playerIndex);
    if (player == nullptr) return std::nullopt;

    auto runner = player->getBrainSnapshot();
    if (!runner) return std::nullopt;

    BrainSnapshot snapshot;
    snapshot.player = playerIndex;
    snapshot.brain = std::move(runner->brainName);
    snapshot.paused = runner->pausedTicks;
    snapshot.vars = std::move(runner->vars);
    snapshot.rules = std::move(runner->rules);
    snapshot.reads = std::move(runner->reads);
    snapshot.squads = std::move(runner->squads);
    return snapshot;
}

std::optional<PositionsSnapshot> cGame::collectPositions()
{
    if (m_stateMachine->getState() != eGameState::PLAYING) {
        return std::nullopt;
    }

    // one block per player that owns something (sorted by player), made when it is first needed
    std::map<int, PlayerPositions> blocks;
    const auto blockOf = [&](int player) -> PlayerPositions & {
        auto [found, isNew] = blocks.try_emplace(player);
        if (isNew) {
            PlayerPositions &block = found->second;
            block.player = player;
            if (const cPlayer *owner = m_players->getPlayer(player)) {
                const Color color = owner->getMinimapColor();
                block.house = static_cast<int>(owner->getHouse());
                block.color = (static_cast<std::uint32_t>(color.r) << 16) | (static_cast<std::uint32_t>(color.g) << 8) | color.b;
            }
        }
        return found->second;
    };

    // only units and structures that are alive and on the map: no free pool slots, no dead ones, no unit that is carried
    // or inside a structure. Fog of war is not applied: this is the whole battlefield, as a spectator sees it.
    cUnits *units = m_gameObjectsContext->getUnits();
    for (int i = 0; i < cUnits::capacity(); i++) {
        cUnit *unit = units->getUnit(i);
        if (unit == nullptr || !unit->isAlive()) continue;

        PlayerPositions &block = blockOf(unit->getPlayerId());
        if (unit->isAirbornUnit()) {
            block.flying.push_back(unit->getCell());
        } else if (unit->isInfantryUnit()) {
            block.infantry.push_back(unit->getCell());
        } else {
            block.mechanical.push_back(unit->getCell());
        }
    }

    for (auto &structure : m_gameObjectsContext->getStructures()) {
        if (!structure || !structure->isValid()) continue;
        PlayerPositions &block = blockOf(structure->getPlayerId());
        for (const int cell : structure->getCellsOfStructure()) {
            block.buildings.push_back(cell);
        }
    }

    PositionsSnapshot snapshot;
    for (auto &entry : blocks) {
        snapshot.players.push_back(std::move(entry.second));
    }
    return snapshot;
}

void cGame::thinkFast()
{
    m_networkServer->processCommands();
    thinkFast_fading();
    thinkFast_audio();
    m_notificationArea->thinkFast();
    if (m_stateMachine->getCurrentState()) {
        m_stateMachine->getCurrentState()->thinkFast();
    }
    if (m_drawManager) {
        m_drawManager->thinkFast();
    }
}

void cGame::setPlayerToInteractFor(cPlayer *pPlayer)
{
    m_controlledPlayer = pPlayer;
}

void cGame::dispatchGameEvent(const s_GameEvent &event)
{
    if (m_gameSettings->isDebugMode()) {
        Logger::trace(eLogComponent::COMP_NONE, "cGame::dispatchGameEvent", "event {}", s_GameEvent::toString(event));
    }

    m_gameObjectsContext->getMap()->onNotifyGameEvent(event);

    if (m_stateMachine->getCurrentState()) {
        m_stateMachine->getCurrentState()->onNotifyGameEvent(event);
    }

    if (event.eventType == eGameEventType::GAME_EVENT_NOTIFICATION) {
        if (const auto *notifEvent = std::get_if<NotificationEvent>(&event.data)) {
            if (notifEvent->player == nullptr || notifEvent->player == m_controlledPlayer) {
                m_notificationArea->addNotification(notifEvent->message, notifEvent->type);
            }
        } else {
            Logger::warn(COMP_GAME, "cGame::dispatchGameEvent", "GAME_EVENT_NOTIFICATION did not carry a NotificationEvent");
        }
    }

    m_gameObjectsContext->getPlayers()->onNotifyGameEvent(event);

    m_missionStatsCollector->onNotifyGameEvent(event);
}

void cGame::onNotifyGameEvent(const s_GameEvent &event)
{
    m_eventEmitter->emit(event);
}

void cGame::onNotifyMouseEvent(const s_MouseEvent &event)
{
    if (m_drawManager) {
        // keep mouse drawer updates before state handling to preserve legacy ordering
        m_drawManager->getMouseDrawer()->onNotify(event);
    }

    if (m_guiConsole->isVisible()) {
        m_guiConsole->onNotifyMouseEvent(event);
    }

    // pass through any classes that are interested
    if (m_stateMachine->getCurrentState() && m_cScreenFader->getAction() != eFadeAction::FadeOut) {
        m_stateMachine->getCurrentState()->onNotifyMouseEvent(event);
    }

    syncTextInputState();
}

void cGame::onNotifyKeyboardEvent(const cKeyboardEvent &event)
{
    // The console is disabled by default for now (Console in settings.ini): it opens in every state,
    // is hard to close, swallows keyboard input and only knows "help". When disabled it never opens.
    // TODO(#1632) - only open in game and main menu, close with Escape, add real commands
    if (m_gameSettings->isConsoleEnabled() && isConsoleToggleKey(event)) {
        m_guiConsole->toggle();
        syncTextInputState();
        return;
    }

    if (m_guiConsole->isVisible()) {
        if (m_guiConsole->isKeyboardCaptured() && isConsoleToggleTextInput(event)) {
            return;
        }

        m_guiConsole->onNotifyKeyboardEvent(event);
        if (m_guiConsole->isKeyboardCaptured()) {
            syncTextInputState();
            return;
        }
    }

    // pass through any classes that are interested
    if (m_stateMachine->getCurrentState()) {
        m_stateMachine->getCurrentState()->onNotifyKeyboardEvent(event);

        if (m_stateMachine->getCurrentState()->isKeyboardCapturedByUi()) {
            syncTextInputState();
            return;
        }
    }

    syncTextInputState();

    switch (event.getType()) {
        case eKeyEventType::HOLD:
            onKeyDownGame(event);
            break;
        case eKeyEventType::PRESSED:
            onKeyPressedGame(event);
            break;
        default:
            break;
    }
}

void cGame::transitionStateIfRequired()
{
    if (m_nextState.has_value()) {
        setState(*m_nextState);

        if (m_nextState == eGameState::BRIEFING) {
            playMusicByType(eMusicType::BRIEFING);
            prepareMentatForPlayer();
        }

        m_nextState.reset();
    }
}

void cGame::setNextStateToTransitionTo(eGameState newState)
{
    m_nextState = newState;
}

void cGame::saveBmpScreenToDisk()
{
    // Screenshot key fires during updateMouseAndKeyboardState(), before
    // beginDrawingToTexture(actualRenderer). The default render target is
    // SDL3's logical presentation texture which has been cleared to black.
    // Read from actualRenderer directly — it holds the last complete frame.
    SDL_SetRenderTarget(renderer, actualRenderer->tex.get());
    bool saved = cScreenShotSaver::saveScreen(renderer, m_gameSettings->m_screenW, m_gameSettings->m_screenH);
    SDL_SetRenderTarget(renderer, nullptr);
    if (saved) {
        m_notificationArea->addNotification("Screenshot saved.", eNotificationType::NEUTRAL);
    }
}

void cGame::onKeyDownGame(const cKeyboardEvent &)
{
    
}

void cGame::onKeyPressedGame(const cKeyboardEvent &event)
{
    if (m_gameSettings->isDebugMode() && isState(eGameState::MENU)) {
        if (event.isAction(eKeyAction::DEBUG_WIN)) {
            m_gameSettings->setAllMissionsUnlocked(true);
            m_notificationArea->addNotification("All campaign missions unlocked", eNotificationType::NEUTRAL);
        }
        if (event.isAction(eKeyAction::DEBUG_LOSE)) {
            m_gameSettings->setAllMissionsUnlocked(false);
            m_notificationArea->addNotification("Campaign missions follow your progress", eNotificationType::NEUTRAL);
        }
    }

    if (event.isAction(eKeyAction::SCREENSHOT)) {
        saveBmpScreenToDisk();
    }

    if (event.isAction(eKeyAction::TOGGLE_MUSIC)) {
        m_audioContext->toggleMusic();
        m_notificationArea->addNotification("Music toggle successfully", eNotificationType::NEUTRAL);
    }

    if (event.isAction(eKeyAction::MUSIC_VOLUME_DOWN)) {
        m_audioContext->changeMusicVolume(-10);
        m_notificationArea->addNotification("Music volume down", eNotificationType::NEUTRAL);
    }

    if (event.isAction(eKeyAction::MUSIC_VOLUME_UP)) {
        m_audioContext->changeMusicVolume(10);
        m_notificationArea->addNotification("Music volume up", eNotificationType::NEUTRAL);
    }

    if (event.isAction(eKeyAction::GAME_SPEED_UP)) {
        auto timerManager = ctx->getTimeManager();
        timerManager->setGlobalSpeedVariation(-1);
        m_notificationArea->addNotification("Game speed up", eNotificationType::NEUTRAL);
    }

    if (event.isAction(eKeyAction::GAME_SPEED_DOWN)) {
        auto timerManager = ctx->getTimeManager();
        timerManager->setGlobalSpeedVariation(1);
        m_notificationArea->addNotification("Game speed down", eNotificationType::NEUTRAL);
    }

    if (event.isAction(eKeyAction::TOGGLE_FULLSCREEN)) {
        if (m_windowed) {
            m_Screen->setFullScreenMode();
            m_windowed = false;
        } else {
            m_Screen->setWindowMode();
            m_windowed = true;
        }
    }

    if (event.isAction(eKeyAction::TOGGLE_SCALING_MODE)) {
        m_Screen->toggleScalingMode();
        m_scalingMode = m_Screen->getScalingMode();
        auto message = std::format("Scaling mode: {}", m_scalingMode == eScalingMode::INTEGER_SCALE ? "Integer scale" : "Letterbox");
        m_notificationArea->addNotification(message, eNotificationType::NEUTRAL);
    }

    if (event.isAction(eKeyAction::TOGGLE_CHEAT)) {
        m_gameSettings->m_cheatMode = !m_gameSettings->m_cheatMode;
        auto message = std::format("Cheat mode {}", m_gameSettings->m_cheatMode ? "enabled" : "disabled");
        Logger::info(COMP_CHEATS, "Cheat mode", "{}", message);
        m_notificationArea->addNotification(message, eNotificationType::OTHER);
    }
}

void cGame::playSound(audioID sampleId)
{
    m_audioContext->playSound(sampleId);
}

void cGame::playSound(audioID sampleId, int vol)
{
    m_audioContext->playSound(sampleId, vol);
}

void cGame::playMusicByTypeForStateTransition(eMusicType iType)
{
    m_audioContext->playMusicByTypeForStateTransition(iType, m_gameObjectsContext->getPlayer(HUMAN)->getHouse());
}

bool cGame::playMusicByType(eMusicType iType, bool triggerWithVoice)
{
    return m_audioContext->playMusicByType(iType, triggerWithVoice, isState(eGameState::PLAYING), m_gameObjectsContext->getPlayer(HUMAN)->getHouse());
}

int cGame::getMaxVolume()
{
    return m_audioContext->getMaxVolume();
}

void cGame::thinkNormal()
{
    m_positionsFeed->tick();
    m_brainFeed->tick();
    if (m_stateMachine->getCurrentState()) {
        m_stateMachine->getCurrentState()->thinkNormal();
    }
}

void cGame::thinkSlow()
{
    if (m_stateMachine->getCurrentState()) {
        m_stateMachine->getCurrentState()->thinkSlow();
    }
    m_timeManager->capFps();
    m_timeManager->adaptWaitingTime();
}

void cGame::thinkCache()
{
    ctx->resetCache();
}

void cGame::onKeyDownDebugMode(const cKeyboardEvent &event)
{
    const cPlayer *humanPlayer = m_gameObjectsContext->getPlayer(HUMAN);
    if (event.isAction(eKeyAction::DEBUG_WIN)) {
        setMissionWon();
    }

    if (event.isAction(eKeyAction::DEBUG_LOSE)) {
        setMissionLost();
    }

    if (event.isAction(eKeyAction::DEBUG_GIVE_CREDITS)) {
        for (int i = 0; i < AI_WORM; i++) {
            m_gameObjectsContext->getPlayer(i)->setCredits(5000);
        }
    }

    if (event.isAction(eKeyAction::DEBUG_DESTROY_AT_CURSOR)) {
        int mc = humanPlayer->getGameControlsContext()->getMouseCell();
        if (mc > -1) {
            int idOfUnitAtCell = m_gameObjectsContext->getMap()->getCellIdUnitLayer(mc);
            if (idOfUnitAtCell > -1) {
                m_gameObjectsContext->getUnit(idOfUnitAtCell)->die(true, false);
            }

            int idOfStructureAtCell = m_gameObjectsContext->getMap()->getCellIdStructuresLayer(mc);
            if (idOfStructureAtCell > -1) {
                m_gameObjectsContext->getStructures()[idOfStructureAtCell]->die();
            }

            idOfUnitAtCell = m_gameObjectsContext->getMap()->getCellIdWormsLayer(mc);
            if (idOfUnitAtCell > -1) {
                m_gameObjectsContext->getUnit(idOfUnitAtCell)->die(false, false);
            }

            idOfUnitAtCell = m_gameObjectsContext->getMap()->getCellIdAirUnitLayer(mc);
            if (idOfUnitAtCell > -1) {
                m_gameObjectsContext->getUnit(idOfUnitAtCell)->die(false, false);
            }
        }
    }

    if (event.isAction(eKeyAction::DEBUG_DAMAGE_AT_CURSOR)) {
        int mc = humanPlayer->getGameControlsContext()->getMouseCell();
        if (mc > -1) {
            int idOfUnitAtCell = m_gameObjectsContext->getMap()->getCellIdUnitLayer(mc);
            if (idOfUnitAtCell > -1) {
                cUnit *pUnit = m_gameObjectsContext->getUnit(idOfUnitAtCell);
                int damageToTake = pUnit->getHitPoints() - 25;
                if (damageToTake > 0) {
                    pUnit->takeDamage(damageToTake, -1, -1);
                }
            }
        }
    } else if (event.isAction(eKeyAction::DEBUG_REVEAL_MAP)) {
        for (int i = 0; i < AI_WORM; i++) {
            m_gameObjectsContext->getMap()->clear_all(i);
        }
    }

    if (event.isAction(eKeyAction::DEBUG_KILL_CARRYALLS)) {
        const std::vector<int> &myUnitsForType = humanPlayer->getAllMyUnitsForType(unitTypeID::CARRYALL);
        for (auto &unitId : myUnitsForType) {
            cUnit *pUnit = m_gameObjectsContext->getUnit(unitId);
            pUnit->die(true, false);
        }
    }
}

void cGame::setMousePosition(int w, int h)
{
    m_mouse->setCursorPosition(window, w,h);
}

// Fading between menu items
void cGame::initiateFadingOut()
{
    m_cScreenFader->startFadeOut();

    m_sdlDrawer->beginDrawingToTexture(screenTexture);
    SDL_RenderTexture(renderer, actualRenderer->tex.get(), nullptr, nullptr);
    m_sdlDrawer->endDrawingToTexture();
}

void cGame::takeBackGroundScreen()
{
    m_sdlDrawer->beginDrawingToTexture(screenTexture);
    SDL_RenderTexture(renderer, actualRenderer->tex.get(), nullptr, nullptr);
    m_sdlDrawer->endDrawingToTexture();
}

s_DataCampaign* cGame::getDataCampaign() const
{
    return m_dataCampaign.get();
}

void cGame::checkMissionWinOrFail()
{
    if (m_gameConditionChecker->isMissionFailed()) {
        setMissionLost();
        return;
    }

    if (m_gameConditionChecker->isMissionWon()) {
        setMissionWon();
        return;
    }
}

void cGame::loadMapFromEditor(int map)
{
    setState(eGameState::EDITOR);
    auto *pState = dynamic_cast<cEditorState*>(m_creatorState->getState(eGameState::EDITOR));
    pState->loadMap(map);
}
