/**
 * @file cAbstractStructure.cpp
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

#include "cAbstractStructure.h"
#include "gameobjects/structures/StructureID.hpp"
#include "gameobjects/map/TerrainTypes.hpp"

#include "utils/Log.h"
#include "game/cGameSettings.h"
#include "game/cEventEmitter.h"
#include "game/cScreenShake.h"
#include "include/sGameServices.h"
#include "context/GameContext.hpp"
#include "context/cGameObjectContext.h"
#include "context/cInfoContext.h"
#include "gameobjects/map/cMapCamera.h"
#include "drawers/SDLDrawer.hpp"
#include "gameobjects/particles/cParticle.h"
#include "gameobjects/particles/cParticles.h"
#include "gameobjects/structures/cStructures.h"
#include "gameobjects/units/cUnits.h"
#include "gameobjects/map/cMapEditor.h"
#include "gameobjects/map/MapGeometry.hpp"
#include "gameobjects/map/ExitCell.hpp"
#include "gameobjects/players/cPlayer.h"
#include "gameobjects/players/cPlayers.h"
#include "utils/cSoundPlayer.h"
#include "include/Texture.hpp"
#include "utils/RNG.hpp"
#include <SDL3/SDL.h>
#include <format>

#include "data/SoundPools.h"
#include "gameobjects/cFlag.h"
#include "gameobjects/units/UnitTypeID.hpp"

// "default" Constructor
cAbstractStructure::cAbstractStructure() //:
    // flags(std::vector<cFlag *>())
{
    frames = 1;
    iHitPoints=-1;      // default = no hitpoints
    iCell=-1;
    m_smokeParticlesCreated = 0;

    armor = 1;

    fConcrete=0.0f;

    iPlayer=-1;

    iFrame=-1;

    posX = -1;
    posY = -1;

    bRepair=false;
    bAnimate=false;

    iRallyPoint=-1;

    iBuildFase=-1;

    iUnitIDWithinStructure = -1;
    iUnitIDHeadingForStructure = -1;
    iUnitIDEnteringStructure = -1;

    shouldAnimateWhenUnitHeadsTowardsStructure = false;

    iWidth=-1;
    iHeight=-1;

    // TIMERS
    TIMER_repair=-1;
    TIMER_flag=-1;
    TIMER_reduceSmoke=-1;

    TIMER_decay=0;   // damaging stuff
    TIMER_prebuild=0;

    id = -1; // invalid ID at first, it is set in the structureFactory

    dead = false;

    Logger::debug(COMP_STRUCTURES, "cAbstractStructure", "(cAbstractStructure)(ID {}) Constructor", this->id);
}

cAbstractStructure::~cAbstractStructure()
{
    // destructor
    Logger::debug(COMP_STRUCTURES, "cAbstractStructure", "(cAbstractStructure)(ID {}) Destructor", this->id);
    iHitPoints = -1;
    iCell = -1;
    posX = -1;
    posY = -1;
}

void cAbstractStructure::serviceInit(sGameServices *services)
{
    m_objects = services->objects;
    m_info = services->info;
    m_mapCamera = services->mapCamera;
    m_settings = services->settings;
    m_eventEmitter = services->eventEmitter;
    m_screenShake = services->screenShake;
    m_audioContext = services->ctx->getAudioContext();
    m_renderer = services->ctx->getSDLDrawer();
}

int cAbstractStructure::pos_x()
{
    return posX;
}

int cAbstractStructure::pos_y()
{
    return posY;
}

// X drawing position
int cAbstractStructure::iDrawX()
{
    return m_mapCamera->getWindowXPosition(pos_x());
}

// Y drawing position
int cAbstractStructure::iDrawY()
{
    return m_mapCamera->getWindowYPosition(pos_y());
}

Texture *cAbstractStructure::getBitmap()
{
    return this->getPlayer()->getStructureBitmap(getType());
}

Texture *cAbstractStructure::getShadowBitmap()
{
    s_StructureInfo structureType = getStructureInfo();
    return structureType.shadow;
}

cPlayer *cAbstractStructure::getPlayer()
{
    d2tm_assert(iPlayer >= HUMAN);
    d2tm_assert(iPlayer < MAX_PLAYERS);
    return m_objects->getPlayer(iPlayer);
}

int cAbstractStructure::getMaxHP()
{
    structureID type = getType();
    return m_info->getStructureInfo(type).hp;
}

int cAbstractStructure::getCaptureHP()
{
    structureID type = getType();
    // TODO: Capture hp threshold (property in structure)
    return (static_cast<float>(m_info->getStructureInfo(type).hp)) * 0.30f;
}

int cAbstractStructure::getSight()
{
    structureID type = getType();
    return m_info->getStructureInfo(type).sight;
}

int cAbstractStructure::getRange()
{
    structureID type = getType();
    return m_info->getStructureInfo(type).range;
}


// this structure dies
void cAbstractStructure::die(int originId, eBuildType originType, int killingDamage)
{
    // selected structure
    // TODO: remove this, based on events
    cPlayer *pPlayer = getPlayer();
    if (pPlayer->selected_structure == id) {
        pPlayer->selected_structure = -1;
    }

    // remove from array (stays alive until the pool destroys detached structures)
    m_objects->getStructures().detach(id);

    // Destroy structure, take stuff in effect for the player
    pPlayer->decreaseStructureAmount(getType()); // remove from player building indexes

    // UnitID > -1, means a unit is inside: it is ejected (never left hidden, else its player can not be defeated)
    if (iUnitIDWithinStructure > -1) {
        cUnit *pUnit = m_objects->getUnit(iUnitIDWithinStructure);
        if (!pUnit->isMarkedForRemoval()) {
            ejectUnitWithin();
        }
        else {
            Logger::debug(COMP_STRUCTURES, "cAbstractStructure::die",
                "Unit [{}] inside structure [{}] already marked for removal, not ejecting it.", iUnitIDWithinStructure, id);
        }
    }

    if (iUnitIDEnteringStructure > -1) {
        m_objects->getUnit(iUnitIDEnteringStructure)->die(true, false);
    }

    if (iUnitIDHeadingForStructure > -1) {
        // the unit no longer has a structure to enter
        m_objects->getUnit(iUnitIDHeadingForStructure)->forgetStructureToEnter();
        iUnitIDHeadingForStructure = -1;
    }

    int iCll=iCell;
    int iCX= m_objects->getMapGeometry()->getCellX(iCll);
    int iCY= m_objects->getMapGeometry()->getCellY(iCll);

    // create destroy particles
    for (int w = 0; w < iWidth; w++) {
        for (int h = 0; h < iHeight; h++) {
            iCll = m_objects->getMapGeometry()->makeCell(iCX + w, iCY + h);

            m_objects->getMap()->cellChangeType(iCll, TERRAIN_ROCK);
            cMapEditor(m_objects->getMap()).smoothAroundCell(iCll);

            int half = 16;
            int posX = m_objects->getMapGeometry()->getAbsoluteXPositionFromCell(iCll);
            int posY = m_objects->getMapGeometry()->getAbsoluteYPositionFromCell(iCll);

            cParticle::create(posX + half, posY + half, D2TM_PARTICLE_OBJECT_BOOM01, -1, -1, m_objects, m_info);

            for (int i=0; i < 3; i++) {
                m_objects->getMap()->smudge_increase(SmudgeType::S_ROCK, iCll);

                // create particle
                int iType = D2TM_PARTICLE_EXPLOSION_STRUCTURE01 + RNG::rnd(2);
                cParticle::create(posX + half, posY + half, iType, -1, -1, m_objects, m_info);

                // create smoke
                if (RNG::rnd(100) < 15) {
                    int randomX = -8 + RNG::rnd(16);
                    int randomY = -8 + RNG::rnd(16);

                    cParticle::create(posX + half + randomX, posY + half + randomY, D2TM_PARTICLE_SMOKE_WITH_SHADOW, -1, -1, m_objects, m_info);
                }

                // create fire
                if (RNG::rnd(100) < 15) {
                    int randomX = -8 + RNG::rnd(16);
                    int randomY = -8 + RNG::rnd(16);

                    cParticle::create(posX + half + randomX, posY + half + randomY, D2TM_PARTICLE_EXPLOSION_FIRE, -1,
                                      -1, m_objects, m_info);
                }

            }
        }
    }

    // play sound
    playSoundWithDistance(m_audioContext, m_mapCamera, m_objects, soundpools::structureCrumble.pick(), distanceBetweenCellAndCenterOfScreen(iCell, m_objects, m_mapCamera));

    // remove from the playground
    m_objects->getMap()->remove_id(id, MAPID_STRUCTURES);

    spawnCrew();

    // screen shaking
    m_screenShake->shake((iWidth * iHeight) * 20);

    // eligible for cleanup
    dead = true;

    const s_GameEvent event {
        .eventType = eGameEventType::GAME_EVENT_DESTROYED,
        .data = CommonEvent {
            .entityType = eBuildType::STRUCTURE,
            .entityID = getStructureId(),
            .player = pPlayer,
            .entitySpecificType = std::to_underlying(getType()),
            .atCell = iCell,
            .originId = originId,
            .originType = originType,
            .damage = killingDamage
        }
    };
    m_eventEmitter->emit(event);
}


void cAbstractStructure::think_prebuild()
{
    // not yet done prebuilding
    // Buildfase 1, 3, 5, 7, 9 are all 'prebuilds'
    TIMER_prebuild--;

    if (TIMER_prebuild < 0) {
        iBuildFase++;
        int structureSize = getWidthInPixels() * getHeightInPixels();
        TIMER_prebuild = ((std::min(structureSize/16, 250)) / iBuildFase);
    }
}

std::vector<int> cAbstractStructure::getCellsAroundStructure()
{
    int iStartX = m_objects->getMapGeometry()->getCellX(iCell);
    int iStartY = m_objects->getMapGeometry()->getCellY(iCell);

    int iEndX = (iStartX + iWidth) + 1;
    int iEndY = (iStartY + iHeight) + 1;

    iStartX--;
    iStartY--;

    std::vector<int> cells = std::vector<int>();

    for (int x = iStartX; x < iEndX; x++) {
        for (int y = iStartY; y < iEndY; y++) {
            int cell = m_objects->getMapGeometry()->getCellWithMapBorders(x, y);
            if (cell > -1) {
                cells.push_back(cell);
            }
        }
    }

    return cells;
}

/**
 * Returns a list of all cells that this structure occupies. Ie a windtrap of 2x2 returns a list of 4 cells.
 * @return
 */
