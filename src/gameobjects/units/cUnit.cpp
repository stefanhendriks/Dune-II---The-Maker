/**
 * @file cUnit.cpp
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

#include "cUnit.h"
#include "gameobjects/players/HouseID.hpp"
#include "gameobjects/structures/StructureID.hpp"
#include "gameobjects/map/TerrainTypes.hpp"
// #include "cUnits.h"


#include "utils/Log.h"
#include "gameobjects/particles/cParticle.h"
#include "gameobjects/particles/cParticles.h"
#include "gameobjects/projectiles/bullet.h"
#include "gameobjects/structures/cStarPort.h"
#include "gameobjects/structures/cStructures.h"
#include "gameobjects/projectiles/cBullets.h"
#include "gameobjects/map/cMapCamera.h"
#include "gameobjects/map/cMapEditor.h"
#include "gameobjects/map/MapGeometry.hpp"
#include "gameobjects/map/BoxedInCells.hpp"
#include "gameobjects/players/cPlayer.h"
#include "gameobjects/players/cPlayers.h"
#include "gameobjects/units/cReinforcements.h"
#include "utils/cSoundPlayer.h"
#include "utils/RNG.hpp"
#include <format>
#include "gameobjects/units/cPathFinder.h"
#include "utils/d2tm_math.h"
#include "context/cInfoContext.h"
#include "context/cGameObjectContext.h"
#include "context/GameContext.hpp"
#include "context/AudioContext.hpp"
#include "include/sGameServices.h"
#include "game/cScreenShake.h"
#include "game/cEventEmitter.h"
#include "gameobjects/map/cMap.h"
#include <cmath>

#include "data/SoundPools.h"
#include "game/cGameSettings.h"
#include "gameobjects/players/cPlayerDifficultySettings.h"
#include <algorithm>
#include <optional>
#include "gameobjects/units/UnitTypeID.hpp"

namespace {
// ticks a unit pauses its thinking (and, for the waits, its moving) after a failed search or a carry-all was called
constexpr int THINK_PAUSE_NO_STRUCTURE_FOUND = 10;           // no refinery/repair facility found, look again later
constexpr int WAIT_FOR_PICKUP = 650;                         // carry-all was called to bring the unit to a structure
constexpr int WAIT_FOR_CARRYALL_TO_HARVEST_SPOT = 500;       // carry-all was called to bring a harvester to spice
}



// Class specific on top
// Globals on bottom

void cUnit::init(int i)
{
    Logger::debug(eLogComponent::COMP_UNITS, "Initialization", "Initializing unit {}", i);
    mission = -1;
    boundParticleId = -1;
    m_bSelected = false;
    rendering.bHovered  = false;

    unitsEaten = 0;

    isReinforcement = false; // set to true by REINFORCE when a carry-all is spawned to bring a 'real' reinforcement. So we can
    // emit the proper CREATED game event later. :/

    fExperience = 0;

    iID = i;

    iType = unitTypeID::SOLDIER; // type of unit

    iHitPoints = -1;     // hitpoints of unit
    m_presence = eUnitPresence::ON_MAP;

    iPlayer = -1;        // belongs to player

    bRemoveMe = false;

    iGroups.fill(false);

    // Movement
    movement.iNextCell = -1;      // where to move to (next cell)
    m_goalCell = -1;
    position.iCell = -1;          // cell of unit
    position.iCellX = -1;
    position.iCellY = -1;
    position.posX = -1;
    position.posY = -1;
    std::fill(std::begin(movement.iPath), std::end(movement.iPath), -1);    // path of unit
    std::fill(std::begin(movement.waypointCells), std::end(movement.waypointCells), -1); // remembered waypoints on path
    movement.iPathIndex = -1;     // where are we?
    movement.iPathFails = 0;

    lastDroppedOffCell = -1;

    m_carry.clear();
    // it should wait when moving, etc, etc


    m_driving = false;
    m_orders.clear();

    // selected
    m_bSelected = false;

    // Carry-All specific
    // iUnitIDWithinStructure = unit we CARRY (when TransferType == 1)

    iNewUnitType = unitTypeID::INVALID;    // new unit that will be brought, will be this type

    // harv

    // Drawing
    rendering.iBodyFacing = Facing::UP;    // Body of tanks facing
    rendering.iHeadFacing = Facing::UP;    // Head of tanks facing
    rendering.iBodyShouldFace = rendering.iBodyFacing;    // where should the unit body look at?
    rendering.iHeadShouldFace = rendering.iHeadFacing;    // where should th eunit look at?

    rendering.iFrame = 0;

    // TIMERS
    moveTimer.zero();
    stopWaiting();
    thinkwaitTimer.zero();    // wait with normal thinking..
    turnTimer.zero();       // turning around
    frameTimer.zero();
    guardTimer.zero();
    m_readyToHunt = false;
    boredTimer.zero();    // how long are we bored?
    attackTimer.zero();
    wormTrailTimer.zero();
    revealTimer.zero();
    m_fly.reset();
    m_harvest.reset();
}

void cUnit::serviceInit(sGameServices* services)
{
    d2tm_assert(services != nullptr);
    m_settings = services->settings;
    d2tm_assert(m_settings != nullptr);
    m_infos = services->info;
    d2tm_assert(m_infos != nullptr);
    m_objects = services->objects;
    d2tm_assert(m_objects != nullptr);
    m_audioContext = services->ctx->getAudioContext();
    d2tm_assert(m_audioContext != nullptr);
    m_mapCamera = services->mapCamera;
    d2tm_assert(m_mapCamera != nullptr);
    m_eventEmitter = services->eventEmitter;
    d2tm_assert(m_eventEmitter != nullptr);
    m_screenShake = services->screenShake;
    d2tm_assert(m_screenShake != nullptr);
    m_map = m_objects->getMap();
    d2tm_assert(m_map != nullptr);
    m_pathFinder = m_map->getPathFinder();
    d2tm_assert(m_pathFinder != nullptr);
}

void cUnit::recreateDimensions()
{
    // set up dimensions
    dimensions = cRectangle(draw_x(), draw_y(), getBmpWidth(), getBmpHeight());
}

void cUnit::setBoundParticleId(int particleId)
{
    this->boundParticleId = particleId;
    if (particleId > -1) {
        // the smoke starts at the unit, never at a stale position
        m_objects->getParticles()[particleId].setPos(pos_x_centered(), pos_y_centered());
    }
}

// Temporary: cUnit gets rewritten with a real action plan, the smoke is handled there then
void cUnit::setDamageSmokeHidden(bool hidden)
{
    if (boundParticleId < 0) return;
    cParticle &pParticle = m_objects->getParticles()[boundParticleId];
    if (pParticle.isValid()) {
        pParticle.setHidden(hidden);
    }
}

void cUnit::removeDamageSmoke()
{
    if (boundParticleId < 0) return;
    cParticle &pParticle = m_objects->getParticles()[boundParticleId];
    if (pParticle.isValid()) {
        pParticle.die();
    }
    boundParticleId = -1;
}

void cUnit::die(bool bBlowUp, bool bSquish, int originId, eBuildType originType, int killingDamage)
{
    // DO NOTE: We do *not* set the HP to -1 here for a reason. Being: that the isValid() function checks for
    // health and that will give us a unit ID that is the *same* as this unit ID. (see UNIT_NEW() implementation).
    // hence we don't want to fiddle with that (for now), but instead we set a "removeMe" flag.
    //
    // Usually the Hitpoints will be < 0; but the die() function could be called without a unit having < 0 HP for now
    // via debug (and other) possible means. Hence, we don't want to rely on this and introduced this flag.
    //
    // TODO: this should be revisited and fixed in a later version properly!
    bRemoveMe = true;

    // Guard against die() running on a unit that has already been destroyed and re-initialized
    // this tick. die() ends by calling init(iID), which resets iPlayer to -1. If a unit destroys
    // something and then dies within the same thinkFast pass, die() can be invoked a second time
    // on the now re-initialized unit; the GAME_EVENT_DESTROYED event below calls getPlayer() ->
    // cPlayers::getPlayer(-1), which asserts (see #1404). bRemoveMe is set above so that isValid()
    // skips its HP check and reliably returns false only for re-initialized slots.
    if (!isValid()) {
        return;
    }

    // any damage particle dies with the unit?
    if (boundParticleId > -1) {
        cParticle &pParticle = m_objects->getParticles()[boundParticleId];
        if (pParticle.isValid()) {
            pParticle.die();
        }
        boundParticleId = -1;
    }

    // Animation / Sound

    // Anyone who was attacking this unit is on actionGuard
    for (int i = 0; i < m_objects->getUnitsSize(); i++) {
        cUnit *pUnit = m_objects->getUnit(i);
        if (!pUnit->isValid()) continue; // skip invalid
        if (pUnit->attackUnitId() != iID) continue; // skip those who did not want to attack me

        pUnit->actionGuard();
    }

    if (structureToEnterId() > -1) {
        unitWillNoLongerBeInteractingWithStructure();
    }

    if (isAirbornUnit()) {
        if (unitToPickupOrDropId() > -1) {
            // we intended to pick up this unit, or carry it
            cUnit *pUnit = m_objects->getUnit(unitToPickupOrDropId());
            if (pUnit->isValid()) {
                pUnit->m_carry.stopAwaiting(iID); // no longer being picked up by this one
                if (m_carry.isCarrying() && pUnit->m_carry.isCarriedBy(iID)) {
                    // the unit we carry goes down with us (else it stays hidden and 'alive' forever, #1837)
                    pUnit->m_carry.clear();
                    pUnit->die(false, false, originId, originType, 0);
                }
            }
        }
    }
    else {
        tellCarryAllThatWouldPickMeUpToForgetAboutMe();
    }

    if (bBlowUp) {
        createExplosionParticle();
    }

    if (bSquish) {
        createSquishedParticle();
    }

    if (structureToEnterId() > -1) {
        cAbstractStructure *pStructure = m_objects->getStructure(structureToEnterId());
        if (pStructure && pStructure->isValid()) {
            // TODO: Use events, and let structure deal with this themselves!
        }
    }

    if (iPlayer < 0) {
        Logger::fatal(COMP_UNITS, "die()", "iPlayer became < 0 while it was >= 0 just a moment ago!");
    }

    // before re-initing, send out event, so in case we need to handle the event and fetch the data from that
    // entity then we can atleast pry it for data...
    const s_GameEvent event {
        .eventType = eGameEventType::GAME_EVENT_DESTROYED,
        .data = CommonEvent {
            .entityType = eBuildType::UNIT,
            .entityID = iID,
            .player = getPlayer(),
            .entitySpecificType = std::to_underlying(iType),
            .originId = originId,
            .originType = originType,
            .damage = killingDamage
        }
    };
    m_eventEmitter->emit(event);

    init(iID);    // re-init

    m_map->remove_id(iID, MAPID_UNITS);
    m_map->remove_id(iID, MAPID_AIR);
    m_map->remove_id(iID, MAPID_WORMS);
}

namespace {

// What happens when a unit of a type dies. A type can have more than one of these.
enum DeathEffect : unsigned {
    NO_EFFECT = 0,
    QUICK_BOOM = 1,            // light wheeled vehicles
    SIEGE_BOOM = 2,            // sometimes a special explosion
    TANK_BOOM = 4,             // the explosion of most vehicles and aircraft
    CIRCLE_OF_EXPLOSIONS = 8,  // explodes like a Devastator, damages everything around it
    SINGLE_BODY = 16,          // one dead body (and one squished body)
    GROUP_BODY = 32,           // three dead bodies (and a squished group)
};

unsigned deathEffectsOf(unitTypeID unitType)
{
    switch (unitType) {
        case unitTypeID::TRIKE:
        case unitTypeID::RAIDER:
        case unitTypeID::RAIDERQUAD:
        case unitTypeID::QUAD:
            return QUICK_BOOM;
        case unitTypeID::SIEGETANK:
            return SIEGE_BOOM | TANK_BOOM;
        case unitTypeID::DEVASTATOR:
            return SIEGE_BOOM | CIRCLE_OF_EXPLOSIONS;
        case unitTypeID::SABOTEUR:
            return CIRCLE_OF_EXPLOSIONS;
        case unitTypeID::TANK:
        case unitTypeID::SONICTANK:
        case unitTypeID::LAUNCHER:
        case unitTypeID::DEVIATOR:
        case unitTypeID::HARVESTER:
        case unitTypeID::ORNITHOPTER:
        case unitTypeID::CARRYALL:
        case unitTypeID::MCV:
        case unitTypeID::FRIGATE:
            return TANK_BOOM;
        case unitTypeID::TROOPER:
        case unitTypeID::SOLDIER:
        case unitTypeID::FREMENTROOPER:
        case unitTypeID::FREMEN_SOLDIER:
        case unitTypeID::SARDAUKAR:
        case unitTypeID::HARKONNEN_TROOPER:
        case unitTypeID::HARKONNEN_GUNNER:
        case unitTypeID::DEVIANT:
        case unitTypeID::CIVILIAN:
            return SINGLE_BODY;
        case unitTypeID::TROOPERS:
        case unitTypeID::INFANTRY:
        case unitTypeID::FREMENTROOPERS:
        case unitTypeID::FREMEN_SOLDIERS:
        case unitTypeID::SARDAUKARS:
        case unitTypeID::HARKONNEN_TROOPERS:
        case unitTypeID::HARKONNEN_GUNNERS:
        case unitTypeID::DEVIANTS:
            return GROUP_BODY;
        default:
            return NO_EFFECT;
    }
}

// What a hurt squad turns into, nothing for a unit that is not a squad
std::optional<unitTypeID> singleOfSquad(unitTypeID unitType)
{
    switch (unitType) {
        case unitTypeID::INFANTRY:
            return unitTypeID::SOLDIER;
        case unitTypeID::TROOPERS:
            return unitTypeID::TROOPER;
        case unitTypeID::FREMENTROOPERS:
            return unitTypeID::FREMENTROOPER;
        case unitTypeID::FREMEN_SOLDIERS:
            return unitTypeID::FREMEN_SOLDIER;
        case unitTypeID::SARDAUKARS:
            return unitTypeID::SARDAUKAR;
        case unitTypeID::HARKONNEN_TROOPERS:
            return unitTypeID::HARKONNEN_TROOPER;
        case unitTypeID::HARKONNEN_GUNNERS:
            return unitTypeID::HARKONNEN_GUNNER;
        case unitTypeID::DEVIANTS:
            return unitTypeID::DEVIANT;
        default:
            return std::nullopt;
    }
}

}

void cUnit::createSquishedParticle()
{
    int iDieX = pos_x_centered();
    int iDieY = pos_y_centered();
    // when we do not 'blow up', we died by something else. Only infantry will be 'squished' here now.
    const unsigned effects = deathEffectsOf(iType);
    if (effects & SINGLE_BODY) {
        int iType1 = D2TM_PARTICLE_SQUISH01 + RNG::rnd(2);
        cParticle::create(iDieX, iDieY, iType1, iPlayer, rendering.iFrame, m_objects, m_infos);
        playSoundWithDistance(m_audioContext, m_mapCamera, m_objects, getUnitInfo().deathSound, distanceBetweenCellAndCenterOfScreen(position.iCell, m_objects, m_mapCamera));
    }
    else if (effects & GROUP_BODY) {
        // the remains of a whole squad crushed at once; no house, so the blood is not recolored
        cParticle::create(iDieX, iDieY, D2TM_PARTICLE_DEADINF03, -1, -1, m_objects, m_infos);
        cParticle::create(iDieX, iDieY, D2TM_PARTICLE_SQUISH03, iPlayer, rendering.iFrame, m_objects, m_infos);
        playSoundWithDistance(m_audioContext, m_mapCamera, m_objects, getUnitInfo().deathSound, distanceBetweenCellAndCenterOfScreen(position.iCell, m_objects, m_mapCamera));
    }
}

void cUnit::createExplosionParticle()
{
    const unsigned effects = deathEffectsOf(iType);

    if (effects & QUICK_BOOM) {
        createQuickBoom();
    }
    if (effects & SIEGE_BOOM) {
        createSiegeBoom();
    }
    if (effects & TANK_BOOM) {
        createTankBoom();
    }
    if (effects & CIRCLE_OF_EXPLOSIONS) {
        createCircleOfExplosions();
    }
    if (effects & SINGLE_BODY) {
        createDeadBody(D2TM_PARTICLE_DEADINF02);
    }
    if (effects & GROUP_BODY) {
        createDeadBody(D2TM_PARTICLE_DEADINF01);
    }
}

void cUnit::createQuickBoom()
{
    int iDieX = pos_x_centered();
    int iDieY = pos_y_centered();

    // play quick 'boom' sound and show animation
    cParticle::create(iDieX, iDieY, D2TM_PARTICLE_EXPLOSION_TRIKE, -1, -1, m_objects, m_infos);
    playSoundWithDistance(m_audioContext, m_mapCamera, m_objects, getUnitInfo().deathSound, distanceBetweenCellAndCenterOfScreen(position.iCell, m_objects, m_mapCamera));

    if (RNG::rnd(100) < 30) {
        cParticle::create(iDieX, iDieY - 24, D2TM_PARTICLE_SMOKE_WITH_SHADOW, -1, -1, m_objects, m_infos);
    }
}

void cUnit::createSiegeBoom()
{
    if (RNG::rnd(100) >= 25) return;

    if (rendering.iBodyFacing == Facing::UPLEFT ||
        rendering.iBodyFacing == Facing::DOWNRIGHT) {
        cParticle::create(pos_x_centered(), pos_y_centered(), D2TM_PARTICLE_SIEGEDIE, iPlayer, -1, m_objects, m_infos);
    }
}

void cUnit::createTankBoom()
{
    int iDieX = pos_x_centered();
    int iDieY = pos_y_centered();

    auto mapEditor = cMapEditor(m_map);

    // play quick 'boom' sound and show animation
    if (RNG::rnd(100) < 50) {
        cParticle::create(iDieX, iDieY, D2TM_PARTICLE_EXPLOSION_TANK_ONE, -1, -1, m_objects, m_infos);
        playSoundWithDistance(m_audioContext, m_mapCamera, m_objects, soundpools::tankDie.at(1), distanceBetweenCellAndCenterOfScreen(position.iCell, m_objects, m_mapCamera));
    }
    else {
        cParticle::create(iDieX, iDieY, D2TM_PARTICLE_EXPLOSION_TANK_TWO, -1, -1, m_objects, m_infos);
        playSoundWithDistance(m_audioContext, m_mapCamera, m_objects, soundpools::tankDie.at(0), distanceBetweenCellAndCenterOfScreen(position.iCell, m_objects, m_mapCamera));
    }

    if (RNG::rnd(100) < 30) {
        cParticle::create(iDieX, iDieY - 24, D2TM_PARTICLE_SMOKE_WITH_SHADOW, -1, -1, m_objects, m_infos);
    }

    if (m_harvest) {
        m_screenShake->shake(25);
        mapEditor.createRandomField(position.iCell, TERRAIN_SPICE, ((m_harvest->credits() + 1) / 7));
    }

    // For now carry-all and ornithopter share same death particle
    if (iType == unitTypeID::ORNITHOPTER) {
        cParticle::create(iDieX, iDieY, D2TM_PARTICLE_EXPLOSION_ORNI, -1, -1, m_objects, m_infos);
    }
    // For now carry-all and ornithopter share same death particle
    if (iType == unitTypeID::CARRYALL) {
        cParticle::create(iDieX, iDieY, D2TM_PARTICLE_EXPLOSION_CARRYALL, -1, -1, m_objects, m_infos);
    }
    // Frigate death particle? (doesnt exist in Dune 2, but would be cool to have)
}

void cUnit::createCircleOfExplosions()
{
    int iDieX = pos_x_centered();
    int iDieY = pos_y_centered();

    auto mapEditor = cMapEditor(m_map);

    int iOrgDieX = iDieX;
    int iOrgDieY = iDieY;


    // create a cirlce of explosions (big ones)
    iDieX -= 32;
    iDieY -= 32;

    for (int cx = 0; cx < 3; cx++)
        for (int cy = 0; cy < 3; cy++) {


            for (int i = 0; i < 2; i++) {
                int iType1 = D2TM_PARTICLE_EXPLOSION_STRUCTURE01 + RNG::rnd(2);
                cParticle::create(iDieX + (cx * 32), iDieY + (cy * 32), iType1, -1, -1, m_objects, m_infos);
            }

            if (RNG::rnd(100) < 35)
                playSoundWithDistance(m_audioContext, m_mapCamera, m_objects, soundpools::tankDie.pick(), distanceBetweenCellAndCenterOfScreen(position.iCell, m_objects, m_mapCamera));

            // calculate cell and damage stuff around this
            int cll = m_objects->getMapGeometry()->getCellWithMapBorders((position.iCellX - 1) + cx, (position.iCellY - 1) + cy);

            if (cll < 0 || cll == position.iCell)
                continue; // do not do own cell

            if (m_map->getCellType(cll) == TERRAIN_WALL) {
                // damage this type of wall...
                m_map->cellTakeDamage(cll, 150);

                if (m_map->getCellHealth(cll) < 0) {
                    // remove wall, turn into smudge:
                    mapEditor.createCell(cll, TERRAIN_ROCK, 0);

                    mapEditor.smoothAroundCell(cll);

                    m_map->smudge_increase(SmudgeType::S_WALL, cll);
                }
            }

            // damage surrounding units
            int idOfUnitAtCell = m_map->getCellIdUnitLayer(cll);
            if (idOfUnitAtCell > -1) {
                int id = idOfUnitAtCell;
                cUnit *pHitUnit = m_objects->getUnit(id);

                // Skip units already dying: a saboteur/devastator dies with positive HP (die() is
                // called before taking damage), so the HP check alone does not guard against a
                // recursive die() being triggered by a chained explosion (see #1404).
                if (!pHitUnit->bRemoveMe && !pHitUnit->isHidden() && pHitUnit->iHitPoints > 0) {
                    pHitUnit->iHitPoints -= 150; //TODO: make use of takeDamage or something

                    // NO HP LEFT, DIE
                    if (pHitUnit->iHitPoints <= 1) {
                        //TODO: make use of takeDamage so that it determines then to call die
                        // credit this unit as origin: still valid until init() at the end of die()
                        pHitUnit->die(true, false, iID, eBuildType::UNIT);
                    }
                } // only die when the unit is going to die
            }

            int idOfStructureAtCell = m_map->getCellIdStructuresLayer(cll);
            if (idOfStructureAtCell > -1) {
                // structure hit!
                int id = idOfStructureAtCell;

                cAbstractStructure *pStructure = m_objects->getStructure(id);
                d2tm_assert(pStructure);
                if (pStructure->getHitPoints() > 0) {

                    int iDamage = 150 + RNG::rnd(100);
                    // credit this unit as origin: still valid until init() at the end of die()
                    pStructure->damage(iDamage, iID, eBuildType::UNIT);

                    int iChance = 10;

                    if (pStructure->getHitPoints() < (m_infos->getStructureInfo(pStructure->getType()).hp / 2)) {
                        iChance = 30;
                    }

                    if (RNG::rnd(100) < iChance) {
                        long x = pos_x() + 16 + (-8 + RNG::rnd(16));
                        long y = pos_y() + 16 + (-8 + RNG::rnd(16));
                        cParticle::create(x, y, D2TM_PARTICLE_SMOKE_WITH_SHADOW, -1, -1, m_objects, m_infos);
                    }
                }
            }


            int cellType = m_map->getCellType(cll);
            if (cellType == TERRAIN_ROCK) {
                if (cellType != TERRAIN_WALL)
                    m_map->cellTakeDamage(cll, 30);

                if (m_map->getCellHealth(cll) < -25) {
                    m_map->smudge_increase(SmudgeType::S_ROCK, cll);
                    m_map->cellGiveHealth(cll, RNG::rnd(25));
                }
            }
            else if (cellType == TERRAIN_SAND ||
                     cellType == TERRAIN_HILL ||
                     cellType == TERRAIN_SPICE ||
                     cellType == TERRAIN_SPICEHILL) {
                if (cellType != TERRAIN_WALL)
                    m_map->cellTakeDamage(cll, 30);

                if (m_map->getCellHealth(cll) < -25) {
                    m_map->smudge_increase(SmudgeType::S_SAND, cll);
                    m_map->cellGiveHealth(cll, RNG::rnd(25));
                }
            }
        }


    cParticle::create(iOrgDieX, iOrgDieY, D2TM_PARTICLE_OBJECT_BOOM02, -1, -1, m_objects, m_infos);

    cParticle::create(iOrgDieX - 32, iOrgDieY, D2TM_PARTICLE_OBJECT_BOOM02, -1, -1, m_objects, m_infos);
    cParticle::create(iOrgDieX + 32, iOrgDieY, D2TM_PARTICLE_OBJECT_BOOM02, -1, -1, m_objects, m_infos);
    cParticle::create(iOrgDieX, iOrgDieY - 32, D2TM_PARTICLE_OBJECT_BOOM02, -1, -1, m_objects, m_infos);
    cParticle::create(iOrgDieX, iOrgDieY + 32, D2TM_PARTICLE_OBJECT_BOOM02, -1, -1, m_objects, m_infos);
}

void cUnit::createDeadBody(int particleType)
{
    // create particle of dead body
    cParticle::create(pos_x_centered(), pos_y_centered(), particleType, iPlayer, -1, m_objects, m_infos);

    playSoundWithDistance(m_audioContext, m_mapCamera, m_objects, soundpools::infantryDie.pick(), distanceBetweenCellAndCenterOfScreen(position.iCell, m_objects, m_mapCamera));
}

/**
 * Any unit this structure was "interacting with" (ie, wanted to enter), make sure
 * to remove that connection.
 */
