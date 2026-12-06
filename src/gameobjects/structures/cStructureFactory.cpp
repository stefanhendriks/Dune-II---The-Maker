/**
 * @file cStructureFactory.cpp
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

#include "cStructureFactory.h"
#include "gameobjects/structures/StructureID.hpp"
#include "gameobjects/map/TerrainTypes.hpp"

#include "gameobjects/units/cReinforcements.h"
#include "gameobjects/structures/cStructures.h"
#include "context/cInfoContext.h"
#include "context/cGameObjectContext.h"
#include "context/GameContext.hpp"
#include "include/sGameServices.h"
#include "game/cEventEmitter.h"
#include "game/cGameSettings.h"
#include "utils/cStructureUtils.h"
#include "gameobjects/map/cMapCamera.h"

#include "cBarracks.h"
#include "cConstYard.h"
#include "cGunTurret.h"
#include "cHeavyFactory.h"
#include "cHighTech.h"
#include "cIx.h"
#include "cLightFactory.h"
#include "cOutPost.h"
#include "cPalace.h"
#include "cRefinery.h"
#include "cRepairFacility.h"
#include "cRocketTurret.h"
#include "cSpiceSilo.h"
#include "cStarPort.h"
#include "cWindTrap.h"
#include "cWor.h"
#include "gameobjects/map/cMapEditor.h"
#include "gameobjects/map/MapGeometry.hpp"
#include "gameobjects/players/cPlayer.h"
#include "gameobjects/players/cPlayers.h"
#include "utils/Log.h"
#include "utils/RNG.hpp"
#include "gameobjects/cFlag.h"
#include <format>
#include "gameobjects/units/UnitTypeID.hpp"

cStructureFactory::cStructureFactory()
{
}

void cStructureFactory::serviceInit(sGameServices *services)
{
    m_services = services;
    m_objects = services->objects;
    m_info = services->info;
    m_mapCamera = services->mapCamera;
    m_settings = services->settings;
    m_structureUtils = services->structureUtils;
    m_eventEmitter = services->eventEmitter;
    m_renderer = services->ctx->getSDLDrawer();
}

cStructureFactory::~cStructureFactory()
{
    deleteAllExistingStructures();
}

std::unique_ptr<cAbstractStructure> cStructureFactory::createStructureInstance(structureID type)
{
    // Depending on type, create proper derived class. The constructor
    // will take care of the rest
    if (type == structureID::CONSTYARD)		return std::make_unique<cConstYard>();
    if (type == structureID::STARPORT)		return std::make_unique<cStarPort>();
    if (type == structureID::WINDTRAP)		return std::make_unique<cWindTrap>();
    if (type == structureID::SILO)			return std::make_unique<cSpiceSilo>();
    if (type == structureID::REFINERY)		return std::make_unique<cRefinery>();
    if (type == structureID::RADAR)			return std::make_unique<cOutPost>();
    if (type == structureID::PALACE)			return std::make_unique<cPalace>();
    if (type == structureID::HIGHTECH)		return std::make_unique<cHighTech>();
    if (type == structureID::LIGHTFACTORY)      return std::make_unique<cLightFactory>();
    if (type == structureID::HEAVYFACTORY)      return std::make_unique<cHeavyFactory>();
    if (type == structureID::TURRET)      return std::make_unique<cGunTurret>();
    if (type == structureID::RTURRET)      return std::make_unique<cRocketTurret>();
    if (type == structureID::REPAIR)      return std::make_unique<cRepairFacility>();
    if (type == structureID::IX)      return std::make_unique<cIx>();
    if (type == structureID::WOR)      return std::make_unique<cWor>();
    if (type == structureID::BARRACKS)      return std::make_unique<cBarracks>();
    return nullptr;
}

void cStructureFactory::deleteStructureInstance(cAbstractStructure *pStructure)
{
    // the pool owns the structure, emptying the slot destroys it
    m_objects->getStructures().remove(pStructure->getStructureId());
}

/**
	Shorter version, creates structure at full health.
**/
// cAbstractStructure *cStructureFactory::createStructure(int iCell, structureID iStructureType, int iPlayer)
// {
//     return createStructure(iCell, iStructureType, iPlayer, 100);
// }