std::vector<int> cAbstractStructure::getCellsOfStructure()
{
    int iStartX = m_objects->getMapGeometry()->getCellX(iCell);
    int iStartY = m_objects->getMapGeometry()->getCellY(iCell);

    int iEndX = (iStartX + iWidth);
    int iEndY = (iStartY + iHeight);

    std::vector<int> cells = std::vector<int>();

    for (int x = iStartX; x < iEndX; x++) {
        for (int y = iStartY; y < iEndY; y++) {
            int cell = m_objects->getMapGeometry()->getCellWithMapBorders(x, y);
            if (cell > -1) {
                cells.push_back(cell);
            }
        }
    }

    return cells;
}

/**
 * Searches around the border of a structure for a cell where a unit of this type can be put. Of those cells it
 * returns the one facing the rally point of a human player, otherwise the one facing the map centre.
 * If there is no such cell, it returns -1
 * @return
 */
int cAbstractStructure::getNonOccupiedCellAroundStructure(unitTypeID unitType)
{
    cMap *map = m_objects->getMap();
    const bool airborn = m_info->getUnitInfo(unitType).airborn;

    std::vector<int> freeCells;
    for (int cell : getCellsAroundStructure()) {
        // a flying unit only needs free air, any other unit needs ground it can stand on
        const bool isFree = airborn ? !map->occupiedInDimension(cell, MAPID_AIR) : map->canDeployUnitTypeAtCell(cell, unitType);
        if (isFree) {
            freeCells.push_back(cell);
        }
    }

    const MapGeometry &geometry = *m_objects->getMapGeometry();
    int targetCell = geometry.makeCell(geometry.getWidth() / 2, geometry.getHeight() / 2);
    if (getPlayer()->isHuman() && getRallyPoint() > -1) {
        targetCell = getRallyPoint();
    }
    return ExitCell::choose(geometry, freeCells, targetCell);
}