void cUnit::unitWillNoLongerBeInteractingWithStructure() const
{
    cAbstractStructure *pStructure = getStructureUnitWantsToEnter();
    if (pStructure == nullptr) return; // nothing to do here

    if (pStructure->isValid()) {
        pStructure->unitIsNoLongerInteractingWithStructure(iID);
        if (unitToPickupOrDropId() > -1) {
            // in case I am a Carry-All picking up or carrying a unit
            pStructure->unitIsNoLongerInteractingWithStructure(unitToPickupOrDropId());
        }
    }
}

void cUnit::logPreBug(std::string_view where, std::string_view what) const
{
    Logger::warn(eLogComponent::COMP_UNITS, "pre_bug",
                 "<pre_bug> {}: {} (unit {}, type {}, player {}, cell {}, goal {}, orders {})",
                 where, what, iID, iType, iPlayer, position.iCell, goalCell(), m_orders.size());
}

void cUnit::logIfInvalidWhenWrittenToCell(std::string_view writer, int cell) const
{
    if (isValid()) return;
    Logger::warn(eLogComponent::COMP_UNITS, "logIfInvalidWhenWrittenToCell",
                 "Invalid unit {} written to cell {} by {}: type {}, player {}, own cell {}, hp {}, presence {}, remove {}",
                 iID, cell, writer, iType, iPlayer, position.iCell, iHitPoints, static_cast<int>(m_presence), bRemoveMe);
}

/**
 * Returns true when it belongs to a player. If removeMe flag is set, it does not care if it is dead yet; and will return true.
 * Meaning, a dead unit still is valid when removeMe flag is set. This is usually done when a unit is in the process of
 * dying but the HP is > 0.
 * @return
 */
bool cUnit::isValid() const
{
    if (iPlayer < 0)
        return false;

    // invalid cell, not good
    if (position.iCell < 0 || position.iCell >= m_map->getMaxCells())
        return false;

    // not marked (not dying) so do a health check. Else, don't care about health check.
    if (bRemoveMe == false) {
        // no hitpoints (dead) and not in a structure
        if (iHitPoints < 0 && !isHidden())
            return false;
    }

    // when eligible for removal, it is still 'valid'. We do this so other code does not pick this unit
    // while it is in the process of dying or something. The whole resource cleaning and creating should
    // be done differently, this is a mess.
    // see also UNIT_NEW() which returns an id of a 'unused' unit based on the isValid() function.
    return true;
}

int cUnit::pos_x()
{
    return position.posX;
}

int cUnit::pos_y()
{
    return position.posY;
}

int cUnit::draw_x()
{
    return draw_x(getBmpWidth());
}

int cUnit::draw_x(int bmpWidth)
{
    // Example:
    // unit with 48 width (harvester, carry-all)
    // (32 - 48) = -16 / 2 = -8
    int bmpOffset = (TILESIZE_WIDTH_PIXELS - bmpWidth) / 2;
    // x is -8 pixels (ie, 8 pixels more to the left than top-left corner (pos_x) of a cell
    return m_mapCamera->getWindowXPositionWithOffset(pos_x(), bmpOffset);
}

int cUnit::draw_y()
{
    return draw_y(getBmpHeight());
}

int cUnit::draw_y(int bmpHeight)
{
    // same as draw_x
    int bmpOffset = (TILESIZE_HEIGHT_PIXELS - bmpHeight) / 2;
    return m_mapCamera->getWindowYPositionWithOffset(pos_y(), bmpOffset);
}

int cUnit::center_draw_x()
{
    return m_mapCamera->getWindowXPosition(pos_x_centered());
}

int cUnit::center_draw_y()
{
    return m_mapCamera->getWindowYPosition(pos_y_centered());
}

int cUnit::getBmpHeight() const
{
    return m_infos->getUnitInfo(iType).bmp_height;
}

int cUnit::getBmpWidth() const
{
    return m_infos->getUnitInfo(iType).bmp_width;
}

float cUnit::getHealthNormalized()
{
    s_UnitInfo &unitType = getUnitInfo();
    float flMAX = unitType.hp;
    return (iHitPoints / flMAX);
}

// this method returns the amount of percent extra damage may be done
float cUnit::fExpDamage()
{
    if (fExperience < 1) return 0; // no stars

    // MAX EXPERIENCE = 10 (9 stars)

    // A unit can do 2x damage on full experience; being very powerfull.
    // it does take a long time to get there though.
    float fResult = (fExperience / 10);

    // never make a unit weaker.
    if (fResult < 1.0) fResult = 1.0F;
    return fResult;
}

bool cUnit::isDrawUnitDebugEnabled() const
{
    return m_settings->isDrawUnitDebug();
}

// TODO: only do this when iCell is updated
void cUnit::updateCellXAndY()
{
    position.iCellX = m_objects->getMapGeometry()->getCellX(position.iCell);
    position.iCellY = m_objects->getMapGeometry()->getCellY(position.iCell);
}

/**
 * Attack unit, and will chase target when out of range.
 * @param targetUnit
 */
void cUnit::attackUnit(int targetUnit)
{
    attackUnit(targetUnit, true);
}

void cUnit::attackUnit(int targetUnit, bool chaseWhenOutOfRange)
{
    log(std::format("attackUnit() : targetUnit is [{}]. Chase target? [{}]", targetUnit, chaseWhenOutOfRange));
    if (targetUnit == iID) {
        log(std::format("attackUnit() : targetUnit is [{}] Cannot attack self.", targetUnit));
        return;
    }

    cUnit *target = m_objects->getUnit(targetUnit);
    if (target == nullptr || !target->isValid()) {
        log(std::format("attackUnit() : targetUnit is [{}] Invalid target.", targetUnit));
        return;
    }
    if (target->getPlayer()->isSameTeamAs(getPlayer())) {
        log(std::format("attackUnit() : targetUnit is [{}] Cannot attack allied unit.", targetUnit));
        return;
    }

    attack(target->position.iCell, targetUnit, -1, -1, chaseWhenOutOfRange);
}

void cUnit::attackStructure(int targetStructure)
{
    log(std::format("attackStructure() : target is [{}]", targetStructure));

    if (!canDamageStructures()) {
        log("attackStructure() : unit cannot damage structures, ignoring order.");
        return;
    }

    cAbstractStructure *target = m_objects->getStructure(targetStructure);
    if (target == nullptr || !target->isValid()) {
        log(std::format("attackStructure() : target is [{}] Invalid target.", targetStructure));
        return;
    }
    if (target->getPlayer()->isSameTeamAs(getPlayer())) {
        log(std::format("attackStructure() : target is [{}] Cannot attack allied structure.", targetStructure));
        return;
    }

    attack(target->getCell(), -1, targetStructure, -1, true);
}

void cUnit::attackCell(int cell)
{
    log(std::format("attackCell() : cell target is [{}]", cell));
    attack(cell, -1, -1, cell, true);
}

void cUnit::attack(int goalCell, int unitId, int structureId, int attackCell, bool chaseWhenOutOfRange)
{
    // basically the same as move, but since the unit does not drive to the target but attacks
    // it will think first in attack mode, determining if it will be CHASE now or not.
    // if not, it will just fire.

    log(std::format("Attacking UNIT ID [{}], STRUCTURE ID [{}], ATTACKCLL [{}], GoalCell [{}]",
                    unitId, structureId, attackCell, goalCell));

    if (unitId < 0 && structureId < 0 && attackCell < 0) {
        log("What is this? Ordered to attack but no target?");
        return;
    }

    if (unitId == iID) {
        log("Cannot attack self");
        return;
    }

    if (unitId > -1) {
        cUnit *targetUnit = m_objects->getUnit(unitId);
        if (targetUnit == nullptr || !targetUnit->isValid()) {
            log(std::format("attack() : unit target [{}] invalid", unitId));
            return;
        }
        if (targetUnit->getPlayer()->isSameTeamAs(getPlayer())) {
            log(std::format("attack() : unit target [{}] is allied", unitId));
            return;
        }
    }

    if (structureId > -1) {
        cAbstractStructure *targetStructure = m_objects->getStructure(structureId);
        if (targetStructure == nullptr || !targetStructure->isValid()) {
            log(std::format("attack() : structure target [{}] invalid", structureId));
            return;
        }
        if (targetStructure->getPlayer()->isSameTeamAs(getPlayer())) {
            log(std::format("attack() : structure target [{}] is allied", structureId));
            return;
        }
    }

    // an unarmed unit (no weapon at all) takes no attack order, from the player nor from the AI
    if (getUnitInfo().bulletType < 0 && !isAttackingUnit() && !canAttackOnEnterStructure()) {
        return;
    }

    // TODO: We have somewhere else something with "intents", so this whole if statement should be removed / replaced?
    if (canAttackOnEnterStructure()) {
        move_to(goalCell, structureId, eUnitActionIntent::INTENT_CAPTURE);
        return;
    }

    giveOrder(n_Attack{
        .goalCell = goalCell,
        .attackUnit = unitId,
        .attackStructure = structureId,
        .attackCell = attackCell,
        .chaseWhenOutOfRange = chaseWhenOutOfRange
    });
}

void cUnit::carryOutAttackOrder(const n_Attack &order)
{
    if (!m_orders.currentAs<n_Attack>()) {
        logPreBug("carryOutAttackOrder", "attacking without the attack order being the current order (a unit leaving the map): before it had the action ATTACK, now isAttacking() is false");
    }
    m_driving = false; // attacking is not driving, it chases by its own steps
    setGoalCell(order.goalCell);
    forgetAboutCurrentPathAndPrepareToCreateNewOne(RNG::rnd(5));
}

void cUnit::attackAt(int cell)
{
    if (!isAttackingUnit() && !canAttackOnEnterStructure()) {
        return;
    }

    log(std::format("attackAt() : cell target is [{}]", cell));

    if (!m_objects->getMapGeometry()->isWithinBoundaries(cell)) {
        log("attackAt() : Invalid cell, aborting");
        return;
    }

    int unitId = m_map->getCellIdUnitLayer(cell);
    int structureId = m_map->getCellIdStructuresLayer(cell);
    int wormId = m_map->getCellIdWormsLayer(cell);
    log(std::format("attackAt() : cell target is [{}], structureId [{}], unitId [{}], wormId [{}]", cell, structureId, unitId, wormId));

    if (structureId > -1) {
        attackStructure(structureId);
        return;
    }

    if (unitId > -1) {
        attackUnit(unitId);
        return;
    }

    if (wormId > -1) {
        attackUnit(wormId);
        return;
    }

    attackCell(cell);
}

void cUnit::move_to(int iCll, int iStructureIdToEnter)
{
    move_to(iCll, iStructureIdToEnter, eUnitActionIntent::INTENT_MOVE);
}

void cUnit::move_to(int iCll, int iStructureIdToEnter, eUnitActionIntent intent)
{
    if (std::optional<QueuedOrder> order = moveOrder(iCll, iStructureIdToEnter, intent)) {
        giveOrder(*order);
    }
}

std::optional<QueuedOrder> cUnit::moveOrder(int iCll, int iStructureIdToEnter, eUnitActionIntent intent)
{
    if (isSandworm() && m_settings->isDisableWormAi()) {
        // don't do anything
        return std::nullopt;
    }

    // halfway into the structure we are entering: finish entering, the unit completes its step onto the structure
    // cell anyway and must not end up standing on it without entering
    if (isMovingBetweenCells() && structureToEnterId() > -1 &&
            m_map->getCellIdStructuresLayer(movement.iNextCell) == structureToEnterId()) {
        cAbstractStructure *pStructure = m_objects->getStructure(structureToEnterId());
        if (pStructure && pStructure->isValid() && pStructure->getUnitIdEntering() == iID) {
            log("(move_to - IGNORED) : already entering structure");
            return std::nullopt;
        }
    }

    log(std::format("(move_to - START) : to cell [{}], iStructureIdToEnter[{}], intent[{}]",
                    iCll, iStructureIdToEnter, eUnitActionIntentString(intent)));

    // never send a unit onto the invisible map border, it would sit outside the play area
    int goalCell = m_objects->getMapGeometry()->clampCellToPlayableMap(iCll);
    if (iStructureIdToEnter > -1) {
        if (intent != eUnitActionIntent::INTENT_MOVE && intent != eUnitActionIntent::INTENT_CAPTURE &&
                intent != eUnitActionIntent::INTENT_REPAIR && intent != eUnitActionIntent::INTENT_RETURN_TO_REFINERY) {
            logPreBug("moveOrder", std::format("intent {} has no order of its own, the unit only drives to the structure", eUnitActionIntentString(intent)));
        }
        return enterOrderFor(intent, iStructureIdToEnter, goalCell);
    }
    // without a structure to enter the intent does nothing: only a saboteur (or another unit that attacks by entering)
    // moving to a unit or cell it attacks gives one (INTENT_CAPTURE); repair and unload always come with a structure
    return n_MoveTo{.cell = goalCell};
}

void cUnit::giveOrder(const QueuedOrder &order)
{
    // a harvester inside a carry-all goes nowhere by itself and must not get a second carry-all (#1830):
    // it unloads once it is set down
    if (std::holds_alternative<n_UnloadSpice>(order) && isCarried()) {
        rendering.iFrame = 0; // stop animating
        return;
    }

    // a harvester that is on its way to a refinery keeps going: it asks for a refinery again while it stands at its
    // goal cell with a full load
    if (std::holds_alternative<n_UnloadSpice>(order) && m_orders.currentAs<n_ReturnToRefinery>()) {
        return;
    }

    // a unit leaving the map stays leaving: it carries out a move or attack it gets (ie, an ornithopter of a
    // defeated player that picks a target), and is removed at the next cell it reaches
    if (m_orders.currentAs<n_LeaveMap>() && isMoveOrAttackOrder(order)) {
        carryOutMoveOrAttackOrder(order);
        return;
    }

    unitWillNoLongerBeInteractingWithStructure(); // the structure of the order it was carrying out
    m_orders.replace(order);
    carryOutCurrentOrder();
}

