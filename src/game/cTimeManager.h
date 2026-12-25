/**
 * @file cTimeManager.h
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
#include <stdint.h>
#include <string>
#include <memory>
#include <SDL3/SDL.h>

class cGame;
class cTimeCounter;

/**
  Time management is done in this class
*/
class cTimeManager {
public:
    explicit cTimeManager(cGame *game);
    void processTime();
    // as above, but with the given time in ms instead of the clock: the auto-test runs faster than real time
    void processTime(uint64_t now);

    // returns the current FPS
    int getFps() const;
    // return time to wait for CPU
    int getWaitingTime() const { return m_waitingTime; }
    // wait for CPU to catch up
    void waitForCPU();
    // get after 1s the FPS
    void capFps();
    // adapt waiting time based on FPS
    void adaptWaitingTime();
    // change global speed
    void setGlobalSpeed(int speed);
    void setGlobalSpeedVariation(int variation);
    // get global speed
    uint16_t getGlobalSpeed() const { return m_timerGameTime.tickDuration; }
    // get current local Time
    std::string getCurrentTime() const;
    // returns the stored timer value on time format
    std::string getCurrentTimer() const;
    // returns the stored timer value in seconds (pause-aware, see pauseTimer()/restartTimer())
    uint64_t getElapsedSeconds() const;

    // start timer control
    void startTimer();
    // take a pause
    void pauseTimer();
    // restart Timer
    void restartTimer();

    // freeze time when focus is lost, and catch up when focus is regained
    void onWindowFocusLost();
    // catch up time when focus is regained
    void onWindowFocusGained();

private:
    // gametime timer is called every 5 ms, try to keep up with that.
    void handleTimerFast();
    // gametime timer is called every 100 ms, try to keep up with that.
    void handleTimerNormal();
    // gametime timer is called every 1000 ms, try to keep up with that.
    void handleTimerSlow();
    // system capping to avoid extremely high timers
    void capTimers();
    // start every 60000 ms
    void handleTimerCache();
    // reset or set the tick duration based on the global speed
    void initTimers(int baseSpeed);

    cGame *m_game;

    struct Timer {
        int count = 0;                  // number of cycles to process
        uint64_t lastTick = 0;          // last tick processed
        uint64_t tickDuration = 0;      // duration of a tick (in ms)
    };

    Timer m_timerUnits;
    Timer m_timerGameTime;
    Timer m_timerSecond;
    Timer m_timerMinute;

    int m_gameTime = 0;         // Definition of game time (= in seconds)
    int m_fps = 0;			    // Frames per second
    int m_frameCount = 0;	    // Frame count for FPS calculation
    int m_waitingTime = 10;	    // Waiting time in ms, used to adapt FPS
    Uint64 m_focusLostTime = 0;  // Time when focus was lost, used to calculate time to catch up when focus is regained

    std::unique_ptr<cTimeCounter> m_timeCounter;
};