void cAbstractStructure::think_guard()
{
// filled in by derived class
}

// This method thinks about basic animation
void cAbstractStructure::think_animation()
{
    // show (common) prebuild animation
    if (iBuildFase < 10) {
        think_prebuild();
    }
}

void cAbstractStructure::setRepairing(bool value)
{
    bRepair = value;
}

void cAbstractStructure::think_flag()
{
    think_flag_new();

    if (isAnimating()) return; // do no flag animation when animating

    // old flag behavior
    TIMER_flag++;

    if (TIMER_flag > 70) {
        iFrame++;

        // switch between 0 and 1.
        if (iFrame > frames) {
            iFrame=0;
        }

        TIMER_flag=0;
    }
}

void cAbstractStructure::think_flag_new()
{
    // iterate over all flags and think
    for (const auto& flag : flags) {
        flag->thinkFast();
    }
}

void cAbstractStructure::think_decay()
{
    TIMER_decay--;
    if (TIMER_decay > 0) {
        return; // wait until timer is passed
    }

    TIMER_decay = RNG::rnd(500) + 500;

    // chance based (so it does not decay all the time)
    if (RNG::rnd(100) < getPercentageNotPaved()) {
        if (iHitPoints > (getStructureInfo().hp / 2)) {
            decay(1);
        }
    }
}

