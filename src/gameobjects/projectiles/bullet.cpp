/**
 * @file bullet.cpp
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

#include "bullet.h"
#include "gameobjects/map/TerrainTypes.hpp"
#include "game/cGameSettings.h"
#include "game/cEventEmitter.h"
#include "game/cScreenShake.h"
#include "drawers/SDLDrawer.hpp"
#include "gameobjects/particles/cParticle.h"
#include "gameobjects/structures/cStructures.h"
#include "gameobjects/units/cUnits.h"
#include "gameobjects/map/cMapCamera.h"
#include "gameobjects/map/cMapEditor.h"
#include "gameobjects/map/MapGeometry.hpp"
#include "gameobjects/players/cPlayer.h"
#include "gameobjects/players/cPlayers.h"
#include "utils/cSoundPlayer.h"
#include "include/Texture.hpp"
#include "include/sGameServices.h"
#include "utils/Log.h"
#include "utils/RNG.hpp"
#include "utils/d2tm_math.h"
#include <format>
#include <cmath>
#include <numbers>

#include "data/SoundPools.h"
#include "context/cInfoContext.h"
#include "context/cGameObjectContext.h"
#include "context/GameContext.hpp"
#include "context/AudioContext.hpp"
#include "gameobjects/players/cPlayerDifficultySettings.h"
#include "gameobjects/projectiles/cBulletInfos.h"

static constexpr auto ANIMATION_SPEED = 12;

void cBullet::init()
{
    bAlive = false;
    bStartedFromMountain = false;

    iCell = -1;          // cell of bullet
    iType = -1;          // type of bullet

    // Movement
    posX = -1;
    posY = -1;
    targetX = -1;
    targetY = -1;
    startX = -1;
    startY = -1;

    iOwnerUnit = -1;     // unit who shoots
    iOwnerStructure = -1;// structure who shoots (rocket turret?)
    iPlayer = -1;

    iFrame = 0;           // frame (for rockets)
    m_unitsHit.clear();
    m_structuresHit.clear();
    m_unitsAbsorbed = 0;

    TIMER_frame = 0;      // timer for switching frames

    iHoming = -1;        // homing to unit...
    TIMER_homing = 0;   // when timer set, > 0 means homing
}

void cBullet::serviceInit(sGameServices *services)
{
    m_objects = services->objects;
    d2tm_assert(m_objects != nullptr);
    m_info = services->info;
    d2tm_assert(m_info != nullptr);
    m_settings = services->settings;
    d2tm_assert(m_settings != nullptr);
    m_audioContext = services->ctx->getAudioContext();
    d2tm_assert(m_audioContext != nullptr);
    m_mapCamera = services->mapCamera;
    d2tm_assert(m_mapCamera != nullptr);
    m_eventEmitter = services->eventEmitter;
    m_screenShake = services->screenShake;
    m_renderer = services->ctx->getSDLDrawer();
    d2tm_assert(m_renderer != nullptr);
}

int cBullet::pos_x() const
{
    return posX;
}

int cBullet::pos_y() const
{
    return posY;
}

int cBullet::draw_x()
{
    int bmpOffset = (getBulletBmpWidth()/2) * -1;
    return m_mapCamera->getWindowXPositionWithOffset(pos_x(), bmpOffset);
}

int cBullet::draw_y()
{
    int bmpOffset = (getBulletBmpHeight()/2) * -1;
    return m_mapCamera->getWindowYPositionWithOffset(pos_y(), bmpOffset);
}

// draw the bullet
void cBullet::draw()
{
    int x = draw_x();
    int y = draw_y();

    if (x < -getBulletBmpWidth() || x > (m_settings->getScreenW() + getBulletBmpWidth()))
        return;

    if (y < getBulletBmpHeight() || y > m_settings->getScreenH() + getBulletBmpHeight())
        return;

    int ba = bullet_face_angle(fDegrees(posX, posY, targetX, targetY));

    int h = 32;
    int bmp_width = getBulletBmpWidth();


    // source X,Y image coordinates?
    int sx, sy;

    sy = iFrame * h;

    if (iType == ROCKET_BIG) {
        sy = (iFrame * 48);
    }

    if (iType == ROCKET_SMALL ||
            iType == ROCKET_SMALL_FREMEN ||
            iType == ROCKET_SMALL_GAS ||
            iType == ROCKET_SMALL_ORNI) {
        sy = (iFrame * 16);
    }

    if (iType != BULLET_SMALL &&
            iType != BULLET_TRIKE &&
            iType != BULLET_QUAD &&
            iType != BULLET_TANK &&
            iType != BULLET_SIEGE &&
            iType != BULLET_DEVASTATOR &&
            iType != BULLET_TURRET) {
        sx = ba * getBulletBmpWidth();
    }
    else {
        sx = 0;
    }

    // The shimmer wave has no facing columns: its frames are stacked, from the tank (0) to the target (last)
    if (iType == BULLET_SHIMMER) {
        sx = 0;
        sy = getShimmerFrame() * h;
    }

    if (m_info->getBulletInfo(iType).bmp != nullptr) {
        cRectangle src = {sx,sy, bmp_width, bmp_width};
        cRectangle dest = {x,y, static_cast<int>(round(m_mapCamera->factorZoomLevel(bmp_width))), static_cast<int>(round(m_mapCamera->factorZoomLevel(bmp_width)))};
        if (iType == BULLET_SHIMMER) {
            // the sprite points south (0 degrees); rotate clockwise to the firing direction
            const double angle = std::atan2(startX - targetX, targetY - startY) * 180.0 / std::numbers::pi;
            m_renderer->renderStrechSpriteRotated(m_info->getBulletInfo(iType).bmp, src, dest, angle);
            return;
        }
        m_renderer->renderStrechSprite(m_info->getBulletInfo(iType).bmp, src, dest);
    }
}

int cBullet::getShimmerFrame() const
{
    const int lastFrame = std::max(0, m_info->getBulletInfo(iType).max_frames - 1);
    const float total = std::hypot(targetX - startX, targetY - startY);
    if (total <= 0.0f) return 0;
    const float travelled = std::hypot(posX - startX, posY - startY);
    return std::clamp(static_cast<int>(travelled / total * (lastFrame + 1)), 0, lastFrame);
}

int cBullet::getBulletBmpWidth() const
{
    return m_info->getBulletInfo(iType).bmp_width;
}

int cBullet::getBulletBmpHeight() const
{
    return getBulletBmpWidth(); // the bullets are always assumed to be a square (height==width)
}


// called every 5 ms
void cBullet::thinkFast()
{
    int maxFrames = gets_Bullet().max_frames;
    if (maxFrames > 0) {
        // frame animation first
        TIMER_frame++;

        if (TIMER_frame > ANIMATION_SPEED) {
            iFrame++;
            if (iFrame > maxFrames) { // fire animation of rocket
                iFrame = 0;
            }

            int smokeParticle = gets_Bullet().smokeParticle;
            if (smokeParticle > -1) {
                long x = pos_x();
                long y = pos_y();
                cParticle::create(x, y, smokeParticle, -1, -1, m_objects, m_info);
            }

            TIMER_frame = 0;
        }
    }

    // when this bastard is homing... set goal
    if (TIMER_homing > 0) {
        TIMER_homing--;

        if (m_objects->getUnits()->isValidUnit(iHoming)) {
            int cll = m_objects->getUnit(iHoming)->getCell();
            targetX = m_objects->getMapGeometry()->getAbsoluteXPositionFromCell(cll);
            targetY = m_objects->getMapGeometry()->getAbsoluteYPositionFromCell(cll);
        }
    }

    think_move();
}


void cBullet::think_move()
{
    iCell = m_mapCamera->getCellFromAbsolutePosition(posX, posY);

    int iCellX = m_objects->getMapGeometry()->getCellX(iCell);
    int iCellY = m_objects->getMapGeometry()->getCellY(iCell);

    // out of bounds somehow; then die
    if (!m_objects->getMapGeometry()->isWithinBoundaries(iCellX, iCellY)) {
        die();
        return;
    }

    // move bullet a bit towards its goal
    moveBulletTowardsGoal();

    if (isAtDestination()) {
        arrivedAtDestinationLogic();
        return;
    }

    int idOfStructureAtCell = m_objects->getMap()->getCellIdStructuresLayer(iCell);
    int cellTypeAtCell = m_objects->getMap()->getCellType(iCell);

    damageEnemiesPassedOver();

    if (!isGroundBullet()) {
        return;
    }

    // from here, all bullets that are not 'flying' (ie can't get over things).
    // these bullets will be blocked by other buildings, walls, mountains

    // hit structures, walls and mountains only when being fired from 'below'
    if (!bStartedFromMountain) {
        if (cellTypeAtCell == TERRAIN_MOUNTAIN) {
            arrivedAtDestinationLogic();
            return;
        }

        // non flying bullets hit against a wall, except for bullets from turrets
        if (cellTypeAtCell == TERRAIN_WALL) {
            arrivedAtDestinationLogic();
            return;
        }
    }

    if (idOfStructureAtCell > -1) {
        // structures block non-flying bullets, except when it is from the structure
        // which spawned the bullet. It will also 'shoot over' our own buildings.
        int id = idOfStructureAtCell;
        bool bHitsEnemyBuilding = false;

        if (iOwnerStructure > -1) {
            if (id != iOwnerStructure) {
                bHitsEnemyBuilding = true;
            }
            else {
                // do not hit own or allied structures
                if (!m_objects->getStructures()[id]->getPlayer()->isSameTeamAs(getPlayer())) {
                    bHitsEnemyBuilding = true;
                }
            }
        }
        else {
            // OG Dune 2 effect: Hit structures
            bHitsEnemyBuilding = true;
        }

        if (bHitsEnemyBuilding) {
            arrivedAtDestinationLogic();
            return;
        }
    }
}

void cBullet::arrivedAtDestinationLogic()
{
    //
    // we handle different kind of places where we can inflict damage
    // and we don't bail out after doing that, allowing to inflict damage on several layers on the battle field
    // for instance: damage a wall, but also a unit (ornithopter), and so forth
    //

    const s_BulletInfo &sBullet = gets_Bullet();

    // damage is inflicted to size of explosion
    int x = m_objects->getMapGeometry()->getCellX(iCell);
    int y = m_objects->getMapGeometry()->getCellY(iCell);

    int halfExplosionSize = std::round(static_cast<float>(sBullet.explosionSize / 2));
    int startX = (x - halfExplosionSize);
    int startY = (y - halfExplosionSize);
    int endX = x + (halfExplosionSize + 1);
    int endY = y + (halfExplosionSize + 1);

    // a sonic wave arrives with whatever strength is left
    const double waveStrength = isSonicWave() ? getWaveStrength() : 1.0;

    float maxDistanceFromCenter = halfExplosionSize + 0.5f;
    for (int sx = startX; sx < endX; sx++) {
        for (int sy = startY; sy < endY; sy++) {
            int cellToDamage = m_objects->getMapGeometry()->getCellWithMapBorders(sx, sy);
            if (cellToDamage < 0) continue;

            float actualDistance = ABS_length(sx, sy, x, y);
            if (actualDistance > maxDistanceFromCenter) actualDistance = maxDistanceFromCenter;

            float factor = 1.0f;
            if (actualDistance > 1.0f) {
                factor = 1.0f - (actualDistance / maxDistanceFromCenter);
            }
            factor *= waveStrength;

            int half = 16;
            int randomX = -8 + RNG::rnd(half);
            int randomY = -8 + RNG::rnd(half);
            int posX = m_objects->getMapGeometry()->getAbsoluteXPositionFromCellCentered(cellToDamage) + randomX;
            int posY = m_objects->getMapGeometry()->getAbsoluteYPositionFromCellCentered(cellToDamage) + randomY;

            Logger::info(COMP_BULLET, "bullet", "iCell {} : cellToDamage : {} : ExplosionSize is {}, maxDistanceFromCenter is {} , actualDistance = {}, x={}, y={} and factor = {}",
                         iCell, cellToDamage, sBullet.explosionSize, maxDistanceFromCenter, actualDistance, sx, sy, factor);

            // when air layer is hit, it won't damage ground things
            if (!damageAirUnit(cellToDamage)) {                // inflict damage on air unit (if rocket)
                damageStructure(cellToDamage, factor);                 // damage structure at cell if applicable
                damageWall(cellToDamage, factor);                      // damage wall if applicable

                if (!damageGroundUnit(cellToDamage, factor)) {         // inflict damage on ground unit if applicable
                    // only inflict damage when nothing 'above it' (ie a ground unit) is hit first.
                    damageSandworm(cellToDamage, factor);              // inflict damage on sandworm if applicable

                    detonateSpiceBloom(cellToDamage);          // detonate spice bloom if applicable
                }
            }

            // create particle of explosion
            if (sBullet.deathParticle > -1) {
                // depending on 'explosion size'
                cParticle::create(posX, posY, sBullet.deathParticle, -1, -1, m_objects, m_info);
            }

            if (iType == ROCKET_BIG) {
                // HACK HACK: produce sounds here... should be taken from bullet data structure; or via events
                // so that elsewhere this can be handled.
                if (RNG::rnd(100) < 35) {
                    playSoundWithDistance(m_audioContext, m_mapCamera, m_objects, soundpools::tankDie.pick(),
                                               ABS_length(m_mapCamera->getViewportCenterX(), m_mapCamera->getViewportCenterY(),
                                                          m_objects->getMapGeometry()->getAbsoluteXPositionFromCell(cellToDamage),
                                                          m_objects->getMapGeometry()->getAbsoluteYPositionFromCell(cellToDamage)));
                }
                if (RNG::rnd(100) < 20) {
                    cParticle::create(posX, posY, D2TM_PARTICLE_SMOKE_WITH_SHADOW, -1, -1, m_objects, m_info);
                }
            }

            damageTerrain(cellToDamage, factor);
        }
    }

    if (iType == ROCKET_BIG) {
        m_screenShake->shake(40);
    }

    die();
}

/**
 * Only when bullet can damage ground, this function will do something.
 * @param cell
 * @param factor
 */
