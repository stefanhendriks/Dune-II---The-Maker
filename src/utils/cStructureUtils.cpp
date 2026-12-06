/**
 * @file cStructureUtils.cpp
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

#include "cStructureUtils.h"
#include "gameobjects/structures/StructureID.hpp"
#include "game/cGameSettings.h"
#include "include/sGameServices.h"
#include "utils/common.h"
#include "utils/Log.h"
#include "gameobjects/structures/cRefinery.h"
#include "gameobjects/structures/cSpiceSilo.h"
#include "gameobjects/structures/cWindTrap.h"
// #include "gameobjects/particles/cParticles.h"
#include "gameobjects/structures/cStructures.h"
#include "context/cInfoContext.h"
#include "context/cGameObjectContext.h"
#include "gameobjects/map/cMapCamera.h"
#include "gameobjects/map/cMap.h"
#include "gameobjects/map/MapGeometry.hpp"
#include "gameobjects/players/cPlayer.h"
#include "gameobjects/cSpecialInfos.h"

#include <format>
#include <utility>

cStructureUtils::cStructureUtils()
{
}

cStructureUtils::~cStructureUtils()
{
}

void cStructureUtils::serviceInit(sGameServices* services)
{
    m_objects = services->objects;
    m_infos = services->info;
    m_mapCamera = services->mapCamera;
    m_settings = services->settings;
}

int cStructureUtils::getHeightOfStructureTypeInCells(structureID structureType)
{
    d2tm_assert(structureType != structureID::INVALID);
    d2tm_assert(structureType < structureID::COUNT);
    return m_infos->getStructureInfo(structureType).bmp_height / TILESIZE_HEIGHT_PIXELS;
}

int cStructureUtils::getWidthOfStructureTypeInCells(structureID structureType)
{
    d2tm_assert(structureType != structureID::INVALID);
    d2tm_assert(structureType < structureID::COUNT);
    return m_infos->getStructureInfo(structureType).bmp_width / TILESIZE_WIDTH_PIXELS;
}


/**
 * This is almost the same as the findStructureToDeployUnit
 *
 * However, whenever the pPlayer has not set any primary building. Try to find a structure that has some free cell around it.
 */
int cStructureUtils::findStarportToDeployUnit(cPlayer *pPlayer)
{
    d2tm_assert(pPlayer);
    int playerId = pPlayer->getId();

    // check primary building first if set
    int primaryBuildingOfStructureType = pPlayer->getPrimaryStructureForStructureType(structureID::STARPORT);

    if (primaryBuildingOfStructureType > -1) {
        cAbstractStructure *theStructure = m_objects->getStructures()[primaryBuildingOfStructureType];
        if (theStructure && theStructure->getNonOccupiedCellAroundStructure() > -1) {
            return primaryBuildingOfStructureType;
        }
    }

    // find a starport that has space around it.
    int starportId = -1;
    int firstFoundStarportId = -1;
    bool foundStarportWithFreeAround = false;
    for (int i=0; i < MAX_STRUCTURES; i++) {
        cAbstractStructure *theStructure = m_objects->getStructures()[i];
        if (theStructure && theStructure->getOwner() == playerId) {
            if (theStructure->getType() == structureID::STARPORT) {
                // when no id set, always set one id
                if (starportId < 0) {
                    starportId = i;
                }

                if (firstFoundStarportId < 0) {
                    firstFoundStarportId = i;
                }

                if (theStructure->getNonOccupiedCellAroundStructure() > -1) {
                    // when free around structure, override id and break out of loop
                    starportId = i;
                    foundStarportWithFreeAround = true;
                    break;
                }
            }
        }
    }

    if (!foundStarportWithFreeAround) {
        if (primaryBuildingOfStructureType > -1) {
            return primaryBuildingOfStructureType;
        }
        if (firstFoundStarportId > -1) {
            return firstFoundStarportId;
        }
    }
    return starportId;

}

/**
 * Finds a building to deploy a unit from. Does this by first checking if a primary structure has been set;
 * if so, it will check if the primary building has space around it. If not, then it will check other structures.
 * If found other structure to deploy (space around) it will automatically set the primary building to that structure.
 *
 * Returns the structure ID of the found structure.
 *
 */
int cStructureUtils::findStructureToDeployUnit(cPlayer *pPlayer, structureID structureType)
{
    d2tm_assert(pPlayer);
    d2tm_assert(structureType != structureID::INVALID);

    int playerId = pPlayer->getId();

    Logger::debug(COMP_STRUCTURES,"Primary building",
        "Looking for (type {}, name {}, pPlayer {})", 
        std::to_underlying(structureType), m_infos->getStructureInfo(structureType).name, playerId);

    // check primary building first if set
    int primaryBuildingOfStructureType = pPlayer->getPrimaryStructureForStructureType(structureType);

    if (primaryBuildingOfStructureType > -1) {
        cAbstractStructure *theStructure = m_objects->getStructures()[primaryBuildingOfStructureType];
        // this IF is needed, because the structure could be destroyed/replaced
        if (theStructure &&
                theStructure->isValid() &&
                theStructure->getType() == structureType &&
                theStructure->belongsTo(playerId) && // in case this changed...
                theStructure->getNonOccupiedCellAroundStructure() > -1) {
            return primaryBuildingOfStructureType;
        }
    }

    int structureIdFound = findStructureBy(playerId, structureType, true);

    // assign as primary building
    if (structureIdFound > -1) {
        pPlayer->setPrimaryBuildingForStructureType(structureType, structureIdFound);
    }

    return structureIdFound;
}

