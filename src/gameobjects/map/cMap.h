/**
 * @file cMap.h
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

#include "definitions.h"
#include "gameobjects/structures/StructureID.hpp"
#include "gameobjects/map/cCell.h"
#include "gameobjects/map/FogMemory.hpp"
#include "gameobjects/map/MapGeometry.hpp"
#include "observers/cScenarioObserver.h"
#include "sGameEvent.h"
#include <map>
#include <vector>
#include <memory>
#include "gameobjects/units/UnitTypeID.hpp"

#define TILESIZE_WIDTH_PIXELS 32
#define TILESIZE_HEIGHT_PIXELS 32

class cAbstractStructure;
class cReinforcements;
struct s_TerrainInfo;
class GameContext;
class cUnit;
class cTextDrawer;
struct sGameServices;

class cGameSettings;
class cInfoContext;
class cGameObjectContext;
class cScreenShake;
class cEventEmitter;
class cLog;
class cPathFinder;
class SDLDrawer;
class Graphics;
class cMapCamera;
class cRectangle;

/**
 * Manages the game world grid and the state of every tile: terrain data, occupancy, passability,
 * visibility and general map state. This is the main world-state container used by the game logic.
 */
class cMap : public cScenarioObserver {

public:

    cMap();
    ~cMap();

    void serviceInit(sGameServices* services);

    void init(int width, int height);

    virtual void onNotifyGameEvent(const s_GameEvent &event) override;

    bool canDeployUnitAtCell(int iCell, int iUnitId);
    bool canDeployUnitTypeAtCell(int iCell, unitTypeID iUnitType);
    bool occupiedByUnit(int iCell);
    bool occupied(int iCell);
    bool occupied(int iCll, int iUnitID);
    bool occupiedInDimension(int iCell, int dimension);
    bool occupiedByWallOrMountain(int iCell);
    int findCloseMapBorderCellRelativelyToDestinationCel(int destinationCell);

    int  mouse_draw_x(int mouseCell);
    int  mouse_draw_y(int mouseCell);
    void draw_units_2nd();
    void draw_units();
    void drawRememberedUnits();
    void drawRevealedUnitsInFog();
    // debug mode: the current order of each selected unit, drawn on top of all map layers
    void drawSelectedUnitsOrderName();
    void draw_bullets();

    void smudge_increase(SmudgeType iType, int iCell);

    void thinkFast();
    void thinkNormal();
    void thinkSlow();

    void clear_all(int playerId);

    /**
     * Clear circular area, with `cell` as center and the circle being of `size` (in cells).
     * Clears on map for playerId.
     * @param cell
     * @param size
     * @param playerId
     */
    void clearShroud(int cell, int size, int playerId);

    /**
     * Clears shroud for all players at cell
     * @param c
     * @param size
     */
    void clearShroudForAllPlayers(int cell, int size);

    /**
     * returns pointer to cell or nullptr when not valid
     * @param cellNr
     * @return
     */
    [[nodiscard]] tCell *getCell(int cellNr) {
        if (cellNr < 0) return nullptr;
        if (cellNr >= m_mapGeometry->getMaxCells()) return nullptr;
        return &m_cell[cellNr];
    }

    [[nodiscard]] int getCellType(int cellNr) {
        tCell *pCell = getCell(cellNr);
        if (pCell) return pCell->type;
        return -1;
    }

    [[nodiscard]] std::vector<int> getAllCellsOfType(int cellType);

    /**
     * Returns ID at layer on cell. Returns -1 when layer or cell is not valid.
     * @param cellNr
     * @param idLayer
     * @return
     */
    [[nodiscard]] int cellGetIdFromLayer(int cellNr, int idLayer) {
        if (idLayer < 0 || idLayer >= 4) return -1; // safeguard layers
        tCell *pCell = getCell(cellNr);
        if (pCell) return pCell->id[idLayer];
        return -1;
    }

    void cellSetIdForLayer(int cellNr, int idLayer, int id) {
        if (idLayer < 0 || idLayer >= 4) return; // safeguard layers
        tCell *pCell = getCell(cellNr);
        if (!pCell) return;
        pCell->id[idLayer] = id;
    }

    // id leaves cellNr: see tCell::releaseId
    void cellResetIdFromLayer(int cellNr, int idLayer, int id) {
        if (idLayer < 0 || idLayer >= 4) return; // safeguard layers
        tCell *pCell = getCell(cellNr);
        if (!pCell) return;
        pCell->releaseId(idLayer, id);
    }