void cUnit::giveOrders(std::initializer_list<QueuedOrder> orders)
{
    unitWillNoLongerBeInteractingWithStructure();
    m_orders.replace(orders);
    carryOutCurrentOrder();
}

void cUnit::completeCurrentOrder()
{
    m_orders.completeCurrent();
    carryOutCurrentOrder();
}

bool cUnit::canCarryOut(const QueuedOrder &order) const
{
    if (const n_Pickup *pickupOrder = std::get_if<n_Pickup>(&order)) {
        // a unit already in a carry-all is not picked up again (#1830)
        return pickupOrder->unitId > -1 && m_objects->getUnit(pickupOrder->unitId)->isValid() &&
               !m_objects->getUnit(pickupOrder->unitId)->isCarried();
    }
    if (std::holds_alternative<n_Drop>(order)) {
        return isCarryingSomething();
    }
    if (const n_Wait *waitOrder = std::get_if<n_Wait>(&order)) {
        return waitOrder->thinkFastCycles > 0;
    }
    return true;
}

bool cUnit::isCarryingSomething() const
{
    // a frigate always carries a package (for the starport)
    return iNewUnitType != unitTypeID::INVALID || m_carry.isCarrying() || iType == unitTypeID::FRIGATE;
}

bool cUnit::isTransferring() const
{
    return m_orders.currentAs<n_Pickup>() || m_orders.currentAs<n_Drop>();
}

void cUnit::loadNewUnit(unitTypeID unitType)
{
    m_carry.clear();
    iNewUnitType = unitType;
}

void cUnit::carryOutCurrentOrder()
{
    // an order that can no longer be carried out (ie, there is nothing to drop) is skipped
    while (m_orders.current() && !canCarryOut(*m_orders.current())) {
        m_orders.completeCurrent();
    }

    const QueuedOrder *current = m_orders.current();
    if (!current) return;

    // a copy: carrying out an order may change the queue
    if (isMoveOrAttackOrder(*current)) {
        carryOutMoveOrAttackOrder(QueuedOrder(*current));
    }
    else if (const n_Pickup *pickupOrder = std::get_if<n_Pickup>(current)) {
        carryOutPickupOrder(n_Pickup(*pickupOrder));
    }
    else if (const n_Drop *dropOrder = std::get_if<n_Drop>(current)) {
        carryOutDropOrder(n_Drop(*dropOrder));
    }
    else if (std::holds_alternative<n_LeaveMap>(*current)) {
        carryOutLeaveMapOrder();
    }
    else if (std::holds_alternative<n_Harvest>(*current)) {
        carryOutHarvestOrder();
    }
    else if (const n_UnloadSpice *unloadOrder = std::get_if<n_UnloadSpice>(current)) {
        carryOutUnloadSpiceOrder(n_UnloadSpice(*unloadOrder));
    }
}

void cUnit::carryOutHarvestOrder()
{
    // the drive to the spice is part of this order: it stays the current order while the harvester harvests there
    if (std::optional<QueuedOrder> order = moveOrder(cUnit::findHarvestSpot(iID, m_objects), -1, eUnitActionIntent::INTENT_MOVE)) {
        carryOutMoveOrAttackOrder(*order);
    }
}

void cUnit::carryOutUnloadSpiceOrder(const n_UnloadSpice &order)
{
    // finding a refinery is all this order does: it is replaced by the order to enter the refinery that is found
    eHeadTowardsStructureResult result = findBestStructureCandidateAndHeadTowardsItOrWait(structureID::REFINERY, true, INTENT_RETURN_TO_REFINERY);
    if (result != eHeadTowardsStructureResult::FAILED_NO_STRUCTURE_AVAILABLE) return;

    // no refinery: a full harvester gives itself this order again until there is one
    m_orders.completeCurrent();
    if (order.retreatToBaseWhenNoRefinery) {
        retreatToNearbyBase();
    }
}

void cUnit::carryOutDropOrder(const n_Drop &order)
{
    setGoalCell(order.cell);
}

bool cUnit::isMoveOrAttackOrder(const QueuedOrder &order)
{
    return std::holds_alternative<n_MoveTo>(order) || structureTargetOf(order).has_value() ||
           std::holds_alternative<n_Attack>(order);
}

void cUnit::carryOutMoveOrAttackOrder(const QueuedOrder &order)
{
    if (const n_MoveTo *moveToOrder = std::get_if<n_MoveTo>(&order)) {
        carryOutMoveOrder(*moveToOrder);
    }
    else if (const std::optional<StructureTarget> target = structureTargetOf(order)) {
        carryOutEnterStructureOrder(*target);
    }
    else if (const n_Attack *attackOrder = std::get_if<n_Attack>(&order)) {
        carryOutAttackOrder(*attackOrder);
    }
}

void cUnit::carryOutPickupOrder(const n_Pickup &order)
{
    // the carry-all flies to the unit to pick it up; the drop order that follows says where to bring it
    cUnit *pUnit = m_objects->getUnit(order.unitId);
    setGoalCell(pUnit->position.iCell);

    iNewUnitType = unitTypeID::INVALID;
    m_carry.clear(); // the unit to pick up is the one of the order

    // let the unit know we intent to pick it up
    pUnit->m_carry.awaitCarryAll(iID);
}

void cUnit::carryOutLeaveMapOrder()
{
    setGoalCell(iFindCloseBorderCell(position.iCell, m_objects));
}

void cUnit::carryOutMoveOrder(const n_MoveTo &order)
{
    carryOutMoveOrder(order.cell, -1);
}

void cUnit::carryOutEnterStructureOrder(const StructureTarget &order)
{
    carryOutMoveOrder(order.cell, order.structure);
}

void cUnit::carryOutMoveOrder(int goalCell, int structureToEnter)
{
    setGoalCell(goalCell);
    if (m_harvest) {
        m_harvest->stayAtGoalCell(false);
    }
    // a rescue carry-all keeps coming: this unit cannot drive away, it carries out this order after the drop
    if (!isAwaitingRescue()) {
        tellCarryAllThatWouldPickMeUpToForgetAboutMe();
    }

    if (structureToEnter > -1) {
        cAbstractStructure *pStructure = m_objects->getStructure(structureToEnter);
        if (!pStructure->hasUnitHeadingTowards() && !pStructure->hasUnitWithin()) {
            pStructure->unitHeadsTowardsStructure(iID);
        }
    }

    startDriving();

    forgetAboutCurrentPathAndPrepareToCreateNewOne();

    log("(move_to - FINISHED)");
}

/**
 * If this unit would be picked up by a carry-all (awaiting it in its carry state), then let it know we no
 * longer want to be picked up. Ie, we died, or we wanted to move away ourselves and the carry-all should not
 * interfere.
 */
void cUnit::tellCarryAllThatWouldPickMeUpToForgetAboutMe()
{
    if (m_carry.isAwaitingCarryAll()) {
        cUnit *pUnit = m_objects->getUnit(m_carry.carryAllId());
        if (pUnit->isValid()) {
            pUnit->forgetAboutUnitToPickUp();
        }
        m_carry.clear();
    }
}


/**
 * Called every 5 ms, when action = ACTION_GUARD
 */
void cUnit::thinkFast_guard()
{
    if (!isValid()) {
        return;
    }

    // in a carry-all or structure, there is nothing to guard from there
    if (isHidden()) return;

    // unit is not able to 'guard', so guarding does nothing.
    if (!isAbleToGuard()) {
        return;
    }

    if (boredTimer.incrementUntil(3500)) {
        rendering.iBodyShouldFace = randomFacing();
        rendering.iHeadShouldFace = randomFacing();
    }

    guardTimer.decrementUntil(0);
    if (isWaiting() || guardTimer.get() > 0) {
        return;
    }

    // scan area
    guardTimer.reset(20 + RNG::rnd(35));

    updateCellXAndY();

    if (isSandworm() && !m_settings->isDisableWormAi()) {
        m_readyToHunt = true;
        return;
    }

    // not sandworm
    // TODO: make 'guard range' configurable for ground units
    int unitIdToAttack = findNearbyGroundUnitToAttack(getSight());

    // can attack air units, and no ground threats found. (prioritize ground over air units!)
    if (canAttackAirUnits() && unitIdToAttack < 0) {
        // TODO: make 'guard range' configurable for air units
        int range = getSight() + 3; // do react earlier than already in range for air units
        int airUnitToAttack = findNearbyAirUnitToAttack(range);

        if (airUnitToAttack > -1) {
            // air units override ground units for units that can attack air units ?
            // TODO: Make this configurable?
            unitIdToAttack = airUnitToAttack;
        }
    }

    if (unitIdToAttack > -1) {
        cUnit *unitToAttack = m_objects->getUnit(unitIdToAttack);

        if (unitToAttack->isValid()) {
//            s_GameEvent event {
//                    .eventType = eGameEventType::GAME_EVENT_DISCOVERED,
//                    .entityType = eBuildType::UNIT,
//                    .entityID = unitToAttack->iID,
//                    .player = getPlayer(),
//                    .entitySpecificType = unitToAttack->getType(),
//                    .atCell = unitToAttack->iCell
//            };
//            m_interface->onNotifyGameEvent(event);
        }

        // TODO: move this code somewhere else?
        if (!getPlayer()->isHuman()) {
            if (wantsToRunOver(*unitToAttack)) {
                // AI will try to squish infantry units (only units without a weapon do)
                move_to(unitToAttack->position.iCell);
            }
            else {
                attackUnit(unitIdToAttack, false);
            }
        }
        else {
            attackUnit(unitIdToAttack, false);
        }

        return;
    }

    // no unit found for attacking
    // TODO: think about how to make this generic and deviate from default behavior elsewhere?
    if (!getPlayer()->isHuman()) {
        // TODO: Move this to the AI / brain classes?
        // ai units will auto-attack structures nearby
        int range = getSight() + 3;
        int id = findNearbyStructureToAttack(range);

        if (id > -1) {
            attackStructure(id);
        }
        return;
    }
    else {
        // human units do auto-attack structures that can attack things
        int id = findNearbyStructureThatCanDamageUnitsToAttack(getRange());
        if (id > -1) {
            attackStructure(id);
        }
    }
}

bool cUnit::isSandworm() const
{
    return iType == unitTypeID::SANDWORM;
}

/**
 * Called every 100ms
 */
void cUnit::think()
{
    revealTimer.decrementUntil();

    thinkActionAgnostic();

    // Think attack style
    if (isAttacking()) {
        think_attack();
    }

    thinkNormal_rescueWhenBoxedIn();
}

// terrain and structures box a unit in, other units do not (they can move away)
static std::function<bool(int)> canEnterCell(cMap *map, bool infantry, int structureToEnterId)
{
    return [map, infantry, structureToEnterId](int cell) {
        bool passable = infantry ? map->isCellPassableFoot(cell) : map->isCellPassable(cell);
        if (!passable) return false;
        int structureId = map->getCellIdStructuresLayer(cell);
        return structureId < 0 || structureId == structureToEnterId;
    };
}

std::function<bool(int)> cUnit::canEnterCellPredicate()
{
    cAbstractStructure *structureToEnter = getStructureUnitWantsToEnter();
    return canEnterCell(m_map, isInfantryUnit(), structureToEnter ? structureToEnter->getStructureId() : -1);
}

bool cUnit::isFreeCellToSetDown(cMap *map, const MapGeometry &geometry, int cell, unitTypeID unitType, bool infantry, int structureToEnterId)
{
    // deployable, and not boxed in itself (or the unit would need a rescue right away)
    return map->canDeployUnitTypeAtCell(cell, unitType) &&
           !BoxedInCells::isBoxedIn(geometry, cell, canEnterCell(map, infantry, structureToEnterId));
}

int cUnit::findFreeCellToSetDown(cMap *map, const MapGeometry &geometry, int fromCell, unitTypeID unitType, bool infantry, int structureToEnterId)
{
    auto isUsable = [=, &geometry](int cell) {
        return isFreeCellToSetDown(map, geometry, cell, unitType, infantry, structureToEnterId);
    };

    std::vector<int> cells = BoxedInCells::findClosestUsableCells(geometry, fromCell, isUsable);
    if (cells.empty()) return -1;
    return cells[RNG::rnd(static_cast<int>(cells.size()))];
}

bool cUnit::isAwaitingRescue()
{
    if (!m_carry.isAwaitingCarryAll()) return false;
    cUnit *carryAll = m_objects->getUnit(m_carry.carryAllId());
    return carryAll->isValid() && carryAll->leavesMapAfterTransfer();
}

bool cUnit::isBoxedIn()
{
    return BoxedInCells::isBoxedIn(*m_objects->getMapGeometry(), position.iCell, canEnterCellPredicate());
}

void cUnit::thinkNormal_rescueWhenBoxedIn()
{
    if (!isAlive()) return; // dead, or hidden (inside a structure or carried by a carry-all)
    if (isAirbornUnit() || isSandworm()) return;
    if (m_carry.isAwaitingCarryAll()) return; // a carry-all is already on its way
    if (isMovingBetweenCells()) return;
    if (!isBoxedIn()) return;

    // Fremen never use a carry-all, wherever they came from: without a way out they return to their sietch
    if (iType == unitTypeID::FREMENTROOPER || iType == unitTypeID::FREMENTROOPERS) {
        die(false, false);
        return;
    }

    cAbstractStructure *structureToEnter = getStructureUnitWantsToEnter();
    int dropCell = findFreeCellToSetDown(m_map, *m_objects->getMapGeometry(), position.iCell, iType, isInfantryUnit(),
                                         structureToEnter ? structureToEnter->getStructureId() : -1);
    if (dropCell < 0) return;

    rescueUnitWithCarryAll(m_objects, m_infos, m_eventEmitter, iID, dropCell);
}

void cUnit::thinkActionAgnostic()
{
    if (isSandworm()) {
        // add a worm trail behind worm randomly for now (just not every frame, or else this spams a great
        // deal of particles overlapping eachother.
        // TIMER_wormtrail++;
        if (wormTrailTimer.incrementUntil(2)) {
            long x = pos_x_centered();
            long y = pos_y_centered();
            cParticle::create(x, y, D2TM_PARTICLE_WORMTRAIL, -1, -1, m_objects, m_infos);
        }
    }

    // HEAD is not facing correctly
    if (!isAirbornUnit()) {
        if (rendering.iBodyFacing == rendering.iBodyShouldFace) {
            if (rendering.iHeadFacing != rendering.iHeadShouldFace) {
                if (turnTimer.incrementUntil(getTurnSpeed())) {
                    rendering.iHeadFacing = determineNewFacing(rendering.iHeadFacing, rendering.iHeadShouldFace);
                } // turn
            } // head facing

        }
        else {
            think_turn_to_desired_body_facing();
        }

    }
    else {
        // air units, have only 'body' facing
        if (rendering.iBodyFacing != rendering.iBodyShouldFace) {
            think_turn_to_desired_body_facing();
        }
    }

    // when waiting.. wait
    if (thinkwaitTimer.get() > 0) {
        thinkwaitTimer.decrement();
        return;
    }   

    if (isHidden())
        return;

    // when any non-airborn, non-sandworm unit is on a spice bloom, it dies
    int cellType = m_map->getCellType(position.iCell);
    if (!isAirbornUnit() && !isSandworm() && cellType == TERRAIN_BLOOM) {
        m_map->detonateSpiceBloom(position.iCell);
        die(true, false);
        return;
    }

    // --- think
    if (iType == unitTypeID::ORNITHOPTER) {
        think_ornithopter();
        return;
    }

    // HARVESTERs logic here
    if (m_harvest) {
        think_harvester();
    }

    // When this is a carry-all, show proper animation when filled
    if (iType == unitTypeID::CARRYALL) {
        think_carryAll();
    }
}

cAbstractStructure *cUnit::findClosestAvailableStructureTypeWhereNoUnitIsHeadingTo(structureID structureType)
{
    return m_map->findClosestAvailableStructureTypeWhereNoUnitIsHeadingTo(position.iCell, structureType, getPlayer());
}

cAbstractStructure *cUnit::findClosestAvailableStructureType(structureID structureType)
{
    return m_map->findClosestAvailableStructureType(position.iCell, structureType, getPlayer());
}

cAbstractStructure *cUnit::findClosestStructureType(structureID structureType)
{
    return m_map->findClosestStructureType(position.iCell, structureType, getPlayer());
}

void cUnit::think_carryAll()  // A carry-all has something when:
{
// - it carries a unit (iUnitIDWithinStructure > -1)
// - it brings a new unit (an n_Drop is current)

    bool picksUpUnit = m_orders.currentAs<n_Pickup>() != nullptr;
    if (picksUpUnit || m_carry.isCarrying() || m_orders.currentAs<n_Drop>()) {

        // when picking up a unit.. only draw when picked up (then it carries the unit and the drop order is current),
        // any other transfer means it is filled from start...
        if (!picksUpUnit)
            rendering.iFrame = 1;
    }
    else {
        rendering.iFrame = 0;
    }
}

void cUnit::think_ornithopter()
{
    cPlayer *pPlayer = getPlayer();
    rendering.iFrame++;

    if (rendering.iFrame > 3) {
        rendering.iFrame = 0;
    }

    if (attackUnitId() < 0 && attackStructureId() < 0) {
        selectTargetForOrnithopter(pPlayer);
    }
    else {
        attackTimer.increment();
    }
}

void cUnit::selectTargetForOrnithopter(cPlayer *pPlayer)
{
    // find enemy unit or structure to attack
    // units within range are taking priority, else we select a random structure.
    int iDistance = 9999;
    int iTarget = -1;

    for (int i = 0; i < m_objects->getUnitsSize(); i++) {
        cUnit *target = m_objects->getUnit(i);
        if (target->isValid() && i != iID) {
            if (pPlayer->isSameTeamAs(target->getPlayer()))
                continue;

            // not ours and its visible
            if (target->iPlayer != iPlayer &&
                    m_map->isVisible(target->position.iCell, iPlayer) &&
                    !target->isAirbornUnit()) { // for now, to prevent orni's taking down carry-alls?
                int distance = ABS_length(position.iCellX, position.iCellY, target->position.iCellX, target->position.iCellY);

                if (distance <= getRange() && distance < iDistance) {
                    // ATTACK
                    iDistance = distance;
                    iTarget = i;
                }
            }

        }
    }

    // target known?
    if (iTarget > -1) {
        attackUnit(iTarget);
        return;
    }
    else {
        // no unit found, attack structure
        // scan for enemy activities.
        int iDistance = 9999;
        int iTarget = -1;

        for (int i = 0; i < MAX_STRUCTURES; i++) {
            cAbstractStructure *pStructure = m_objects->getStructure(i);
            if (!pStructure) continue;
            if (!pStructure->isValid()) continue;

            // skip same team
            if (pPlayer->isSameTeamAs(pStructure->getPlayer()))
                continue;

            // not ours and its visible
            if (pStructure->getPlayerId() != iPlayer && // enemy
                    m_map->isStructureVisible(pStructure, iPlayer)) {
                int c = pStructure->getCell();
                int distance = m_objects->getMapGeometry()->distance(position.iCell, c);

                // attack closest structure
                if (distance < iDistance) {
                    iDistance = distance;
                    iTarget = i;
                }
            }
        }

        if (iTarget > -1) {
            attackStructure(iTarget);
        }
    }
}