/**
 * Depending on list item, return a structure type; used to determine where to deploy this item.
 */
structureID cStructureUtils::findStructureTypeByTypeOfList(cBuildingListItem *item)
{
    if (!item) return structureID::INVALID;
    if (item->isTypeUpgrade()) {
        return structureID::INVALID; // no clue
    }
    if (item->isTypeStructure()) {
        return structureID::INVALID;
    }

    if (item->isTypeSpecial()) {
        const s_SpecialInfo &special = item->getSpecialInfo();
        if (special.providesType == UNIT) {
            return special.deployAtStructure;
        }
        return structureID::INVALID;
    }

    int unitBuildId = item->getBuildId();
    return getStructureTypeByUnitBuildId(unitBuildId);
}

/**
 * Return from which structure type a certain unit type will be deployed from.
 * TODO: configure this in unit type itself?
 * @param unitBuildId
 * @return
 */
structureID cStructureUtils::getStructureTypeByUnitBuildId(int unitBuildId) const
{
    switch(unitBuildId) {
        case INFANTRY:
            return structureID::BARRACKS;
        case SOLDIER:
            return structureID::BARRACKS;
        case TROOPER:
            return structureID::WOR;
        case TROOPERS:
            return structureID::WOR;
        case QUAD:
            return structureID::LIGHTFACTORY;
        case TRIKE:
            return structureID::LIGHTFACTORY;
        case RAIDER:
            return structureID::LIGHTFACTORY;
        case TANK:
            return structureID::HEAVYFACTORY;
        case SIEGETANK:
            return structureID::HEAVYFACTORY;
        case LAUNCHER:
            return structureID::HEAVYFACTORY;
        case DEVASTATOR:
            return structureID::HEAVYFACTORY;
        case HARVESTER:
            return structureID::HEAVYFACTORY;
        case MCV:
            return structureID::HEAVYFACTORY;
        case SONICTANK:
            return structureID::HEAVYFACTORY;
        case DEVIATOR:
            return structureID::HEAVYFACTORY;
        case ORNITHOPTER:
            return structureID::HIGHTECH;
        case CARRYALL:
            return structureID::HIGHTECH;
        default:
            Logger::warn(COMP_STRUCTURES, "cStructureUtils", "Item buildId is [{}], which is not mapped", unitBuildId);
            d2tm_assert(false);
            return structureID::INVALID;
    }
}

void cStructureUtils::putStructureOnDimension(int dimensionId, cAbstractStructure *theStructure)
{
    if (!theStructure) {
        Logger::warn(COMP_STRUCTURES, "cStructureUtils::putStructureOnDimension", "theStructure is null");
        // bail
        return;
    }

    int cellOfStructure = theStructure->getCell();

    d2tm_assert(cellOfStructure > -1);

    for (int w = 0; w < theStructure->getWidth(); w++) {
        for (int h = 0; h < theStructure->getHeight(); h++)	{
            int xOfStructureCell = m_objects->getMapGeometry()->getCellX(cellOfStructure);
            int yOfStructureCell = m_objects->getMapGeometry()->getCellY(cellOfStructure);

            int iCell = m_objects->getMapGeometry()->makeCell(xOfStructureCell + w, yOfStructureCell + h);

            m_objects->getMap()->cellSetIdForLayer(iCell, dimensionId, theStructure->getStructureId());
        }
    }
}

bool cStructureUtils::isStructureVisibleOnScreen(cAbstractStructure *structure)
{
    if (!structure) return false;

    int drawX = structure->iDrawX();
    int drawY = structure->iDrawY();
    int width = m_mapCamera->factorZoomLevel(structure->getWidthInPixels());
    int height = m_mapCamera->factorZoomLevel(structure->getHeightInPixels());

    return (drawX + width  >= 0 && drawX < m_settings->getScreenW()) &&
           (drawY + height >= 0 && drawY < m_settings->getScreenH());
}

bool cStructureUtils::isMouseOverStructure(cAbstractStructure *structure, int screenX, int screenY)
{
    if (!structure) return false;

    // translate the structure coordinates to screen coordinates
    int drawX = structure->iDrawX();
    int drawY = structure->iDrawY();
    int width = m_mapCamera->factorZoomLevel(structure->getWidthInPixels());
    int height = m_mapCamera->factorZoomLevel(structure->getHeightInPixels());

    return cRectangle::isWithin(screenX, screenY, drawX, drawY, width, height);
}

