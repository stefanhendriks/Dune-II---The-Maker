/**
 * @file common.cpp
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

#include "common.h"
#include "gameobjects/structures/StructureID.hpp"
#include "gameobjects/map/TerrainTypes.hpp"

#include "gameobjects/projectiles/bullet.h"
#include "gameobjects/map/cMapCamera.h"
#include "gameobjects/map/cMap.h"
#include "sidebar/cSideBar.h"
#include "utils/Log.h"
#include "utils/cSoundPlayer.h"
#include "utils/cIniFile.h"
#include "utils/Graphics.hpp"
#include "utils/InitialGameSettings.hpp"
// #include "gameobjects/particles/cParticles.h"
#include "gameobjects/structures/cStructures.h"
#include "gameobjects/projectiles/cBullets.h"
#include "gameobjects/units/cUnits.h"
#include "utils/d2tm_math.h"
#include "context/cInfoContext.h"
#include "context/cGameObjectContext.h"
#include "context/AudioContext.hpp"

#include "game/Preferences.hpp"
#include "gameobjects/cSpecialInfos.h"
#include "gameobjects/cUpgradeInfo.h"
#include "gameobjects/projectiles/cBulletInfos.h"

std::unique_ptr<InitialGameSettings> loadSettingsFromIni(const std::string& filename)
{
    std::shared_ptr<cIniFile> file = std::make_shared<cIniFile>(filename);
    std::unique_ptr<InitialGameSettings> gameSettings = std::make_unique<InitialGameSettings>();

    if (!file->hasSection("SETTINGS")) {
        Logger::error(COMP_GAMERULES, "loadSettingsFromIni", "Expected to find [SETTINGS] in {}", filename);
        return gameSettings;
    }

    Preferences::readIni(*file, *gameSettings);

    const bool edgeMoveSet = file->getSection("SETTINGS").hasValue("CameraEdgeMove")
        || (file->hasSection("MOUSE") && file->getSection("MOUSE").hasValue("CameraEdgeMove"));
    if (!edgeMoveSet) {
        // no explicit setting: default off when windowed (edge-scrolling fights
        // with normal window interactions), on when fullscreen
        gameSettings->cameraEdgeMove = !gameSettings->windowed;
    }

    return gameSettings;
}


int slowThinkMsToTicks(int desiredMs)
{
    if (desiredMs < 100) {
        return 1; // fastest thinking is 1 tick (100 ms)
    }
    // "slow" thinking, is 1 tick == 100ms
    return desiredMs / 100;
}

int fastThinkTicksToMs(int ticks)
{
    // "fast" thinking, is 1 tick == 5ms
    return ticks * 5;
}

int fastThinkMsToTicks(int desiredMs)
{
    if (desiredMs < 5) {
        return 1; // fastest thinking is 1 tick (5 ms)
    }
    // "fast" thinking, is 1 tick == 5ms
    return desiredMs / 5;
}

/******************************
 Calculation for SPICE/POWER bars, returns amount of pixels
 ******************************/
// MAX_W = pixels maxed
// I = How much we have (CURRENT STATE)
// W = MAX it can have
float healthBar(float max_w, int i, int w)
{
    float flHP   = i;
    float flMAX  = w;

    if (flHP > flMAX) {
        return max_w;
    }

    // amount of pixels (max_w = 100%)
    auto health = flHP / flMAX;

    return (health * max_w);
}

// return a border cell, close to iCll
int iFindCloseBorderCell(int iCll, cGameObjectContext* objects)
{
    return objects->getMap()->findCloseMapBorderCellRelativelyToDestinationCel(iCll);
}


void playSoundWithDistance(AudioContext* audioContext, cMapCamera* mapCamera, cGameObjectContext* objects, audioID sampleId, int distance)
{
    if (distance <= 1) { // means "on screen" (meaning fixed volume, and no need for panning)
        audioContext->playSound(sampleId);
        return;
    }

    // zoom factor influences distance we can 'hear'. The closer up, the less max distance. Unzoomed, this is half the map.
    // where when unit is at half map, we can hear it only a bit.
    float maxDistance = mapCamera->divideByZoomLevel(objects->getMapGeometry()->getMaxDistanceInPixels() / 2);
    float distanceNormalized = 1.0 - (distance / maxDistance);

    float volume = audioContext->getMaxVolume() * distanceNormalized;

    // zoom factor influences volume (more zoomed in means louder)
    float volumeFactor = mapCamera->factorZoomLevel(0.7f);
    int iVolFactored = volumeFactor * volume;

    Logger::debug(COMP_SOUND, "playSoundWithDistance", "distance [{}], distanceNormalized [{}] maxDistance [{}], m_zoomLevel [{}], volumeFactor [{}], volume [{}], iVolFactored [{}]",
        distance, distanceNormalized, maxDistance, mapCamera->getZoomLevel(), volumeFactor, volume, iVolFactored);

    audioContext->playSound(sampleId, iVolFactored);
}

int distanceBetweenCellAndCenterOfScreen(int iCell, cGameObjectContext* objects, cMapCamera* mapCamera)
{
    if (objects->getMapGeometry()->isValidCell(iCell)) {
        int centerX = mapCamera->getViewportCenterX();
        int centerY = mapCamera->getViewportCenterY();

        int cellX = objects->getMapGeometry()->getAbsoluteXPositionFromCell(iCell);
        int cellY = objects->getMapGeometry()->getAbsoluteYPositionFromCell(iCell);

        return ABS_length(centerX, centerY, cellX, cellY);
    }
    // return as if very close?
    return 1;
}