    [[nodiscard]] int getCellTile(int cellNr) {
        tCell *pCell = getCell(cellNr);
        if (pCell) return pCell->tile;
        return -1;
    }

    [[nodiscard]] int getCellHealth(int cellNr) {
        tCell *pCell = getCell(cellNr);
        if (pCell) return pCell->health;
        return -1;
    }

    [[nodiscard]] int getCellCredits(int cellNr) {
        tCell *pCell = getCell(cellNr);
        if (pCell) return pCell->credits;
        return -1;
    }

    /**
     * Returns if the cell is passable for non-infantry ground units
     * @param cellNr
     * @return
     */
    [[nodiscard]] bool isCellPassable(int cellNr) {
        tCell *pCell = getCell(cellNr);
        if (pCell) return pCell->passable;
        return false;
    }

    /**
     * Returns if the cell is passable for infantry ground units
     * @param cellNr
     * @return
     */
    [[nodiscard]] bool isCellPassableFoot(int cellNr) {
        tCell *pCell = getCell(cellNr);
        if (pCell) return pCell->passableFoot;
        return false;
    }

    /**
     * returns if id of layer units is filled (if so, a unit is recorded to be on this cell)
     * @param cellNr
     * @return
     */
    [[nodiscard]] int getCellIdUnitLayer(int cellNr) {
        return cellGetIdFromLayer(cellNr, MAPID_UNITS);
    }

    /**
     * returns if id of layer airborn units is filled (if so, an airborn unit is recorded to be on this cell)
     * @param cellNr
     * @return
     */
    [[nodiscard]] int getCellIdAirUnitLayer(int cellNr) {
        return cellGetIdFromLayer(cellNr, MAPID_AIR);
    }

    /**
     * returns if id of layer worms is filled (if so, a worm is recorded to be on this cell)
     * @param cellNr
     * @return
     */
    [[nodiscard]] int getCellIdWormsLayer(int cellNr) {
        return cellGetIdFromLayer(cellNr, MAPID_WORMS);
    }

    /**
     * returns if id of layer structures is filled (if so, a structure is recorded to be on this cell)
     * @param cellNr
     * @return
     */
    [[nodiscard]] int getCellIdStructuresLayer(int cellNr) {
        return cellGetIdFromLayer(cellNr, MAPID_STRUCTURES);
    }

    [[nodiscard]] bool isCellPassableForFootUnits(int cellNr) {
        bool isPassable = isCellPassableFoot(cellNr); // -> this will block for ALL units, so don't do this
        int unitId = getCellIdUnitLayer(cellNr);
        int strucId = getCellIdStructuresLayer(cellNr);
        return isPassable && unitId < 0 && strucId < 0;
    }

    /**
     * Finds the closest structure (compared to cell param) of required type, for player.
     * It also checks if the structure is not occupied by any unit AND that no other unit is already heading towards the structure.
     *
     * Returns nullptr if none found.
     *
     * @return pointer to cAbstractStructure
     */
    [[nodiscard]] cAbstractStructure *findClosestAvailableStructureTypeWhereNoUnitIsHeadingTo(int cell, structureID structureType, cPlayer *pPlayer);

    /**
     * Finds the closest structure (compared to cell param) of required type, for player.
     * It also checks if the structure is not occupied by any unit. It does not care if any other unit is already heading for this structure.
     *
     * Returns nullptr if none found.
     *
     * @return pointer to cAbstractStructure
     */
    [[nodiscard]] cAbstractStructure *findClosestAvailableStructureType(int cell, structureID structureType, cPlayer *pPlayer);

    /**
     * Finds the closest structure (compared to cell param) of required type, for player.
     * It does not care if structure is occupied nor does it care if any other unit is already heading for this structure.
     *
     * Returns nullptr if none found.
     *
     * @return pointer to cAbstractStructure
     */
    [[nodiscard]] cAbstractStructure *findClosestStructureType(int cell, structureID structureType, cPlayer *player);

    void cellTakeDamage(int cellNr, int damage);

    void cellTakeCredits(int cellNr, int amount) {
        tCell *pCell = getCell(cellNr);
        if (pCell) pCell->credits -= amount;
    }

    void cellGiveHealth(int cellNr, int hp) {
        tCell *pCell = getCell(cellNr);
        if (pCell) pCell->health += hp;
    }

    void cellGiveCredits(int cellNr, int amount) {
        tCell *pCell = getCell(cellNr);
        if (pCell) pCell->credits += amount;
    }