void cBullet::damageTerrain(int cell, double factor) const
{
    if (!m_objects->getMapGeometry()->isValidCell(cell)) return;
    if (!canDamageGround()) return;

    float iDamage = getDamageToInflictToNonInfantry() * factor;

    int idOfStructureAtCell = m_objects->getMap()->getCellIdStructuresLayer(cell);
    int cellTypeAtCell = m_objects->getMap()->getCellType(cell);

    m_objects->getMap()->cellTakeDamage(cell, iDamage);

    if (cellTypeAtCell == TERRAIN_SLAB) {
        // change into rock, get destroyed. But only when we did not hit a structure.
        if (idOfStructureAtCell < 0) {
            m_objects->getMap()->cellChangeType(cell, TERRAIN_ROCK);
            cMapEditor(m_objects->getMap()).smoothAroundCell(cell);
        }
    }
}

bool cBullet::isInfantryBullet() const
{
    return iType == BULLET_SMALL;
}

bool cBullet::isSonicWave() const
{
    return iType == BULLET_SHIMMER;
}

double cBullet::getWaveStrength() const
{
    const s_BulletInfo &info = gets_Bullet();
    double range = std::hypot(targetX - startX, targetY - startY) / TILESIZE_WIDTH_PIXELS;
    if (m_objects->getUnits()->isValidUnit(iOwnerUnit)) {
        range = m_info->getUnitInfo(m_objects->getUnit(iOwnerUnit)->iType).range;
    }
    const double distance = std::hypot(posX - startX, posY - startY) / TILESIZE_WIDTH_PIXELS;
    return sonicwave::distanceFactor(distance, range, info.waveMinDamagePercent) *
           sonicwave::absorbFactor(m_unitsAbsorbed, info.waveAbsorbPercent);
}

