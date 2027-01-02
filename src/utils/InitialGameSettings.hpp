/**
 * @file InitialGameSettings.hpp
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
#include <string>

#include "game/eScalingMode.h"
#include "utils/cPoint.h"

struct InitialGameSettings {
    int screenW = 800;
    int screenH = 600;
    float cameraDragMoveSpeed = 0.5f;
    float cameraBorderOrKeyMoveSpeed = 0.5f;
    bool cameraEdgeMove = true;
    float gamepadCursorSpeed = 600.0f; // pixels per second at full stick tilt
    float gamepadDeadzone = 0.2f;        // stick tilt (0..1) that is ignored
    float gamepadCursorCurve = 2.0f;     // response curve of the cursor stick, 1 is linear, higher is more precise near the center
    float gamepadScrollThreshold = 0.5f; // right stick tilt (after the deadzone) at which the map scrolls
    bool windowed = false;
    eScalingMode scalingMode = eScalingMode::INTEGER_SCALE;
    cPoint cursorShadowOffset{2, 2};         // drop shadow of the mouse cursor, in pixels
    cPoint cursorShadowOffsetMountain{1, 1}; // same, while the mouse is over a mountain on the map
    bool allowRepeatingReinforcements = false;
    bool turretsDownOnLowPower = false;
    bool rocketTurretsDownOnLowPower = false;
    bool showLowPowerIcon = false;
    bool playMusic = true;
    bool customMusic = false;
    bool playSound = true;
    bool playCreditsSound = true;
    bool debugMode = false;
    bool console = false; // in-game console (` key), disabled by default for now
    bool drawUnitDebug = false;
    bool disableAI = false;
    bool oneAi = false;
    bool disableWormAi = false;
    bool disableReinforcements = false;
    bool noAiRest = false;
    // TODO(#2069) - remove -norules and the old brain pipeline once the ECA rules replace it
    bool noRules = false;
    bool autoTest = false;
    int autoTestMinutes = 15; // game time per game
    int autoTestGames = 5;
    bool autoTestNoDraw = false;
    bool drawUsages = false;
    bool fogOfWarEnabled = false;
    bool pauseWhenLosingFocus = false;
    bool useNetwork = false; // listen for commands on a TCP port (see TcpNetworkServer)
    std::string rulesDirectory = "."; // directory with the rules files, INI files in ini/ (houses.ini, units.ini, ...);
};