    void cellChangeType(int cellNr, int type);

    void cellChangeHealth(int cellNr, int value) {
        tCell *pCell = getCell(cellNr);
        if (pCell) pCell->health = value;
    }

    void cellChangeTile(int cellNr, int tile) {
        tCell *pCell = getCell(cellNr);
        if (pCell) pCell->tile = tile;
    }

    void cellChangeCredits(int cellNr, int value) {
        tCell *pCell = getCell(cellNr);
        if (pCell) pCell->credits = value;
    }

    void cellChangeSmudgeTile(int cellNr, int value) {
        tCell *pCell = getCell(cellNr);
        if (pCell) pCell->smudgetile = value;
    }

    void cellChangeSmudgeType(int cellNr, std::optional<SmudgeType> value) {
        tCell *pCell = getCell(cellNr);
        if (pCell) pCell->smudgetype = value;
    }

    void cellChangePassable(int cellNr, bool value) {
        tCell *pCell = getCell(cellNr);
        if (pCell) pCell->passable = value;
    }

    void cellChangePassableFoot(int cellNr, bool value) {
        tCell *pCell = getCell(cellNr);
        if (pCell) pCell->passableFoot = value;
    }

    void cellInit(int cellNr);

    void remove_id(int iIndex, int iIDType);    // removes ID of IDtype (unit/structure), etc

    [[nodiscard]] bool isVisible(int iCell, int iPlayer);

    /**
     * is Cell visible for player?
     * @param iCell
     * @param
     */
    [[nodiscard]] bool isVisible(int iCell, cPlayer *thePlayer);

    /**
     * Is cell within sight range of any unit/structure of player right now? When false, but the cell
     * is visible, the cell is 'fogged' (discovered earlier, but not observed at this moment).
     * @param iCell
     * @param iPlayer
     */
    [[nodiscard]] bool isSeen(int iCell, int iPlayer);

    /**
     * What the player remembers of the terrain of a fogged cell (purely visual, never targetable).
     * Only kept for the human player.
     * @return nullptr when nothing is remembered: draw the live terrain then
     */
    [[nodiscard]] const s_RememberedTerrain *getRememberedTerrain(int iCell, int iPlayer) const;

    /**
     * The structure slice the player remembers on a fogged cell (purely visual, never targetable).
     * Only kept for the human player.
     * @return nullptr when no structure is remembered
     */
    [[nodiscard]] const s_RememberedStructure *getRememberedStructure(int iCell, int iPlayer) const;

    /**
     * The unit (base type, hull and turret) the player remembers on a fogged cell. Purely visual,
     * never targetable or hoverable. Only kept for the human player.
     * @return nullptr when no unit is remembered
     */
    [[nodiscard]] const s_RememberedUnit *getRememberedUnit(int iCell, int iPlayer) const;

    /**
     * Is this unit hidden from the human player because it stands in the fog of war? Units of the
     * human player (and its allies) are never hidden.
     * @param pUnit
     */
    [[nodiscard]] bool isHiddenByFogOfWar(cUnit *pUnit);

    /**
     * Is this structure hidden from the human player because none of its cells is in sight? Structures
     * of the human player (and its allies) are never hidden. The player only sees the remembered
     * structure (see getRememberedStructure) then.
     * @param pStructure
     */
    [[nodiscard]] bool isHiddenByFogOfWar(cAbstractStructure *pStructure);

    /**
     * Makes cell visible for player (ID)
     * @param iCell
     * @param iPlayer
     */
    void setVisibleFor(int iCell, int iPlayer) {
        setVisible(iCell, iPlayer, true);
    }

    /**
     * Makes cell visible for player (pointer)
     * @param iCell
     * @param pPlayer
     */
    void setVisibleFor(int iCell, cPlayer *pPlayer);

    /**
     * Returns the amount of cells of a specific type
     * @param cellType
     * @return
     */
    [[nodiscard]] int getTotalCountCellType(int cellType);

    /**
     * Depending on terrain type, return amount of 'slow down' is experienced by ground unit (this assumes it is about
     * ground units). 0 means no slow down (SLAB), the higher the more slow down. Default is 1 (slight slow down).
     * @param i
     * @return
     */
    [[nodiscard]] int getCellSlowDown(int i);

    int getMaxCells() const {
        return m_mapGeometry->getMaxCells();
    }

    void createCell(int cell, int terrainType, int tile);

    void clearAllCells();