void cBullet::damageEnemiesPassedOver()
{
    if (!gets_Bullet().damageWhileTravelling) return;
    // the target cell is damaged by the arrival logic; skipping it here prevents double damage
    if (iCell == m_mapCamera->getCellFromAbsolutePosition(targetX, targetY)) return;

    const cPlayer *owner = getPlayer();

    const int unitId = m_objects->getMap()->getCellIdUnitLayer(iCell);
    if (unitId >= 0 && unitId != iOwnerUnit && m_objects->getUnit(unitId)->isValid()) {
        const bool friendly = m_objects->getUnit(unitId)->getPlayer()->isSameTeamAs(owner);
        if (m_unitsHit.shouldDamage(unitId, friendly)) {
            damageGroundUnit(iCell, getWaveStrength());
            m_unitsAbsorbed++;
        }
    }

    const int structureId = m_objects->getMap()->getCellIdStructuresLayer(iCell);
    if (structureId >= 0) {
        const bool friendly = m_objects->getStructures()[structureId]->getPlayer()->isSameTeamAs(owner);
        if (m_structuresHit.shouldDamage(structureId, friendly)) {
            damageStructure(iCell, getWaveStrength());
        }
    }
}

/**
 * Returns true if air unit exists and can be damaged. Takes same team into account.
 *
 * @param unitIdOnAirLayer
 * @return
 */