void cUnit::think_turn_to_desired_body_facing()
{
    // BODY is not facing correctly
    turnTimer.increment();

    float turnspeed = m_infos->getUnitInfo(iType).turnspeed;
    if (isAirbornUnit()) {
        double distance = m_objects->getMapGeometry()->distance(position.iCell, goalCell());
        turnspeed = FlyCapability::turnSpeed(turnspeed, distance, position.iCellX, position.iCellY,
                                             m_map->getGeometry()->getWidth(), m_map->getGeometry()->getHeight());
    }

    if (turnTimer.get() > turnspeed) {
        turnTimer.zero();
        rendering.iBodyFacing = determineNewFacing(rendering.iBodyFacing, rendering.iBodyShouldFace);
    } // turn body
}

Facing cUnit::determineNewFacing(Facing currentFacing, Facing desiredFacing)
{
    int newFacing = facingToInt(currentFacing);
    const int desiredFacingInt = facingToInt(desiredFacing);

    int d = 1;

    int toleft = (newFacing + 8) - desiredFacingInt;
    if (toleft > 7) toleft -= 8;

    int toright = abs(toleft - 8);

    if (toright == toleft) d = -1 + (RNG::rnd(2));
    if (toleft > toright) d = 1;
    if (toright > toleft) d = -1;

    newFacing += d;

    if (newFacing < 0)
        newFacing = 7;

    if (newFacing > 7)
        newFacing = 0;

    return facingFromInt(newFacing);
}

// aircraft specific thinking
void cUnit::thinkFast_move_airUnit()
{
    if (isHidden()) {
        return;
    }

    if (isWaiting()) {
        return;
    }

    movement.iNextCell = getNextCellToMoveTo();

    if (!m_objects->getMapGeometry()->isValidCell(position.iCell)) {
        die(true, false);

        // KILL UNITS WHO SOMEHOW GET INVALID
        Logger::debug(COMP_UNITS, "cUnit::thinkFast_moveAirUnit", "Air unit [{}] got invalid cell [{}], and thus got killed.", iID, position.iCell);
        return;
    }

    if (m_objects->getMapGeometry()->isAtMapBoundaries(position.iCell)) {
        if (!isReinforcement) {
            // let unit face directly to ideal angle, so it won't fly into its doom (out of map)
            rendering.iBodyFacing = rendering.iBodyShouldFace;
            rendering.iHeadFacing = rendering.iHeadShouldFace;
        }
    }

    if (!m_objects->getMapGeometry()->isValidCell(movement.iNextCell))
        movement.iNextCell = position.iCell;

    if (!m_objects->getMapGeometry()->isValidCell(goalCell())) {
        setGoalCell(position.iCell);
    }

    // same cell (no goal specified or something)
    if (movement.iNextCell == position.iCell) {
        carryOutAirUnitOrderAtGoal();
        return;
    }

    flyTowardsGoal();
}

void cUnit::carryOutAirUnitOrderAtGoal()
{
    // an air unit's next cell is its goal, so from here on the unit is at its goal
    bool isWithinMapBoundaries = m_objects->getMapGeometry()->isWithinBoundaries(position.iCellX, position.iCellY);

    if (m_orders.currentAs<n_LeaveMap>()) {
        // kill (probably reached border or something)
        die(false, false);
        return;
    }

    // pick up a unit, or drop the unit this carry-all picked up
    if (m_orders.currentAs<n_Pickup>() || (m_carry.isCarrying() && m_orders.currentAs<n_Drop>())) {
        if (carryOutPickupOrDropOfUnitAtGoal(isWithinMapBoundaries)) return;
    }

    // set down the new unit this carry-all brings, or the package a frigate brings to a starport
    if (const n_Drop *dropOrder = m_orders.currentAs<n_Drop>(); dropOrder && !m_carry.isCarrying()) {
        if (iType == unitTypeID::FRIGATE) {
            dropPackageAtStarport();
        }
        else {
            setDownNewUnit(*dropOrder, isWithinMapBoundaries);
        }
        return;
    }

    // transfer done or cancelled
    if (leavesMapAfterTransfer()) {
        retreatToMapEdge();
        return;
    }

    // move randomly
    int cell = lastDroppedOffCell;
    if (cell < 0) {
        cell = getPlayer()->getFocusCell();
    }
    setGoalCell(m_objects->getMapGeometry()->getRandomCellFromWithRandomDistance(cell, 12));
}

bool cUnit::carryOutPickupOrDropOfUnitAtGoal(bool isWithinMapBoundaries)
{
    if (unitToPickupOrDropId() < 0) {
        completeCurrentOrder(); // unit is not valid?
        return true;
    }

    cUnit &unitToPickupOrDrop = getUnitToPickupOrDrop();
    if (!m_carry.isCarrying()) {
        return pickUpUnit(unitToPickupOrDrop);
    }

    if (!unitToPickupOrDrop.m_carry.isCarriedBy(iID)) {
        // the slot no longer holds the unit this carry-all picked up (it was freed and given to another
        // unit, #1830): there is nothing to drop, carry on
        log("The unit I carried is gone, nothing to drop");
        m_carry.clear();
        completeCurrentOrder();
        return true;
    }

    return dropCarriedUnit(unitToPickupOrDrop, isWithinMapBoundaries);
}

bool cUnit::pickUpUnit(cUnit &unitToPickup)
{
    // gone, or already in another carry-all (picking it up again would free its slot, #1830)
    if (!unitToPickup.isValid() || unitToPickup.isDead() || unitToPickup.isCarried()) {
        forgetAboutUnitToPickUp();
        return true;
    }

    if (position.iCell != unitToPickup.position.iCell) {
        // not there yet, keep following the unit until it is picked up
        setGoalCell(unitToPickup.position.iCell);
        return true;
    }

    // it can only be picked up when it is not moving
    if (unitToPickup.isMovingBetweenCells()) return false;

    m_fly->speedUpSlowly();

    unitToPickup.m_carry.beCarriedBy(iID); // set state in aircraft, that it has picked up a unit
    m_carry.carry(unitToPickup.iID);

    // the unit 'disappears' from the map without being really dead
    unitToPickup.hideUnit(eUnitPresence::CARRIED);

    // remove unit from map id (so it wont block other units)
    m_map->cellResetIdFromLayer(position.iCell, MAPID_UNITS, unitToPickup.iID);

    // picked up: carry out the drop order, which flies the unit to where it is brought
    completeCurrentOrder();

    // a carried unit does not guard or attack, it is on its way to where it is dropped (#1837)
    unitToPickup.forgetAttackTarget();
    if (!unitToPickup.isDriving()) {
        unitToPickup.startDriving();
        unitToPickup.setGoalCell(goalCell());
    }

    createCarryPuff();

    log("Pick up unit");
    return true;
}

bool cUnit::dropCarriedUnit(cUnit &carriedUnit, bool isWithinMapBoundaries)
{
    m_fly->speedUpSlowly();
    lastDroppedOffCell = position.iCell; // remember this cell

    // check if its valid for this unit...
    if (m_map->occupied(position.iCell, carriedUnit.iID) || !isWithinMapBoundaries) {
        // find a new spot
        updateCellXAndY();
        setGoalCell(findNewDropLocation(carriedUnit.iType, position.iCell));
        return true;
    }

    // valid structure (a rescue only frees the unit, it does not bring it to a structure)
    cAbstractStructure *structureUnitWantsToEnter = leavesMapAfterTransfer() ? nullptr : carriedUnit.getStructureUnitWantsToEnter();

    if (structureUnitWantsToEnter &&
            m_map->getCellIdStructuresLayer(position.iCell) == structureUnitWantsToEnter->getStructureId() &&
            structureUnitWantsToEnter->isInProcessOfBeingEnteredOrOccupiedByUnit(carriedUnit.iID)) {
        flyToAlternativeStructure(carriedUnit, structureUnitWantsToEnter);
        return true;
    }

    setDownCarriedUnit(carriedUnit, structureUnitWantsToEnter);

    // dropped: carry out the next order, if any
    if (!m_orders.empty()) {
        carryOutCurrentOrder();
        return true;
    }
    return false;
}

// a carry-all only brings units to a refinery (to unload spice) or a repair facility (to be repaired)
static eUnitActionIntent intentForEntering(const cAbstractStructure &structure)
{
    return structure.getType() == structureID::REFINERY ? eUnitActionIntent::INTENT_RETURN_TO_REFINERY : eUnitActionIntent::INTENT_REPAIR;
}

void cUnit::flyToAlternativeStructure(cUnit &carriedUnit, cAbstractStructure *takenStructure)
{
    // TODO: Do this with events
    // already became occupied, so try to find a different kind of structure
    cAbstractStructure *alternative = findClosestAvailableStructureType(takenStructure->getType());

    if (alternative) {
        setGoalCell(alternative->getRandomStructureCell());
        carriedUnit.awaitBeingPickedUpToBeTransferedByCarryAllToStructure(alternative, intentForEntering(*alternative));
        return;
    }

    // no alternative, drop it near this structure
    setGoalCell(m_map->findNearByValidDropLocation(position.iCell, 3, carriedUnit.iType));
}

void cUnit::setDownCarriedUnit(cUnit &carriedUnit, cAbstractStructure *structureUnitWantsToEnter)
{
    // a rescued unit carries on with its order (a goal elsewhere than where it was picked up)
    bool keepOrder = leavesMapAfterTransfer() && carriedUnit.goalCell() != carriedUnit.position.iCell;

    // dump it here (unload from carry-all)
    carriedUnit.setCell(position.iCell);
    if (keepOrder) {
        carriedUnit.forgetAboutCurrentPathAndPrepareToCreateNewOne(0);
    }
    else {
        carriedUnit.setGoalCell(position.iCell);
    }
    carriedUnit.updateCellXAndY(); // update cellx and celly
    carriedUnit.logIfInvalidWhenWrittenToCell("carry-all drop", position.iCell);
    m_map->cellSetIdForLayer(position.iCell, MAPID_UNITS, carriedUnit.iID);

    carriedUnit.unhideUnit();
    carriedUnit.stopWaiting();
    carriedUnit.thinkwaitTimer.zero();
    carriedUnit.m_carry.clear();

    // match facing of carryall
    carriedUnit.rendering.iHeadFacing = rendering.iHeadFacing;
    carriedUnit.rendering.iHeadShouldFace = rendering.iHeadShouldFace;
    carriedUnit.rendering.iBodyFacing = rendering.iBodyFacing;
    carriedUnit.rendering.iBodyShouldFace = rendering.iBodyShouldFace;

    // clear spot
    m_map->clearShroud(position.iCell, carriedUnit.getUnitInfo().sight, iPlayer);

    m_carry.clear();      // reset this
    m_orders.completeCurrent(); // dropped

    // make it enter the structure instantly
    if (structureUnitWantsToEnter) {
        if (!structureUnitWantsToEnter->isInProcessOfBeingEnteredOrOccupiedByUnit(carriedUnit.iID)) {
            structureUnitWantsToEnter->enterStructure(carriedUnit.iID);
        }
        else {
            // still occupied (we got dropped nearby), keep heading for it instead of forgetting about it
            // (carry-all transfers to a structure are only done for refineries and repair facilities)
            carriedUnit.move_to_enter_structure(structureUnitWantsToEnter, intentForEntering(*structureUnitWantsToEnter));
        }
    }

    createCarryPuff();
}

void cUnit::dropPackageAtStarport()
{
    int iStrucId = m_map->getCellIdStructuresLayer(position.iCell);

    if (iStrucId > -1) {
        m_objects->getStructure(iStrucId)->setFrame(4); // show package on this structure
        m_objects->getStructure(iStrucId)->setAnimating(true); // keep animating
        cStarPort *starport = dynamic_cast<cStarPort *>(m_objects->getStructure(iStrucId));
        if (starport) {
            starport->setFrigateDroppedPackage(true);
        }

        // dropped the package: carry out the next order (leave the map)
        completeCurrentOrder();
        return;
    }

    // find closest Starport to deliver next (Starport got mid-way destroyed)
    cAbstractStructure *starport = findClosestAvailableStructureTypeWhereNoUnitIsHeadingTo(structureID::STARPORT);
    if (!starport) {
        // not found, die
        die(true, false);
        return;
    }
    setGoalCell(starport->getCell());
    starport->setUnitIdHeadingTowards(iID);
}

void cUnit::setDownNewUnit(const n_Drop &dropOrder, bool isWithinMapBoundaries)
{
    bool canDeployAtCell = m_map->occupied(position.iCell, iID) == false;

    if (iNewUnitType != unitTypeID::INVALID) {
        canDeployAtCell = m_map->canDeployUnitAtCell(position.iCell, iID);
    }

    if (!canDeployAtCell || !isWithinMapBoundaries) {
        // find a new spot for delivery
        updateCellXAndY();
        setGoalCell(findNewDropLocation(iNewUnitType, position.iCell));
        return;
    }

    if (iNewUnitType != unitTypeID::INVALID) {
        const s_GameEvent event {
            .eventType = eGameEventType::GAME_EVENT_CREATE_UNIT,
            .data = DeployUnitEvent {
                .iCell = position.iCell,
                .unitType = iNewUnitType,
                .iPlayer = getPlayer()->getId(),
                .bOnStart = true,
                .isReinforcement = isReinforcement,
                .moveToCell = dropOrder.unitMoveToCell
            }
        };
        m_eventEmitter->emit(event);
    }

    // now make sure this carry-all will not be drawn as having a unit:
    iNewUnitType = unitTypeID::INVALID;

    // dropped: carry out the next order (ie, leave the map)
    completeCurrentOrder();
}

void cUnit::createCarryPuff()
{
    int pufX = (pos_x() + getBmpWidth() / 2);
    int pufY = (pos_y() + getBmpHeight() / 2);
    cParticle::create(pufX, pufY, D2TM_PARTICLE_CARRYPUFF, -1, -1, m_objects, m_infos);
}

void cUnit::flyTowardsGoal()
{
    moveTimer.increment();

    int goalCellX = m_objects->getMapGeometry()->getCellX(goalCell());
    int goalCellY = m_objects->getMapGeometry()->getCellY(goalCell());

    // use this when picking something up
    if (m_carry.isCarrying() || isTransferring()) {
        int iLength = ABS_length(position.iCellX, position.iCellY, goalCellX, goalCellY);

        // 'sand dust' when nearing target and hovering over sandy terrain
        if (m_fly->approachGoal(iLength, iType == unitTypeID::FRIGATE)) {
            if (RNG::rnd(100) < 5) {
                int cellType = m_map->getCellType(position.iCell);
                if (cellType == TERRAIN_SAND ||
                        cellType == TERRAIN_SPICE ||
                        cellType == TERRAIN_HILL ||
                        cellType == TERRAIN_SPICEHILL) {
                    createCarryPuff();
                }
            }
        }
    }

    int iSlowDown = m_fly->takeSlowDown();

    cPlayerDifficultySettings *difficultySettings = getPlayer()->getDifficultySettings();
    if (moveTimer.get() < (difficultySettings->getMoveSpeed(iType, iSlowDown))) {
        return;
    }

    moveTimer.zero();

    // air units 'turn around' facing the ideal angle. But they can't turn around swiftly, only when very close.
    s_FlightStep step = FlyCapability::step(position.posX, position.posY, position.iCellX, position.iCellY,
                                            rendering.iBodyFacing, goalCellX, goalCellY);
    rendering.iBodyShouldFace = step.facingToGoal;
    rendering.iHeadFacing = step.facingToGoal;

    m_map->cellResetIdFromLayer(position.iCell, MAPID_AIR, iID);

    // the actual 'speed' is done by the delay above using moveTimer
    setPosX(step.posX);
    setPosY(step.posY);

    // Cell of unit is determined by its center
    position.iCell = m_mapCamera->getCellFromAbsolutePosition(pos_x_centered(), pos_y_centered());

    updateCellXAndY();
    m_map->cellSetIdForLayer(position.iCell, MAPID_AIR, iID);
}

void cUnit::setPosX(float newVal)
{
    float diff = newVal - position.posX;
    position.posX = newVal;
    if (boundParticleId > -1) {
        cParticle &pParticle = m_objects->getParticles()[boundParticleId];
        pParticle.addPosX(diff);
    }
}

void cUnit::setPosY(float newVal)
{
    float diff = newVal - position.posY;
    position.posY = newVal;
    if (boundParticleId > -1) {
        cParticle &pParticle = m_objects->getParticles()[boundParticleId];
        pParticle.addPosY(diff);
    }
}

void cUnit::forgetAboutUnitToPickUp()  // forget about this
{
    if (const n_Pickup *pickupOrder = m_orders.currentAs<n_Pickup>()) {
        // let the unit know it should no longer wait for us
        cUnit *pUnit = m_objects->getUnit(pickupOrder->unitId);
        if (pUnit->isValid()) {
            pUnit->m_carry.stopAwaiting(iID);
        }
    }

    // stop picking up (the drop that follows is skipped, there is nothing to drop); a carry-all that is leaving
    // the map keeps leaving
    if (m_orders.currentAs<n_Pickup>()) {
        setGoalCell(position.iCell);
        completeCurrentOrder();
    }
}

cUnit &cUnit::getUnitToPickupOrDrop() const
{
    d2tm_assert(unitToPickupOrDropId() > -1 && "cUnit::getUnitToPickupOrDrop() called without a unit to pick up or drop!");
    return *m_objects->getUnit(unitToPickupOrDropId());
}

// the unit this carry-all is picking up (from its pickup order), or else the unit it carries (-1 = none)
int cUnit::unitToPickupOrDropId() const
{
    if (const n_Pickup *pickupOrder = m_orders.currentAs<n_Pickup>()) {
        return pickupOrder->unitId;
    }
    return m_carry.carriedUnitId();
}

int cUnit::structureToEnterId() const
{
    const QueuedOrder *current = m_orders.current();
    if (const std::optional<StructureTarget> target = current ? structureTargetOf(*current) : std::nullopt) {
        return target->structure;
    }
    return -1;
}

eUnitActionIntent cUnit::intentToEnterStructure() const
{
    const QueuedOrder *current = m_orders.current();
    return current ? intentOf(*current) : eUnitActionIntent::INTENT_NONE;
}

int cUnit::attackUnitId() const
{
    const n_Attack *attackOrder = m_orders.currentAs<n_Attack>();
    return attackOrder ? attackOrder->attackUnit : -1;
}

int cUnit::attackStructureId() const
{
    const n_Attack *attackOrder = m_orders.currentAs<n_Attack>();
    return attackOrder ? attackOrder->attackStructure : -1;
}

int cUnit::attackCellId() const
{
    const n_Attack *attackOrder = m_orders.currentAs<n_Attack>();
    return attackOrder ? attackOrder->attackCell : -1;
}

void cUnit::forgetAttackTarget()
{
    if (m_orders.currentAs<n_Attack>()) {
        m_orders.completeCurrent();
    }
}

void cUnit::waitBeforeMoving(int thinkFastCycles)
{
    m_orders.waitFirst(thinkFastCycles);
}

void cUnit::stopWaiting()
{
    m_orders.stopWaiting();
}

bool cUnit::isWaiting() const
{
    return m_orders.isWaiting();
}

int cUnit::waitCycles() const
{
    return m_orders.waitCycles();
}

void cUnit::forgetStructureToEnter()
{
    if (m_orders.current() && structureTargetOf(*m_orders.current())) {
        m_orders.completeCurrent();
    }
}

cAbstractStructure *cUnit::getStructureUnitWantsToEnter() const
{
    cAbstractStructure *structureUnitWantsToEnter = nullptr;
    if (structureToEnterId() > -1) {
        structureUnitWantsToEnter = m_objects->getStructure(structureToEnterId());
        if (structureUnitWantsToEnter && !structureUnitWantsToEnter->isValid()) {
            structureUnitWantsToEnter = nullptr;
        }
    }
    return structureUnitWantsToEnter;
}

