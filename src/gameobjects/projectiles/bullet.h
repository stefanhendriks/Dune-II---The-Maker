/**
 * @file bullet.h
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

#include "gameobjects/projectiles/SonicWaveDamage.hpp"
#include "gameobjects/projectiles/WaveHitLog.hpp"

class cUnit;
class cPlayerDifficultySettings;
struct s_BulletInfo;

class cPlayer;
class cGameObjectContext;
class cInfoContext;
class cMapCamera;
class AudioContext;
class cGameSettings;
class cEventEmitter;
class cScreenShake;
class SDLDrawer;
struct sGameServices;

class cBullet {

public:

    void init();
    void serviceInit(sGameServices *services);

    void draw();

    void thinkFast();       // think (when dying, doing damage, etc)
    void think_move();  // thinking for movement

    bool bAlive;
    bool bStartedFromMountain; // was fired from a mountain level tile? (if so, it won't be locked by mountains or walls)

    int iCell;          // cell of bullet - calculated in think_move() based on posX/posY
    int iType;          // type of bullet

    int iOwnerUnit;     // unit who shoots
    int iOwnerStructure;// structure who shoots (rocket/normal turret for example)
    int iPlayer;        // what player shot this? (for damage control)

    // when set, the bullet will follow the unit, but only for a while
    int iHoming;
    int TIMER_homing;   // when timer set, > 0 means homing (follow unit until timer runs out)

    // absolute coordinates of bullet. These coordinates are the 'center' of a bullet.
    float posX;
    float posY;

    // where the bullet started, for bullets that animate over the distance travelled
    float startX;
    float startY;

    float targetX;
    float targetY;

    int iFrame;         // frame for rockets

    // what a sonic wave has damaged on its way (each object once)
    WaveHitLog m_unitsHit;
    WaveHitLog m_structuresHit;
    int m_unitsAbsorbed;      // how many units the wave damaged on its way (each one weakens it)

    int TIMER_frame;

private:
    int pos_x() const;
    int pos_y() const;
    int draw_x();
    int draw_y();

    int getShimmerFrame() const;

    int getBulletBmpWidth() const;

    int getBulletBmpHeight() const;

    bool doesAirUnitTakeDamage(int unitIdOnAirLayer) const;

    void die();

    void damageStructure(int idOfStructureAtCell, double factor);

    cPlayer *getPlayer() const;

    float getDamageToInflictToNonInfantry() const;

    s_BulletInfo gets_Bullet() const;

    bool isGroundBullet() const;

    void moveBulletTowardsGoal();

    int getRandomX() const;

    int getRandomY() const;

    void damageWall(int cell, double factor) const;

    bool isAtDestination() const;

    void arrivedAtDestinationLogic();

    void damageSandworm(int cell, double factor) const;

    void detonateSpiceBloom(int cell) const;

    bool damageGroundUnit(int cell, double factor) const;

    float getDamageToInflictToInfantry() const;

    float getDamageToInflictToUnit(cUnit &unitTakingDamage) const;

    int getMoveSpeed() const;

    bool canDamageAirUnits() const;

    bool damageAirUnit(int cell) const;

    void damageTerrain(int cell, double factor) const;

    bool isSonicWave() const;

    // A sonic wave damages every enemy unit and structure it passes over, except at its target (handled on arrival)
    void damageEnemiesPassedOver();

    // how strong the wave is here, as a factor on its max damage (distance falloff and units absorbed)
    double getWaveStrength() const;

    bool isInfantryBullet() const;

    cPlayerDifficultySettings *getDifficultySettings() const;

    bool canDamageGround() const;

    cGameObjectContext *m_objects = nullptr;
    cInfoContext *m_info = nullptr;
    cMapCamera *m_mapCamera = nullptr;
    AudioContext *m_audioContext = nullptr;
    cGameSettings *m_settings = nullptr;
    cEventEmitter *m_eventEmitter = nullptr;
    cScreenShake *m_screenShake = nullptr;
    SDLDrawer* m_renderer = nullptr;
};
