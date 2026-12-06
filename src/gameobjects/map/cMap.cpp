/**
 * @file cMap.cpp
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

#include "cMap.h"
#include "gameobjects/structures/StructureID.hpp"
#include "gameobjects/map/TerrainTypes.hpp"
#include "gameobjects/structures/cAbstractStructure.h"
#include "cMapCamera.h"
#include "cMapEditor.h"
#include "game/cScreenShake.h"
#include "game/cEventEmitter.h"
#include "utils/Log.h"
#include "gameobjects/particles/cParticle.h"
#include "gameobjects/projectiles/bullet.h"
#include "gameobjects/structures/cStructureFactory.h"
#include "gameobjects/particles/cParticles.h"
#include "gameobjects/structures/cStructures.h"
#include "gameobjects/projectiles/cBullets.h"
#include "gameobjects/players/cPlayer.h"
#include "gameobjects/players/cPlayers.h"
#include "gameobjects/units/cReinforcements.h"
#include "gameobjects/units/cPathFinder.h"
#include "utils/RNG.hpp"
#include "gameobjects/map/MapGeometry.hpp"
#include "context/GameContext.hpp"
#include "gameobjects/sTerrainInfo.h"
#include "utils/d2tm_math.h"
#include "controls/cGameControlsContext.h"
#include "context/cInfoContext.h"
#include "context/cGameObjectContext.h"
#include "gameobjects/units/cUnit.h"
#include "drawers/cTextDrawer.h"
#include "drawers/cUnitDrawer.h"
#include "drawers/SDLDrawer.hpp"
#include "context/GraphicsContext.hpp"
#include "include/sGameServices.h"
#include "context/TextContext.hpp"
#include "game/cGameSettings.h"

#include <format>
#include <algorithm>
#include <cmath>
#include "gameobjects/units/UnitTypeID.hpp"

cMap::cMap()
{
    m_TIMER_scroll = 0;
    m_iScrollSpeed = 1;
    m_reinforcements = nullptr;
    m_iDesiredAmountOfWorms = 0;
    m_iTIMER_respawnSandworms = -1;
    m_pathFinder = std::make_unique<cPathFinder>();
    m_mapGeometry = std::make_unique<MapGeometry>(64,64);
    init(64, 64);
    m_terrainInfo = nullptr;
    m_settings = nullptr;
    m_infos = nullptr;
    m_objects = nullptr;
    m_log = nullptr;
}

cMap::~cMap() = default;

MapGeometry *cMap::getGeometry() const
{
    return m_mapGeometry.get();
}

void cMap::serviceInit(sGameServices* services)
{
    d2tm_assert(services != nullptr);
    m_ctx = services->ctx;
    d2tm_assert(m_ctx != nullptr);

    m_textDrawer = m_ctx->getTextContext()->getBeneTextDrawer();
    d2tm_assert(m_textDrawer != nullptr);

    m_sdlDrawer = m_ctx->getSDLDrawer();
    d2tm_assert(m_sdlDrawer != nullptr);

    m_gfxdata = m_ctx->getGraphicsContext()->gfxdata.get();
    d2tm_assert(m_gfxdata != nullptr);

    m_settings = services->settings;
    d2tm_assert(m_settings != nullptr);
    m_infos = services->info;
    d2tm_assert(m_infos != nullptr);
    m_objects = services->objects;
    d2tm_assert(m_objects != nullptr);
    m_mapCamera = services->mapCamera;
    d2tm_assert(m_mapCamera != nullptr);
    m_mapViewport = services->mapViewport;
    d2tm_assert(m_mapViewport != nullptr);
    m_screenShake = services->screenShake;
    d2tm_assert(m_screenShake != nullptr);
    m_eventEmitter = services->eventEmitter;
    d2tm_assert(m_eventEmitter != nullptr);
    m_pathFinder->serviceInit(services);
}

void cMap::setReinforcements(cReinforcements* reinforcements)
{
    m_reinforcements = reinforcements;
    d2tm_assert(m_reinforcements != nullptr);
}

void cMap::setTerrainInfo(s_TerrainInfo* terrainInfo)
{
    m_terrainInfo = terrainInfo;
}

void cMap::init(int width, int height)
{
    if (m_reinforcements) {
        m_reinforcements->init();
    }

    m_bAutoDetonateSpiceBlooms = false;
    m_bAutoSpawnSpiceBlooms = true;

    m_iTIMER_blooms = 200;
    m_mBloomTimers = std::map<int, int>();
    m_mBloomTimers.clear();

    m_iDesiredAmountOfWorms = 0;
    m_iTIMER_respawnSandworms = -1;

    m_mapGeometry->resize(width, height);
    m_cell = std::vector<tCell>(m_mapGeometry->getMaxCells(), tCell());
    m_fogMemory = FogMemory(m_mapGeometry->getMaxCells());

    // clear out all cells
    clearAllCells();

    if (m_objects) {
        m_objects->getStructureFactory()->deleteAllExistingStructures();
    }

    m_TIMER_scroll = 0;
    m_iScrollSpeed = 1;

    m_pathFinder->resize(m_mapGeometry->getMaxCells(), width, height);
}

void cMap::smudge_increase(SmudgeType iType, int iCell)
{
    if (!m_mapGeometry->isValidCell(iCell)) return;
    tCell *pCell = getCell(iCell);

    if ( !pCell->smudgetype.has_value() )
        pCell->smudgetype = iType;

    if (pCell->smudgetype == SmudgeType::S_WALL)
        pCell->smudgetile = 0;

    if (pCell->smudgetype == SmudgeType::S_ROCK) {
        if (pCell->smudgetile < 0)
            pCell->smudgetile = RNG::rnd(2);
        else if (pCell->smudgetile + 2 < 6)
            pCell->smudgetile += 2;
    }

    if (pCell->smudgetype == SmudgeType::S_SAND) {
        if (pCell->smudgetile < 0)
            pCell->smudgetile = RNG::rnd(2);
        else if (pCell->smudgetile + 2 < 6)
            pCell->smudgetile += 2;
    }
}

/**
 * Is this cell occupied? This returns true when type of terrain is WALL or MOUNTAIN.
 *
 * @param iCell
 * @return
 */
bool cMap::occupiedByWallOrMountain(int iCell)
{
    if (iCell < 0 || iCell >= m_mapGeometry->getMaxCells()) return false;

    if (getCellType(iCell) == TERRAIN_WALL) return true;
    if (getCellType(iCell) == TERRAIN_MOUNTAIN) return true;

    return false;
}

bool cMap::occupiedInDimension(int iCell, int dimension)
{
    if (!m_mapGeometry->isValidCell(iCell)) return false;
    if (dimension < 0 || dimension >= MAPID_MAX) return false;

    return m_cell[iCell].id[dimension] > -1;
}

bool cMap::occupiedByUnit(int iCell)
{
    return occupiedInDimension(iCell, MAPID_UNITS);
}

/**
 * Is the specific cell occupied by any dimension?
 *
 * @param iCll
 * @return
 */
bool cMap::occupied(int iCell)
{
    if (iCell < 0 || iCell >= m_mapGeometry->getMaxCells()) return false;

    if (occupiedInDimension(iCell, MAPID_UNITS)) return true;
    if (occupiedInDimension(iCell, MAPID_AIR)) return true;
    if (occupiedInDimension(iCell, MAPID_STRUCTURES)) return true;
    if (occupiedByWallOrMountain(iCell)) return true;

    return false;
}

