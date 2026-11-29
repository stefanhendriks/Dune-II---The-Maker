/**
 * @file FlyCapability.h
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

#include "Facing.h"
#include "gameobjects/units/cTimer.h"

// One step of flight: where the aircraft is after the step, and the facing towards its goal.
struct s_FlightStep {
    float posX;
    float posY;
    Facing facingToGoal;
};

// The capability to fly, given to airborn units (carry-all, frigate, ornithopter).
// An aircraft flies straight ahead where it is facing until it faces its goal, then flies straight at it.
// It turns slower near its goal and does not turn near the map border, and it hovers in and out slowly
// when it picks up, drops or delivers something.
class FlyCapability {
public:
    // pixels flown per step; the speed itself comes from how often a step is taken
    static constexpr int kPixelsPerStep = 2;

    static s_FlightStep step(float posX, float posY, int cellX, int cellY, Facing bodyFacing, int goalCellX, int goalCellY);

    static float turnSpeed(float baseTurnSpeed, double distanceToGoal, int cellX, int cellY, int mapWidth, int mapHeight);

    // after picking up or dropping a unit the aircraft speeds up slowly
    void speedUpSlowly();

    // nearing the goal while carrying something, the aircraft slows down; returns true when it hovers
    // low enough to blow up sand dust (not a frigate)
    bool approachGoal(int distanceToGoal, bool isFrigate);

    // the slow down for this step (0 is full speed); it wears off a little every step
    int takeSlowDown();

private:
    cTimer m_slowDownTimer;
};