    /**
     * Finds the nearest spice Bloom near cell. If param <b>iCell</b> &lt; 0 then use middle of map.
     * If no close cell is found
     * a fall back of 'select any spice bloom randomly' is performed.
     * @param iCell
     * @return > -1 if found or < 0 upon failure
     */
    [[nodiscard]] int findNearestSpiceBloom(int iCell);

    /**
     * Returns true if a structure may be placed at this cell. This evaluates if terrain type allows placement AND
     * if any other structure occupies this cell. It does *not* check if a unit is at this cell. If invalid cell
     * is given this also returns false.
     *
     * @param cll
     * @return
     */
    [[nodiscard]] bool isValidTerrainForStructureAtCell(int cell);

    [[nodiscard]] int getRandomCellFromWithRandomDistanceValidForUnitType(int cell, int minRange, int maxRange, unitTypeID unitType);

    [[nodiscard]] bool isStructureVisible(cAbstractStructure *pStructure, int iPlayer);

    [[nodiscard]] bool isStructureVisible(cAbstractStructure *pStructure, cPlayer *thePlayer);

    [[nodiscard]] int findNearByValidDropLocation(int cell, int range, unitTypeID unitTypeToDrop);
    [[nodiscard]] int findNearByValidDropLocation(int cell, int minRange, int maxRange, unitTypeID unitTypeToDrop);

    [[nodiscard]] int findRandomCellToMoveToForSandworm();
    [[nodiscard]] bool isCellPassableForWorm(int cell);

    [[nodiscard]] bool isValidTerrainForConcreteAtCell(int cell);

    void detonateSpiceBloom(int cell);

    void setAutoDetonateSpiceBlooms(bool value) {
        m_bAutoDetonateSpiceBlooms = value;
    }

    void setAutoSpawnSpiceBlooms(bool value) {
        m_bAutoSpawnSpiceBlooms = value;
    }

    void setDesiredAmountOfWorms(int value);

    void setReinforcements(cReinforcements* reinforcements);

    [[nodiscard]] MapGeometry *getGeometry() const;

    [[nodiscard]] cPathFinder *getPathFinder() const {
        return m_pathFinder.get();
    }

    void setTerrainInfo(s_TerrainInfo* terrainInfo);
private:
    void setVisible(int iCell, int iPlayer, bool flag);

    void updateFogOfWar();
    void updateFogMemory();
    std::optional<s_RememberedStructure> describeStructureOnCell(int iCell);
    std::optional<s_RememberedUnit> describeUnitOnCell(int iCell);
    void markSeen(int cell, int size, int playerId);

    std::vector<tCell> m_cell;
    std::vector<bool> m_wasSeen;  // human iSeen before the latest fog update (reused buffer)
    FogMemory m_fogMemory;  // what the human player last saw of fogged cells
    GameContext *m_ctx = nullptr;
    cGameSettings *m_settings = nullptr;
    cInfoContext *m_infos = nullptr;
    cGameObjectContext *m_objects = nullptr;
    cScreenShake *m_screenShake = nullptr;
    cEventEmitter *m_eventEmitter = nullptr;
    cMapCamera *m_mapCamera = nullptr;
    cRectangle *m_mapViewport = nullptr;
    cLog *m_log = nullptr;
    cTextDrawer *m_textDrawer = nullptr;
    SDLDrawer *m_sdlDrawer = nullptr;
    Graphics *m_gfxdata = nullptr;

    std::unique_ptr<MapGeometry> m_mapGeometry;
    std::unique_ptr<cPathFinder> m_pathFinder;

    // Spice Blooms related
    bool m_bAutoSpawnSpiceBlooms;
    bool m_bAutoDetonateSpiceBlooms;
    int m_iTIMER_blooms;
    std::map<int, int> m_mBloomTimers;

    cReinforcements* m_reinforcements = nullptr;
    s_TerrainInfo* m_terrainInfo = nullptr;
    // Sandworms related
    int m_iDesiredAmountOfWorms;
    int m_iTIMER_respawnSandworms;

    // Scrolling around map, timer based
    int m_TIMER_scroll;
    int m_iScrollSpeed;

    void drawUnitDebug(cUnit *pUnit) const;

    // thinking related
    void thinkAutoDetonateSpiceBlooms();
    void thinkAboutSpawningNewSpiceBlooms();
    void thinkAboutRespawningWorms();

    // event related
    void onEntityDestroyed(const s_GameEvent &event);
    void onEntityCreated(const s_GameEvent &event);

    void setSandwormRespawnTimer();
    void evaluateIfWeShouldSetTimerToRespawnWorm();
};