bool cMap::canDeployUnitTypeAtCell(int iCell, unitTypeID iUnitType)
{
    if (iCell < 0 || iUnitType == unitTypeID::INVALID)
        return false;

    s_UnitInfo &unitToDeploy = m_infos->getUnitInfo(iUnitType);

    bool isAirbornUnit = unitToDeploy.airborn;
    bool isInfantryUnit = unitToDeploy.infantry;
    bool isWorm = (iUnitType == unitTypeID::SANDWORM);

    if (isAirbornUnit) return true;

    if (isWorm) {
        int wormId = getCellIdWormsLayer(iCell);
        return isCellPassableForWorm(iCell) && wormId < 0;
    }

    if (isInfantryUnit && isCellPassableForFootUnits(iCell)) return true;

    if (!isCellPassable(iCell)) return false;

    int strucId = getCellIdStructuresLayer(iCell);
    int unitId = getCellIdUnitLayer(iCell);

    return unitId < 0 && strucId < 0;
}

/**
 * Checks if a cary-all (passed with iUnitIDWithinStructure) can deploy a unit at iCll.
 *
 * @param iCll (cell to deploy)
 * @param iUnitID (the carry-all)
 * @return
 */
bool cMap::canDeployUnitAtCell(int iCell, int iUnitID)
{
    if (iCell < 0 || iUnitID < 0)
        return false;

    cUnit *pUnit = m_objects->getUnit(iUnitID);
    if (!pUnit) return false;
    if (!pUnit->isAirbornUnit()) return false; // weird unit passed in
    if (pUnit->iNewUnitType == unitTypeID::INVALID) return false; // safe-guard when this unit has no new unit to spawn

    int structureIdOnMap = getCellIdStructuresLayer(iCell);
    if (structureIdOnMap > -1) {
        // the cell contains a structure that the unit wants to enter (for repairment?)
        if (pUnit->structureToEnterId() > -1) {
            if (structureIdOnMap == pUnit->structureToEnterId()) {
                return true;
            }
        }

        // all other cases are occupied / blocked
        return false;
    }

    s_UnitInfo &unitToDeploy = m_infos->getUnitInfo(pUnit->iNewUnitType);

    bool isAirbornUnit = unitToDeploy.airborn;
    bool isInfantryUnit = unitToDeploy.infantry;

    if (!isAirbornUnit) {
        int cellIdOnMap = getCellIdUnitLayer(iCell);
        if (cellIdOnMap > -1 && cellIdOnMap != iUnitID) {
            return false; // other unit at cell
        }
    }

    // walls block as do mountains
    if (getCellType(iCell) == TERRAIN_WALL) {
        return false;
    }

    // mountains only block infantry
    if (getCellType(iCell) == TERRAIN_MOUNTAIN) {
        // we can deploy infantry types on mountains, airborn units can fly over
        if (!isInfantryUnit && !isAirbornUnit) {
            return false;
        }
    }

    return true;
}

/**
 * Returns true if cell is occupied, for a given unit. The unitId is given so it can ignore its own ID if that
 * is recorded on map data. (ie when moving, a unit can occupy 2 cells at once).
 * @param iCll
 * @param iUnitID
 * @return
 */
bool cMap::occupied(int iCll, int iUnitID)
{
    if (iCll < 0 || iUnitID < 0)
        return true;

    cUnit *pUnit = m_objects->getUnit(iUnitID);
    if (!pUnit) return true;

    int structureIdOnMap = getCellIdStructuresLayer(iCll);
    if (structureIdOnMap > -1) {
        // the cell contains a structure that the unit wants to enter
        if (pUnit->structureToEnterId() > -1) {
            if (structureIdOnMap == pUnit->structureToEnterId()) {
                // the unit wants to enter this structure, so it does not block the unit
                return false;
            }
        }

        // all other cases are occupied / blocked
        return true;
    }

    // non airborn units can block each other
    if (!pUnit->isAirbornUnit() && !pUnit->isSandworm()) {
        int cellIdOnMap = getCellIdUnitLayer(iCll);
        if (cellIdOnMap > -1 && cellIdOnMap != iUnitID) {
            return true; // other unit at cell
        }
    }

    // walls block as do mountains
    if (getCellType(iCll) == TERRAIN_WALL) {
        return true;
    }

    // mountains only block infantry
    if (getCellType(iCll) == TERRAIN_MOUNTAIN) {
        if (!pUnit->isInfantryUnit() && !pUnit->isAirbornUnit()) {
            return true;
        }
    }

    return false;
}

/**
 * Think function, called every 5 ms
 */
void cMap::thinkFast()
{
    thinkAutoDetonateSpiceBlooms();
    thinkAboutSpawningNewSpiceBlooms();
    thinkAboutRespawningWorms();
}

void cMap::thinkNormal()
{
    if (m_settings->isFogOfWarEnabled()) {
        updateFogOfWar();
    }
}

void cMap::thinkSlow()
{
    m_pathFinder->resetPathCreatedByUnit();
}

void cMap::updateFogOfWar()
{
    m_wasSeen.resize(m_mapGeometry->getMaxCells());
    for (int c = 0; c < m_mapGeometry->getMaxCells(); c++) {
        m_wasSeen[c] = m_cell[c].iSeen[HUMAN];
        memset(m_cell[c].iSeen, 0, sizeof(m_cell[c].iSeen));
    }

    for (int i = 0; i < m_objects->getUnitsSize(); i++) {
        cUnit *pUnit = m_objects->getUnit(i);
        if (!pUnit || !pUnit->isValid()) continue;

        markSeen(pUnit->getCell(), pUnit->getUnitInfo().sight, pUnit->iPlayer);
    }

    for (int i = 0; i < MAX_STRUCTURES; i++) {
        cAbstractStructure *pStructure = m_objects->getStructures()[i];
        if (!pStructure || !pStructure->isValid()) continue;

        markSeen(pStructure->getCell(), pStructure->getSight(), pStructure->getOwner());
    }

    updateFogMemory();
}

void cMap::updateFogMemory()
{
    for (int c = 0; c < m_mapGeometry->getMaxCells(); c++) {
        const tCell &cell = m_cell[c];
        s_RememberedTerrain live;
        live.type = cell.type;
        live.tile = cell.tile;
        live.smudgetile = cell.smudgetile;
        live.smudgetype = cell.smudgetype;
        // cells default to 'seen', so only a discovered cell can really drop out of sight
        bool dropped = m_wasSeen[c] && cell.iVisible[HUMAN];
        m_fogMemory.update(c, dropped, cell.iSeen[HUMAN], live);
        m_fogMemory.updateStructure(c, dropped, cell.iSeen[HUMAN], dropped ? describeStructureOnCell(c) : std::nullopt);
        m_fogMemory.updateUnit(c, dropped, cell.iSeen[HUMAN], dropped ? describeUnitOnCell(c) : std::nullopt);
    }
}

std::optional<s_RememberedUnit> cMap::describeUnitOnCell(int iCell)
{
    int unitId = m_cell[iCell].id[MAPID_UNITS];
    if (unitId < 0) return std::nullopt;

    cUnit *pUnit = m_objects->getUnit(unitId);
    if (!pUnit || !pUnit->isValid() || pUnit->isHidden()) return std::nullopt;
    if (pUnit->isSandworm() || pUnit->isAirbornUnit()) return std::nullopt;

    // the unit that provides the vision leaves the cell, remembering our own units would leave ghosts behind
    if (m_objects->getPlayer(HUMAN)->isSameTeamAs(pUnit->getPlayer())) return std::nullopt;

    s_RememberedUnit remembered;
    remembered.type = pUnit->iType;
    remembered.ownerId = pUnit->iPlayer;
    remembered.bodyIndex = convertAngleToDrawIndex(facingToInt(pUnit->rendering.iBodyFacing));
    remembered.headIndex = convertAngleToDrawIndex(facingToInt(pUnit->rendering.iHeadFacing));
    remembered.frame = pUnit->rendering.iFrame;
    return remembered;
}