bool cBullet::doesAirUnitTakeDamage(int unitIdOnAirLayer) const
{
    if (unitIdOnAirLayer < 0) return false;
    if (iOwnerUnit > 0 && unitIdOnAirLayer == iOwnerUnit) return false; // do not damage self

    cUnit *airUnit = m_objects->getUnit(unitIdOnAirLayer);
    if (!airUnit->isValid()) {
        return false;
    }

    if (iOwnerUnit < 0) {
        // yes, an air unit is present, is not of my team and can should be damaged.
        return true;
    }

    cUnit *ownerUnit = m_objects->getUnit(iOwnerUnit);
    if (!ownerUnit->isValid()) {
        return true;
    }

    if (ownerUnit->getPlayer()->isSameTeamAs(airUnit->getPlayer())) {
        return false;
    }

    return true;
}

/**
 * Handle damaging at cell, returns true if an (non-owner) unit is damaged.
 * Returns false when cell is invalid, bullet cannot damage air units, or if unit at cell is same as owner of this bullet.
 */
bool cBullet::damageAirUnit(int cell) const
{
    if (!m_objects->getMapGeometry()->isValidCell(cell)) return false;
    if (!canDamageAirUnits()) return false;
    int unitIdOnAirLayer = m_objects->getMap()->getCellIdAirUnitLayer(cell);

    float iDamage = getDamageToInflictToNonInfantry();

    if (doesAirUnitTakeDamage(unitIdOnAirLayer)) {
        cUnit *airUnit = m_objects->getUnit(unitIdOnAirLayer);
        int originUnitId = m_objects->getUnits()->isValidUnit(iOwnerUnit) ? iOwnerUnit : -1;
        airUnit->takeDamage(iDamage, originUnitId, iOwnerStructure);
        return true;
    }

    return false;
}