void cAbstractStructure::setWidth(int width)
{
    d2tm_assert(width > 0);
    d2tm_assert(width < 4);
    iWidth = width;
}

void cAbstractStructure::setHeight(int height)
{
    d2tm_assert(height > 0);
    d2tm_assert(height < 4);
    iHeight = height;
}

void cAbstractStructure::setRallyPoint(int cell)
{
    d2tm_assert(cell > -2); // -1 is allowed (means disable);
    d2tm_assert(cell < m_objects->getMap()->getMaxCells());
    iRallyPoint = cell;
}

void cAbstractStructure::setAnimating(bool value)
{
    bAnimate = value;
    startAnimating();
}

void cAbstractStructure::setFrame(int frame)
{
    iFrame = frame;
}

/**
	Damage structure by amount of hp. The amount passed to this method
	must be > 0. When it is < 0, it will be wrapped to > 0 anyway and
	an error is written in the log.

	Decay will never get structure below 1 HP (so won't let the building be destroyed).
**/
void cAbstractStructure::decay(int hp)
{
    int damage = hp;
    if (damage < 0) {
        Logger::warn(COMP_STRUCTURES, "cAbstractStructure::decay", "got negative parameter, wrapped");
        damage *= -1; // - * - = +
    }

    iHitPoints -= damage; // do damage
    if (iHitPoints < 1) iHitPoints = 1;

    const s_GameEvent event {
        .eventType = eGameEventType::GAME_EVENT_DECAY,
        .data = CommonEvent {
            .entityType = eBuildType::STRUCTURE,
            .entityID = getStructureId(),
            .player = getPlayer(),
            .entitySpecificType = std::to_underlying(getType())
        }
    };
    m_eventEmitter->emit(event);
}


/**
	Damage structure by amount of hp. The amount passed to this method
	must be > 0. When it is < 0, it will be wrapped to > 0 anyway and
	an error is written in the log.

	When the hitpoints drop below 1, the structure will die / cause destroyed animation and set 'dead' flag
    so that the structure can be cleaned up from memory.

    @param originId = ID of unit who damaged me. It can be < 0 meaning unknown unit (or not applicable)
**/
void cAbstractStructure::damage(int hp, int originId, eBuildType originType)
{
    int damage = hp;
    if (damage < 0) {
        Logger::warn(COMP_STRUCTURES, "cAbstractStructure::damage", "got negative parameter, wrapped");
        damage *= -1; // - * - = +
    }

    iHitPoints -= damage; // do damage
    Logger::info(COMP_STRUCTURES, "cAbstractStructure::damage", "Structure [{}] received [{}] damage from originId [{}], HP is now [{}]", id, damage, originId, iHitPoints);

    if (iHitPoints < 1) {
        die(originId, originType, damage);
    }
    else {
        int iChance = getSmokeChance();

        // Structure on fire?
        if (RNG::rnd(100) < iChance) {
            long x = getRandomPosX();
            long y = getRandomPosY();
            int particleIndex = cParticle::create(x, y, D2TM_PARTICLE_SMOKE_WITH_SHADOW, -1, -1, m_objects, m_info);
            if (particleIndex > -1) {
                TIMER_reduceSmoke = m_objects->getParticles()[particleIndex].getTimerDeadInTicks();
                m_smokeParticlesCreated++;
            }
        }

        const s_GameEvent event {
            .eventType = eGameEventType::GAME_EVENT_DAMAGED,
            .data = DamagedEvent {
                .entityType = eBuildType::STRUCTURE,
                .entityID = getStructureId(),
                .player = getPlayer(),
                .entitySpecificType = std::to_underlying(getType()),
                .originId = originId,
                .originType = originType,
                .damage = damage
            }
        };
        m_eventEmitter->emit(event);
    }
}