std::optional<s_RememberedStructure> cMap::describeStructureOnCell(int iCell)
{
    int structureId = getCellIdStructuresLayer(iCell);
    if (structureId < 0) return std::nullopt;

    cAbstractStructure *pStructure = m_objects->getStructures()[structureId];
    if (!pStructure || !pStructure->isValid()) return std::nullopt;

    // own and allied structures are never hidden by the fog, so nothing to remember
    if (m_objects->getPlayer(HUMAN)->isSameTeamAs(pStructure->getPlayer())) return std::nullopt;

    int structureCell = pStructure->getCell();
    s_RememberedStructure remembered;
    remembered.type = pStructure->getType();
    remembered.ownerId = pStructure->getOwner();
    remembered.frame = pStructure->getFrame();
    remembered.offsetX = m_mapGeometry->getCellX(iCell) - m_mapGeometry->getCellX(structureCell);
    remembered.offsetY = m_mapGeometry->getCellY(iCell) - m_mapGeometry->getCellY(structureCell);
    return remembered;
}

const s_RememberedTerrain *cMap::getRememberedTerrain(int iCell, int iPlayer) const
{
    if (iPlayer != HUMAN) return nullptr;
    return m_fogMemory.getTerrain(iCell);
}

const s_RememberedUnit *cMap::getRememberedUnit(int iCell, int iPlayer) const
{
    if (iPlayer != HUMAN) return nullptr;
    return m_fogMemory.getUnit(iCell);
}

const s_RememberedStructure *cMap::getRememberedStructure(int iCell, int iPlayer) const
{
    if (iPlayer != HUMAN) return nullptr;
    return m_fogMemory.getStructure(iCell);
}

void cMap::markSeen(int cell, int size, int playerId)
{
    if (!m_mapGeometry->isWithinBoundaries(cell)) return;
    if (playerId < 0 || playerId >= MAX_PLAYERS) return;

    // same radius as clearShroud, so the fog of war never lags behind the discovered area
    int maxRadius = (size <= 1) ? size : (size - 1);
    if (maxRadius < 0) maxRadius = 0;

    int cellX = m_mapGeometry->getCellX(cell);
    int cellY = m_mapGeometry->getCellY(cell);

    for (int dx = -maxRadius; dx <= maxRadius; dx++) {
        for (int dy = -maxRadius; dy <= maxRadius; dy++) {
            if ((dx * dx) + (dy * dy) > (maxRadius * maxRadius)) continue; // outside the circle

            int x = cellX + dx;
            int y = cellY + dy;
            if (!m_mapGeometry->isWithinBoundaries(x, y)) continue;

            m_cell[m_mapGeometry->makeCell(x, y)].iSeen[playerId] = true;
        }
    }
}

bool cMap::isHiddenByFogOfWar(cUnit *pUnit)
{
    if (!m_settings->isFogOfWarEnabled()) return false;

    // TODO(#1465) - hardcoded to the human observer; AI decision-making doesn't
    // consult this (or per-player visibility) at all yet, so AI still has
    // perfect knowledge of unit positions regardless of fog of war.
    cPlayer *humanPlayer = m_objects->getPlayer(HUMAN);
    if (humanPlayer->isSameTeamAs(pUnit->getPlayer())) return false;
    if (pUnit->isRevealedByAttack()) return false;

    return !isSeen(pUnit->getCell(), HUMAN);
}

bool cMap::isHiddenByFogOfWar(cAbstractStructure *pStructure)
{
    if (!m_settings->isFogOfWarEnabled()) return false;
    if (m_objects->getPlayer(HUMAN)->isSameTeamAs(pStructure->getPlayer())) return false;

    int startX = m_mapGeometry->getCellX(pStructure->getCell());
    int startY = m_mapGeometry->getCellY(pStructure->getCell());
    for (int x = startX; x < startX + pStructure->getWidth(); x++) {
        for (int y = startY; y < startY + pStructure->getHeight(); y++) {
            if (isSeen(m_mapGeometry->getCellWithMapBorders(x, y), HUMAN)) return false;
        }
    }
    return true;
}

void cMap::thinkAboutRespawningWorms()
{
    if (m_iTIMER_respawnSandworms < 0) return;

    if (m_iTIMER_respawnSandworms > 1) {
        m_iTIMER_respawnSandworms--;
        return;
    }

    // timer hit exactly '1'
    m_iTIMER_respawnSandworms--;

    int currentAmountOfWorms = m_objects->getPlayer(AI_WORM)->getAmountOfUnitsForType(unitTypeID::SANDWORM);
    if (currentAmountOfWorms < m_iDesiredAmountOfWorms) {
        // spawn one worm, set timer again
        int failures = 0;
        while (failures < 10) {
            int cell = m_mapGeometry->getRandomCellWithinMapWithSafeDistanceFromBorder(2);
            if (!isCellPassableForWorm(cell)) {
                failures++;
                continue;
            }
            Logger::info(COMP_MAP, "cMap::thinkAboutRespawningWorms","Spawning sandworm at cell [{}]", cell);
             const s_GameEvent event {
                .eventType = eGameEventType::GAME_EVENT_CREATE_UNIT,
                .data = DeployUnitEvent {
                    .iCell = cell,
                    .unitType = unitTypeID::SANDWORM,
                    .iPlayer = AI_WORM,
                    .bOnStart = true
                }
            };
            m_eventEmitter->emit(event);
            break;
        }
    }

    // we have the desired amount of worms already so don't do anything
}

void cMap::thinkAboutSpawningNewSpiceBlooms()
{
    if (!m_bAutoSpawnSpiceBlooms) {
        return;
    }

    if (m_iTIMER_blooms > 0) {
        m_iTIMER_blooms--;
        return;
    }

    // Evaluate every 30 seconds orso
    m_iTIMER_blooms = m_terrainInfo->bloomTimerDuration * 30;

    const std::vector<int> &blooms = getAllCellsOfType(TERRAIN_BLOOM);
    int totalSpiceBloomsCount = blooms.size();

    // When no blooms are detected, we must 'spawn' one
    // TODO(#1617) - base the desired amount of spice blooms on something better than a 64*64 map size threshold
    int desiredAmountOfSpiceBloomsInMap = (m_mapGeometry->getWidth()*m_mapGeometry->getHeight()>64*64) ? 6 : 3;

    if (totalSpiceBloomsCount < desiredAmountOfSpiceBloomsInMap) {
        // randomly create a new spice bloom somewhere on the map
        int iCll = -1;
        for (int i = 0; i < 10; i++) {
            int cell = m_mapGeometry->getRandomCell();
            // find place to spawn bloom
            if (getCellType(cell) == TERRAIN_SAND) {
                iCll = cell;
                break;
            }
        }

        if (iCll > -1) {
            // create bloom (can deal with < -1 cell)
            cMapEditor(this).createCell(iCll, TERRAIN_BLOOM, 0);
        }
        else {
            m_iTIMER_blooms = (1000 / 5) * 5; // try again sooner than 30 secs
        }
    }
}