/**
	Create a structure, place it and return a reference to this created class.

	This method will return nullptr when either an error occurred, or the creation
	of a non-structure type (ie SLAB/WALL) is done.
**/
cAbstractStructure *cStructureFactory::createStructure(int iCell, structureID iStructureType, int iPlayer, int iPercent)
{
    d2tm_assert(iPlayer >= 0);
    d2tm_assert(iPlayer <= MAX_PLAYERS);

    if (iPercent > 100) iPercent = 100;

    updatePlayerCatalogAndPlaceNonStructureTypeIfApplicable(iCell, iStructureType, iPlayer);
    clearFogForStructureType(iCell, iStructureType, 2, iPlayer);

    // SLAB and WALL is not a real structure. The terrain is manipulated
    // therefore quit here, as we won't place real structure.
    if (iStructureType == structureID::SLAB1 || iStructureType == structureID::SLAB4 || iStructureType == structureID::WALL) {
        return nullptr;
    }

    float fPercent = static_cast<float>(iPercent)/100; // divide by 100 (to make it 0.x)

    s_StructureInfo &structureInfo = m_info->getStructureInfo(iStructureType);
    int hp = structureInfo.hp;
    if (hp < 0) {
        Logger::info(COMP_STRUCTURES, "create structure", "Structure to create has no hp, aborting creation.");
        return nullptr;
    }

    int iNewId = getFreeSlot();

    // fail
    if (iNewId < 0) {
        Logger::info(COMP_STRUCTURES, "create structure", "No free slot available, returning nullptr");
        return nullptr;
    }

    std::unique_ptr<cAbstractStructure> newStructure = createStructureInstance(iStructureType);

    if (newStructure == nullptr) {
        Logger::info(COMP_STRUCTURES, "create structure", "cannot create structure: createStructureInstance returned nullptr");
        return nullptr; // fail
    }

    cAbstractStructure *str = newStructure.get();

    cPoint absTopLeft = m_objects->getMapGeometry()->getAbsolutePositionFromCell(iCell);
    cPlayer *player = m_objects->getPlayer(iPlayer);

    for (auto flag : structureInfo.flags) {
        cPoint pos = cPoint(
                         absTopLeft.x + flag.relX,
                         absTopLeft.y + flag.relY
                     );

        if (flag.big) {
            str->addFlag(cFlag::createBigFlag(player, pos, m_mapCamera, m_settings, m_renderer));
        }
        else {
            str->addFlag(cFlag::createSmallFlag(player, pos, m_mapCamera, m_settings, m_renderer));
        }
    }

    // calculate actual health
    float fHealth = hp * fPercent;

    Logger::debug(COMP_STRUCTURES, "cStructureFactory", "Structure with id [{}] has [{}] hp , fhealth is [{}]", iStructureType, hp, fHealth);

    int structureSize = structureInfo.bmp_width * structureInfo.bmp_height;

    // assign to array
    str->serviceInit(m_services);
    m_objects->getStructures().place(iNewId, std::move(newStructure));

    // Now set it up for location & player
    str->setCell(iCell);
    str->setOwner(iPlayer);
    str->setBuildingFase(1); // prebuild
    str->TIMER_prebuild = std::min(structureSize/16, 250); // prebuild timer. A structure of 64x64 will result in 256, bigger structure has longer timer
    str->TIMER_decay = RNG::rnd(1000) + 100;
    str->fConcrete = (1 - fPercent);
    str->setHitPoints(static_cast<int>(fHealth));
    str->setFrame(RNG::rnd(1)); // random start frame (flag)
    str->setStructureId(iNewId);
    str->setWidth(structureInfo.bmp_width / TILESIZE_WIDTH_PIXELS);
    str->setHeight(structureInfo.bmp_height / TILESIZE_HEIGHT_PIXELS);

    // clear fog around structure
    clearFogForStructureType(iCell, str);

    // additional forces: (UNITS)
    if (iStructureType == structureID::REFINERY) {
        REINFORCE(m_objects, m_info, m_eventEmitter, iPlayer, unitTypeID::HARVESTER, iCell, -1);
    }

    m_structureUtils->putStructureOnDimension(MAPID_STRUCTURES, str);

    // handle update
    const s_GameEvent event {
        .eventType = eGameEventType::GAME_EVENT_CREATED,
        .data = CommonEvent {
            .entityType = eBuildType::STRUCTURE,
            .entityID = str->getStructureId(),
            .player = str->getPlayer(),
            .entitySpecificType = std::to_underlying(iStructureType)
        }
    };
    m_eventEmitter->emit(event);

    return str;
}