/**
 * Set HP of structure, caps it at its maximum.
 */
void cAbstractStructure::setHitPoints(int hp)
{
    iHitPoints = hp;
    int maxHp = m_info->getStructureInfo(getType()).hp;

    if (iHitPoints > maxHp) {
        Logger::warn(COMP_STRUCTURES, "cAbstractStructure::setHitpoints", "setHitpoints({}) while max is {}; capped at max.", hp, maxHp);

        // will fail (uncomment to let it be capped)
        d2tm_assert(iHitPoints <= maxHp); // may never be more than the maximum of that structure

        iHitPoints = maxHp;
    }

}

void cAbstractStructure::setCell(int cell)
{
    iCell = cell;
    posX = m_objects->getMapGeometry()->getAbsoluteXPositionFromCell(iCell);
    posY = m_objects->getMapGeometry()->getAbsoluteYPositionFromCell(iCell);
}

void cAbstractStructure::setOwner(int player)
{
    iPlayer = player;
}

/**
	Think actions like any other structure would have.
**/
void cAbstractStructure::thinkFast()
{
    think_decay();
    think_repair();

    if (TIMER_reduceSmoke > 0) {
        TIMER_reduceSmoke--;
        if (TIMER_reduceSmoke == 0) {
            m_smokeParticlesCreated--;
            if (m_smokeParticlesCreated > 0) {
                TIMER_reduceSmoke = 500;
            }
        }
    }

    if (getStructureInfo().flags.empty()) {
        think_flag();
    }
    else {
        think_flag_new();
    }
}

void cAbstractStructure::think_repair()
{
    // REPAIRING (from think_fast, so called every 5 ms).
    if (bRepair) {
        cPlayer *player = m_objects->getPlayer(iPlayer);
        float costToRepair = 1.0f;
        s_StructureInfo &structureInfo = m_info->getStructureInfo(getType());
        if (player->hasEnoughCreditsFor(costToRepair)) {
            TIMER_repair++;

            int repairDelay = fastThinkMsToTicks(150);
            if (TIMER_repair > repairDelay) {
                TIMER_repair = 0;
                iHitPoints += structureInfo.fixhp;
                player->substractCredits(costToRepair);
            }

            // done repairing
            if (iHitPoints >= getMaxHP()) {
                iHitPoints = getMaxHP();
                bRepair=false;
            }
        }
        d2tm_assert(iHitPoints <= structureInfo.hp);
    }
}

s_StructureInfo cAbstractStructure::getStructureInfo() const
{
    return m_info->getStructureInfo(getType());
}

int cAbstractStructure::getPercentageNotPaved()
{
    return fConcrete * 100;
}

bool cAbstractStructure::isPrimary()
{
    return getPlayer()->getPrimaryStructureForStructureType(getType()) == id;
}

int cAbstractStructure::getPowerUsage()
{
    return getStructureInfo().power_drain;
}

bool cAbstractStructure::isValid()
{
    if (iPlayer < 0)
        return false;

    if (dead) // flagged for deletion, so no longer 'valid'
        return false;

    if (!m_objects->getMapGeometry()->isValidCell(iCell))
        return false;

    return true;
}

float cAbstractStructure::getHealthNormalized() const
{
    const s_StructureInfo &structureType = getStructureInfo();
    float flMAX  = structureType.hp;
    return (iHitPoints / flMAX);
}

int cAbstractStructure::getWidthInPixels()
{
    return getStructureInfo().bmp_width;
}

int cAbstractStructure::getHeightInPixels()
{
    return getStructureInfo().bmp_height;
}

bool cAbstractStructure::isDamaged()
{
    return getHitPoints() < getMaxHP();
}