void cMap::thinkAutoDetonateSpiceBlooms()  // let spice bloom detonate after X amount of time
{
    if (!m_bAutoDetonateSpiceBlooms) {
        return;
    }

    std::vector<int> keys;
    for (auto const &pair: m_mBloomTimers) {
        keys.push_back(pair.first);
    }

    // key == cell
    for (auto const &key: keys) {
        m_mBloomTimers[key] -= 1; // decrease timer
        if (m_mBloomTimers[key] < 1) {
            // detonate spice bloom
            detonateSpiceBloom(key);
        }
    }
}

void cMap::draw_bullets()
{
    // Loop through all units, check if they should be drawn, and if so, draw them
    for (auto& bullet : m_objects->getBullets()) {
        if (bullet.bAlive) {
            bullet.draw();
        }
    }
}

void cMap::clear_all(int playerId)
{
    for (int c = 0; c < m_mapGeometry->getMaxCells(); c++) {
        m_cell[c].iVisible[playerId] = true;
    }
}

void cMap::clearShroudForAllPlayers(int c, int size)
{
    for (int p = 0; p < MAX_PLAYERS; p++) {
        clearShroud(c, size, p);
    }
}

void cMap::clearShroud(int c, int size, int playerId)
{
    if (!m_mapGeometry->isWithinBoundaries(c)) return;

    auto *mapCamera = m_mapCamera;

    setVisibleFor(c, playerId);

    // go around 360 fDegrees and calculate new stuff.
    int maxRadius = (size <= 1) ? size : (size - 1);
    for (float dr = 1; dr <= maxRadius; dr++) {
        for (float d = 0; d < 360; d++) { // if we reduce the amount of degrees, we don't get full coverage.
            // need a smarter way to do this (less CPU intensive).

            int x = m_mapGeometry->getAbsoluteXPositionFromCellCentered(c);
            int y = m_mapGeometry->getAbsoluteYPositionFromCellCentered(c);

            float dr1 = cos(d) * (dr * TILESIZE_WIDTH_PIXELS);
            float dr2 = sin(d) * (dr * TILESIZE_HEIGHT_PIXELS);

            x = (x + dr1);
            y = (y + dr2);

            // convert back
            int cl = mapCamera->getCellFromAbsolutePosition(x, y);

            if (cl < 0) continue;

            if (!isVisible(cl, playerId)) {
                setVisibleFor(cl, playerId);

                int structureId = getCellIdStructuresLayer(cl);
                if (structureId > -1) {
                    cAbstractStructure *pStructure = m_objects->getStructure(structureId);
                    if (!pStructure) continue;
                    const s_GameEvent event {
                        .eventType = eGameEventType::GAME_EVENT_DISCOVERED,
                        .data = CommonEvent {
                            .entityType = eBuildType::STRUCTURE,
                            .entityID = structureId,
                            .player = m_objects->getPlayer(playerId),
                            .entitySpecificType = std::to_underlying(pStructure->getType()),
                            .atCell = cl
                        }
                    };
                    m_eventEmitter->emit(event);
                }

                int unitId = getCellIdUnitLayer(cl);
                if (unitId > -1) {
                    cUnit *cUnit = m_objects->getUnit(unitId);
                    if (cUnit && cUnit->isValid()) {
                        s_GameEvent event {
                            .eventType = eGameEventType::GAME_EVENT_DISCOVERED,
                            .data = CommonEvent {
                                .entityType = eBuildType::UNIT,
                                .entityID = unitId,
                                .player = m_objects->getPlayer(playerId),
                                .entitySpecificType = std::to_underlying(cUnit->getType()),
                                .atCell = cl
                            }
                        };

                        m_eventEmitter->emit(event);
                    }
                }
            } // make visible
        }
    }
}

// Each index is a map data field holding indexes of the map layout
//
void cMap::remove_id(int iIndex, int iIDType)
{
    // Search through the entire map and remove the id
    for (int iCell = 0; iCell < m_mapGeometry->getMaxCells(); iCell++) {
        tCell &tCell = m_cell[iCell];
        if (tCell.id[iIDType] == iIndex) {
            tCell.id[iIDType] = -1;
        }
    }
}

void cMap::drawRememberedUnits()
{
    if (!m_settings->isFogOfWarEnabled()) return;

    for (int viewportX = m_mapCamera->getViewportStartX(); viewportX < m_mapCamera->getViewportEndX() + 32; viewportX += 32) {
        for (int viewportY = m_mapCamera->getViewportStartY(); viewportY < m_mapCamera->getViewportEndY() + 32; viewportY += 32) {
            int iCell = m_mapCamera->getCellFromAbsolutePosition(viewportX, viewportY);
            if (iCell < 0 || !m_mapGeometry->isWithinBoundaries(iCell)) continue;
            if (isSeen(iCell, HUMAN)) continue;

            const s_RememberedUnit *remembered = getRememberedUnit(iCell, HUMAN);
            if (!remembered) continue;

            // drawn in the house color of the owner as it was when last seen
            const s_UnitInfo &info = m_infos->getUnitInfo(remembered->type);
            cPlayer *owner = m_objects->getPlayer(remembered->ownerId);
            Texture *body = owner->getUnitBitmap(remembered->type);
            if (!body) continue;

            int absX = m_mapGeometry->getAbsoluteXPositionFromCell(iCell);
            int absY = m_mapGeometry->getAbsoluteYPositionFromCell(iCell);
            int drawX = m_mapCamera->getWindowXPositionWithOffset(absX, (TILESIZE_WIDTH_PIXELS - info.bmp_width) / 2);
            int drawY = m_mapCamera->getWindowYPositionWithOffset(absY, (TILESIZE_HEIGHT_PIXELS - info.bmp_height) / 2);
            int destWidth = static_cast<int>(round(m_mapCamera->factorZoomLevel(info.bmp_width)));
            int destHeight = static_cast<int>(round(m_mapCamera->factorZoomLevel(info.bmp_height)));
            cRectangle dest = {drawX, drawY, destWidth, destHeight};
            int srcY = info.bmp_height * remembered->frame;

            cRectangle bodySrc = {remembered->bodyIndex * info.bmp_width, srcY, info.bmp_width, info.bmp_height};
            if (Texture *shadow = owner->getUnitShadowBitmap(remembered->type)) {
                m_sdlDrawer->renderStrechSprite(shadow, bodySrc, dest, ShadowTrans);
            }
            m_sdlDrawer->renderStrechSprite(body, bodySrc, dest);

            if (Texture *top = owner->getUnitTopBitmap(remembered->type)) {
                cRectangle topSrc = {remembered->headIndex * info.bmp_width, srcY, info.bmp_width, info.bmp_height};
                m_sdlDrawer->renderStrechSprite(top, topSrc, dest);
            }
        }
    }
}

/**
 * The remembered content of fogged cells is drawn over everything live in the fog, so an attacker
 * that is revealed there (see cUnit::isRevealedByAttack) has to be drawn again on top of it.
 */
void cMap::drawRevealedUnitsInFog()
{
    if (!m_settings->isFogOfWarEnabled()) return;

    for (int i = 0; i < m_objects->getUnitsSize(); i++) {
        cUnit *pUnit = m_objects->getUnit(i);
        if (!pUnit || !pUnit->isValid() || !pUnit->isRevealedByAttack()) continue;
        if (isSeen(pUnit->getCell(), HUMAN)) continue; // already drawn live
        if (!pUnit->isWithinViewport(m_mapViewport) || isHiddenByFogOfWar(pUnit)) continue;

        cUnitDrawer(*pUnit, m_sdlDrawer, m_gfxdata).draw();
    }
}

