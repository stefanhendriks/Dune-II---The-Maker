/**
 * @file cGamePlaying.h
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
#include "utils/AudioID.hpp"
#include "controls/cKeyboardEvent.h"
#include "controls/eKeyAction.h"
#include "controls/sMouseEvent.h"
#include <optional>
#include <vector>
#include <SDL3/SDL.h>

class Texture;

class cReinforcements;
class cTextDrawer;
class cTimeManager;
class cMapCamera;
class ScenarioFlow;
class MissionFlow;
class GameStateTransition;
class cStructureFactory;
class cDrawManager;
class cPlayer;
class cTextDrawer;
class cInfoContext;
class cStructureUtils;
class cScreenFader;
class cScreenShake;
class cEventEmitter;
class AudioContext;
class cMouse;
class cRectangle;
struct CommonEvent;
struct DeployUnitEvent;
struct LaunchDeathHandEvent;
class cGameObjectContext;
class cGameSettings;

class cGamePlaying : public cGameState {
public:
    explicit cGamePlaying(sGameServices* services);
    ~cGamePlaying() override;

    void thinkFast() override;
    void thinkNormal() override;
    void thinkSlow() override;
    void draw() const override;
    void update() override;

    void onNotifyMouseEvent(const s_MouseEvent &event) override;
    void onNotifyKeyboardEvent(const cKeyboardEvent &event) override;
    void onNotifyGameEvent(const s_GameEvent &event) override;

    void onPlayerDefeated(cPlayer *player);

    eGameStateType getType() override;

    void missionInit();

    // performance measurement: writes perf_*.csv once per second during a skirmish
    void logPerformance() const;
private:
    void drawTextFps() const;
    void drawTextTime() const;
    cGameObjectContext* m_objects = nullptr;
    cInfoContext *m_info = nullptr;
    cGameSettings* m_settings = nullptr;
    cStructureUtils *m_structureUtils = nullptr;
    cReinforcements* m_reinforcements = nullptr;
    ScenarioFlow* m_scenarioFlow = nullptr;
    GameStateTransition* m_stateTransitions = nullptr;
    MissionFlow* m_missionFlow = nullptr;
    AudioContext* m_audioContext = nullptr;
    audioID m_placeSound = audioID::invalid;
    cScreenFader* m_screenFader = nullptr;
    cMapCamera* m_mapCamera = nullptr;
    cRectangle* m_mapViewport = nullptr;
    cMouse* m_mouse = nullptr;
    cEventEmitter* m_eventEmitter = nullptr;
    cScreenShake* m_screenShake = nullptr;
    cStructureFactory* m_structureFactory = nullptr;
    cDrawManager *m_drawManager = nullptr;
    cPlayer *m_controlledPlayer = nullptr;
    cTextDrawer* m_textDrawer = nullptr;
    cTimeManager* m_timeManager = nullptr;
    void evaluatePlayerStatus();
    void drawCombatMouse() const;
    int m_TIMER_evaluatePlayerStatus;
    

    void onKeyDownGamePlaying(const cKeyboardEvent &event);
    void onKeyPressedGamePlaying(const cKeyboardEvent &event);
    void onKeyDownDebugMode(const cKeyboardEvent &event);
    void tryDebugSwitchToPlayer(int playerIndex);
    void onEventEntityDestroyed(const CommonEvent &event);
    void onEventCreateUnit(const DeployUnitEvent &event);
    void onEventSpecialLaunch(const LaunchDeathHandEvent &event);

    void centerCameraOnUnits(const std::vector<int>& unitIds);
    void drawTrackingOverlays() const;

    std::vector<int> m_trackedUnitIds;
    int m_lastGroupKeyPressed = 0;
    Uint32 m_lastGroupKeyPressedTick = 0;
    std::optional<eKeyAction> m_lastDebugSwitchAction;
};