/**
 * Probability between 0-100 when to create smoke particles.
 * Based on health of structure.
 * @return
 */
int cAbstractStructure::getSmokeChance()
{
    if (getHitPoints() < (getMaxHP() / 2)) {
        if (m_smokeParticlesCreated > 2) {
            return 1;
        }
        if (m_smokeParticlesCreated > 1) {
            return 3;
        }
        return 5;
    }

    return 1;
}

bool cAbstractStructure::belongsTo(int playerId) const
{
    return iPlayer == playerId;
}

bool cAbstractStructure::belongsTo(const cPlayer *other) const
{
    if (other == nullptr) return false;
    return belongsTo(other->getId());
}

/**
 * Makes sure this structure switches owner, and takes care of the player internal bookkeeping.
 * @param pPlayer
 */
void cAbstractStructure::getsCapturedBy(cPlayer *pPlayer)
{
    getPlayer()->decreaseStructureAmount(getType());
    iPlayer = pPlayer->getId();
    pPlayer->increaseStructureAmount(getType());
}

int cAbstractStructure::getRandomPosX()
{
    return pos_x() + RNG::rnd(getWidthInPixels()); // posX = most left, so just increase
}

int cAbstractStructure::getRandomPosY()
{
    return pos_y() + RNG::rnd(getHeightInPixels()); // posY = top coordinate, so just increase
}

void cAbstractStructure::startRepairing()
{
    bRepair = true;
}

void cAbstractStructure::setUnitIdWithin(int unitId)
{
    if (unitId > -1) {
        if (unitId != iUnitIDWithinStructure) {
            d2tm_assert(iUnitIDWithinStructure < 0 &&
                   "cAbstractStructure::setUnitIdWithin - Cannot set iUnitIDWithinStructure, because it has been set already!");
        }
    }
    this->iUnitIDWithinStructure = unitId;
}

void cAbstractStructure::setUnitIdHeadingTowards(int unitId)
{
    if (unitId > -1) {
        if (unitId != iUnitIDHeadingForStructure) {
            d2tm_assert(iUnitIDHeadingForStructure < 0 &&
                   "cAbstractStructure::setUnitIdHeadingTowards - Cannot set iUnitIDHeadingForStructure, because it has been set already!");
        }
    }
    this->iUnitIDHeadingForStructure = unitId;
}

void cAbstractStructure::setUnitIdEntering(int unitId)
{
    if (unitId > -1) {
        if (unitId != iUnitIDEnteringStructure) {
            d2tm_assert(iUnitIDEnteringStructure < 0 &&
                   "cAbstractStructure::setUnitIdHeadingTowards - Cannot set iUnitIDEnteringStructure, because it has been set already!");
        }
    }
    this->iUnitIDEnteringStructure = unitId;
}

void cAbstractStructure::enterStructure(int unitId)
{
    setUnitIdHeadingTowards(-1);
    setUnitIdWithin(unitId);
    setUnitIdEntering(-1);
    setAnimating(false);
    setFrame(0);

    cUnit *pUnit = m_objects->getUnit(unitId);

    pUnit->hideUnit(eUnitPresence::IN_STRUCTURE);
    pUnit->setCell(getCell());
    pUnit->updateCellXAndY();

    m_objects->getMap()->remove_id(unitId, MAPID_UNITS);
}

void cAbstractStructure::unitLeavesStructure()
{
    cUnit *unitToLeave = m_objects->getUnit(iUnitIDWithinStructure);
    int iNewCell = getNonOccupiedCellAroundStructure(unitToLeave->iType);

    if (iNewCell > -1) {
        unitToLeave->setCell(iNewCell);
    }
    else {
        Logger::warn(COMP_STRUCTURES, "cAbstractStructure", "Could not find space for this unit");
        // TODO: Pick up by carry-all!?
    }

    // done & restore unit
    if (HarvestCapability *harvest = unitToLeave->harvest()) {
        harvest->empty();
    }
    unitToLeave->forgetStructureToEnter(); // entered, done

    if (getType() == structureID::REPAIR) {
        unitToLeave->removeDamageSmoke(); // repaired, no longer needed
    }
    unitToLeave->unhideUnit();

    unitToLeave->setGoalCell(unitToLeave->getCell());
    unitToLeave->movement.iPathIndex = -1;

    unitToLeave->stopWaiting();
    unitToLeave->thinkwaitTimer.zero();

    if (getRallyPoint() > -1) {
        unitToLeave->move_to(getRallyPoint(), -1);
    }

    unitToLeave->logIfInvalidWhenWrittenToCell("leave structure", unitToLeave->getCell());
    m_objects->getMap()->cellSetIdForLayer(unitToLeave->getCell(), MAPID_UNITS, iUnitIDWithinStructure);

    setUnitIdWithin(-1);
    setUnitIdHeadingTowards(-1);
}