void cMap::drawSelectedUnitsOrderName()
{
    if (!m_settings->isDebugMode() && !m_settings->isDrawUnitDebug()) return;

    for (int i = 0; i < m_objects->getUnitsSize(); i++) {
        cUnit *pUnit = m_objects->getUnit(i);
        if (!pUnit || !pUnit->isValid() || !pUnit->isSelected()) continue;
        if (pUnit->isHidden() || !pUnit->isWithinViewport(m_mapViewport)) continue;

        cUnitDrawer(*pUnit, m_sdlDrawer, m_gfxdata).draw_order_name(m_textDrawer);
    }
}

void cMap::draw_units()
{
    auto *mapViewport = m_mapViewport;

    // draw all worms first
    for (int i = 0; i < m_objects->getUnitsSize(); i++) {
        cUnit *pUnit = m_objects->getUnit(i);
        if (!pUnit || !pUnit->isValid()) continue;

        cUnitDrawer unitDrawer(*pUnit, m_sdlDrawer, m_gfxdata);

        // DEBUG MODE: DRAW PATHS
        if (m_settings->isDrawUnitDebug()) {
            unitDrawer.draw_path();
        }

        if (pUnit->iType != unitTypeID::SANDWORM) continue;

        if (pUnit->isWithinViewport(mapViewport) && !isHiddenByFogOfWar(pUnit)) {
            unitDrawer.draw();
        }

        drawUnitDebug(pUnit);

    }

    // then: draw infantry units
    for (int i = 0; i < m_objects->getUnitsSize(); i++) {
        cUnit *pUnit = m_objects->getUnit(i);
        if (!pUnit || !pUnit->isValid()) continue;

        if (!pUnit->isInfantryUnit())
            continue; // skip non-infantry units

        if (pUnit->isWithinViewport(mapViewport) && !isHiddenByFogOfWar(pUnit)) {
            // draw
            cUnitDrawer(*pUnit, m_sdlDrawer, m_gfxdata).draw();
        }

        drawUnitDebug(pUnit);
    }

    // then: draw ground units
    for (int i = 0; i < m_objects->getUnitsSize(); i++) {
        cUnit *pUnit = m_objects->getUnit(i);
        if (!pUnit || !pUnit->isValid()) continue;

        if (pUnit->isAirbornUnit() ||
                pUnit->isSandworm() ||
                pUnit->isInfantryUnit())
            continue; // skip airborn, infantry and sandworm

        if (pUnit->isWithinViewport(mapViewport) && !isHiddenByFogOfWar(pUnit)) {
            // draw
            cUnitDrawer(*pUnit, m_sdlDrawer, m_gfxdata).draw();
        }

        drawUnitDebug(pUnit);
    }

    // DEBUG MODE: show units hidden in a carry-all or structure, so a lost one (a 'ghost', #1837) can be seen
    if (m_settings->isDebugMode()) {
        for (int i = 0; i < m_objects->getUnitsSize(); i++) {
            cUnit *pUnit = m_objects->getUnit(i);
            if (!pUnit || !pUnit->isValid() || !pUnit->isHidden()) continue;

            cUnitDrawer(*pUnit, m_sdlDrawer, m_gfxdata).draw_hidden();
        }
    }
}

void cMap::drawUnitDebug(cUnit *pUnit) const
{
    if (!pUnit) return;
    if (!m_settings->isDrawUnitDebug()) return;

    cUnitDrawer(*pUnit, m_sdlDrawer, m_gfxdata).draw_debug(m_textDrawer);
}

// draw 2nd layer for units, this is health/spice bars and eventually airborn units (last)
void cMap::draw_units_2nd()
{
    auto *mapViewport = m_mapViewport;

    // draw health of units
    for (int i = 0; i < m_objects->getUnitsSize(); i++) {
        cUnit *pUnit = m_objects->getUnit(i);
        if (!pUnit || !pUnit->isValid()) continue;
        if (!pUnit->rendering.bHovered && !pUnit->isSelected()) continue;
        if (!pUnit->isWithinViewport(mapViewport)) continue;
        if (pUnit->isHidden()) continue;
        if (isHiddenByFogOfWar(pUnit)) continue;

        cUnitDrawer unitDrawer(*pUnit, m_sdlDrawer, m_gfxdata);
        unitDrawer.draw_health();
        unitDrawer.draw_group(m_textDrawer);
        unitDrawer.draw_experience();
        if (pUnit->isHarvester()) {
            unitDrawer.draw_spice();
        }
    }

    // draw airborn units
    for (int i = 0; i < m_objects->getUnitsSize(); i++) {
        cUnit *pUnit = m_objects->getUnit(i);
        if (!pUnit || !pUnit->isValid()) continue;
        if (!pUnit->isAirbornUnit()) continue;

        if (pUnit->isWithinViewport(mapViewport) && !isHiddenByFogOfWar(pUnit)) {
            cUnitDrawer unitDrawer(*pUnit, m_sdlDrawer, m_gfxdata);
            unitDrawer.draw();
            // TODO: Only human players?
            unitDrawer.draw_health();
            if (m_settings->isDebugMode()) {
                drawUnitDebug(pUnit);
            }
        }
    }
}

int cMap::mouse_draw_x(int mouseCell)
{
    if (mouseCell > -1) {
        int absX = m_mapGeometry->getAbsoluteXPositionFromCell(mouseCell);
        return m_mapCamera->getWindowXPosition(absX);
    }
    return -1;
}

int cMap::mouse_draw_y(int mouseCell)
{
    if (mouseCell > -1) {
        int absY = m_mapGeometry->getAbsoluteYPositionFromCell(mouseCell);
        return m_mapCamera->getWindowYPosition(absY);
    }
    return -1;
}

/**
 * Return amount of cells of a specific type. (SLOW!)
 *
 * TODO: This can be sped up quite a lot, by letting the mapEditor remember what it has placed (keep counter, or list, etc)
 *
 * @param cellType
 * @return
 */
int cMap::getTotalCountCellType(int cellType)
{
    return getAllCellsOfType(cellType).size();
}

/**
 * Returns cell nr's which are of a specific cellType
 *
 * NOTE: This is a slow method, as it iterates though all possible cells
 * @return
 */
std::vector<int> cMap::getAllCellsOfType(int cellType)
{
    std::vector<int> cellsOfType = std::vector<int>();
    for (int c = 0; c < m_mapGeometry->getMaxCells(); c++) {
        if (getCellType(c) == cellType) {
            cellsOfType.push_back(c);
        }
    }
    return cellsOfType;
}

int cMap::getCellSlowDown(int iCell)
{
    int cellType = getCellType(iCell);

    if (cellType == TERRAIN_SAND) return 2;
    if (cellType == TERRAIN_MOUNTAIN) return 5;
    if (cellType == TERRAIN_HILL) return 3;
    if (cellType == TERRAIN_SPICEHILL) return 3;
    if (cellType == TERRAIN_ROCK) return 1;
    if (cellType == TERRAIN_SLAB) return 0;

    return 1;
}

