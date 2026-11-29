/**
 * @file FlyCapability.cpp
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

#include "gameobjects/units/FlyCapability.h"
#include "utils/d2tm_math.h"

#include <cmath>

s_FlightStep FlyCapability::step(float posX, float posY, int cellX, int cellY, Facing bodyFacing, int goalCellX, int goalCellY)
{
    int d = fDegrees(cellX, cellY, goalCellX, goalCellY);
    Facing facingToGoal = facingFromInt(faceAngle(d));
    float angle = 0;

    if (bodyFacing != facingToGoal) {
        // not facing the goal: fly straight ahead where it is facing
        int nextX = cellX;
        int nextY = cellY;

        switch (bodyFacing) {
            case Facing::UP:
                nextY--;
                break;
            case Facing::UPRIGHT:
                nextY--;
                nextX++;
                break;
            case Facing::RIGHT:
                nextX++;
                break;
            case Facing::DOWNRIGHT:
                nextY++;
                nextX++;
                break;
            case Facing::DOWN:
                nextY++;
                break;
            case Facing::DOWNLEFT:
                nextY++;
                nextX--;
                break;
            case Facing::LEFT:
                nextX--;
                break;
            case Facing::UPLEFT:
                nextY--;
                nextX--;
                break;
            case Facing::COUNT:
                break;
        }
        angle = fRadians(cellX, cellY, nextX, nextY);
    }
    else {
        // facing the goal, fly straight towards it
        angle = fRadians(cellX, cellY, goalCellX, goalCellY);
    }

    float newPosX = posX + cos(angle) * kPixelsPerStep;
    float newPosY = posY + sin(angle) * kPixelsPerStep;
    return s_FlightStep {
        .posX = newPosX,
        .posY = newPosY,
        .facingToGoal = facingToGoal
    };
}

float FlyCapability::turnSpeed(float baseTurnSpeed, double distanceToGoal, int cellX, int cellY, int mapWidth, int mapHeight)
{
    // when closer to goal, turnspeed decreases.
    int distanceInCells = 8;
    if (distanceToGoal < distanceInCells) {
        return (baseTurnSpeed/distanceInCells) * distanceToGoal;
    }

    // when close to a border, then reduce turnspeed so that orni's wont crash over the map borders
    if ((cellX < 4 || cellX >= (mapWidth-4)) || (cellY < 4 || cellY >= (mapHeight-4))) {
        return 0;
    }
    return baseTurnSpeed;
}

void FlyCapability::speedUpSlowly()
{
    m_slowDownTimer.reset(300);
}

bool FlyCapability::approachGoal(int distanceToGoal, bool isFrigate)
{
    if (isFrigate) {
        int dist = 6;
        if (distanceToGoal < dist) {
            m_slowDownTimer.reset((dist - distanceToGoal) * (dist * 6));
        }
        return false;
    }

    // 6 * 6 = 36
    int dist = 4;
    int maxSlowDown = 36;
    float slowDownStep = maxSlowDown / dist;
    if (distanceToGoal < dist) {
        m_slowDownTimer.reset((dist - distanceToGoal) * (dist * slowDownStep));
        return true;
    }
    return false;
}

int FlyCapability::takeSlowDown()
{
    int slowDown = 0;
    if (m_slowDownTimer.get() > 0) {
        slowDown = (m_slowDownTimer.get()/20);
        m_slowDownTimer.decrement();
    }
    return slowDown;
}