// The structure is destroyed: the unit inside survives next to it, as it is. Without room it is lost with the structure.
void cAbstractStructure::ejectUnitWithin()
{
    const int unitId = iUnitIDWithinStructure;
    cUnit *unit = m_objects->getUnit(unitId);
    const int cell = getNonOccupiedCellAroundStructure(unit->iType);

    setUnitIdWithin(-1);

    if (cell < 0) {
        Logger::warn(COMP_STRUCTURES, "cAbstractStructure::ejectUnitWithin", "No room to eject unit [{}], it is lost.", unitId);
        unit->init(unitId); // die here... softly
        return;
    }

    unit->setCell(cell);
    unit->forgetStructureToEnter();
    unit->unhideUnit();

    unit->setGoalCell(cell);
    unit->movement.iPathIndex = -1;
    unit->stopWaiting();
    unit->thinkwaitTimer.zero();

    unit->logIfInvalidWhenWrittenToCell("eject from destroyed structure", cell);
    m_objects->getMap()->cellSetIdForLayer(cell, MAPID_UNITS, unitId);
}

static constexpr int CREW_ESCAPE_CHANCE_PERCENTAGE = 25; // per cell of a destroyed structure

// The structure is destroyed: on each of its cells the crew can escape, as an infantry unit of the owner
void cAbstractStructure::spawnCrew()
{
    if (getType() == structureID::WALL || getType() == structureID::SLAB1 || getType() == structureID::SLAB4) return; // nobody works there

    const auto *mapGeometry = m_objects->getMapGeometry();
    const int cellX = mapGeometry->getCellX(iCell);
    const int cellY = mapGeometry->getCellY(iCell);
    for (int w = 0; w < iWidth; w++) {
        for (int h = 0; h < iHeight; h++) {
            if (RNG::rnd(100) >= CREW_ESCAPE_CHANCE_PERCENTAGE) continue;
            cUnits::unitCreate(m_objects, m_info, m_eventEmitter, mapGeometry->makeCell(cellX + w, cellY + h), unitTypeID::SOLDIER, iPlayer, false);
        }
    }
}

void cAbstractStructure::startEnteringStructure(int unitId)
{
    setUnitIdWithin(-1);
    setUnitIdEntering(unitId);
    setUnitIdHeadingTowards(-1);
}

void cAbstractStructure::unitHeadsTowardsStructure(int unitId)
{
    setUnitIdHeadingTowards(unitId);
    setAnimating(shouldAnimateWhenUnitHeadsTowardsStructure);
}

int cAbstractStructure::getRandomStructureCell()
{
    const auto *mapGeometry = m_objects->getMapGeometry();
    return getCell() + RNG::rnd(getWidth()) + (RNG::rnd(getHeight()) * mapGeometry->getWidth());
}

/**
 * Returns true when a different unit id is entering the structure or it has been occupied
 * @param unitId
 * @return
 */
bool cAbstractStructure::isInProcessOfBeingEnteredOrOccupiedByUnit(int unitId)
{
    return hasUnitWithin() || (hasUnitEntering() && getUnitIdEntering() != unitId);
}

void cAbstractStructure::unitStopsHeadingTowardsStructure()
{
    setUnitIdHeadingTowards(-1);
    setAnimating(false);
}

void cAbstractStructure::unitStopsEnteringStructure()
{
    setUnitIdEntering(-1);
    setAnimating(false);
}

/**
 * Call this when a unit will stop going for this structure, for whatever reason. It could either be dead or it
 * simply stops moving to this structure. In any case, call this function set the structure state if this structure
 * would have expected this unitID
 * @param unitID
 */