int cMap::findCloseMapBorderCellRelativelyToDestinationCel(int destinationCell)
{
    d2tm_assert(destinationCell > -1);
    // Cell x and y coordinates
    int iCllX = m_mapGeometry->getCellX(destinationCell);
    int iCllY = m_mapGeometry->getCellY(destinationCell);

    // STEP 1: determine starting
    int iStartCell = -1;
    int lDistance = 9999;

    int tDistance = 9999;
    int cll = -1;

    // HORIZONTAL cells
    for (int iX = 0; iX < m_mapGeometry->getWidth(); iX++) {
        // check when Y = 0 (top)
        tDistance = m_mapGeometry->distance(iX, 0, iCllX, iCllY);

        if (tDistance < lDistance) {
            lDistance = tDistance;

            cll = m_mapGeometry->makeCell(iX, 0);

            if (occupied(cll) == false) {
                iStartCell = cll;
            }
        }

        // check when Y = height (bottom)
        tDistance = m_mapGeometry->distance(iX, m_mapGeometry->getHeight() - 1, iCllX, iCllY);

        if (tDistance < lDistance) {
            lDistance = tDistance;

            cll = m_mapGeometry->makeCell(iX, m_mapGeometry->getHeight() - 1);

            if (occupied(cll) == false) {
                iStartCell = cll;
            }
        }
    }

    // VERTICAL cells
    for (int iY = 0; iY < m_mapGeometry->getHeight(); iY++) {
        // check when X = 0 (left)
        tDistance = m_mapGeometry->distance(0, iY, iCllX, iCllY);

        if (tDistance < lDistance) {
            lDistance = tDistance;

            cll = m_mapGeometry->makeCell(0, iY);

            if (occupied(cll) == false) {
                iStartCell = cll;
            }
        }

        // check when X = width - 1 (right)
        tDistance = m_mapGeometry->distance(m_mapGeometry->getWidth() - 1, iY, iCllX, iCllY);

        if (tDistance < lDistance) {
            lDistance = tDistance;
            cll = m_mapGeometry->makeCell(m_mapGeometry->getWidth() - 1, iY);

            if (occupied(cll) == false) {
                iStartCell = cll;
            }
        }
    }

    return iStartCell;
}

void cMap::createCell(int cell, int terrainType, int tile)
{
    if (!m_mapGeometry->isValidCell(cell)) return;
    if (terrainType > TERRAIN_WALL) return;
    if (terrainType < TERRAIN_BLOOM) return;
    if (tile < 0) return;
    if (tile > 16) return;

    d2tm_assert(terrainType >= TERRAIN_BLOOM);
    d2tm_assert(terrainType <= TERRAIN_WALL);
    d2tm_assert(tile > -1);
    d2tm_assert(tile < 17);

    // Set
    cellChangeType(cell, terrainType);
    cellChangeTile(cell, tile);
    cellChangeCredits(cell, 0);
    cellChangeHealth(cell, 0);

    cellChangePassable(cell, true);
    cellChangePassableFoot(cell, true);

    cellChangeSmudgeTile(cell, -1);
    cellChangeSmudgeType(cell, std::nullopt);

    if (terrainType == TERRAIN_SPICE) {
        cellChangeCredits(cell, RNG::genInt(m_terrainInfo->terrainSpiceMinSpice,m_terrainInfo->terrainSpiceMaxSpice));
    }
    else if (terrainType == TERRAIN_SPICEHILL) {
        cellChangeCredits(cell, RNG::genInt(m_terrainInfo->terrainSpiceHillMinSpice,m_terrainInfo->terrainSpiceHillMaxSpice));
    }
    else if (terrainType == TERRAIN_MOUNTAIN) {
        cellChangePassable(cell, false);
        cellChangePassableFoot(cell, true);
    }
    else if (terrainType == TERRAIN_WALL) {
        cellChangeHealth(cell, m_terrainInfo->terrainWallHp);
        cellChangePassable(cell, false);
        cellChangePassableFoot(cell, false);
    }
    else if (terrainType == TERRAIN_BLOOM) {
        cellChangeCredits(cell, -23);

        s_GameEvent event {
            .eventType = eGameEventType::GAME_EVENT_SPICE_BLOOM_SPAWNED,
            .data = CommonEvent {
                .entityType = eBuildType::SPECIAL,
                .atCell = cell
            }
        };
        m_eventEmitter->emit(event);
    }
}

void cMap::clearAllCells()
{
    for (int c = 0; c < getMaxCells(); c++) {
        cellInit(c);
    }
}

bool cMap::isVisible(int iCell, cPlayer *thePlayer)
{
    if (!thePlayer) return false;
    int playerId = thePlayer->getId();
    return isVisible(iCell, playerId);
}

void cMap::setVisibleFor(int iCell, cPlayer *pPlayer)
{
    if (!pPlayer) return;
    setVisible(iCell, pPlayer->getId(), true);
}

void cMap::setVisible(int iCell, int iPlayer, bool flag)
{
    if (!m_mapGeometry->isValidCell(iCell)) return;
    if (iPlayer < 0 || iPlayer >= MAX_PLAYERS) return;

    m_cell[iCell].iVisible[iPlayer] = flag;
}

int cMap::findNearestSpiceBloom(int iCell)
{
    const int mapWidth = m_mapGeometry->getWidth();
    const int quarterOfMap = mapWidth / 4;
    int iDistance = quarterOfMap;
    const int halfWidth = mapWidth / 2;
    const int halfHeight = m_mapGeometry->getHeight() / 2;

    if (iCell < 0) {
        // use cell at center
        iCell = m_mapGeometry->getCellWithMapDimensions(halfWidth, halfHeight);
        iDistance = mapWidth;
    }

    int cx, cy;
    int closestBloomFoundSoFar = -1;
    int bloomsEvaluated = 0;

    cx = m_mapGeometry->getCellX(iCell);
    cy = m_mapGeometry->getCellY(iCell);

    for (int i = 0; i < getMaxCells(); i++) {
        int cellType = getCellType(i);
        if (cellType != TERRAIN_BLOOM) continue;
        bloomsEvaluated++;

        int d = ABS_length(cx, cy, m_mapGeometry->getCellX(i), m_mapGeometry->getCellY(i));

        if (d < iDistance) {
            closestBloomFoundSoFar = i;
            iDistance = d;
        }
    }

    // found a close spice bloom
    if (closestBloomFoundSoFar > 0) {
        return closestBloomFoundSoFar;
    }

    // no spice blooms evaluated, abort
    if (bloomsEvaluated < 0) {
        return -1;
    }

    // randomly pick one
    int iTargets[10];
    memset(iTargets, -1, sizeof(iTargets));
    int iT = 0;

    for (int i = 0; i < getMaxCells(); i++) {
        int cellType = getCellType(i);
        if (cellType == TERRAIN_BLOOM) {
            iTargets[iT] = i;
            iT++;
            if (iT >= 10) break;
        }
    }

    // when finished, return bloom
    return iTargets[RNG::rnd(iT)];
}

bool cMap::isValidTerrainForStructureAtCell(int cll)
{
    if (!m_mapGeometry->isValidCell(cll)) return false;
    int cellType = getCellType(cll);
    // TODO: make this a flag in the cell/terrain type kind? (there is no such thing yet, its all hard-coded)
    bool allowedCellType = (cellType == TERRAIN_SLAB || cellType == TERRAIN_ROCK);
    if (!allowedCellType) {
        return false;
    }

    return true;
}

/**
 * returns a (randomized) cell. Taking cell param as 'start' position and 'distance' the amount of cells you want to
 * move away. This function will not chose a random position between cell and position. Hence, the amount of cells
 * to move is guaranteed to be so many cells away.
 * @param cell
 * @param distance
 */
/**
 * Takes structure, evaluates all its cells, and if any of these are visible, this function returns true.
 *
 * @param pStructure
 * @param thePlayer (for who it should be visible)
 * @return
 */
bool cMap::isStructureVisible(cAbstractStructure *pStructure, cPlayer *thePlayer)
{
    if (!thePlayer) return false;
    return isStructureVisible(pStructure, thePlayer->getId());
}