/**
	If this is a SLAB1, SLAB4, or WALL. Make changes in terrain.
    Also updates player catalog of structure types.
**/
void cStructureFactory::updatePlayerCatalogAndPlaceNonStructureTypeIfApplicable(int iCell, structureID iStructureType, int iPlayer)
{
    // add this structure to the array of the player (for some score management)
    cPlayer *cPlayer = m_objects->getPlayer(iPlayer);
    cPlayer->increaseStructureAmount(iStructureType);

    auto mapEditor = cMapEditor(m_objects->getMap());

    if (iStructureType == structureID::SLAB1) {
        mapEditor.createCell(iCell, TERRAIN_SLAB, 0);
        return; // done
    }

    if (iStructureType == structureID::SLAB4) {
        if (m_objects->getMap()->occupiedByUnit(iCell) == false) {
            if (m_objects->getMap()->getCellType(iCell) == TERRAIN_ROCK) {
                mapEditor.createCell(iCell, TERRAIN_SLAB, 0);
            }
        }

        int cellRight = m_objects->getMapGeometry()->getCellRight(iCell);
        if (m_objects->getMap()->occupiedByUnit(cellRight) == false) {
            if (m_objects->getMap()->getCellType(cellRight) == TERRAIN_ROCK) {
                mapEditor.createCell(cellRight, TERRAIN_SLAB, 0);
            }
        }

        int oneRowBelowCell = m_objects->getMapGeometry()->getCellBelow(iCell);
        if (m_objects->getMap()->occupiedByUnit(oneRowBelowCell) == false) {
            if (m_objects->getMap()->getCellType(oneRowBelowCell) == TERRAIN_ROCK) {
                mapEditor.createCell(oneRowBelowCell, TERRAIN_SLAB, 0);
            }
        }

        int rightToRowBelowCell = m_objects->getMapGeometry()->getCellRight(oneRowBelowCell);
        if (m_objects->getMap()->occupiedByUnit(rightToRowBelowCell) == false) {
            if (m_objects->getMap()->getCellType(rightToRowBelowCell) == TERRAIN_ROCK) {
                mapEditor.createCell(rightToRowBelowCell, TERRAIN_SLAB, 0);
            }
        }

        return;
    }

    if (iStructureType == structureID::WALL) {
        mapEditor.createCell(iCell, TERRAIN_WALL, 0);
        // change surrounding walls here
        mapEditor.smoothAroundCell(iCell);
        return;
    }
}



/**
	Clear fog around structure, using a cAbstractStructure class.
**/
void cStructureFactory::clearFogForStructureType(int iCell, cAbstractStructure *str)
{
    if (str == nullptr) {
        return;
    }

    clearFogForStructureType(iCell, str->getType(), m_info->getStructureInfo(str->getType()).sight, str->getOwner());
}

/**
	Clear the cells of a structure on location of iCell, the size that is cleared is
	determined from the iStructureType
**/
void cStructureFactory::clearFogForStructureType(int iCell, structureID iStructureType, int iSight, int iPlayer)
{
    int iWidth = m_info->getStructureInfo(iStructureType).bmp_width / 32;;
    int iHeight = m_info->getStructureInfo(iStructureType).bmp_height / 32;

    int iCellX = m_objects->getMapGeometry()->getCellX(iCell);
    int iCellY = m_objects->getMapGeometry()->getCellY(iCell);
    int iCellXMax = iCellX + iWidth;
    int iCellYMax = iCellY + iHeight;

    for (int x = iCellX; x < iCellXMax; x++) {
        for (int y = iCellY; y < iCellYMax; y++) {
            m_objects->getMap()->clearShroud(m_objects->getMapGeometry()->makeCell(x, y), iSight, iPlayer);
        }
    }
}