void cAbstractStructure::unitIsNoLongerInteractingWithStructure(int unitID)
{
    if (unitID < 0) return; // we don't care about invalid ID's

    if (iUnitIDWithinStructure == unitID) {
        // this is weird, but set it to -1
        iUnitIDWithinStructure = -1;
    }
    if (iUnitIDHeadingForStructure == unitID) {
        // update structure state that this unit is no longer heading towards this building
        unitStopsHeadingTowardsStructure();
    }
    if (iUnitIDEnteringStructure == unitID) {
        // update structure state that this unit is no longer entering this building
        unitStopsEnteringStructure();
    }
}

void cAbstractStructure::drawFlags()
{
    for (const auto& flag : flags) {
        flag->draw();
    }
}

void cAbstractStructure::addFlag(std::unique_ptr<cFlag> flag)
{
    flags.push_back(std::move(flag));
}

void cAbstractStructure::drawWithShadow()
{
    int pixelWidth = getWidthInPixels();
    int pixelHeight = getHeightInPixels();

    // structures are animated within the same source bitmap. The Y coordinates determine
    // what frame is being drawn. So multiply the height of the structure size times frame
    int iSourceY = pixelHeight * iFrame;

    int drawX = iDrawX();
    int drawY = iDrawY();

    int scaledWidth = m_mapCamera->factorZoomLevel(pixelWidth);
    int scaledHeight = m_mapCamera->factorZoomLevel(pixelHeight);

    Texture *bitmapToDraw = getBitmap();

    cRectangle src =  {0, iSourceY, pixelWidth, pixelHeight};
    cRectangle dest =  {drawX, drawY, scaledWidth, scaledHeight};
    Texture *shadow = getShadowBitmap();
    if (shadow) {
        m_renderer->renderStrechSprite(shadow, src, dest, ShadowTrans);
    }
    m_renderer->renderStrechSprite(bitmapToDraw, src, dest);
}

/**
 * Returns true, if this unit can create units, or have them enter/leave.
 * @return
 */
bool cAbstractStructure::canSpawnUnits() const
{
    // TODO: make this virtual and implement at the structure classes themselves
    return getType() == structureID::REFINERY ||
           getType() == structureID::HEAVYFACTORY ||
           getType() == structureID::LIGHTFACTORY ||
           getType() == structureID::WOR ||
           getType() == structureID::BARRACKS ||
           /*getType() == PALACE ||*/
           getType() == structureID::STARPORT ||
           getType() == structureID::HIGHTECH ||
           getType() == structureID::REPAIR;
}

/**
 * Returns true, if a rally point can be set for this structure: only for structures that produce units
 * (#1051). Repair facilities too: repaired units leave to the rally point. Rally points elsewhere (e.g. the hi-tech factory) let units be sent anywhere for free.
 * @return
 */
bool cAbstractStructure::canHaveRallyPoint() const
{
    return getType() == structureID::REFINERY ||
           getType() == structureID::BARRACKS ||
           getType() == structureID::WOR ||
           getType() == structureID::PALACE ||
           getType() == structureID::LIGHTFACTORY ||
           getType() == structureID::HEAVYFACTORY ||
           getType() == structureID::STARPORT ||
           getType() == structureID::REPAIR;
}

eListType cAbstractStructure::getAssociatedListID() const
{
    // TODO: make this virtual and implement at the structure classes themselves
    switch (getType()) {
        case structureID::CONSTYARD:
            return eListType::LIST_CONSTYARD;
        case structureID::LIGHTFACTORY:
            return eListType::LIST_UNITS;
        case structureID::HEAVYFACTORY:
            return eListType::LIST_UNITS;
        case structureID::HIGHTECH:
            return eListType::LIST_UNITS;
        case structureID::PALACE:
            return eListType::LIST_PALACE;
        case structureID::BARRACKS:
            return eListType::LIST_FOOT_UNITS;
        case structureID::WOR:
            return eListType::LIST_FOOT_UNITS;
        case structureID::STARPORT:
            return eListType::LIST_STARPORT;
        default:
            return eListType::LIST_NONE;
    }
}

std::string cAbstractStructure::getDefaultStatusMessageBar() const
{
    s_StructureInfo info = getStructureInfo();
    int health = getHealthNormalized() * 100;
    return std::format("{} at {} percent health", info.name, health);
}
