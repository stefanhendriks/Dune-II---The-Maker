/**
 * @file cGameSettings.h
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

#include "include/definitions.h"
#include "utils/cPoint.h"

#include <optional>


class cGameSettings {
public:
    cGameSettings() = default;

    int getScreenW() const {
        return m_screenW;
    }
    int getScreenH() const {
        return m_screenH;
    }
    bool isDisableAI() const {
        return m_disableAI;
    }
    bool isOneAi() const {
        return m_oneAi;
    }
    bool isDisableWormAi() const {
        return m_disableWormAi;
    }
    bool isDisableReinforcements() const {
        return m_disableReinforcements;
    }
    bool isDrawUsages() const {
        return m_drawUsages;
    }
    bool isFogOfWarEnabled() const {
        return m_fogOfWarEnabled;
    }
    void setFogOfWarEnabled(bool value) {
        m_fogOfWarEnabled = value;
    }
    bool isDrawUnitDebug() const {
        return m_drawUnitDebug;
    }
    bool isNoAiRest() const {
        return m_noAiRest;
    }
    bool isNoRules() const {
        return m_noRules;
    }
    bool isTurretsDownOnLowPower() const {
        return m_turretsDownOnLowPower;
    }
    void setTurretsDownOnLowPower(bool value) {
        m_turretsDownOnLowPower = value;
    }
    bool isRocketTurretsDownOnLowPower() const {
        return m_rocketTurretsDownOnLowPower;
    }
    void setRocketTurretsDownOnLowPower(bool value) {
        m_rocketTurretsDownOnLowPower = value;
    }
    bool isShowLowPowerIcon() const {
        return m_showLowPowerIcon;
    }
    void setShowLowPowerIcon(bool value) {
        m_showLowPowerIcon = value;
    }
    cPoint getCursorShadowOffset() const {
        return m_cursorShadowOffset;
    }
    cPoint getCursorShadowOffsetMountain() const {
        return m_cursorShadowOffsetMountain;
    }
    bool isPlayMusic() const {
        return m_playMusic;
    }
    void setPlayMusic(bool value) {
        m_playMusic = value;
    }

    bool isPlaying() const {
        return m_playing;
    }
    void setPlaying(bool value) {
        m_playing = value;
    }
    bool isSkirmish() const {
        return m_skirmish;
    }
    void setSkirmish(bool value) {
        m_skirmish = value;
    }
    // performance test: computer-only skirmishes without clicks or display, see cGame::runAutoTest()
    bool isAutoTest() const {
        return m_autoTest;
    }
    int getAutoTestMinutes() const {
        return m_autoTestMinutes;
    }
    int getAutoTestGames() const {
        return m_autoTestGames;
    }
    bool isAutoTestNoDraw() const {
        return m_autoTestNoDraw;
    }
    // a skirmish the human only watches
    bool isSpectator() const {
        return m_skirmish && m_spectator;
    }
    void setSpectator(bool value) {
        m_spectator = value;
    }
    bool shouldDrawFps() const {
        return m_drawFps;
    }
    void setDrawFps(bool value) {
        m_drawFps = value;
    }
    bool shouldDrawTime() const {
        return m_drawTime;
    }
    void setDrawTime(bool value) {
        m_drawTime = value;
    }

    bool isAllowRepeatingReinforcements() const {
        return m_allowRepeatingReinforcements;
    }
    std::optional<eMusicType> getMusicType() const {
        return m_musicType;
    }
    void setMusicType(eMusicType value) {
        m_musicType = value;
    }
    bool isPlaySound() const {
        return m_playSound;
    }
    bool isCustomMusic() const {
        return m_customMusic;
    }
    bool isPlayCreditsSound() const {
        return m_playCreditsSound;
    }
    bool isDebugMode() const {
        return m_debugMode;
    }
    bool isConsoleEnabled() const {
        return m_consoleEnabled;
    }
    bool isAiFrozen() const {
        return m_aiFrozen;
    }
    void setAiFrozen(bool value) {
        m_aiFrozen = value;
    }
    bool isAllMissionsUnlocked() const {
        return m_allMissionsUnlocked;
    }
    void setAllMissionsUnlocked(bool value) {
        m_allMissionsUnlocked = value;
    }
    bool isCheatMode() const {
        return m_cheatMode;
    }
    bool isWindowed() const {
        return m_windowed;
    }

private:
    bool m_spectator = false;
    bool m_autoTest = false;
    int m_autoTestMinutes = 15;
    int m_autoTestGames = 5;
    bool m_autoTestNoDraw = false;
    // resolution of the game
    int m_screenW;
    int m_screenH;

    bool m_disableAI;  
    bool m_oneAi;      
    bool m_disableWormAi;
    bool m_disableReinforcements;
    bool m_drawUsages;
    bool m_fogOfWarEnabled = false;
    bool m_playCreditsSound = true;
    bool m_drawUnitDebug;
    bool m_noAiRest;
    bool m_noRules = false;
    bool m_turretsDownOnLowPower = false;
    bool m_rocketTurretsDownOnLowPower = false;
    bool m_showLowPowerIcon = false;
    cPoint m_cursorShadowOffset{2, 2};
    cPoint m_cursorShadowOffsetMountain{1, 1};
    bool m_playMusic;
    bool m_customMusic = false;

    bool m_playing;
    bool m_skirmish;
    bool m_drawFps;
    bool m_drawTime;
    bool m_allowRepeatingReinforcements;

    std::optional<eMusicType> m_musicType;

    //-----------------------
    bool m_playSound;
    bool m_debugMode;
    bool m_consoleEnabled = false;
    bool m_aiFrozen = false; // debug mode testing aid
    bool m_allMissionsUnlocked = false; // debug mode testing aid, never saved
    bool m_cheatMode;
    bool m_windowed;
    //-----------------------

    friend class cGame;
};