/**
 * Inflicts damage on ground unit if it exists at this cell.
 * If cell param is invalid or no ground unit exists at (valid) cell, then this method aborts.
 * @param cell
 */
bool cBullet::damageGroundUnit(int cell, double factor) const
{
    if (!m_objects->getMapGeometry()->isValidCell(cell)) return false;
    int id = m_objects->getMap()->getCellIdUnitLayer(cell);
    if (id < 0) return false;
    if (iOwnerUnit >= 0 && id == iOwnerUnit) return false; // do not damage self

    cUnit *groundUnitTakingDamage = m_objects->getUnit(id);
    if (!groundUnitTakingDamage->isValid()) return false;

    float iDamage = getDamageToInflictToUnit(*groundUnitTakingDamage) * factor;
    int originUnitId = m_objects->getUnits()->isValidUnit(iOwnerUnit) ? iOwnerUnit : -1;
    groundUnitTakingDamage->takeDamage(iDamage, originUnitId, iOwnerStructure);

    // this unit will think what to do now (he got hit ouchy!)
    groundUnitTakingDamage->think_hit(originUnitId, iOwnerStructure);

    // NO HP LEFT, DIE
    if (groundUnitTakingDamage->isDead()) {
        // who is to blame for killing this unit?
        if (originUnitId > -1) {
            cUnit *ownerUnit = m_objects->getUnit(originUnitId);
            if (ownerUnit->isValid()) {
                // TODO: update statistics

                if (m_info->getUnitInfo(groundUnitTakingDamage->iType).infantry) {
                    ownerUnit->fExperience += 0.25; // 4 kills = 1 star
                }
                else {
                    ownerUnit->fExperience += 0.45; // ~ 3 kills = 1 star
                }
            }
        }
    }

    if (gets_Bullet().deviateProbability > 0 && iOwnerUnit > -1) {
        // can deviate a unit upon impact

        // TODO: Stefan: is this needed?!- aren't we playing sound effects in a more generic way?
        // TODO: impact sound effect should be configured!?
        playSoundWithDistance(m_audioContext, m_mapCamera, m_objects, gets_Bullet().deviateSound,
                                           ABS_length(m_mapCamera->getViewportCenterX(), m_mapCamera->getViewportCenterY(),
                                                      m_objects->getMapGeometry()->getAbsoluteXPositionFromCell(cell),
                                                      m_objects->getMapGeometry()->getAbsoluteYPositionFromCell(cell)));

        // take over unit
        if (RNG::rnd(100) < gets_Bullet().deviateProbability) {
            cUnit *ownerUnit = m_objects->getUnit(iOwnerUnit);
            if (ownerUnit->isValid()) {
                groundUnitTakingDamage->iPlayer = ownerUnit->iPlayer;
                groundUnitTakingDamage->iGroups.fill(false);

                // send out event that this unit got deviated (and what the new owner ID is)
                const s_GameEvent event {
                    .eventType = eGameEventType::GAME_EVENT_DEVIATED,
                    .data = CommonEvent {
                        .entityType = eBuildType::UNIT,
                        .entityID = groundUnitTakingDamage->iID,
                        .player = groundUnitTakingDamage->getPlayer(), // <-- is now changed
                        .entitySpecificType = std::to_underlying(groundUnitTakingDamage->iType)
                    }
                };
                m_eventEmitter->emit(event);
            }
        }
    }
    return true;
}