/**
 * Takes structure, evaluates all its cells, and if any of these are visible, this function returns true.
 *
 * @param pStructure
 * @param iPlayer
 * @return
 */
bool cMap::isStructureVisible(cAbstractStructure *pStructure, int iPlayer)
{
    if (!pStructure) return false;
    if (!pStructure->isValid()) return false;

    // iterate over all cells of structure
    const std::vector<int> &cells = pStructure->getCellsOfStructure();
    for (auto &cll: cells) {
        if (isVisible(cll, iPlayer)) {
            return true;
        }
    }

    return false;
}

int cMap::findNearByValidDropLocation(int cell, int minRange, int range, unitTypeID unitTypeToDrop)
{
    auto *mapCamera = m_mapCamera;

    if (minRange < 1) {
        minRange = 1;
    }

    // go around 360 fDegrees and calculate new stuff.
    for (float dr = minRange; dr < range; dr++) { // go outwards
        for (float d = 0; d < 360; d++) { // if we reduce the amount of degrees, we don't get full coverage.
            // need a smarter way to do this (less CPU intensive).

            int x = m_mapGeometry->getAbsoluteXPositionFromCellCentered(cell);
            int y = m_mapGeometry->getAbsoluteYPositionFromCellCentered(cell);

            float dr1 = cos(d) * (dr * TILESIZE_WIDTH_PIXELS);
            float dr2 = sin(d) * (dr * TILESIZE_HEIGHT_PIXELS);

            x = (x + dr1);
            y = (y + dr2);

            // convert back
            int cl = mapCamera->getCellFromAbsolutePosition(x, y);

            if (cl < 0) continue;
            if (!m_mapGeometry->isWithinBoundaries(cl)) continue;

            if (canDeployUnitTypeAtCell(cl, unitTypeToDrop)) {
                return cl;
            }
        }
    }
    return -1;
}

int cMap::findNearByValidDropLocation(int cell, int range, unitTypeID unitTypeToDrop)
{
    return findNearByValidDropLocation(cell, 1, range, unitTypeToDrop);
}

/**
 * Scans structures, belonging to player. If it is the same type it will be returned.
 * @param player
 * @param structureType
 * @return
 */
cAbstractStructure *cMap::findClosestStructureType(int cell, structureID structureType, cPlayer *player)
{
    d2tm_assert(player);
    d2tm_assert(structureType != structureID::INVALID);
    d2tm_assert(m_mapGeometry->isValidCell(cell));

    int foundStructureId = -1;    // found structure id
    long shortestDistance = 9999; // max distance to search in

    const std::vector<int> &myStructuresAsId = player->getAllMyStructuresAsId();
    for (auto &i: myStructuresAsId) {
        cAbstractStructure *pStructure = m_objects->getStructure(i);
        if (pStructure == nullptr) continue;
        if (pStructure->getType() != structureType) continue;

        long _distance = m_mapGeometry->distance(cell, pStructure->getCell());

        // if distance is lower than last found distance, it is the closest for now.
        if (_distance < shortestDistance) {
            foundStructureId = i;
            shortestDistance = _distance;
        }
    }

    if (foundStructureId > -1) {
        return m_objects->getStructure(foundStructureId);
    }

    return nullptr;
}

void cMap::cellTakeDamage(int cellNr, int damage)
{
    tCell *pCell = getCell(cellNr);
    if (pCell) {
        pCell->health -= damage;

        if (pCell->health < -25) {
            if (pCell->type == TERRAIN_ROCK) {
                smudge_increase(SmudgeType::S_ROCK, cellNr);
            }

            if (pCell->type == TERRAIN_SAND ||
                    pCell->type == TERRAIN_HILL ||
                    pCell->type == TERRAIN_SPICE ||
                    pCell->type == TERRAIN_SPICEHILL) {
                smudge_increase(SmudgeType::S_SAND, cellNr);
            }

            pCell->health += RNG::rnd(35);
        }
    }
}

void cMap::cellChangeType(int cellNr, int type)
{
    tCell *pCell = getCell(cellNr);
    if (pCell) {
        if (type > TERRAIN_WALL) {
            pCell->type = type;
        }
        else if (type < TERRAIN_BLOOM) {
            pCell->type = type;
        }
        else {
            pCell->type = type;
        }
    }
}

void cMap::cellInit(int cellNr)
{
    tCell *pCell = getCell(cellNr);
    if (!pCell) return; // bail

    pCell->credits = 0;
    pCell->health = 0;
    pCell->passable = true;
    pCell->passableFoot = true;
    pCell->tile = 0;
    pCell->type = TERRAIN_SAND;    // refers to gfxdata!

    pCell->smudgetile = -1;
    pCell->smudgetype = std::nullopt;

    // clear out the ID stuff
    memset(pCell->id, -1, sizeof(pCell->id));
    memset(pCell->iVisible, 0, sizeof(pCell->iVisible));
    // default to 'seen', so states that never update the fog of war do not render a fogged map
    memset(pCell->iSeen, 1, sizeof(pCell->iSeen));
}

cAbstractStructure *cMap::findClosestAvailableStructureType(int cell, structureID structureType, cPlayer *pPlayer)
{
    d2tm_assert(pPlayer);
    d2tm_assert(structureType != structureID::INVALID);
    d2tm_assert(m_mapGeometry->isValidCell(cell));

    int foundStructureId = -1;    // found structure id
    long shortestDistance = 9999; // max distance to search in

    const std::vector<int> &myStructuresAsId = pPlayer->getAllMyStructuresAsId();
    for (auto &i: myStructuresAsId) {
        cAbstractStructure *pStructure = m_objects->getStructure(i);
        if (pStructure == nullptr) continue;
        if (pStructure->getType() != structureType) continue;
        if (pStructure->hasUnitWithin()) continue; // already occupied

        long _distance = m_mapGeometry->distance(cell, pStructure->getCell());

        // if distance is lower than last found distance, it is the closest for now.
        if (_distance < shortestDistance) {
            foundStructureId = i;
            shortestDistance = _distance;
        }
    }

    if (foundStructureId > -1) {
        return m_objects->getStructure(foundStructureId);
    }

    return nullptr;
}

cAbstractStructure *
cMap::findClosestAvailableStructureTypeWhereNoUnitIsHeadingTo(int cell, structureID structureType, cPlayer *pPlayer)
{
    d2tm_assert(pPlayer);
    d2tm_assert(structureType != structureID::INVALID);
    d2tm_assert(m_mapGeometry->isValidCell(cell));

    int foundStructureId = -1;    // found structure id
    long shortestDistance = 9999; // max distance to search in

    int playerId = pPlayer->getId();

    const std::vector<int> &myStructuresAsId = pPlayer->getAllMyStructuresAsId();
    for (auto &i: myStructuresAsId) {
        cAbstractStructure *pStructure = m_objects->getStructure(i);
        if (pStructure == nullptr) continue;
        if (pStructure->getOwner() != playerId) continue;
        if (pStructure->getType() != structureType) continue;
        if (pStructure->hasUnitWithin()) continue; // already occupied

        if (!pStructure->hasUnitHeadingTowards()) {    // no other unit is heading to this structure
            long _distance = m_mapGeometry->distance(cell, pStructure->getCell());

            // if distance is lower than last found distance, it is the closest for now.
            if (_distance < shortestDistance) {
                foundStructureId = i;
                shortestDistance = _distance;
            }
        }
    }

    if (foundStructureId > -1) {
        return m_objects->getStructure(foundStructureId);
    }

    return nullptr;
}