int cUnit::findNewDropLocation(unitTypeID unitTypeToDrop, int cell) const
{
    int dropLocation = m_map->findNearByValidDropLocation(cell, 4, unitTypeToDrop);
    if (dropLocation < 0) {
        dropLocation = m_map->findNearByValidDropLocation(cell, 8, unitTypeToDrop);
    }
    if (dropLocation < 0) {
        dropLocation = m_map->findNearByValidDropLocation(cell, 16, unitTypeToDrop);
    }
    return dropLocation;
}

void cUnit::shoot(int iTargetCell)
{
    // particles are rendered at the center, so do it here as well
    int iShootX = pos_x() + (getBmpWidth() / 2);
    int iShootY = pos_y() + (getBmpHeight() / 2);
    int bmp_head = convertAngleToDrawIndex(facingToInt(rendering.iHeadFacing));

    s_UnitInfo &unitInfo = getUnitInfo();
    if (unitInfo.muzzleFlash > -1) {
        const int flashId = cParticle::create(iShootX, iShootY, unitInfo.muzzleFlash, -1, bmp_head, m_objects, m_infos);
        if (flashId > -1 && unitInfo.mirrorMuzzleFlash) {
            m_objects->getParticles()[flashId].setMirrored(m_mirrorMuzzleFlash);
            m_mirrorMuzzleFlash = !m_mirrorMuzzleFlash;
        }
    }

    int bulletType = unitInfo.bulletType;
    // if secondary fire is configured properly
    if (unitInfo.fireSecondaryWithinRange > -1 && unitInfo.bulletTypeSecondary > -1) {
        if (m_objects->getMapGeometry()->distance(position.iCell, iTargetCell) <= unitInfo.fireSecondaryWithinRange) {
            bulletType = unitInfo.bulletTypeSecondary;
        }
    }


    if (bulletType < 0) return; // no bullet type to spawn

    revealWhenAttackingHumanUnitAt(iTargetCell);

    int iBull = createBullet(bulletType, position.iCell, iTargetCell, iID, -1, m_objects, m_infos, m_audioContext, m_mapCamera);

    cUnit *attackUnit = nullptr;
    if (attackUnitId() > -1) {
        attackUnit = m_objects->getUnit(attackUnitId());
        if (attackUnit && attackUnit->isValid()) {
            // allowing homing bullets towards air units from the ground
            if (iBull > -1 && attackUnit->isAirbornUnit()) {
                m_objects->getBullets()[iBull].iHoming = attackUnitId();
                m_objects->getBullets()[iBull].TIMER_homing = 200;
            }
        }
    }
}

/**
 * An attacker that fires at a unit of the human player's team shows up in the fog of war for a
 * few seconds (no permanent reveal, the fog resumes afterwards).
 */
void cUnit::revealWhenAttackingHumanUnitAt(int targetCell)
{
    constexpr int revealTicks = 30; // think() runs every ~100 ms, so 3 seconds

    cPlayer *human = m_objects->getPlayer(HUMAN);
    if (human->isSameTeamAs(getPlayer())) return;

    // the shoot cell can be scattered (launchers) or the target may have moved, so also look at
    // what this unit is actually attacking
    bool attacksHuman = false;
    if (attackUnitId() > -1) {
        cUnit *target = m_objects->getUnit(attackUnitId());
        attacksHuman = target && target->isValid() && human->isSameTeamAs(target->getPlayer());
    }
    if (!attacksHuman && attackStructureId() > -1) {
        cAbstractStructure *target = m_objects->getStructure(attackStructureId());
        attacksHuman = target && target->isValid() && human->isSameTeamAs(target->getPlayer());
    }

    cMap *map = m_objects->getMap();
    for (int targetId : {map->getCellIdUnitLayer(targetCell), map->getCellIdAirUnitLayer(targetCell)}) {
        if (attacksHuman) break;
        if (targetId < 0) continue;
        cUnit *target = m_objects->getUnit(targetId);
        attacksHuman = target->isValid() && human->isSameTeamAs(target->getPlayer());
    }

    if (attacksHuman) {
        revealTimer.reset(revealTicks);
    }
}

int cUnit::getNextCellToMoveTo()
{
    if (isAirbornUnit()) {
        if (goalCell() == position.iCell) {
            return position.iCell;
        }

        return goalCell(); // return the goal
    }

    if (movement.iPathIndex < 0) {
        return -1;
    }

    // not valid OR same location
    int nextCell = movement.iPath[movement.iPathIndex];
    if (nextCell < 0) {
        log("No valid movement.iPath[pathindex], nextCell is < 0");
        return -1;
    }

    // now, we are sure it will be another location
    return nextCell;
}

// ouch, who shot me?
void cUnit::think_hit(int iShotUnit, int iShotStructure)
{
    if (!isValid()) {
        return;
    }

    if (isDead()) {
        // I've died , so don't bother
        return;
    }

    if (isSaboteur()) {
        return;
    }

    if (iShotUnit > -1) {
        reactToBeingShotByUnit(iShotUnit);
    }
    else if (iShotStructure > -1) {
        // TODO?
    }

    turnIntoSmallerInfantryWhenHurt();
}

// a unit shot at me: fight back when I do nothing (and the AI reacts in more ways)
void cUnit::reactToBeingShotByUnit(int iShotUnit)
{
    cUnit *unitWhoShotMe = m_objects->getUnit(iShotUnit);
    if (!unitWhoShotMe || !unitWhoShotMe->isValid()) {
        return;
    }
    if (unitWhoShotMe->getPlayer()->isSameTeamAs(getPlayer())) return; // ignore friendly fire

    // an AI unit on its way to a Repair Facility keeps going instead of turning around to fight
    if (!getPlayer()->isHuman() && isHeadingForRepair()) return;

    // only act when we are doing 'nothing'...
    // a unit without a weapon (harvester, MCV) gets no attack order, it keeps doing what it did
    if (isIdle() && getUnitInfo().canAttackUnits) {
        // only auto attack back when it is not an airborn unit
        // note: guard state already takes care of scanning for air units and attacking them
        attackUnitUnlessAirborn(*unitWhoShotMe); // by default chase unit in case it is out of range
    }

    if (!getPlayer()->isHuman()) {
        aiReactToBeingShotByUnit(*unitWhoShotMe);
    }
}

void cUnit::attackUnitUnlessAirborn(const cUnit &unit)
{
    if (!unit.isAirbornUnit()) {
        attackUnit(unit.iID);
    }
}

bool cUnit::wantsToRunOver(const cUnit &unit)
{
    // only units without a weapon (harvester, MCV) attack infantry by squishing it, all others shoot it
    return canSquishInfantry() && !getUnitInfo().canAttackUnits && unit.isInfantryUnit();
}

void cUnit::aiReactToBeingShotByUnit(cUnit &unitWhoShotMe)
{
    const int unitCellWhichShotMe = unitWhoShotMe.position.iCell;

    if (isHarvester()) {
        if (unitWhoShotMe.isInfantryUnit() && !isMovingBetweenCells()) {
            // this harvester will try to run over the infantry that attacks it; unless it is full, harvesting is
            // queued behind that move, so it goes back to work afterwards
            std::optional<QueuedOrder> runOver = moveOrder(unitCellWhichShotMe, -1, eUnitActionIntent::INTENT_MOVE);
            if (runOver && !m_harvest->isFull()) {
                giveOrders({*runOver, n_Harvest{}});
            }
            else if (runOver) {
                giveOrder(*runOver);
            }
        }
        // else: under attack, retreat to base? find nearby units to help out?
        return;
    }

    const bool attacking = isAttacking();
    if (attacking) {
        aiDefendWhileAttacking(unitWhoShotMe);
        return;
    }

    if (wantsToRunOver(unitWhoShotMe)) {
        if (goalCell() != unitCellWhichShotMe) {
            double distance = 9999;
            if (goalCell() != position.iCell && isDriving()) {
                // moving towards a goal already
                distance = m_objects->getMapGeometry()->distance(position.iCell, unitCellWhichShotMe);
            }
            // found a unit closer to squish, so move towards it
            if (distance < m_objects->getMapGeometry()->distance(position.iCell, goalCell())) {
                // AI tries to run over infantry units that attack it
                move_to(unitCellWhichShotMe);
            }
        }
        return;
    }

    if (unitWhoShotMe.isAirbornUnit()) return;

    // a sandworm only fights back what it can reach (tough luck otherwise)
    if (isSandworm() && !m_map->isCellPassableForWorm(unitCellWhichShotMe)) return;

    attackUnit(unitWhoShotMe.iID);
}

// we are attacking, but when target is very far away (out of range?) then we should not attack that but defend
// ourselves
void cUnit::aiDefendWhileAttacking(cUnit &unitWhoShotMe)
{
    // a force attack on a cell is carried on
    if (attackCellId() > -1) return;

    int iDestCell = -1;
    if (attackUnitId() > -1) {
        const cUnit *unitIAttack = m_objects->getUnit(attackUnitId());
        if (unitIAttack) {
            iDestCell = unitIAttack->position.iCell;
        }
    }

    if (attackStructureId() > -1) {
        cAbstractStructure *pStructure = m_objects->getStructure(attackStructureId());
        // it can become null, so check!
        if (pStructure && pStructure->isValid()) {
            iDestCell = pStructure->getCell();
        }
    }

    if (m_objects->getMapGeometry()->distance(position.iCell, iDestCell) < getRange()) {
        // within range, don't move (just prepare retaliation fire)
        return;
    }

    // out of range unit, attack it
    if (wantsToRunOver(unitWhoShotMe)) {
        // AI tries to run over infantry units that attack it
        move_to(unitWhoShotMe.position.iCell);
    }
    else {
        // else simply shoot it
        attackUnitUnlessAirborn(unitWhoShotMe);
    }
}

// a squad turns into its single unit when on 50% damage (it is a third of the hit points
// actually). The other one of the group is left as a dead body.
void cUnit::turnIntoSmallerInfantryWhenHurt()
{
    const std::optional<unitTypeID> single = singleOfSquad(iType);
    if (!single) return;
    if (iHitPoints > (m_infos->getUnitInfo(iType).hp / 3)) return;

    // leave 2 dead bodies (of 3 ;))

    // turn into single one
    iType = *single;

    iHitPoints = m_infos->getUnitInfo(iType).hp;

    int half = 16;
    int iDieX = pos_x() + half;
    int iDieY = pos_y() + half;

    cParticle::create(iDieX, iDieY, D2TM_PARTICLE_DEADINF01, iPlayer, -1, m_objects, m_infos);

    playSoundWithDistance(m_audioContext, m_mapCamera, m_objects, soundpools::infantryDie.pick(),
                          distanceBetweenCellAndCenterOfScreen(position.iCell, m_objects, m_mapCamera));
}

void cUnit::log(const std::string &txt) const
{
    // logs unit stuff, but gives unit information
    m_objects->getPlayer(iPlayer)->log(std::format("[UNIT[{}]: type = {}(={}), iCell = {}, goalCell() = {}] '{}'",
                                     iID, iType, m_infos->getUnitInfo(iType).name, position.iCell, goalCell(), txt));
}

/**
 * Thinking, called every 100ms
 */
void cUnit::think_attack()
{
    // in a carry-all or structure, it cannot attack from there
    if (isHidden()) return;

    updateCellXAndY();

    if (isSandworm()) {
        think_attack_sandworm();
        return;
    }

    cUnit *attackUnit = nullptr;
    if (attackUnitId() > -1) {
        attackUnit = m_objects->getUnit(attackUnitId());

        // should be impossible
        if (!attackUnit) {
            actionGuard();
            return;
        }

        // no longer valid, dead, or off the map (in carryall/structure)
        if (!attackUnit->isAlive()) {
            actionGuard();
            return;
        }

        setGoalCell(attackUnit->position.iCell);
    }

    cAbstractStructure *pStructure = nullptr;
    if (attackStructureId() > -1) {
        pStructure = m_objects->getStructure(attackStructureId());
        if (pStructure && pStructure->isValid()) {
            setGoalCell(pStructure->getCell());
        }
        else {
            forgetAttackTarget();
            setGoalCell(position.iCell);
            backOnGuard();
            return;
        }

        if (pStructure->isDead()) {
            actionGuard();
            log("Destroyed structure target");
            return;
        }
    }

    if (attackCellId() > -1) {
        setGoalCell(attackCellId());

        bool isBloomOrWallTerrain =
            m_map->getCellType(attackCellId()) == TERRAIN_BLOOM || m_map->getCellType(attackCellId()) == TERRAIN_WALL;

        if (isBloomOrWallTerrain) {
            // stop attacking a spice bloom or a wall when it got destroyed
            if (m_map->getCellHealth(attackCellId()) < 0) {
                actionGuard();
                return;
            }
        }
        else {
            if (!getPlayer()->isHuman()) {
                // non human units should stop attacking the ground
                actionGuard();
                return;
            }
        }
    }

    // Distance check
    int distance = m_objects->getMapGeometry()->distance(position.iCell, goalCell());

    if (isAirbornUnit()) {
        // AIRBORN UNITS ATTACK THINKING
        int minDistance = 2;

        if (distance > minDistance && distance <= getRange()) {
            // when this function returns true, it is done firing bullets
            if (setAngleTowardsTargetAndFireBullets(distance)) {
                int randomCellFrom = m_objects->getMapGeometry()->getRandomCellFrom(goalCell(), 16);
                int rx = m_objects->getMapGeometry()->getCellX(randomCellFrom);
                int ry = m_objects->getMapGeometry()->getCellY(randomCellFrom);

                forgetAttackTarget();
                startDriving();
                setGoalCell(m_objects->getMapGeometry()->getCellWithMapDimensions(rx, ry));
            }
        }
        else {
            // stop attacking, move instead?
            forgetAttackTarget();
            startDriving();
        }

        return; // bail, air-unit attack thinking finished
    }

    if (!isMovingBetweenCells()) {
        if (distance <= getRange()) {
            setAngleTowardsTargetAndFireBullets(distance);
        }
        else {   // not within distance
            if (isAttackChase()) {
                startChasingTarget();
            }
            else {
                actionGuard();
            }
        }
    }
    else {
        if (distance > getRange()) {
            // atleast don't try to attack it
            if (isAttackChase()) {
                startChasingTarget();
            }
            else {
                actionGuard();
            }
        }
    }
}

void cUnit::think_attack_sandworm()
{
    if (attackUnitId() < 0) {
        // no attack unit
        actionGuard();
        return;
    }

    cUnit *attackUnit = m_objects->getUnit(attackUnitId());

    // should be impossible
    if (!attackUnit) {
        actionGuard();
        return;
    }

    // no longer valid, dead, or off the map (in carryall/structure)
    if (!attackUnit->isAlive()) {
        actionGuard();
        return;
    }

    // Sandworms may only chase/eat units on worm-passable terrain.
    if (!m_map->isCellPassableForWorm(attackUnit->position.iCell)) {
        actionGuard();
        return;
    }

    // update goalCell() with where the attacking unit is (chase)
    setGoalCell(attackUnit->position.iCell);

    // Only eat when the worm center is within 2 pixels of the target center.
    // Cell comparison alone allowed eating across up to a full tile width, causing
    // visual jarring (worm eating units that had visually escaped to rock).
    int dx = std::abs(pos_x_centered() - attackUnit->pos_x_centered());
    int dy = std::abs(pos_y_centered() - attackUnit->pos_y_centered());
    if (dx <= 2 && dy <= 2) {
        // Defensive guardrail: never eat on forbidden terrain.
        if (!m_map->isCellPassableForWorm(position.iCell)) {
            actionGuard();
            return;
        }

        attackUnit->die(false, false);
        unitsEaten++;
        long x = pos_x_centered();
        long y = pos_y_centered();
        cParticle::create(x, y, D2TM_PARTICLE_WORMEAT, -1, -1, m_objects, m_infos);
        playSoundWithDistance(m_audioContext, m_mapCamera, m_objects, getUnitInfo().eatSound, distanceBetweenCellAndCenterOfScreen(position.iCell, m_objects, m_mapCamera));
        actionGuard();
        waitBeforeMoving((1000/5) * 4); // wait for 4 seconds before moving again
        guardTimer.reset((1000/5) * 4); // timer guard works other way around..

        if (unitsEaten >= getUnitInfo().appetite) {
            // let worm die (and respawn later)
            iHitPoints = getUnitInfo().dieWhenLowerThanHP;
            takeDamage(1); // get below the thresh-hold to die/vanish
        }
        else {
            guardTimer.reset((1000/5) * ((5*unitsEaten) + RNG::rnd((20*unitsEaten))));
        }

        Logger::debug(COMP_UNITS, "cUnit::think_attack_sandworm", "eaten unit. Units eaten {}, TIMER_guard {}", unitsEaten, guardTimer.get());
        return;
    }

    startChasingTarget();
    return;
}

void cUnit::actionGuard()
{
    backOnGuard();
    forgetAttackTarget();
}

Facing cUnit::getFaceAngleToCell(int cell) const
{
    int d = fDegrees(position.iCellX, position.iCellY, m_objects->getMapGeometry()->getCellX(cell), m_objects->getMapGeometry()->getCellY(cell));
    return facingFromInt(faceAngle(d)); // get the angle
}

void cUnit::startChasingTarget()
{
    if (attackStructureId() > -1) {
        setChasing(true);
        // a structure does not move, so don't need to re-calculate path?
//        forgetAboutCurrentPathAndPrepareToCreateNewOne();
    }
    else if (attackUnitId() > -1) {
        cUnit *attackUnit = m_objects->getUnit(attackUnitId());
        // chase unit, but only when ground unit
        if (!attackUnit->isAirbornUnit()) {
            setChasing(true);
            // only think of new path when our target moved
            if (attackUnit->getCell() != goalCell()) {
                forgetAboutCurrentPathAndPrepareToCreateNewOne();
            }
        }
        else {
            // do not chase air units, very ... inconvenient
            backOnGuard();
            setGoalCell(position.iCell);
            forgetAboutCurrentPathAndPrepareToCreateNewOne();
        }
    }
    else if (attackCellId() > -1) {
        setChasing(true);
    }
}

bool cUnit::setAngleTowardsTargetAndFireBullets(int distance)
{
    s_UnitInfo &unitType = getUnitInfo();
    // in range , fire and such

    // Facing
    Facing angle = getFaceAngleToCell(goalCell());

    rendering.iBodyShouldFace = angle;
    rendering.iHeadShouldFace = angle;

    if (rendering.iBodyShouldFace == rendering.iBodyFacing && rendering.iHeadShouldFace == rendering.iHeadFacing) {

        attackTimer.increment();
        if (attackTimer.get() >= unitType.attack_frequency) {
            int shootCell = goalCell();

            if (iType == unitTypeID::LAUNCHER || iType == unitTypeID::DEVIATOR) {
                if (distance < unitType.range) {
                    int dx = m_objects->getMapGeometry()->getCellX(shootCell);
                    int dy = m_objects->getMapGeometry()->getCellY(shootCell);

                    int inaccuracy = ((unitType.range - distance) / 3) + 1; // at 'perfect' range, we always have a inaccuracy of 1 at minimum

                    dx -= inaccuracy;
                    dx += RNG::rnd((inaccuracy * 2)+1); // we need + 1, because it is 'until'

                    dy -= inaccuracy;
                    dy += RNG::rnd((inaccuracy * 2)+1); // we need + 1, because it is 'until'

                    shootCell = m_objects->getMapGeometry()->getCellWithMapDimensions(dx, dy);
                }
            }

            // first bullet
            if (attackTimer.get() == unitType.attack_frequency) {
                shoot(shootCell);
            }

            bool canFireTwice = unitType.fireTwice && getHealthNormalized() > unitType.fireTwiceHpThresholdFactor;
            if (!canFireTwice) {
                attackTimer.zero();
                return true;
            }
            else {
                int secondShotTimeLimit = unitType.next_attack_frequency < 0 ?
                                          unitType.attack_frequency + (unitType.attack_frequency / 4)
                                          :
                                          unitType.attack_frequency + unitType.next_attack_frequency;

                if (attackTimer.get() > secondShotTimeLimit) {
                    shoot(shootCell);
                    attackTimer.zero();
                    return true;
                }
            }
        }
    }
    return false;
}