/**
 * Given a unit that is taking damage, decide what kind and how many damage to inflict
 * @param unitTakingDamage
 * @return
 */
float cBullet::getDamageToInflictToUnit(cUnit &unitTakingDamage) const
{
    if (unitTakingDamage.isInfantryUnit()) {
        return getDamageToInflictToInfantry();
    }
    return getDamageToInflictToNonInfantry();
}

float cBullet::getDamageToInflictToInfantry() const
{
    cPlayerDifficultySettings *difficultySettings = getDifficultySettings();

    float result = difficultySettings->getInflictDamage(m_info->getBulletInfo(iType).damage_infantry);

    if (iOwnerUnit > -1) {
        float fDam = m_objects->getUnit(iOwnerUnit)->fExpDamage() * result;
        result += fDam;
    }
    return result;
}

/**
 * If cell is TERRAIN_BLOOM, then it will detonate the spice bloom.
 * if cell is invalid, or terrain is not TERRAIN_BLOOM; it will abort.
 * @param cell
 */
void cBullet::detonateSpiceBloom(int cell) const
{
    m_objects->getMap()->detonateSpiceBloom(cell);
}

void cBullet::damageSandworm(int cell, double factor) const
{
    if (!m_objects->getMapGeometry()->isValidCell(cell)) return;
    int id = m_objects->getMap()->getCellIdWormsLayer(cell);
    if (id < 0) return; // bail

    cUnit *worm = m_objects->getUnit(id);
    float damage = getDamageToInflictToNonInfantry() * factor;
    int originUnitId = m_objects->getUnits()->isValidUnit(iOwnerUnit) ? iOwnerUnit : -1;
    worm->takeDamage(damage, originUnitId, iOwnerStructure);
}

bool cBullet::isAtDestination() const
{
    int distanceX = abs(targetX - posX);
    int distanceY = abs(targetY - posY);

    // use 'movespeed' as 'closest' distance, so that we prevent overshoots
    return distanceX < getMoveSpeed() && distanceY < getMoveSpeed();
}

/**
 * If provided cell is of TERRAIN_WALL, then damage it.
 * If the terrain is not TERRAIN_WALL, then it aborts.
 * If cell param provided is invalid, it aborts.
 * @param cell
 */
void cBullet::damageWall(int cell, double factor) const
{
    if (!m_objects->getMapGeometry()->isValidCell(cell)) return;
    int cellTypeAtCell = m_objects->getMap()->getCellType(cell);
    if (cellTypeAtCell != TERRAIN_WALL) return;

    float iDamage = getDamageToInflictToNonInfantry() * factor;

    m_objects->getMap()->cellTakeDamage(cell, iDamage);

    if (m_objects->getMap()->getCellHealth(cell) < 0) {
        // remove wall, turn into smudge:
        auto mapEditor = cMapEditor(m_objects->getMap());
        mapEditor.createCell(cell, TERRAIN_ROCK, 0);
        mapEditor.smoothAroundCell(cell);
        m_objects->getMap()->smudge_increase(SmudgeType::S_WALL, cell);
    }
}