int cMap::getRandomCellFromWithRandomDistanceValidForUnitType(int cell, int minRange, int maxRange, unitTypeID unitType)
{
    return findNearByValidDropLocation(cell, minRange, maxRange, unitType);
}

int cMap::findRandomCellToMoveToForSandworm() {
    for (int iTries = 0; iTries < 5; iTries++) {
        int iMoveTo = m_mapGeometry->getRandomCellWithinMapWithSafeDistanceFromBorder(2);
        if (isCellPassableForWorm(iMoveTo)) {
            return iMoveTo;
        }
    }
    return -1;
}

bool cMap::isCellPassableForWorm(int cell)
{
    if (cell < 0) return false;
    int cellType = getCellType(cell);
    return cellType == TERRAIN_SAND ||
           cellType == TERRAIN_HILL ||
           cellType == TERRAIN_SPICE ||
           cellType == TERRAIN_SPICEHILL;
}

bool cMap::isValidTerrainForConcreteAtCell(int cell)
{
    if (!m_mapGeometry->isValidCell(cell)) return false;
    int cellType = getCellType(cell);
    // TODO: make this a flag in the cell/terrain type kind? (there is no such thing yet, its all hard-coded)
    bool allowedCellType = (cellType == TERRAIN_SLAB || cellType == TERRAIN_ROCK);
    if (!allowedCellType) {
        return false;
    }

    return true;
}

void cMap::detonateSpiceBloom(int cell)
{
    if (!m_mapGeometry->isValidCell(cell)) return;
    int cellTypeAtCell = getCellType(cell);
    if (cellTypeAtCell != TERRAIN_BLOOM) return;

    // change type of terrain to sand
    auto mapEditor = cMapEditor(this);
    mapEditor.createCell(cell, TERRAIN_SAND, 0);
    int size = 75 + (RNG::rnd(100));
    mapEditor.createRandomField(cell, TERRAIN_SPICE, size);
    m_screenShake->shake(20);

    s_GameEvent event {
        .eventType = eGameEventType::GAME_EVENT_SPICE_BLOOM_BLEW,
        .data = CommonEvent {
            .entityType = eBuildType::SPECIAL,
            .atCell = cell,
        }
    };
    m_eventEmitter->emit(event);

}

void cMap::onNotifyGameEvent(const s_GameEvent &event)
{
    switch (event.eventType) {
        case eGameEventType::GAME_EVENT_SPICE_BLOOM_SPAWNED:
            if (m_bAutoDetonateSpiceBlooms) {
                if (const auto *commonEvent = std::get_if<CommonEvent>(&event.data)) {
                    // 1000/5 = taking care of thinkFast 5ms loop. The second part
                    // is the actual amount of seconds we want to delay before blowing up the spice bloom
                    m_mBloomTimers[commonEvent->atCell] = (1000 / 5) * (45 + RNG::rnd(120));
                } else {
                    Logger::warn(COMP_MAP, "cMap::onNotifyGameEvent", "GAME_EVENT_SPICE_BLOOM_SPAWNED did not carry a CommonEvent");
                }
            }
            break;
        case eGameEventType::GAME_EVENT_SPICE_BLOOM_BLEW:
            if (m_bAutoDetonateSpiceBlooms) {
                if (const auto *commonEvent = std::get_if<CommonEvent>(&event.data)) {
                    m_mBloomTimers.erase(commonEvent->atCell);
                } else {
                    Logger::warn(COMP_MAP, "cMap::onNotifyGameEvent", "GAME_EVENT_SPICE_BLOOM_BLEW did not carry a CommonEvent");
                }
            }
            break;
        case eGameEventType::GAME_EVENT_DESTROYED:
            onEntityDestroyed(event);
            break;
        case eGameEventType::GAME_EVENT_CREATED:
            onEntityCreated(event);
            break;
        default:
            break;
    }
}

void cMap::onEntityCreated(const s_GameEvent &event)
{
    if (const auto *commonEvent = std::get_if<CommonEvent>(&event.data)) {
        if (commonEvent->entityType != eBuildType::UNIT) return;

        // only care about units
        if (toUnitTypeID(commonEvent->entitySpecificType) == unitTypeID::SANDWORM) {
            evaluateIfWeShouldSetTimerToRespawnWorm();
        }
    } else {
        Logger::warn(COMP_MAP, "cMap::onEntityCreated", "GAME_EVENT_CREATED did not carry a CommonEvent");
    }
}

void cMap::evaluateIfWeShouldSetTimerToRespawnWorm()
{
    int currentAmountOfWorms = m_objects->getPlayer(AI_WORM)->getAmountOfUnitsForType(unitTypeID::SANDWORM);

    // as long as we don't have the desired amount, set respawn timer
    if (currentAmountOfWorms < m_iDesiredAmountOfWorms) {
        setSandwormRespawnTimer();
    }
    else {
        // we spawned a worm and got to the total amount, so set timer to -1
        // until a worm has been destroyed (either by enemy units or by withdrawal of worm)
        m_iTIMER_respawnSandworms = -1;
        Logger::debug(COMP_UNITS, "cMap::evaluateIfWeShouldSetTimerToRespawnWorm", "set m_iTIMER_respawnSandworms to -1, because current amount sandworms ({}) == desired amount ({})", currentAmountOfWorms, m_iDesiredAmountOfWorms);
    }
}

void cMap::setSandwormRespawnTimer()
{
    //only set timer when it has been < 0 (not set already)
    if (m_iTIMER_respawnSandworms < 0) {
        // 1000/5 = taking care of thinkFast 5ms loop. The second part
        // is the actual amount of seconds we want to delay

        // give at least a minute (max 3) without that sandworm
        m_iTIMER_respawnSandworms = (1000 / 5) * (60 + RNG::rnd(180));

        Logger::debug(COMP_UNITS, "cMap::setSandwormRespawnTimer", "set timer to {}", this->m_iTIMER_respawnSandworms);
    }
    else {
        Logger::debug(COMP_UNITS, "cMap::setSandwormRespawnTimer", "not change value because timer was already set (value = {})", this->m_iTIMER_respawnSandworms);
    }
}

void cMap::setDesiredAmountOfWorms(int value)
{
    Logger::debug(COMP_UNITS, "cMap::setDesiredAmountOfWorms", "changed value from {} to {}", this->m_iDesiredAmountOfWorms, value);
    m_iDesiredAmountOfWorms = value;
    evaluateIfWeShouldSetTimerToRespawnWorm();
}

void cMap::onEntityDestroyed(const s_GameEvent &event)
{
    if (const auto *commonEvent = std::get_if<CommonEvent>(&event.data)) {
        if (commonEvent->entityType != eBuildType::UNIT) return;

        // only care about units
        if (toUnitTypeID(commonEvent->entitySpecificType) == unitTypeID::SANDWORM) {
            // a sandworm got destroyed, set timer to re-spawn it
            setSandwormRespawnTimer();
        }
    } else {
        Logger::warn(COMP_MAP, "cMap::onEntityDestroyed", "GAME_EVENT_DESTROYED did not carry a CommonEvent");
    }
}

bool cMap::isVisible(int iCell, int iPlayer)
{
    if (!m_mapGeometry->isValidCell(iCell)) return false;
    if (iPlayer < 0 || iPlayer >= MAX_PLAYERS) return false;
    return m_cell[iCell].iVisible[iPlayer];
}

bool cMap::isSeen(int iCell, int iPlayer)
{
    if (!m_mapGeometry->isValidCell(iCell)) return false;
    if (iPlayer < 0 || iPlayer >= MAX_PLAYERS) return false;
    return m_cell[iCell].iSeen[iPlayer];
}