int cUnit::getRange() const
{
    return getUnitInfo().range;
}

int cUnit::getSight() const
{
    return getUnitInfo().sight;
}

s_UnitInfo &cUnit::getUnitInfo() const
{
    return m_infos->getUnitInfo(iType);
}

// thinking about movement (called every 5 ms)
// called when ACTION_CHASE or ACTION_MOVE
void cUnit::thinkFast_move()
{
    if (!isValid()) {
        d2tm_assert(false && "Expected to have a valid unit calling thinkFast_move()");
    }

    if (isSandworm() && m_settings->isDisableWormAi()) {
        return; // skip
    }

    // this is about non-aircraft only, so bail for aircraft units
    if (isAirbornUnit()) {
        return;
    }

    // it is a unit that is temporarily not available on the map (picked up by carry-all for instance, or
    // within a structure)
    if (isHidden()) {
        return;
    }

    // a unit between two cells first completes its step onto its next cell (#1885): a wait, a new goal or a blocked
    // next cell are only looked at once it stands on a whole cell, so it never stops between two cells
    if (isMovingBetweenCells()) {
        stepTowardsNextCell();
        return;
    }

    if (isWaiting()) {
        return;
    }

    // a carry-all is on its way to pick us up; it can only do so when we stand still on a cell
    if (m_carry.isAwaitingCarryAll()) return;

    // when there is a valid goal cell (differs), then we go further
    if (goalCell() == position.iCell) {
        backOnGuard(); // do nothing
        forgetAboutCurrentPathAndPrepareToCreateNewOne();
        return;
    }

    // on a whole cell: pick the next cell to move to
    movement.iNextCell = getNextCellToMoveTo();
    if (movement.iNextCell < 0) {
        forgetAboutCurrentPathAndPrepareToCreateNewOne(0);
        createPathToGoal();
        return;
    }

    // Update the 'should' facing (ideal facing) of body and head.
    rendering.iBodyShouldFace = getFaceAngleToCell(movement.iNextCell);
    rendering.iHeadShouldFace = getFaceAngleToCell(goalCell());

    const int idOfUnitAtNextCell = m_map->getCellIdUnitLayer(movement.iNextCell);
    const int idOfStructureAtNextCell = m_map->getCellIdStructuresLayer(movement.iNextCell);

    const eStructureAtNextCell structureAtNextCell = approachStructureAtNextCell(idOfStructureAtNextCell);
    if (structureAtNextCell == eStructureAtNextCell::ORDER_CHANGED) return;

    bool blocked = isBlockedByUnit(idOfUnitAtNextCell) ||
                   structureAtNextCell == eStructureAtNextCell::BLOCKS ||
                   isBlockedByTerrain(movement.iNextCell);

    // TODO: this "thinkFast_move" thing should be abstracted somewhere, so that "occupied" becomes an abstraction
    // as well and thus this kind of hack can be prevented.
    if (isSandworm()) {
        blocked = !m_map->isCellPassableForWorm(movement.iNextCell);
    }

    if (blocked) {
        waitOrFindWayAroundBlockedNextCell(idOfUnitAtNextCell, idOfStructureAtNextCell);
        return;
    }

    stepTowardsNextCell();
}

void cUnit::stepTowardsNextCell()
{
    rendering.iBodyShouldFace = getFaceAngleToCell(movement.iNextCell);
    updateCellXAndY();

    if (rendering.iBodyShouldFace != rendering.iBodyFacing) return;

    eUnitMoveToCellResult result = moveToNextCellLogic();
    if (result == eUnitMoveToCellResult::MOVERESULT_AT_GOALCELL ||
            result == eUnitMoveToCellResult::MOVERESULT_AT_CELL) {
        enterStructureAtMyCell();
    }
}

void cUnit::createPathToGoal()
{
    int iResult = m_pathFinder->createPath(iID); // do not take units into account yet
    log(std::format("Create path ... result = {}", iResult));

    if (iResult >= 0) return;

    if (isBoxedIn()) {
        // keep the order: a carry-all rescues this unit, after which it carries on
        waitBeforeMoving(100);
        return;
    }

    if (iResult == -1) {
        if (findAlternativeForUnreachableGoal()) return;
    }
    else if (iResult == -2) {
        // we have a problem here, units/stuff around us blocks the unit
        log("Units surround me, what to do?");
    }
    else if (iResult == -3) {
        log("I just failed, ugh");
    }

    movement.iPathFails++;
    if (movement.iPathFails > 2) {
        giveUpCreatingPath();
    }
}

bool cUnit::findAlternativeForUnreachableGoal()
{
    // Check why, is our goal cell occupied?
    int uID = m_map->getCellIdUnitLayer(goalCell());
    int sID = m_map->getCellIdStructuresLayer(goalCell());

    if (uID > -1 && uID != iID) {
        // occupied by another unit, find a goal cell near to it
        int iNewGoal = m_pathFinder->returnCloseGoal(goalCell(), position.iCell, iID);

        if (iNewGoal == goalCell()) {
            // same goal, cant find new, stop
            setGoalCell(position.iCell);
            log("Could not find alternative goal");
            movement.iPathIndex = -1;
            movement.iPathFails = 0;
            return true;
        }

        setGoalCell(iNewGoal);
        waitBeforeMoving(RNG::rnd(20));
        log("Found alternative goal");
        return true;
    }

    if (sID > -1 && structureToEnterId() > -1 && structureToEnterId() != sID) {
        log("Want to enter structure, yet ID's do not match");
        log("Resetting structure id and such to redo what i was doing?");
        forgetStructureToEnter();
        setGoalCell(position.iCell);
        movement.iPathIndex = -1;
        movement.iPathFails = 0;
        return false;
    }

    if (sID > -1 && structureToEnterId() > -1 && sID == structureToEnterId()) {
        log("Path failed toward target structure; will retry.");
        return false;
    }

    log("Something else blocks path, but goal itself is not occupied.");
    setGoalCell(position.iCell);
    movement.iPathIndex = -1;
    movement.iPathFails = 0;
    forgetStructureToEnter();

    // random move around
    int iF = cUnit::freeAroundMove(iID, m_objects);
    if (iF > -1) {
        move_to(iF);
    }
    return false;
}

void cUnit::giveUpCreatingPath()
{
    // notify that we can't create path, we should do something about this?
    // at this point we can still ready unit state about path goal, etc.
    const s_GameEvent event {
        .eventType = eGameEventType::GAME_EVENT_CANNOT_CREATE_PATH,
        .data = CommonEvent {
            .entityType = eBuildType::UNIT,
            .entityID = iID,
            .player = getPlayer(),
            .entitySpecificType = std::to_underlying(iType),
            .atCell = position.iCell,
            .isReinforce = isReinforcement
        }
    };
    m_eventEmitter->emit(event);

    // stop trying - forget about path stuff
    setGoalCell(position.iCell);
    movement.iPathFails = 0;
    movement.iPathIndex = -1;
    if (!isWaiting()) {
        waitBeforeMoving(100);
    }
}

bool cUnit::isBlockedByUnit(int unitId)
{
    if (unitId < 0 || unitId == iID) return false;

    // an enemy infantry unit does not block me when I can squish it
    if (!canSquishInfantry()) return true;
    cUnit *unitAtCell = m_objects->getUnit(unitId);
    return !(unitAtCell->isValid() && !unitAtCell->getPlayer()->isSameTeamAs(getPlayer()) && unitAtCell->isInfantryUnit());
}

bool cUnit::isBlockedByTerrain(int cell)
{
    int cellType = m_map->getCellType(cell);
    if (cellType == TERRAIN_WALL) return true;
    return cellType == TERRAIN_MOUNTAIN && !isInfantryUnit();
}

eStructureAtNextCell cUnit::approachStructureAtNextCell(int structureId)
{
    if (structureId < 0) return eStructureAtNextCell::NONE;

    // not intended to go into this structure, so it blocks
    if (structureToEnterId() < 0 || structureToEnterId() != structureId) return eStructureAtNextCell::BLOCKS;

    cAbstractStructure *pStructure = m_objects->getStructure(structureId);
    if (!pStructure || !pStructure->isValid()) return eStructureAtNextCell::BLOCKS;

    if (m_orders.currentAs<n_ReturnToRefinery>() || m_orders.currentAs<n_Repair>()) {
        return approachStructureThatHoldsOneUnit(pStructure);
    }

    if (m_orders.currentAs<n_Capture>()) {
        if (pStructure->getPlayer()->isSameTeamAs(getPlayer())) {
            // nothing to capture (anymore), stop here
            forgetStructureToEnter();
            setGoalCell(position.iCell);
            movement.iNextCell = position.iCell;
            waitBeforeMoving(100); // we wait
            return eStructureAtNextCell::ORDER_CHANGED;
        }
        return eStructureAtNextCell::ENTER;
    }

    return eStructureAtNextCell::BLOCKS;
}

eStructureAtNextCell cUnit::approachStructureThatHoldsOneUnit(cAbstractStructure *pStructure)
{
    // repair/spice unloading structures can only 'contain' ONE unit. So if it is occupied, find another.
    bool findAlternativeStructure = false;
    const eUnitActionIntent intent = intentToEnterStructure();

    // another unit is entering this structure (or it is occupied)
    if (pStructure->isInProcessOfBeingEnteredOrOccupiedByUnit(iID)) {
        findAlternativeStructure = true;
    }
    else {
        // start entering the structure at next cell
        pStructure->startEnteringStructure(iID);
        deselect();
    }

    // TODO: this should be done via events (EVENT_CAPTURED? and then make unit choose different structure)
    if (!pStructure->getPlayer()->isSameTeamAs(getPlayer())) { // no longer of my team
        findAlternativeStructure = true;
    }

    if (!findAlternativeStructure) return eStructureAtNextCell::ENTER;

    // find alternative structure type nearby
    const sFindBestStructureResult &result = findBestStructureCandidateToHeadTo(pStructure->getType());
    cAbstractStructure *candidate = result.structure;
    if (candidate && candidate->getStructureId() != structureToEnterId()) {
        move_to_enter_structure(candidate, intent);
    }
    else {
        // wait, maybe we can enter later!
        waitBeforeMoving(100);
    }
    return eStructureAtNextCell::ORDER_CHANGED;
}

void cUnit::waitOrFindWayAroundBlockedNextCell(int idOfUnitAtNextCell, int idOfStructureAtNextCell)
{
    if (movement.iNextCell == goalCell()) {
        // it is our goal cell, close enough
        setGoalCell(position.iCell);
        forgetAboutCurrentPathAndPrepareToCreateNewOne();
        return;
    }

    if (idOfStructureAtNextCell < 0 && idOfUnitAtNextCell > -1) {
        // a unit is standing in our way; when it is driving, wait for it, perhaps it will clear our way
        cUnit *unitOccupyingNextCell = m_objects->getUnit(idOfUnitAtNextCell);
        if (unitOccupyingNextCell->isValid() &&
                !unitOccupyingNextCell->isWaiting() &&
                unitOccupyingNextCell->isDriving() &&
                unitOccupyingNextCell->goalCell() != unitOccupyingNextCell->position.iCell) {
            waitBeforeMoving(50);
            return;
        }
    }

    // blocked by a structure, terrain or a unit that has no intention to move away: create a path around it
    forgetAboutCurrentPathAndPrepareToCreateNewOne();
}

void cUnit::enterStructureAtMyCell()
{
    // we wanted to enter this structure
    const int structureId = structureToEnterId();
    if (structureId < 0 || m_map->getCellIdStructuresLayer(position.iCell) != structureId) return;

    cAbstractStructure *pStructure = m_objects->getStructure(structureId);
    if (!pStructure || !pStructure->isValid()) return;

    if (m_orders.currentAs<n_Repair>() || m_orders.currentAs<n_ReturnToRefinery>()) {
        // only when this structure is not occupied
        if (!pStructure->isInProcessOfBeingEnteredOrOccupiedByUnit(iID)) {
            pStructure->enterStructure(iID);
        }
        return;
    }

    if (!m_orders.currentAs<n_Capture>() && !m_orders.currentAs<n_MoveToStructure>()) return;

    if (canAttackOnEnterStructure()) {
        pStructure->damage(getUnitInfo().damageOnEnterStructure, iID, eBuildType::UNIT);
        die(true, false);
    }
    else if (pStructure->getHitPoints() < pStructure->getCaptureHP()) {
        // make structure switch sides
        pStructure->getsCapturedBy(getPlayer());
        die(false, false);
    }
    else {
        // damage before die(), so this unit is still valid to credit as origin
        pStructure->damage(getUnitInfo().damageOnEnterStructure, iID, eBuildType::UNIT);
        die(true, false);
    }
}

/**
 * This moves a unit to a new cell, (pixel by pixel).
 */
eUnitMoveToCellResult cUnit::moveToNextCellLogic()
{
    // the pixel step towards the next cell: -1, 0 or 1 on each axis
    const int stepX = std::clamp(m_objects->getMapGeometry()->getCellX(movement.iNextCell) - position.iCellX, -1, 1);
    const int stepY = std::clamp(m_objects->getMapGeometry()->getCellY(movement.iNextCell) - position.iCellY, -1, 1);

    moveTimer.increment();


    // Influenced by the terrain type
    int cellType = m_map->getCellType(position.iCell);
    int iSlowDown = m_map->getCellSlowDown(position.iCell);

    cPlayerDifficultySettings *difficultySettings = m_objects->getPlayer(iPlayer)->getDifficultySettings();
    if (moveTimer.get() < ((difficultySettings->getMoveSpeed(iType, iSlowDown)))) {
        return eUnitMoveToCellResult::MOVERESULT_SLOWDOWN; // get out
    }

    moveTimer.zero();

    // from here on, set the map id, so no other unit can take its place
    if (groundMapIdLayer() == MAPID_UNITS) {
        logIfInvalidWhenWrittenToCell("move to next cell", movement.iNextCell);
    }
    m_map->cellSetIdForLayer(movement.iNextCell, groundMapIdLayer(), iID);

    // 100% on cell, no offset
    if (!isMovingBetweenCells()) {
        leaveTracks(cellType, stepX, stepY);
    }

    // movement in pixels
    setPosX(position.posX + stepX);
    setPosY(position.posY + stepY);

    if (isInfantryUnit()) {
        animateInfantryStep();
    }

    if (isMovingBetweenCells()) {
        return eUnitMoveToCellResult::MOVERESULT_BUSY_MOVING;
    }
    return arriveAtNextCell(iSlowDown);
}

int cUnit::groundMapIdLayer() const
{
    return isSandworm() ? MAPID_WORMS : MAPID_UNITS;
}

void cUnit::animateInfantryStep()
{
    if (frameTimer.incrementUntil(3)) {
        rendering.iFrame++;
        if (rendering.iFrame > 3)
            rendering.iFrame = 0;
    }
}

eUnitMoveToCellResult cUnit::arriveAtNextCell(int slowDown)
{
    if (isChasing()) {
        resumeAttackAfterChaseStep();
    }

    m_map->cellResetIdFromLayer(position.iCell, groundMapIdLayer(), iID);

    setCell(movement.iNextCell);
    movement.iPathIndex++;
    movement.iPathFails = 0; // we change this to 0... every cell

    updateCellXAndY();

    if (canSquishInfantry()) {
        squishInfantryAtMyCell();
    } else if (canBeSquished() && getSquishedByUnitAtMyCell()) {
        return eUnitMoveToCellResult::MOVERESULT_DIED; // die() re-initialized us, don't touch this unit anymore
    }

    revealAroundMe();

    if (isCarried()) {
        log("A carry all is after me...");
        // wait longer for the carry-all to arrive before thinking of a new path
        forgetAboutCurrentPathAndPrepareToCreateNewOne(10000);
        return eUnitMoveToCellResult::MOVERESULT_WAIT_FOR_CARRYALL;
    }

    if (position.iCell == goalCell()) {
        return eUnitMoveToCellResult::MOVERESULT_AT_GOALCELL;
    }

    waitBeforeMoving(2 + ((getUnitInfo().speed + slowDown) * 3));
    return eUnitMoveToCellResult::MOVERESULT_AT_CELL;
}

void cUnit::setChasing(bool chasing)
{
    n_Attack *attackOrder = m_orders.currentAs<n_Attack>();
    if (!attackOrder) {
        logPreBug("setChasing", "no attack order to chase for (before, the unit had the action CHASE anyway)");
        return;
    }
    attackOrder->chasing = chasing;
    // a unit that took a chase step goes on chasing, also when its order said to give up when out of range
    if (!chasing) {
        if (!attackOrder->chaseWhenOutOfRange) {
            logPreBug("setChasing", "an attack order that gave up when out of range is made a chasing one");
        }
        attackOrder->chaseWhenOutOfRange = true;
    }
}

void cUnit::resumeAttackAfterChaseStep()
{
    // next time we think, will be checking for distance, etc
    if (attackUnitId() > -1) {
        cUnit *attackUnit = m_objects->getUnit(attackUnitId());
        if (attackUnit && attackUnit->isValid()) {
            setChasing(false);
            if (attackUnit->getCell() != goalCell()) {
                forgetAboutCurrentPathAndPrepareToCreateNewOne(0);
            }
        }
    }
    else if (attackStructureId() > -1 || attackCellId() > -1) {
        // structure/cell targets also need to resume attack mode after each chase step
        setChasing(false);
    }
}

void cUnit::squishInfantryAtMyCell()
{
    // perhaps this could be sped up if we had more than 1 unit on a cell possible (for now we don't have
    // this). An alternative is to have a function return per 'segment' the units within it (so we don't need to
    // iterate over all units)
    for (int iq = 0; iq < m_objects->getUnitsSize(); iq++) {
        cUnit *potentialDeadUnit = m_objects->getUnit(iq);
        if (iq == iID) continue; // skip self
        if (!potentialDeadUnit->isValid()) continue;
        if (potentialDeadUnit->position.iCell != position.iCell) continue; // not on my cell
        if (!potentialDeadUnit->canBeSquished()) continue;
        if (potentialDeadUnit->isHidden()) continue; // in a carry-all or structure: not on the map, so not under us

        if (potentialDeadUnit->isSaboteur()) {
            takeDamage(potentialDeadUnit->getUnitInfo().damageOnEnterStructure);
        }

        potentialDeadUnit->die(false, true, iID, eBuildType::UNIT);
    }
}

bool cUnit::getSquishedByUnitAtMyCell()
{
    // Counterpart of squishInfantryAtMyCell(): a squisher only crushes what is on its cell when it arrives, so when
    // we arrive second on a cell that a squisher already took, we must be crushed too. Otherwise we would share the cell.
    for (int iq = 0; iq < m_objects->getUnitsSize(); iq++) {
        cUnit *squisher = m_objects->getUnit(iq);
        if (iq == iID) continue; // skip self
        if (!squisher->isValid()) continue;
        if (squisher->position.iCell != position.iCell) continue; // not on my cell
        if (!squisher->canSquishInfantry()) continue;
        if (squisher->isHidden()) continue;

        if (isSaboteur()) {
            squisher->takeDamage(getUnitInfo().damageOnEnterStructure);
        }

        die(false, true, squisher->iID, eBuildType::UNIT);
        return true;
    }
    return false;
}