int cStructureUtils::getTotalPowerUsageForPlayer(cPlayer *pPlayer)
{
    if (!pPlayer) return -1;

    int totalPowerUsage = 0;

    for (int i = 0; i < MAX_STRUCTURES; i++) {
        cAbstractStructure *theStructure = m_objects->getStructures()[i];
        if (theStructure) {
            if (theStructure->getPlayer()->getId() == pPlayer->getId()) {
                int powerUsageOfStructure = theStructure->getPowerUsage();
                totalPowerUsage += powerUsageOfStructure;
            }
        }
    }

    return totalPowerUsage;
}

int cStructureUtils::getTotalSpiceCapacityForPlayer(cPlayer *pPlayer)
{
    if (!pPlayer) return -1;

    int totalCapacity = 0;
    for (int i = 0; i < MAX_STRUCTURES; i++) {
        cAbstractStructure *theStructure = m_objects->getStructures()[i];
        if (theStructure == nullptr) continue;
        if (!theStructure->isValid()) continue;
        if (theStructure->getPlayer()->getId() != pPlayer->getId()) continue; // does not belong to pPlayer

        int capacity = 0;
        if (theStructure->getType() == structureID::SILO) {
            cSpiceSilo *spiceSilo = dynamic_cast<cSpiceSilo *>(theStructure);
            capacity = spiceSilo->getSpiceSiloCapacity();
        }
        else if (theStructure->getType() == structureID::REFINERY) {
            cRefinery *refinery = dynamic_cast<cRefinery *>(theStructure);
            capacity = refinery->getSpiceSiloCapacity();
        }
        else if (theStructure->getType() == structureID::CONSTYARD) {
            capacity = 1000; // by default CONSTYARD has space for some credits
        }
        totalCapacity += capacity;
    }
    return totalCapacity;
}

int cStructureUtils::getTotalPowerOutForPlayer(cPlayer *pPlayer)
{
    if (!pPlayer) return -1;

    int totalPowerOut = 0;
    for (int i = 0; i < MAX_STRUCTURES; i++) {
        cAbstractStructure *theStructure = m_objects->getStructures()[i];
        if (theStructure == nullptr) continue;
        if (!theStructure->isValid()) continue;
        if (theStructure->getPlayer()->getId() != pPlayer->getId()) continue; // not for pPlayer

        // TODO abstract it further so it wont need to cast/check for structure type
        if (theStructure->getType() == structureID::WINDTRAP) {
            cWindTrap *windTrap = dynamic_cast<cWindTrap *>(theStructure);
            int powerOutOfStructure = windTrap->getPowerOut();
            totalPowerOut += powerOutOfStructure;
        }
        else if (theStructure->getType() == structureID::CONSTYARD) {
            totalPowerOut += 5;
        }
    }

    if (!m_settings->isSkirmish()) {
        // ?? (mission 9 etc AI has no power)
    }
    return totalPowerOut;
}

int cStructureUtils::findHiTechToDeployAirUnit(cPlayer *pPlayer)
{
    d2tm_assert(pPlayer);

    int playerId = pPlayer->getId();

    // check primary building first if set
    int primaryBuildingOfStructureType = pPlayer->getPrimaryStructureForStructureType(structureID::HIGHTECH);

    if (primaryBuildingOfStructureType > -1) {
        cAbstractStructure *theStructure = m_objects->getStructures()[primaryBuildingOfStructureType];
        // this IF is needed, because the structure could be destroyed/replaced
        if (theStructure &&
                theStructure->isValid() &&
                theStructure->getType() == structureID::HIGHTECH &&
                theStructure->belongsTo(playerId) // in case this changed...
           ) {
            return primaryBuildingOfStructureType;
        }
    }

    int structureIdFound = findStructureBy(playerId, structureID::HIGHTECH, false);

    // assign as primary building
    if (structureIdFound > -1) {
        pPlayer->setPrimaryBuildingForStructureType(structureID::HIGHTECH, structureIdFound);
    }

    return structureIdFound;
}

int cStructureUtils::findStructureBy(int iPlayer, structureID iType, bool bFreeAround)
{
    if (iPlayer < 0) return -1;
    if (iPlayer > AI_WORM) return -1;
    if (iType == structureID::INVALID) return -1;

    for (int i=0; i < MAX_STRUCTURES; i++) {
        cAbstractStructure *theStructure = m_objects->getStructures()[i];
        if (theStructure &&
                theStructure->isValid() &&
                theStructure->belongsTo(iPlayer) &&
                theStructure->getType() == iType) {
            if (bFreeAround) {
                if (theStructure->getNonOccupiedCellAroundStructure() > -1) {
                    return i;
                }
                else {
                    continue; // look for next structure with free around
                }
            }
            return i; // return this structure
        }
    }
    return -1;
}