void cBullet::moveBulletTowardsGoal()
{
    float angle = fRadians(posX, posY, targetX, targetY);
    posX += cos(angle) * static_cast<float>(getMoveSpeed());
    posY += sin(angle) * static_cast<float>(getMoveSpeed());
}

bool cBullet::isGroundBullet() const
{
    return gets_Bullet().groundBullet;
}

bool cBullet::canDamageAirUnits() const
{
    return gets_Bullet().canDamageAirUnits;
}

int cBullet::getMoveSpeed() const
{
    return gets_Bullet().moveSpeed;
}

float cBullet::getDamageToInflictToNonInfantry() const
{
    cPlayerDifficultySettings *pDifficultySettings = getDifficultySettings();
    const s_BulletInfo &sBullet = gets_Bullet();
    float iDamage = pDifficultySettings->getInflictDamage(sBullet.damage_vehicles);

    // increase damage by experience of unit
    if (iOwnerUnit > -1) {
        // extra damage by experience:
        cUnit *cUnit = m_objects->getUnit(iOwnerUnit);
        if (cUnit->isValid()) { // in case the unit died while firing
            float iDam = (cUnit->fExpDamage() * iDamage);
            iDamage = iDamage + iDam;
        }
    }

    return iDamage;
}

cPlayerDifficultySettings *cBullet::getDifficultySettings() const
{
    const cPlayer *cPlayer = getPlayer();
    cPlayerDifficultySettings *pDifficultySettings = cPlayer->getDifficultySettings();
    return pDifficultySettings;
}

s_BulletInfo cBullet::gets_Bullet() const
{
    return m_info->getBulletInfo(iType);
}

cPlayer *cBullet::getPlayer() const
{
    return m_objects->getPlayer(iPlayer);
}

/**
 * Damage the structure; if id < 0 then this method does nothing.
 *
 * @param difficultySettings
 * @param idOfStructureAtCell
 */
void cBullet::damageStructure(int idOfStructureAtCell, double factor)
{
    if (!m_objects->getMapGeometry()->isValidCell(idOfStructureAtCell)) return;
    int id = m_objects->getMap()->getCellIdStructuresLayer(idOfStructureAtCell);
    if (id < 0) return; // bail

    cPlayerDifficultySettings *difficultySettings = getDifficultySettings();

    float iDamage = difficultySettings->getInflictDamage(m_info->getBulletInfo(iType).damage_vehicles) * factor;

    cUnit *pUnit = nullptr;
    int originId = -1;
    eBuildType originType = eBuildType::UNKNOWN;
    if (iOwnerUnit > -1) {
        if (m_objects->getUnit(iOwnerUnit)->isValid()) {
            pUnit = m_objects->getUnit(iOwnerUnit);
            originId = iOwnerUnit;
            originType = eBuildType::UNIT;
        }
    }
    else if (iOwnerStructure > -1) {
        // turret/rocket turret killing shot: no exp-damage bonus (that only applies to units)
        originId = iOwnerStructure;
        originType = eBuildType::STRUCTURE;
    }

    if (pUnit) {
        int iDam = (pUnit->fExpDamage() * iDamage);
        iDamage += iDam;
    }

    cAbstractStructure *pStructure = m_objects->getStructures()[id];
    if (pStructure == nullptr) {
        return; // invalid pointer!
    }

    pStructure->damage(iDamage, originId, originType);
}

/**
 * Picks a random Y position around current position. (max half tile distance)
 * @return
 */
int cBullet::getRandomY() const
{
    int half = 16;
    int randomY = -8 + RNG::rnd(half);
    return pos_y() + half + randomY;
}

/**
 * Picks a random X position around current position. (max half tile distance)
 * @return
 */
int cBullet::getRandomX() const
{
    int half = 16;
    int randomX = -8 + RNG::rnd(half);
    return pos_x() + half + randomX;
}

void cBullet::die()
{
    bAlive = false;
}

bool cBullet::canDamageGround() const
{
    return gets_Bullet().canDamageGround;
}