/**
	return free slot in array of structures.
**/
int cStructureFactory::getFreeSlot()
{
    for (int i=0; i < MAX_STRUCTURES; i++) {
        if (m_objects->getStructures()[i] == nullptr) {
            return i;
        }
    }

    return -1; // NONE
}

bool cStructureFactory::isStructureLimitReached()
{
    return m_objects->getStructures().isFull();
}

bool cStructureFactory::isModifyingTerrain(structureID buildId)
{
   return buildId == structureID::SLAB1 || buildId == structureID::SLAB4 || buildId == structureID::WALL;
}

/**
<p>
 This function will return how many (if any) slabs are found for the surface of a structure type. This function
 does *not* check if a structure can be placed at this location.
 </p>
<p>
	Ie, given a constyard of 2x2 (4 cells), this can return 0 (no slabs) or 4 (fully slabbed) or in between.
</p>
 <p>
 <b>Returns:</b><br>
 Any amount of cells that are "slabbed".
 </p>
**/
int cStructureFactory::getSlabStatus(int iCell, structureID iStructureType)
{
    if (!m_objects->getMapGeometry()->isValidCell(iCell)) return 0;

    // checks if this structure can be placed on this cell
    int w = m_info->getStructureInfo(iStructureType).bmp_width / TILESIZE_WIDTH_PIXELS;
    int h = m_info->getStructureInfo(iStructureType).bmp_height / TILESIZE_HEIGHT_PIXELS;

    int slabs = 0;

    int x = m_objects->getMapGeometry()->getCellX(iCell);
    int y = m_objects->getMapGeometry()->getCellY(iCell);

    for (int cx = 0; cx < w; cx++) {
        for (int cy = 0; cy < h; cy++) {
            int cll = m_objects->getMapGeometry()->getCellWithMapBorders(cx + x, cy + y);

            if (cll < 0) {
                continue;
            }

            // If the 'terrain' type is 'slab' increase value of found slabs.
            if (m_objects->getMap()->getCellType(cll) == TERRAIN_SLAB) {
                slabs++;
            }
        }
    }

    return slabs; // ranges from 0 to <max slabs possible of building (ie height * width in cells)
}

void cStructureFactory::createSlabForStructureType(int iCell, structureID iStructureType)
{
    // DUPLICATED BY slabStructure?
    d2tm_assert(iCell > -1);

    int height = m_info->getStructureInfo(iStructureType).bmp_height / 32;
    int width = m_info->getStructureInfo(iStructureType).bmp_width / 32;

    int cellX = m_objects->getMapGeometry()->getCellX(iCell);
    int cellY = m_objects->getMapGeometry()->getCellY(iCell);

    int endCellX = cellX + width;
    int endCellY = cellY + height;
    auto mapEditor = cMapEditor(m_objects->getMap());
    for (int y = cellY; y < endCellY; y++) {
        for (int x = cellX; x < endCellX; x++) {
            int cell = m_objects->getMapGeometry()->getCellWithMapDimensions(x, y);
            mapEditor.createCell(cell, TERRAIN_SLAB, 0);
        }
    }
}

void cStructureFactory::deleteAllExistingStructures()
{
    if (m_objects == nullptr)
        return;
    for (int i=0; i < MAX_STRUCTURES; i++) {
        // clear out all structures
        m_objects->getStructures().remove(i);
    }
    m_objects->getStructures().destroyDetached();
}

void cStructureFactory::slabStructure(int iCll, structureID iStructureType, int iPlayer)
{
    const s_StructureInfo &sStructures = m_info->getStructureInfo(iStructureType);

    int width = sStructures.bmp_width / TILESIZE_WIDTH_PIXELS;
    int height = sStructures.bmp_height / TILESIZE_HEIGHT_PIXELS;

    int x = m_objects->getMapGeometry()->getCellX(iCll);
    int y = m_objects->getMapGeometry()->getCellY(iCll);

    int endX = x + width;
    int endY = y + height;

    for (int sx = x; sx < endX; sx++) {
        for (int sy = y; sy < endY; sy++) {
            createStructure(m_objects->getMapGeometry()->getCellWithMapBorders(sx, sy), structureID::SLAB1, iPlayer);
        }
    }
}