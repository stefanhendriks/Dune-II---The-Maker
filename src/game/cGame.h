/**
 * @file cGame.h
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

class cSetupSkirmishState;
class cMouse;
#include "controls/Gamepad.hpp"
#include "gameobjects/players/HouseID.hpp"
#include "controls/GamepadCursor.hpp"
#include "controls/GamepadKeys.hpp"
#include "controls/cKeyboard.h"
#include "definitions.h"
#include "utils/AudioID.hpp"
class cRectangle;
#include "observers/cScenarioObserver.h"
#include "game/IStateCallbacks.hpp"
#include "game/eScalingMode.h"
#include "include/eGameState.h"
#include "network/NetworkServer.hpp"
#include "network/NullNetworkServer.hpp"
#include "network/BrainFeed.hpp"
#include "network/PositionsFeed.hpp"

#include <memory>
#include <optional>
#include <string>
#include <SDL3/SDL.h>
#include <SDL3_mixer/SDL_mixer.h>

class cGameControlsContext;
class cGameObjectContext;
class cInfoContext;
class cGameState;
class cPlayer;
class cPlayers;
class AudioContext;
class cSDLSystem;
class cHousesInfo;
class cReinforcements;
class cPreviewMaps;
struct InitialGameSettings;
class cGameSettings;
class cTextDrawer;

class cNotificationArea;
class GuiConsole;

class cStructureFactory;
class cSideBarFactory;
class cBuildingListFactory;

class ContextCreator;
class GameContext;
class cScreenShake;
class cFocusManager;
class cGameConditionChecker;
class cMissionStatsCollector;
class cScreenFader;
class SDLDrawer;
class cMapCamera;
class cDrawManager;
class cTimeManager;
class cStructureUtils;
class Texture;
class ScenarioLoader;
class cEventEmitter;
class cCreatorState;
class CampaignProgress;
class GameStateMachine;
class GameStateTransition;
class MentatFlow;
class MissionFlow;
class ScenarioFlow;
class VideoFlow;

struct s_DataCampaign;
// struct s_PreviewMap;
// Naming thoughts:
// member variables, start with m_<camelCasedVariableName>
//
// functions are camelCased()
// exceptions (for now):
// think()
// thinkFast_...()
// thinkSlow_....() --> for now used to distinguish certain speed of "thinking" / invocations

struct sGameServices;

class cGame : public cScenarioObserver, cInputObserver, IStateCallbacks {

public:
    cGame();
    ~cGame();

    void jumpToSelectYourNextConquestMission(int missionNr);

    void setRulesDirectory(const std::string &directory) {
        m_rulesDirectory = directory;
    }

    std::unique_ptr<cRectangle> m_mapViewport;
    // TODO: move these to a another class that we can pass around, instead of having them as global variables.
    // begin
    std::unique_ptr<cMapCamera> m_mapCamera;
    std::unique_ptr<cDrawManager> m_drawManager;
    std::unique_ptr<cStructureUtils>   m_structureUtils;
    std::unique_ptr<cReinforcements> m_reinforcements;
    // end

    //todo: this should get moved to private, but not yet.
    std::unique_ptr<cGameObjectContext> m_gameObjectsContext;
    
    //todo: this should get moved to private, but not yet.
    std::unique_ptr<cInfoContext> m_infoContext;

    //todo: this should get moved to private, but not yet.
    std::unique_ptr<cGameSettings> m_gameSettings;

    // std::unique_ptr<cStructureFactory> m_structureFactory;
    std::unique_ptr<cSideBarFactory> m_sideBarFactory;
    std::unique_ptr<cBuildingListFactory> m_buildingListFactory;


    // Initialization functions
    void init();		            // initialize all game variables
    void missionInit();             // initialize variables for mission loading only
    void setupPlayers();            // initialize players only (combat state initialization)
    bool setupGame();               // only call once, to initialize game object (TODO: in constructor?)
    void shutdown();
    // void loadSkirmishMaps() const;
    void loadScenario();

    void runAutoTest(cSetupSkirmishState &setup);
    void addPlayerResults(std::chrono::seconds gameTime);
    void run();			            // run the game (MAIN LOOP)

    void initiateFadingOut();        // fade out with current screen_bmp, this is a little game loop itself!
    void prepareMentatForPlayer();

    bool isState(eGameState thisState) const;

    // Use this instead
    void setNextStateToTransitionTo(eGameState newState);

    // Game acts as a facade, delegates to sound player
    void playSound(audioID sampleId); // Maximum volume
    void playSound(audioID sampleId, int vol);

    void playMusicByTypeForStateTransition(eMusicType iType);
    bool playMusicByType(eMusicType iType, bool triggerWithVoice = false);

    int getMaxVolume();

    void setPlayerToInteractFor(cPlayer *pPlayer);
    void setMousePosition(int w, int h);


    // Event handling
    void onNotifyGameEvent(const s_GameEvent &event) override;
    void onNotifyMouseEvent(const s_MouseEvent &event) override;
    void onNotifyKeyboardEvent(const cKeyboardEvent &event) override;

    void setMissionLost();
    void setMissionWon();

    void prepareMentatToTellAboutHouse(houseID house);
    void startZooMap();

    void thinkFast();
    void startNetworkIfRequested();
    std::optional<BrainSnapshot> collectBrain(int player); // what SUBSCRIBE BRAIN clients get every thinkNormal
    std::optional<PositionsSnapshot> collectPositions(); // what SUBSCRIBE POSITIONS clients get every thinkNormal
    void thinkNormal();
    void thinkSlow();
    void thinkCache();

    void applySettings(std::unique_ptr<InitialGameSettings> gs);
    // the options as they are right now, including changes made while playing (music, fog of war, fullscreen, ...)
    InitialGameSettings currentSettings() const;
    void changeStateFromMentat();
    void loadMapFromEditor(int map);

    void takeBackGroundScreen();

    void goingToWinLoseBrief(eGameState value);
    void storeCampaignMapPreview(); // builds the GET_MAPS preview of the campaign mission that starts

    s_DataCampaign* getDataCampaign() const;

    void checkMissionWinOrFail();

private:
    bool m_windowed;        			    // windowed
    eScalingMode m_scalingMode;             // how the game scales to the screen in fullscreen
    bool m_pauseWhenLosingFocus;            // pausing the game when losing focus
    float m_cameraDragMoveSpeed;            // speed of camera when dragging mouse (default = 0.5f)
    float m_cameraBorderOrKeyMoveSpeed;     // speed of camera when hitting mouse border or pressing keys (default = 0.5f)
    float m_gamepadCursorSpeed = 600.0f;    // pixels per second the pad-driven cursor moves at full stick tilt
    float m_gamepadDeadzone = 0.2f;         // stick tilt that is ignored
    float m_gamepadCursorCurve = 2.0f;      // response curve exponent of the cursor stick
    float m_gamepadScrollThreshold = 0.5f;  // right stick tilt at which the map scrolls
    bool m_cameraEdgeMove;                  // should move map camera when hitting edges of screen

    std::string m_rulesDirectory;

    std::unique_ptr<cSDLSystem> m_Screen;
    std::unique_ptr<cFocusManager> m_focusManager;

    AudioContext* m_audioContext = nullptr;

    std::unique_ptr<InitialGameSettings> m_initialGameSettings;

    // Non-owning shortcut to the players container (owned by m_gameObjectsContext)
    cPlayers* m_players = nullptr;

    std::unique_ptr<cMouse> m_mouse;
    std::unique_ptr<cKeyboard> m_keyboard;
    std::unique_ptr<Gamepad> m_gamepad;
    std::unique_ptr<NetworkServer> m_networkServer = std::make_unique<NullNetworkServer>(); // a TcpNetworkServer when useNetwork is set
    std::shared_ptr<BrainFeed> m_brainFeed = std::make_shared<NullBrainFeed>(); // a BroadcastBrainFeed when useNetwork is set
    std::unique_ptr<PositionsFeed> m_positionsFeed = std::make_unique<NullPositionsFeed>(); // a BroadcastPositionsFeed when useNetwork is set
    GamepadCursor m_gamepadCursor;
    GamepadKeys m_gamepadKeys;
    SDL_Window *window;
    SDL_Renderer *renderer;
    Texture *screenTexture=nullptr;
    Texture *actualRenderer= nullptr;
    cTextDrawer* m_textDrawer = nullptr;
    cTimeManager* m_timeManager;
    SDLDrawer *m_sdlDrawer = nullptr;

    std::unique_ptr<cHousesInfo> m_Houses;
    bool m_missionWasWon;               // hack: used for state transitioning :/

    std::unique_ptr<cScreenShake> m_screenShake;
    std::unique_ptr<cNotificationArea> m_notificationArea;
    std::unique_ptr<GuiConsole> m_guiConsole;
    cPlayer *m_controlledPlayer = nullptr;

    void thinkFast_audio();
    void thinkFast_fading();


    std::optional<eGameState> m_nextState; // TODO: later even remove with pointer to state


    void transitionStateIfRequired();
    void setState(eGameState newState);

    // IStateCallbacks: the side effects of a state transition
    void onTransitionStarting(eGameState from, eGameState to) override;
    void playMusic(eMusicType musicType) override;
    void setCheatMode(bool enabled) override;
    void setMouseNormal() override;
    void takeBackgroundScreen() override;
    void onTransitionToPlaying(cGameState *state, bool isNew) override;
    void onTransitionToPlayingFromOptions() override;
    void onTransitionToOptions(bool fromPlaying) override;
    void onTransitionToOptionsExisting(cGameState *state, eGameState from) override;
    void onTransitionToRegionNew(cGameState *state) override;
    void onTransitionToRegionExisting(cGameState *state, bool fromWinLoseBrief) override;
    void onTransitionToSkirmish() override;
    void onEnteringTellHouse() override;
    void onEnteringLoseBrief() override;

    void updateMouseAndKeyboardState();
    bool shouldCaptureTextInput() const;
    void syncTextInputState() const;
    void drawState();

    void shakeScreenAndBlitBuffer();

    void saveCampaignProgress();

    void saveBmpScreenToDisk();
    void dispatchGameEvent(const s_GameEvent &event);

    void onKeyDownGame(const cKeyboardEvent &event);
    void onKeyPressedGame(const cKeyboardEvent &event);
    void onKeyDownDebugMode(const cKeyboardEvent &event);

    void fadeOutOrBlitScreenBuffer() const;

    std::unique_ptr<GameContext> ctx;
    std::unique_ptr<ContextCreator> context;
    std::unique_ptr<s_DataCampaign> m_dataCampaign;
    std::unique_ptr<cGameConditionChecker> m_gameConditionChecker;
    std::unique_ptr<cMissionStatsCollector> m_missionStatsCollector;
    std::unique_ptr<cScreenFader> m_cScreenFader;
    std::unique_ptr<GameStateTransition> m_stateTransitions;
    std::unique_ptr<MentatFlow> m_mentatFlow;
    std::unique_ptr<MissionFlow> m_missionFlow;
    std::unique_ptr<ScenarioFlow> m_scenarioFlow;
    std::unique_ptr<VideoFlow> m_videoFlow;

    std::unique_ptr<sGameServices> m_services;
    std::unique_ptr<ScenarioLoader> m_scenarioLoader;
    std::unique_ptr<cEventEmitter> m_eventEmitter;
    std::unique_ptr<cCreatorState> m_creatorState;
    std::unique_ptr<GameStateMachine> m_stateMachine;
    std::unique_ptr<CampaignProgress> m_campaignProgress;
};