/**
 * Creates a bullet, of type, starting at *fromCell* and moving towards *targetCell*. The 'unitWhichShoots' or
 * 'structureWhichShoots' is the owner of the bullet.
 * @param type
 * @param fromCell
 * @param targetCell
 * @param unitWhichShoots
 * @param structureWhichShoots
 * @return
 */
int createBullet(int type, int fromCell, int targetCell, int unitWhichShoots, int structureWhichShoots, cGameObjectContext* objects, cInfoContext* infos, AudioContext* audioContext, cMapCamera* mapCamera)
{
    int new_id = -1;

    int i = 0;
    for (auto &bullet : objects->getBullets()) {
        if (!bullet.bAlive) {
            new_id = i;
            break;
        }
        i++;
    }

    if (new_id < 0)
        return -1;  // failed

    if (type < 0)
        return -1; // failed


    cBullet &newBullet = objects->getBullets()[new_id];
    newBullet.init();

    newBullet.iType = type;
    newBullet.posX = objects->getMapGeometry()->getAbsoluteXPositionFromCellCentered(fromCell);
    newBullet.posY = objects->getMapGeometry()->getAbsoluteYPositionFromCellCentered(fromCell);
    newBullet.iOwnerStructure = structureWhichShoots;
    newBullet.iOwnerUnit = unitWhichShoots;

    newBullet.targetX = objects->getMapGeometry()->getAbsoluteXPositionFromCellCentered(targetCell);
    newBullet.targetY = objects->getMapGeometry()->getAbsoluteYPositionFromCellCentered(targetCell);

    // if we start firing from a mountain, flag it so the bullet won't be blocked by mountains along
    // the way
    newBullet.bStartedFromMountain = objects->getMap()->getCell(fromCell)->type == TERRAIN_MOUNTAIN;

    int structureIdAtTargetCell = objects->getMap()->getCellIdStructuresLayer(targetCell);
    if (structureIdAtTargetCell > -1) {
        cAbstractStructure *pStructure = objects->getStructures()[structureIdAtTargetCell];
        if (pStructure && pStructure->isValid()) {
            newBullet.targetX = pStructure->getRandomPosX();
            newBullet.targetY = pStructure->getRandomPosY();
        }
    }

    newBullet.startX = newBullet.posX;
    newBullet.startY = newBullet.posY;

    newBullet.bAlive = true;
    newBullet.iFrame = 0;

    newBullet.iPlayer = -1;

    if (unitWhichShoots > -1 ) {
        cUnit *cUnit = objects->getUnit(unitWhichShoots);
        newBullet.iPlayer = cUnit->iPlayer;
        // if an airborn unit shoots (ie Ornithopter), reveal on map for everyone
        if (cUnit->isAirbornUnit()) {
            objects->getMap()->clearShroudForAllPlayers(fromCell, 2);
        }
    }

    if (structureWhichShoots > -1) {
        cAbstractStructure *pStructure = objects->getStructures()[structureWhichShoots];
        newBullet.iPlayer = pStructure->getOwner();

        int unitIdAtTargetCell = objects->getMap()->getCellIdUnitLayer(targetCell);
        if (unitIdAtTargetCell > -1) {
            cUnit *unitTarget = objects->getUnit(unitIdAtTargetCell);
            // reveal for player which is being attacked
            objects->getMap()->clearShroud(fromCell, 2, unitTarget->iPlayer);
        }

        unitIdAtTargetCell = objects->getMap()->getCellIdAirUnitLayer(targetCell);
        if (unitIdAtTargetCell > -1) {
            cUnit *unitTarget = objects->getUnit(unitIdAtTargetCell);
            // reveal for player which is being attacked
            objects->getMap()->clearShroud(fromCell, 2, unitTarget->iPlayer);
        }
    }

    if (newBullet.iPlayer < 0) {
        Logger::warn(COMP_BULLET, "createBullet", "New bullet produced without any player!?");
    }

    // play sound (when we have one)
    s_BulletInfo &sBullet = infos->getBulletInfo(type);
    if (sBullet.sound != audioID::invalid) {
        playSoundWithDistance(audioContext, mapCamera, objects, sBullet.sound, distanceBetweenCellAndCenterOfScreen(fromCell, objects, mapCamera));
    }

    return new_id;
}

std::string toStringBuildTypeSpecificType(const eBuildType &buildType, const int &specificTypeId, cInfoContext* infos)
{
    if (specificTypeId < 0) {
        return "Unknown";
    }
    switch (buildType) {
        case eBuildType::SPECIAL:
            return infos->getSpecialInfo(specificTypeId).description;
        case eBuildType::UNIT:
            return infos->getUnitInfo(toUnitTypeID(specificTypeId)).name;
        case eBuildType::STRUCTURE:
            return infos->getStructureInfo(toStructureID(specificTypeId)).name;
        case eBuildType::BULLET:
            return infos->getBulletInfo(specificTypeId).description;
        case eBuildType::UPGRADE:
            return infos->getUpgradeInfo(toUpgradeTypeID(specificTypeId)).description;
        case eBuildType::UNKNOWN:
            return "Unknown";
        default:
            d2tm_assert(false && "Undefined buildType?");
            break;
    }
    return "";
}