void cUnit::revealAroundMe()
{
    if (iPlayer == AI_CPU5 && m_objects->getPlayer(HUMAN)->isHouse(houseID::ATREIDES)) {
        // TODO: make this work for all allied forces
        // hackish way to get Fog of war clearance by allied fremen units (super weapon).
        m_map->clearShroud(position.iCell, m_infos->getUnitInfo(iType).sight, HUMAN);
    }

    m_map->clearShroud(position.iCell, m_infos->getUnitInfo(iType).sight, iPlayer);
}

void cUnit::leaveTracks(int cellType, int stepX, int stepY)
{
    // only vehicles leave tracks, and only in sand
    if (!isValid() || isHidden()) return;
    if (!m_objects->getMapGeometry()->isWithinBoundaries(position.iCell)) return;
    if (isInfantryUnit() || isSandworm()) return;
    if (cellType == TERRAIN_ROCK || cellType == TERRAIN_MOUNTAIN || cellType == TERRAIN_WALL || cellType == TERRAIN_SLAB) return;
    if (stepX == 0 && stepY == 0) return; // not moving to another cell

    int trackType = D2TM_PARTICLE_TRACK_HOR;
    if (stepX == 0) {
        trackType = D2TM_PARTICLE_TRACK_VER;
    }
    else if (stepY != 0) {
        // DIA runs from top-left to bottom-right, DIA2 from top-right to bottom-left
        trackType = stepX == stepY ? D2TM_PARTICLE_TRACK_DIA : D2TM_PARTICLE_TRACK_DIA2;
    }
    cParticle::create(pos_x() + 16, pos_y() + 16, trackType, -1, -1, m_objects, m_infos);
}

int cUnit::pos_y_centered()
{
    return pos_y() + 16;
}

int cUnit::pos_x_centered()
{
    return pos_x() + 16;
}

/**
 * Clears the created path, resets next-cell to current cell. Sets timer to wait to <timeToWait>. So that
 * after that the unit will think of a new path to create.
 */
void cUnit::forgetAboutCurrentPathAndPrepareToCreateNewOne(int timeToWait)
{
    std::fill(std::begin(movement.iPath), std::end(movement.iPath), -1);
    std::fill(std::begin(movement.waypointCells), std::end(movement.waypointCells), -1);
    movement.iPathIndex = -1;
    waitBeforeMoving(timeToWait);
}

bool cUnit::isInfantryUnit() const
{
    return m_infos->getUnitInfo(iType).infantry;
}

bool cUnit::isWheelUnit() const
{
    return (iType == unitTypeID::TRIKE || iType == unitTypeID::RAIDER || iType == unitTypeID::RAIDERQUAD || iType == unitTypeID::QUAD);
}

bool cUnit::isTankUnit() const
{
    return (iType == unitTypeID::TANK || iType == unitTypeID::SIEGETANK || iType == unitTypeID::DEVASTATOR || iType == unitTypeID::SONICTANK);
}

bool cUnit::isLauncherUnit() const
{
    return iType == unitTypeID::LAUNCHER || iType == unitTypeID::DEVIATOR;
}

cUnit::cUnit()
{
    mission = -1;
    init(-1);
}

cUnit::~cUnit()
{
}

/**
 * Poor man solution to frequently update the dimensions of unit, better would be using events?
 * (onMove, onViewportMove, onViewportZoom?)
 */
void cUnit::thinkFast_position()
{
    // keep updating dimensions
    dimensions.move(draw_x(), draw_y());
    if (m_mapCamera) {
        dimensions.resize(m_mapCamera->factorZoomLevel(getBmpWidth()),
                          m_mapCamera->factorZoomLevel(getBmpHeight()));
    }
}

bool cUnit::isMovingBetweenCells()
{
    // when not perfectly divisible then it is 'between' cells.
    return (static_cast<int>(position.posX)) % TILESIZE_WIDTH_PIXELS != 0 || (static_cast<int>(position.posY)) % TILESIZE_HEIGHT_PIXELS != 0;
}

bool cUnit::isDamaged()
{
    return iHitPoints < getUnitInfo().hp;
}

void cUnit::setMaxHitPoints()
{
    iHitPoints = getUnitInfo().hp;
}

bool cUnit::canSquishInfantry()
{
    return getUnitInfo().squish;
}

bool cUnit::canBeSquished()
{
    return getUnitInfo().canBeSquished;
}

cPlayer *cUnit::getPlayer()
{
    return m_objects->getPlayer(iPlayer);
}

bool cUnit::isSaboteur()
{
    return iType == unitTypeID::SABOTEUR;
}

bool cUnit::canAttackOnEnterStructure()
{
    return getUnitInfo().attackIsEnterStructure;
}

void cUnit::move_to_and_stay(int iGoalCell)
{
    move_to(iGoalCell);
    if (m_harvest) {
        m_harvest->stayAtGoalCell(true);
    }
}

void cUnit::move_to(int iGoalCell)
{
    eUnitActionIntent intent = eUnitActionIntent::INTENT_MOVE;

    int structureID = -1;
    if (iGoalCell > -1) {
        structureID = m_map->getCellIdStructuresLayer(iGoalCell);
    }

    if (structureID > -1) {
        cAbstractStructure *pStructure = m_objects->getStructure(structureID);
        if (pStructure && pStructure->isValid()) {
            bool friendlyStructure = getPlayer()->isSameTeamAs(pStructure->getPlayer());
            if (friendlyStructure) {
                if (isInfantryUnit()) {
                    structureID = -1; // reset back, we don't allow capturing own/allied buildings
                }
                else if (isHarvester()) {
                    if (pStructure->getType() == structureID::REFINERY) {
                        intent = eUnitActionIntent::INTENT_RETURN_TO_REFINERY;
                    }
                    else if (pStructure->getType() == structureID::REPAIR) {
                        intent = eUnitActionIntent::INTENT_REPAIR;
                    }
                }
                else {
                    if (pStructure->getType() == structureID::REPAIR) {
                        intent = eUnitActionIntent::INTENT_REPAIR;
                    }
                }
            }
            else {
                // a plain move order never enters (captures) an enemy structure, also not when the ordered cell is
                // hidden by shroud (#1905): the unit moves and stands guard once it cannot get closer
                structureID = -1;
            }
        }
    }

    move_to(iGoalCell, structureID, intent);
}

void cUnit::setCell(int cll)
{
    this->position.iCell = cll;
    setPosX(m_objects->getMapGeometry()->getAbsoluteXPositionFromCell(cll));
    setPosY(m_objects->getMapGeometry()->getAbsoluteYPositionFromCell(cll));
}

void cUnit::assignMission(int aMission)
{
    log(std::format("I'm being assigned to mission {} (prev mission was {})", aMission, mission));
    mission = aMission;
}

bool cUnit::isAssignedAnyMission()
{
    return mission > -1;
}

bool cUnit::isAssignedMission(int aMission)
{
    return mission == aMission;
}

void cUnit::unAssignMission()
{
    mission = -1;
}

int cUnit::getPlayerId() const
{
    return iPlayer;
}

unitTypeID cUnit::getType() const
{
    return iType;
}

std::string cUnit::eUnitActionIntentString(eUnitActionIntent intent)
{
    switch (intent) {
        case eUnitActionIntent::INTENT_CAPTURE:
            return "INTENT_CAPTURE";
        case eUnitActionIntent::INTENT_MOVE:
            return "INTENT_MOVE";
        case eUnitActionIntent::INTENT_ATTACK:
            return "INTENT_ATTACK";
        case eUnitActionIntent::INTENT_NONE:
            return "INTENT_NONE";
        case eUnitActionIntent::INTENT_REPAIR:
            return "INTENT_REPAIR";
        case eUnitActionIntent::INTENT_RETURN_TO_REFINERY:
            return "INTENT_RETURN_TO_REFINERY";
        default:
            d2tm_assert(false);
            break;
    }
    return "";
}

/**
 * Returns true when a unit is surrounded by things that cant move, ie structures or terrain.
 * @return
 */
bool cUnit::isUnableToMove()
{
    if (m_map->occupied(m_objects->getMapGeometry()->getCellLeft(position.iCell), iID) &&
            m_map->occupied(m_objects->getMapGeometry()->getCellRight(position.iCell), iID) &&
            m_map->occupied(m_objects->getMapGeometry()->getCellAbove(position.iCell), iID) &&
            m_map->occupied(m_objects->getMapGeometry()->getCellBelow(position.iCell), iID) &&
            m_map->occupied(m_objects->getMapGeometry()->getCellLowerLeft(position.iCell), iID) &&
            m_map->occupied(m_objects->getMapGeometry()->getCellLowerRight(position.iCell), iID) &&
            m_map->occupied(m_objects->getMapGeometry()->getCellUpperRight(position.iCell), iID) &&
            m_map->occupied(m_objects->getMapGeometry()->getCellUpperLeft(position.iCell), iID)) {
        return true;
    }

    return false;
}

void cUnit::move_to_enter_structure(cAbstractStructure *pStructure, eUnitActionIntent intent)
{
    if (!pStructure) return;
    if (!pStructure->isValid()) return;

    // found a candidate, claim it when no unit heads towards it. Else (more units than available structures are
    // heading towards the same structure) we head for it anyway, the code that deals with "entering a structure"
    // deals with any possibly already occupied structure.
    if (!pStructure->hasUnitHeadingTowards() && !pStructure->hasUnitWithin()) {
        pStructure->unitHeadsTowardsStructure(iID);
    }
    move_to(pStructure->getRandomStructureCell(), pStructure->getStructureId(), intent);
}

sFindBestStructureResult cUnit::findBestStructureCandidateToHeadTo(structureID structureType)
{
    cAbstractStructure *candidate = findClosestAvailableStructureTypeWhereNoUnitIsHeadingTo(structureType);
    // TODO: we could do this even better, by scanning the structures once. Remembering distance and a 'state'
    // so to speak, ie "AVAILABLE, NOT AVAILABLE, ALREADY_HEADING", etc. That way we only need to scan once, and don't
    // need to call these functions multiple times. Also, the logic could be more smart then which (distance) to pick.
    // but for now settle with this - as I want 0.6.0 get done at some point. So deliberately deferring the optimisation
    // in favor of getting things done.
    if (candidate) {
        return sFindBestStructureResult {
            .structure = candidate,
            .reason = eFindBestStructureResultReason::FREE_STRUCTURE
        };
    }

    candidate = findClosestAvailableStructureType(structureType);
    if (candidate) {
        // a structure is found that is free, but another unit is heading towards it.
        return sFindBestStructureResult {
            .structure = candidate,
            .reason = eFindBestStructureResultReason::OTHER_UNIT_ALSO_HEADS_TOWARDS_STRUCTURE
        };
    }

    candidate = findClosestStructureType(structureType);

    // a structure is found, but it is occupied
    if (candidate) {
        return sFindBestStructureResult {
            .structure = candidate,
            .reason = eFindBestStructureResultReason::OCCUPIED
        };
    }

    return sFindBestStructureResult {
        .structure = nullptr,
        .reason = eFindBestStructureResultReason::NO_RESULT
    };
}

eHeadTowardsStructureResult cUnit::findBestStructureCandidateAndHeadTowardsItOrWait(
    structureID structureType,
    bool allowCarryallTransfer,
    eUnitActionIntent actionIntent)
{
    rendering.iFrame = 0; // stop animating
    d2tm_assert(structureType != structureID::INVALID);

    // a unit inside a carry-all goes nowhere by itself, and must not get a second carry-all (#1830)
    if (isCarried()) return eHeadTowardsStructureResult::NOOP_ALREADY_BUSY;

    if (intentToEnterStructure() == actionIntent) {
        // same intent, so ignore?
        return eHeadTowardsStructureResult::NOOP_ALREADY_BUSY;
    }

    log(std::format("cUnit::findBestStructureCandidateAndHeadTowardsItOrWait - Going to look for a [{}]",
                    m_infos->getStructureInfo(structureType).name));

    const sFindBestStructureResult &result = findBestStructureCandidateToHeadTo(structureType);

    // No structure found, so bail
    if (result.reason == eFindBestStructureResultReason::NO_RESULT) {
        pauseThinking(THINK_PAUSE_NO_STRUCTURE_FOUND);
        return eHeadTowardsStructureResult::FAILED_NO_STRUCTURE_AVAILABLE;
    }

    cAbstractStructure *pStructure = result.structure;
    d2tm_assert(pStructure && "Expected to have a valid pStructure pointer here");

    if (allowCarryallTransfer) {
        // TODO: Don't use cell based, but abs coordinates (pixel based) and use center
        int destCell = pStructure->getCell() + 2; // + 2 because refinery 'pad' is there.

        // try to get a carry-all to help when a bit bigger distance
        int distanceWeAllowDriving = 4;
        if (m_objects->getMapGeometry()->distance(position.iCell, destCell) > distanceWeAllowDriving) {
            if (findAndOrderCarryAllToBringMeToStructureAtCell(pStructure, destCell, actionIntent)) {
                return eHeadTowardsStructureResult::SUCCESS_AWAITING_CARRYALL;
            }
        }
    }

    // no Carry-all found/required, or we are close enough to drive
    move_to_enter_structure(pStructure, actionIntent);
    stopWaiting();
    return eHeadTowardsStructureResult::SUCCESS_RETURNING;
}

bool cUnit::findAndOrderCarryAllToBringMeToStructureAtCell(cAbstractStructure *candidate, int destCell, eUnitActionIntent actionIntent)
{
    if (isCarried()) return false; // already in a carry-all

    // a carry-all may still be on its way with an older transfer (ie, back to the spice field)
    tellCarryAllThatWouldPickMeUpToForgetAboutMe();

    int r = cUnit::carryallFreeForTransfer(iPlayer, m_objects);
    if (r < 0) {
        return false;
    }

    cUnit *carryAll = m_objects->getUnit(r);
    carryAll->carryAll_transferUnitTo(iID, destCell);

    // todo: "getCellWhereToBringUnit"? where to enter structure so to speak?
    awaitBeingPickedUpToBeTransferedByCarryAllToStructure(candidate, actionIntent);
    return true;
}

void cUnit::carryAll_transferUnitTo(int unitIdToTransfer, int destinationCell)
{
    if (isTransferring() || m_orders.contains<n_LeaveMap>()) return; // we cannot do multiple things at a time
    if (unitIdToTransfer < 0 || !m_objects->getUnit(unitIdToTransfer)->isValid()) return;

    giveOrders({n_Pickup{.unitId = unitIdToTransfer}, n_Drop{.cell = destinationCell}});
}

void cUnit::awaitBeingPickedUpToBeTransferedByCarryAllToStructure(cAbstractStructure *candidate, eUnitActionIntent intent)
{
    if (!isMovingBetweenCells()) {
        // when between cells, keep moving so the carry-all finds us standing on a cell
        waitBeforeMoving(WAIT_FOR_PICKUP); // wait for pickup!
    }
    pauseThinking(WAIT_FOR_PICKUP);
    unitWillNoLongerBeInteractingWithStructure(); // the structure it was heading for before
    if (!candidate->hasUnitHeadingTowards() && !candidate->hasUnitWithin()) {
        candidate->unitHeadsTowardsStructure(iID);
    }
    // We head for this structure anyway when we can't claim it (more units than available structures are heading
    // towards the same structure), the code that deals with "entering a structure" deals with it being occupied.
    // The carry-all brings us, so this order is not carried out (driven) until we are set down.
    m_orders.replace(enterOrderFor(intent, candidate->getStructureId(), candidate->getCell()));
}

void cUnit::hideUnit(eUnitPresence presence)
{
    m_presence = presence;
    setDamageSmokeHidden(true);
}

void cUnit::unhideUnit()
{
    iHitPoints = std::min(iHitPoints, getUnitInfo().hp); // a repair may have gone past the maximum
    m_presence = eUnitPresence::ON_MAP;
    setDamageSmokeHidden(false);
}

bool cUnit::belongsTo(const cPlayer *pPlayer) const
{
    if (pPlayer == nullptr) return false;
    return pPlayer->getId() == iPlayer;
}

bool cUnit::isMarkedForRemoval()
{
    return bRemoveMe;
}

bool cUnit::isWithinViewport(cRectangle *viewport) const
{
    if (viewport == nullptr) return false;
    return dimensions.isOverlapping(viewport);
}

void cUnit::takeDamage(int damage, int unitWhoDealsDamage, int structureWhoDealsDamage)
{
    // off the map, out of reach
    if (isHidden()) return;

    iHitPoints -= damage;

    // Resolved upfront regardless of outcome: needed both to attribute a kill (below) and to
    // attribute non-lethal damage (further below).
    auto originType = eBuildType::UNKNOWN;
    auto originId = -1;
    auto originCell = -1;
    if (unitWhoDealsDamage > -1) {
        cUnit *pUnit = m_objects->getUnit(unitWhoDealsDamage);
        if (pUnit->isValid()) {
            originType = eBuildType::UNIT;
            originId = unitWhoDealsDamage;
            originCell = pUnit->position.iCell;
        }
    }
    else if (structureWhoDealsDamage > -1) {
        cAbstractStructure *pStructure = m_objects->getStructure(structureWhoDealsDamage);
        if (pStructure) { // can be NULL (destroyed after firing this bullet)
            originId = structureWhoDealsDamage;
            originType = eBuildType::STRUCTURE;
            originCell = pStructure->getCell();
        }
    }

    if (isDead()) {
        die(true, false, originId, originType, damage);
    }
    else {
        if (boundParticleId < 0) {
            if (getUnitInfo().renderSmokeOnUnitWhenThresholdMet) {
                if (getHealthNormalized() < getUnitInfo().smokeHpFactor) {
                    int particleId = cParticle::create(
                                         pos_x_centered(),
                                         pos_y_centered(),
                                         D2TM_PARTICLE_SMOKE, // non-shadow smoke looks better on unit
                                         -1,
                                         -1,
                                         m_objects,
                                         m_infos,
                                         iID
                                     );
                    setBoundParticleId(particleId);
                }
            }
        }

        if (iHitPoints < getUnitInfo().dieWhenLowerThanHP) {
            iHitPoints = 0; // to make it appear 'dead' for the rest of the code
            // unit does not explode in this case, simply vanishes
            die(false, false, originId, originType, damage);
        }
        else {
            const s_GameEvent event {
                .eventType = eGameEventType::GAME_EVENT_DAMAGED,
                .data = DamagedEvent {
                    .entityType = eBuildType::UNIT,
                    .entityID = iID,
                    .player = getPlayer(),
                    .entitySpecificType = std::to_underlying(getType()),
                    .atCell = originCell,
                    .originId = originId,
                    .originType = originType,
                    .damage = damage
                }
            };
            m_eventEmitter->emit(event);
        }
    }
}

bool cUnit::isEligibleForRepair()
{
    return isDamaged() && !isInfantryUnit() && !isAirbornUnit();
}

bool cUnit::isAbleToGuard()
{
    return getUnitInfo().canGuard;
}

// called every 5 ms
// used for movement logic
void cUnit::thinkFast()
{
    thinkFast_position();

    // aircraft
    if (isAirbornUnit()) {
        thinkFast_move_airUnit();

        // a carried unit is where its carry-all is (it stays off the map's unit layer, it is hidden)
        if (isValid() && m_carry.isCarrying()) {
            cUnit &carriedUnit = getUnitToPickupOrDrop();
            if (carriedUnit.m_carry.isCarriedBy(iID)) {
                carriedUnit.position = position;
            }
        }
    }
    else {
        // move
        if (isDriving() || isChasing() || isMovingBetweenCells()) {
            thinkFast_move();
        }
    }

    // guard
    if (isIdle()) {
        thinkFast_guard();
    }

    // this thinkFast cycle is over, so is one cycle of the wait (a waiting unit does not move, nor scan)
    m_orders.countDownWait();
}

/**
 * Checks for units within given range (in cells).
 * @return
 */
int cUnit::findNearbyGroundUnitToAttack(int range)
{
    // TODO: it would be nice if we could have a 'predicate' lambda here, so we can use that in the for loop
    // and have 1 function to do some of the logic. For now it is very explicit and duplicated.
    // See also findNearbyAirUnitToAttack, or SandwormAIBlackboard::nearestPreyWithin (sandworms).

    // TODO: another improvement would be to return list of ids in range, so we can order them
    // later by priority?

    int iDistance = 9999;
    int unitIdToAttack = -1;

    for (int i = 0; i < m_objects->getUnitsSize(); i++) {
        if (i == iID) continue; // skip self
        cUnit *potentialThreat = m_objects->getUnit(i);
        if (!potentialThreat->isAlive()) continue; // not dead, not in a carry-all or structure
        if (potentialThreat->belongsTo(getPlayer())) continue; // skip own units
        if (potentialThreat->isAirbornUnit()) continue; // skip all airborn units (only focus on ground units)
        if (iPlayer == AI_CPU5 && potentialThreat->isSandworm()) continue; // palace special Fremen never go after worms
        if (getPlayer()->isSameTeamAs(potentialThreat->getPlayer())) continue; // skip same team players / allies
        if (!m_map->isVisible(potentialThreat->position.iCell, iPlayer)) continue; // skip non-visible potential enemy units

        int distance = m_objects->getMapGeometry()->distance(position.iCell, potentialThreat->position.iCell);

        if (distance <= range && distance < iDistance) {
            iDistance = distance;
            unitIdToAttack = i;
        }
    }

    return unitIdToAttack;
}

int cUnit::findNearbyAirUnitToAttack(int range)
{
    int iDistance = 9999;
    int airUnitToAttack = -1;

    for (int i = 0; i < m_objects->getUnitsSize(); i++) {
        if (i == iID) continue; // skip self
        cUnit *potentialThreat = m_objects->getUnit(i);
        if (!potentialThreat->isAlive()) continue; // not dead, not in a carry-all or structure
        if (!potentialThreat->isAirbornUnit()) continue; // skip all non-airborn units right away
        if (potentialThreat->getPlayerId() == getPlayerId()) continue; // skip own units
        if (getPlayer()->isSameTeamAs(potentialThreat->getPlayer())) continue; // skip same team players / allies
        if (!potentialThreat->isAttackableAirUnit()) continue;
        if (!m_map->isVisible(potentialThreat->position.iCell, iPlayer)) continue; // skip non-visible potential enemy units

        int distance = m_objects->getMapGeometry()->distance(position.iCell, potentialThreat->position.iCell);

        if (distance <= range &&
                distance < iDistance) { // closer than found thus far
            iDistance = distance;
            airUnitToAttack = i;
        }
    }

    return airUnitToAttack;
}

int cUnit::findNearbyStructureThatCanDamageUnitsToAttack(int range)
{
    // TODO: have some kind of lambda here as well

    // TODO: another improvement would be to return list of ids in range, so we can order them
    // later by priority?
    int structureIdToAttack = -1;
    int iDistance = 9999;

    for (int i = 0; i < MAX_STRUCTURES; i++) {
        cAbstractStructure *pStructure = m_objects->getStructure(i);
        if (!pStructure) continue;
        if (!pStructure->isValid()) continue;
        if (getPlayer()->isSameTeamAs(pStructure->getPlayer())) continue;
        if (!m_map->isStructureVisible(pStructure, iPlayer)) continue; // not visible

        // ignore structures which cannot attack this kind of unit (air or ground)
        bool canDamageThisUnit = isAirbornUnit() ? pStructure->canAttackAirUnits() : pStructure->canAttackGroundUnits();
        if (!canDamageThisUnit) continue;

        // see big comment about this in findNearbyStructureToAttack
        int distance = m_objects->getMapGeometry()->distance(position.iCell, pStructure->getRandomStructureCell());

        if (distance <= range && distance < iDistance) {
            iDistance = distance;
            structureIdToAttack = i;
        }
    }

    return structureIdToAttack;
}

int cUnit::findNearbyStructureToAttack(int range)
{
    // TODO: have some kind of lambda here as well

    // TODO: another improvement would be to return list of ids in range, so we can order them
    // later by priority?
    int structureIdToAttack = -1;
    int iDistance = 9999;

    for (int i = 0; i < MAX_STRUCTURES; i++) {
        cAbstractStructure *pStructure = m_objects->getStructure(i);
        if (!pStructure) continue;
        if (!pStructure->isValid()) continue;
        if (getPlayer()->isSameTeamAs(pStructure->getPlayer())) continue;
        if (!m_map->isStructureVisible(pStructure, iPlayer)) continue; // not visible

        // TODO: this is a bit tricky and hacky
        // basically you want to check against the 'closest' cell from that structure.
        // Example:
        // suppose you want to attack a Palace, and you are at the bottom left of that
        // structure. The palace's bottom-left cell would be closest to the unit and
        // hence be evaluated.
        //
        // the other approach would be to check cells around a unit, but that is potentially
        // even more expensive because then you will be checking for every unit, every cell in range
        // although we can read the ID of a structure.
        //
        // A quick calculation says:
        // 10 units, with a 'range' of 5 cells, gives (if we assume a square for now) ~ 5*5 = 25 - 1 (own cell) = 24
        // cells to evaluate. For every unit * 10 = 240 cells to evaluate.
        //
        // Regardless, this is something to think about. There are probably better/smarter ways to do this.
        int distance = m_objects->getMapGeometry()->distance(position.iCell, pStructure->getRandomStructureCell());

        if (distance <= range && distance < iDistance) {
            iDistance = distance;
            structureIdToAttack = i;
        }
    }

    return structureIdToAttack;
}

int cUnit::getTurnSpeed()
{
    return m_infos->getUnitInfo(iType).turnspeed;
}

bool cUnit::returnToSpiceAfterUnloading()
{
    int iHarvestCell = cUnit::findHarvestSpot(iID, m_objects);
    if (iHarvestCell < 0) return false;

    if (cUnit::carryallTransfer(iID, iHarvestCell, m_objects) > -1) {
        waitBeforeMoving(WAIT_FOR_CARRYALL_TO_HARVEST_SPOT);
        pauseThinking(WAIT_FOR_CARRYALL_TO_HARVEST_SPOT);
    }
    return true;
}

void cUnit::think_harvester()
{
    bool bFindRefinery = false;

    // cell = goal cell (doing nothing)
    if (position.iCell == goalCell()) {
        int cellType = m_map->getCellType(position.iCell);
        // when on spice, harvest
        if (cellType == TERRAIN_SPICE || cellType == TERRAIN_SPICEHILL) {
            m_harvest->rememberSpiceCell(position.iCell);
        }
        else if (m_harvest->staysAtGoalCell()) {
            // the player ordered us here, stay until the next order
            rendering.iFrame = 0;
            return;
        }
        else {
            // not on spice, find a new location
            if (!m_harvest->isFull()) {
                // find harvest cell
                giveOrder(n_Harvest{});
            }
            else {
                rendering.iFrame = 0;
                bFindRefinery = true;
                // find a refinery
            }
        }

        if (m_harvest->isFull()) {
            bFindRefinery = true;
        }

        // when we should harvest...
        if (cellType == TERRAIN_SPICE ||cellType == TERRAIN_SPICEHILL) {
            cPlayerDifficultySettings *difficultySettings = m_objects->getPlayer(iPlayer)->getDifficultySettings();
            if (m_harvest->harvest(difficultySettings->getHarvestSpeed(m_infos->getUnitInfo(iType).harvesting_speed))) {
                rendering.iFrame++;

                if (rendering.iFrame > 3)
                    rendering.iFrame = 1;

                m_map->cellTakeCredits(position.iCell, m_infos->getUnitInfo(iType).harvesting_amount);

                // turn into sand/spice (when spicehill)
                if (m_map->getCellCredits(position.iCell) <= 0) {
                    if (cellType == TERRAIN_SPICEHILL) {
                        m_map->cellChangeType(position.iCell, TERRAIN_SPICE);
                        m_map->cellGiveCredits(position.iCell, RNG::rnd(100));
                    }
                    else {
                        m_map->cellChangeType(position.iCell, TERRAIN_SAND);
                        m_map->cellChangeTile(position.iCell, 0);
                    }

                    giveOrder(n_Harvest{});

                    cMapEditor(m_map).smoothAroundCell(position.iCell);
                }
            }
        }

        // refinery required, go find one that is available
        if (bFindRefinery) {
            giveOrder(n_UnloadSpice{});
            return;
        }
    }
    else {
        rendering.iFrame = 0;

        // not at its goal, not driving and at most a harvest order left: nothing would move it again. Make this cell
        // the goal, so it resumes harvesting or unloading from here
        if (!m_driving && (!m_orders.current() || m_orders.currentAs<n_Harvest>()) && !isMovingBetweenCells()) {
            setGoalCell(position.iCell);
        }
    }
}

void cUnit::setGoalCell(int goalCell)
{
    log(std::format("setGoalCell() from {} to {}", m_goalCell, goalCell));
    // the goal lives next to the move order (which carries the same cell), they must not drift apart
    const n_MoveTo *moveOrder = m_orders.currentAs<n_MoveTo>();
    if (moveOrder && moveOrder->cell != goalCell) {
        logPreBug("setGoalCell", std::format("goal cell {} differs from the cell {} of the current move order", goalCell, moveOrder->cell));
    }
    m_goalCell = goalCell;
}

void cUnit::pauseThinking(int ticks)
{
    if (thinkwaitTimer.get() > 0) {
        logPreBug("pauseThinking", std::format("think pause of {} replaces a running one of {}", ticks, thinkwaitTimer.get()));
    }
    thinkwaitTimer.reset(ticks);
}

void cUnit::startDriving()
{
    log("startDriving()");
    if (m_orders.currentAs<n_Attack>()) {
        logPreBug("startDriving", "driving while an attack order is current: the attack order is still there, so the unit also counts as attacking");
    } else if (!m_orders.current()) {
        logPreBug("startDriving", "driving without any order (an air unit that gave up its attack, a unit picked up by a carry-all): only the driving flag says so");
    }
    m_driving = true;
}

void cUnit::backOnGuard()
{
    log("backOnGuard()");
    if (m_orders.current() && !isMoveOrAttackOrder(*m_orders.current())) {
        logPreBug("backOnGuard", "back on guard while the current order is not a move, enter or attack order (ie harvest): the order stays, the unit now counts as idle");
    }
    m_driving = false;

    // the unit is done with (or gave up) its order
    if (m_orders.current() && isMoveOrAttackOrder(*m_orders.current())) {
        m_orders.completeCurrent();
    }
}

void cUnit::retreatToMapEdge()
{
    giveOrder(n_LeaveMap{});
}

void cUnit::retreatToNearbyBase()
{
    const std::vector<sEntityForDistance> &result = getPlayer()->getAllMyStructuresOrderClosestToCell(position.iCell);
    if (result.empty()) {
        // don't know where to retreat to :/
        return;
    }
    const sEntityForDistance &closest = result[0];
    cAbstractStructure *pStructure = m_objects->getStructure(closest.entityId);
    // use the 'drop location' function, as it will circle around a given cell until a valid cell is found
    int cellToRetreatTo = findNewDropLocation(iType, pStructure->getCell());

    move_to(cellToRetreatTo); // intent retreat?
}

void cUnit::deselect() {
    this->m_bSelected = false;
}

void cUnit::select() {
    this->m_bSelected = true;
}

bool cUnit::isSelected() const {
    return m_bSelected;
}


std::string cUnit::getHarvesterStatusForMessageBar()
{
    s_UnitInfo &info = getUnitInfo();
    return std::format("{} at {} percent health and {} percent harvested", info.name, getHealthNormalized()*100, m_harvest->percentFull());
}

std::string cUnit::getUnitStatusForMessageBar()
{
    s_UnitInfo &info = getUnitInfo();
    if (m_harvest) {
        return getHarvesterStatusForMessageBar();
    }
    return std::format("{} at {} percent health", info.name, getHealthNormalized()*100);

}

bool cUnit::isAttackingUnit()
{
    return getUnitInfo().canAttackAirUnits || getUnitInfo().canAttackUnits;
}

void cUnit::takeDamage(int damage)
{
    takeDamage(damage, -1, -1);
}

bool cUnit::isHidden() const
{
    return m_presence != eUnitPresence::ON_MAP;
}

void cUnit::repair(int hp)
{
    iHitPoints += hp;
}

int cUnit::findHarvestSpot(int id, cGameObjectContext* objects)
{
    // finds the closest harvest spot
    cUnit *cUnit = objects->getUnit(id);
    cUnit->updateCellXAndY();

    // First attempt: only look around remembered harvest cell (max radius 2),
    // then fall back to the old global search.
    int rememberedHarvestCell = cUnit->m_harvest->spiceCellMemory();
    if (rememberedHarvestCell > -1 &&
            objects->getMapGeometry()->isValidCell(rememberedHarvestCell)) {

        auto canUseHarvestCell = [&](int candidateCell) {
            if (candidateCell < 0) return false;
            if (!objects->getMapGeometry()->isValidCell(candidateCell)) return false;
            if (objects->getMap()->getCellCredits(candidateCell) <= 0) return false;

            int cellType = objects->getMap()->getCellType(candidateCell);
            if (cellType != TERRAIN_SPICE && cellType != TERRAIN_SPICEHILL) return false;

            int candidateDx = objects->getMapGeometry()->getCellX(candidateCell);
            int candidateDy = objects->getMapGeometry()->getCellY(candidateCell);
            if (!objects->getMapGeometry()->isWithinBoundaries(candidateDx, candidateDy)) return false;

            if (candidateCell != cUnit->getCell()) {
                int idOfUnitAtCandidateCell = objects->getMap()->getCellIdUnitLayer(candidateCell);
                if (idOfUnitAtCandidateCell > -1 || objects->getMap()->occupied(candidateCell, id)) return false;
            }

            return true;
        };

        int rememberedDx = objects->getMapGeometry()->getCellX(rememberedHarvestCell);
        int rememberedDy = objects->getMapGeometry()->getCellY(rememberedHarvestCell);

        // Radius 0 checks remembered cell first, then ring 1 and ring 2.
        for (int searchRadius = 0; searchRadius <= 2; searchRadius++) {
            for (int dx = -searchRadius; dx <= searchRadius; dx++) {
                for (int dy = -searchRadius; dy <= searchRadius; dy++) {
                    if (searchRadius > 0 && std::abs(dx) != searchRadius && std::abs(dy) != searchRadius) continue;

                    int candidateDx = rememberedDx + dx;
                    int candidateDy = rememberedDy + dy;

                    if (!objects->getMapGeometry()->isWithinBoundaries(candidateDx, candidateDy)) continue;

                    int candidateCell = objects->getMapGeometry()->getCellWithMapDimensions(candidateDx, candidateDy);
                    if (!canUseHarvestCell(candidateCell)) continue;

                    cUnit->m_harvest->rememberSpiceCell(candidateCell);
                    return candidateCell;
                }
            }
        }
    }

    // Next attempt: research for new one area
    int cx = cUnit->getCellX();
    int cy = cUnit->getCellY();

    int TargetSpice = -1;
    int TargetSpiceHill = -1;

    // distances
    int TargetSpiceDistance = 40;
    int TargetSpiceHillDistance = 40;

    for (int i = 0; i < objects->getMap()->getMaxCells(); i++)
        if (objects->getMap()->getCellCredits(i) > 0 && i != cUnit->getCell()) {
            // check if its not out of reach
            int dx = objects->getMapGeometry()->getCellX(i);
            int dy = objects->getMapGeometry()->getCellY(i);

            // skip bordered ones
            if (objects->getMapGeometry()->isWithinBoundaries(dx, dy) == false)
                continue;

            int idOfUnitAtCell = objects->getMap()->getCellIdUnitLayer(i);
            if (idOfUnitAtCell > -1)
                continue;

            if (objects->getMap()->occupied(i, id))
                continue; // occupied

            int d = ABS_length(cx, cy, objects->getMapGeometry()->getCellX(i), objects->getMapGeometry()->getCellY(i));

            int cellType = objects->getMap()->getCellType(i);
            if (cellType == TERRAIN_SPICE) {
                if (d < TargetSpiceDistance) {
                    TargetSpice = i;
                    TargetSpiceDistance = d; // update distance
                }
            }
            else if (cellType == TERRAIN_SPICEHILL) {
                if (d < TargetSpiceHillDistance) {
                    TargetSpiceHill = i;
                    TargetSpiceHillDistance = d; // update distance
                }
            }

            if (TargetSpiceHillDistance < 3 && TargetSpiceDistance < 3)
                break;

        }

    // when distance is greater then 3 (meaning 'far' away)
    int chosenCell = TargetSpice;
    if (!(TargetSpiceHillDistance >= 3 && TargetSpiceDistance >= 3)) {
        // when both are close, prefer spice hill
        if (TargetSpiceHill > -1 && (TargetSpiceHillDistance <= TargetSpiceDistance)) {
            chosenCell = TargetSpiceHill;
        }
    }

    if (chosenCell > -1) {
        cUnit->m_harvest->rememberSpiceCell(chosenCell);
    }

    return chosenCell;
}

int cUnit::carryallFreeForTransfer(int iPlayer, cGameObjectContext* objects)
{
    // find a free carry all
    for (int i = 0; i < objects->getUnitsSize(); i++) {
        cUnit *cUnit = objects->getUnit(i);
        if (!cUnit->isValid()) continue;
        if (cUnit->iPlayer != iPlayer) continue;
        if (cUnit->iType != unitTypeID::CARRYALL) continue; // skip non-carry-all units
        if (cUnit->isTransferring()) continue; // skip busy carry-alls
        if (cUnit->leavesMapAfterTransfer()) continue; // leaving the map, now or after its transfer
        return i;
    }

    return -1;
}

/**
 * Finds a free carryall of the same player as unit iuID. Returns > -1 which is the ID of the
 * carry-all which is going to pick up the unit. Or < 0 if no carry-all has been found to transfer unit.
 * @param iuID
 * @param iGoal
 * @return
 */
int cUnit::carryallTransfer(int iuID, int iGoal, cGameObjectContext* objects)
{
    int carryAllUnitId = carryallFreeForTransfer(objects->getUnit(iuID)->iPlayer, objects);
    if (carryAllUnitId > -1) {
        cUnit *cUnit = objects->getUnit(carryAllUnitId);
        cUnit->carryAll_transferUnitTo(iuID, iGoal);
    }
    return carryAllUnitId;
}

int cUnit::freeAroundMove(int iUnit, cGameObjectContext* objects)
{
    if (iUnit < 0) {
        Logger::warn(COMP_UNITS, "cUnit::freeAroundMove", "Invalid unit");
        return -1;
    }

    cUnit *cUnit = objects->getUnit(iUnit);

    cUnit->updateCellXAndY();
    int iStartX = cUnit->getCellX();
    int iStartY = cUnit->getCellY();

    int iWidth = RNG::rnd(4);

    if (cUnit->isHarvester())
        iWidth = 2;

    int iEndX = (iStartX + 1) + iWidth;
    int iEndY = (iStartY + 1) + iWidth;

    iStartX -= iWidth;
    iStartY -= iWidth;

    int iClls[50];
    std::fill(std::begin(iClls), std::end(iClls), -1);
    int foundCoordinates = 0;

    for (int x = iStartX; x < iEndX; x++) {
        for (int y = iStartY; y < iEndY; y++) {
            int cll = objects->getMapGeometry()->getCellWithMapBorders(x, y);

            if (cll > -1 && !objects->getMap()->occupied(cll)) {
                iClls[foundCoordinates] = cll;
                foundCoordinates++;
            }

        }
    }

    if (foundCoordinates < 1) return -1;

    return iClls[RNG::rnd(foundCoordinates)]; // random cell
}