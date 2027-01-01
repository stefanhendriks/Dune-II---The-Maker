/**
 * @file cUnit.h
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
#include "Facing.h"
#include "include/cAssert.h"
#include "include/enums/CombatEnums.h"
#include "include/enums/BuildEnums.h"
#include "gameobjects/units/cUnitInfos.h"
#include "utils/cRectangle.h"
#include "gameobjects/units/cTimer.h"
#include "gameobjects/units/FlyCapability.h"
#include "gameobjects/units/CarryState.hpp"
#include "gameobjects/units/HarvestCapability.h"
#include "gameobjects/units/UnitOrderQueue.hpp"

#include <array>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include "gameobjects/units/UnitTypeID.hpp"

static constexpr int MAX_PATH_SIZE = 512;
static constexpr int MAX_WAYPOINTS_SIZE = 48;

// where a unit is: on the map, or off it (and out of reach) without being dead
enum class eUnitPresence { ON_MAP, IN_STRUCTURE, CARRIED };

class cPlayer;
class cAbstractStructure;
struct sGameServices;

class cGameSettings;
class cInfoContext;
class cGameObjectContext;
class AudioContext;
class cScreenShake;
class cEventEmitter;
class cMapCamera;
class cMap;
class MapGeometry;
class cPathFinder;

enum class eFindBestStructureResultReason {
    FREE_STRUCTURE,                             // nobody is heading towards this structure, so we can freely occupy it
    OTHER_UNIT_ALSO_HEADS_TOWARDS_STRUCTURE,    // the structure found is also being chased by another unit
    OCCUPIED,                                   // structure is occupied (last resort, hoping it will become free soon)
    NO_RESULT,                                  // nothing found...
};

/**
 * A result when finding a best structure.
 */
struct sFindBestStructureResult {
    cAbstractStructure *structure;
    eFindBestStructureResultReason reason;
};

// what a ground unit does with the structure at the cell it is about to move to
enum class eStructureAtNextCell {
    NONE,               // there is no structure
    ENTER,              // the unit enters it, the structure does not block
    BLOCKS,             // the structure blocks the unit
    ORDER_CHANGED,      // the unit heads elsewhere or waits instead, it does not move this time
};

enum class eHeadTowardsStructureResult {
    FAILED_NO_STRUCTURE_AVAILABLE,
    SUCCESS_AWAITING_CARRYALL,
    SUCCESS_RETURNING,
    NOOP_ALREADY_BUSY,
};


struct sMovement {
    int iNextCell;      // where to move to (next cell)
    int iPath[MAX_PATH_SIZE];    // path of unit
    int waypointCells[MAX_WAYPOINTS_SIZE]; // the cells that are waypoints (ie, where unit needs to turn)
    int iPathIndex;     // where are we?
    int iPathFails;     // failed...
};

struct sRendering {
    Facing iBodyFacing;    // Body of tanks facing
    Facing iHeadFacing;    // Head of tanks facing
    Facing iBodyShouldFace;    // where should the unit body look at?
    Facing iHeadShouldFace;    // where should the unit look at?
    int iFrame;         // framed (animated stuff)
    bool bHovered;      // mouse hovers over this unit or not?
};

class cPosition {
public:
    explicit cPosition(): iCell(0), iCellX(0), iCellY(0), posX(0), posY(0) {}
private:
    int iCell;          // cell of unit
    int iCellX;         // my cell x
    int iCellY;         // my cell y
    // absolute x, y coordinates (pixel based). Do note, these are oriented at top left of cell, and
    // thus are snapped to the grid.
    float posX, posY;
    friend class cUnit;
};


class cUnit {

public:

    cUnit();
    ~cUnit();

    void serviceInit(sGameServices* services);

    float fExperience;	// experience gained by unit

    int iID;            // index of unit in the unit array
    unitTypeID iType;   // type of unit
    std::array<bool, MAX_UNIT_GROUPS> iGroups; // belongs to groups [0..MAX_UNIT_GROUPS-1]
    int iPlayer;        // belongs to player

    sMovement movement;

    unitTypeID iNewUnitType;	// new unit that will be brought, will be this type
    int lastDroppedOffCell; // last cell where we dropepd off a unit

    sRendering rendering;

    void retreatToNearbyBase();
    void retreatToMapEdge();
    void deselect();
    [[nodiscard]] bool isSelected() const;
    void select();

    float fExpDamage();	// experience damage by bullet (extra damage that is)

    bool isWithinViewport(cRectangle *viewport) const;

    // ------------
    void init(int i);        // inits units

    int draw_x();
    int draw_x(int bmpWidth);
    int draw_y();
    int draw_y(int bmpHeight);

    int pos_x();
    int pos_y();

    int pos_x_centered();
    int pos_y_centered();

    int center_draw_x();
    int center_draw_y();

    [[nodiscard]] cMapCamera *getMapCamera() const {
        return m_mapCamera;
    }

    [[nodiscard]] bool isDrawUnitDebugEnabled() const;

    [[nodiscard]] const cRectangle &getDimensions() const {
        return dimensions;
    }

    [[nodiscard]] int getUnitsEaten() const {
        return unitsEaten;
    }

    bool isValid() const;     // valid unit?
    // TODO - temporary, remove once the code that writes a dead unit id into a cell is found (minimap getPlayer crash)
    void logIfInvalidWhenWrittenToCell(std::string_view writer, int cell) const;

    void shoot(int iTargetCell);  // shoot at goalcell
    void revealWhenAttackingHumanUnitAt(int targetCell);

    void die(bool bBlowUp, bool bSquish, int originId = -1, eBuildType originType = eBuildType::UNKNOWN, int killingDamage = 0); // die!

    void updateCellXAndY();        // updateCellXAndY status

    void think();

    void thinkFast_move_airUnit();  // aircraft specific
    void carryOutAirUnitOrderAtGoal();
    bool carryOutPickupOrDropOfUnitAtGoal(bool isWithinMapBoundaries); // true when done for this thinkFast
    bool pickUpUnit(cUnit &unitToPickup); // true when done for this thinkFast
    bool dropCarriedUnit(cUnit &carriedUnit, bool isWithinMapBoundaries); // true when done for this thinkFast
    void flyToAlternativeStructure(cUnit &carriedUnit, cAbstractStructure *takenStructure);
    void setDownCarriedUnit(cUnit &carriedUnit, cAbstractStructure *structureUnitWantsToEnter);
    void dropPackageAtStarport();
    void setDownNewUnit(const n_Drop &dropOrder, bool isWithinMapBoundaries);
    void createCarryPuff();
    void flyTowardsGoal();
    void think_move_foot(); // soldiers specific
    void thinkFast_move();  // thinking about movement (which is called upon a faster rate)
    // for wheeled/tracked units
    void think_attack();
    void thinkFast_guard();

    void log(const std::string &txt) const;

    // a spot where the order refactoring (#1825) may have changed behaviour: written to nlog.txt as a warning with the
    // tag <pre_bug>, so a bug report can be matched to it. Over-logging is fine, remove when proven harmless.
    void logPreBug(std::string_view where, std::string_view what) const;

    void think_hit(int iShotUnit, int iShotStructure);

    // what think_hit does about a unit that shot at this unit
    void reactToBeingShotByUnit(int iShotUnit);
    void aiReactToBeingShotByUnit(cUnit &unitWhoShotMe);
    void aiDefendWhileAttacking(cUnit &unitWhoShotMe);
    void attackUnitUnlessAirborn(const cUnit &unit);
    bool wantsToRunOver(const cUnit &unit);
    void turnIntoSmallerInfantryWhenHurt();

    int getNextCellToMoveTo(); // what is the next cell to move to

    void move_to_enter_structure(cAbstractStructure *pStructure, eUnitActionIntent intent);

    // what the unit attacks (-1 = none): a unit, a structure or a cell (force attack), all from its current attack order
    [[nodiscard]] int attackUnitId() const;
    [[nodiscard]] int attackStructureId() const;
    [[nodiscard]] int attackCellId() const;

    // the unit gave up on (or is done with) what it attacked: its attack order is over
    // (no order queued behind an attack is carried out here; none is queued today)
    void forgetAttackTarget();

    // the unit does not move (nor scans for targets) for thinkFastCycles thinkFast cycles (5 ms each), in front of
    // its current order; new orders do not end the wait
    void waitBeforeMoving(int thinkFastCycles);
    void stopWaiting();
    [[nodiscard]] bool isWaiting() const;
    [[nodiscard]] int waitCycles() const;

    // the unit gave up on (or is done with) the structure it was to enter: its order to enter it is over
    void forgetStructureToEnter();

    // the structure the unit is on its way to enter (-1 = none) and why, both from its current order to enter a structure
    [[nodiscard]] int structureToEnterId() const;
    [[nodiscard]] eUnitActionIntent intentToEnterStructure() const;
    // the goal of the unit's path. Written only by setGoalCell, read by everyone else (pathfinder, drawer) through here
    [[nodiscard]] int goalCell() const { return m_goalCell; }
    void setGoalCell(int goalCell);

    void move_to(int iGoalCell);
    void move_to_and_stay(int iGoalCell); // player order: a harvester stays at the goal cell when it is not spice
    void move_to(int iCll, int iStructureIdToEnter, eUnitActionIntent intent);
    void move_to(int iCll, int iStructureIdToEnter);

    /**
     * Finds best structure type. This is based on distance and on availability.
     *
     * This function:
     * - checks if there is any structure that no unit is heading towards to
     * if failed:
     * - checks if there is any structure with no unit in it
     * if failed:
     * - checks if there is any structure of structure type (closest)
     *
     * Returns pointer to found structure.
     * @param structureType
     * @return
     */
    sFindBestStructureResult findBestStructureCandidateToHeadTo(structureID structureType);

    /**
     * Finds structureType, and if found it will move unit towards it with the action intent given.
     * If allowCarryallTransfer is given, this function will also check if there is a free carry-all and let the
     * unit be transported via that way to the structure.
     *
     * Best structure candidate is based on distance towards unit. (closest == best)
     *
     * @param structureType
     * @param allowCarryallTransfer
     * @param actionIntent
     * @return
     */
    eHeadTowardsStructureResult findBestStructureCandidateAndHeadTowardsItOrWait(structureID structureType, bool allowCarryallTransfer,
            eUnitActionIntent actionIntent);

    cAbstractStructure *findClosestAvailableStructureTypeWhereNoUnitIsHeadingTo(structureID structureType);
    cAbstractStructure *findClosestAvailableStructureType(structureID structureType);
    cAbstractStructure *findClosestStructureType(structureID structureType);

    cTimer moveTimer;         // movement timer
    cTimer turnTimer;       // turning around
    // The think pause: while it runs, think() does nothing at all (no AI, no attack decisions). Counted down in think().
    // Not the same as the wait order n_Wait / waitBeforeMoving(), which only holds the unit back from moving and is counted
    // down in thinkFast(); a unit can have both. Use pauseThinking() to start it.
    cTimer thinkwaitTimer;
    cTimer frameTimer;
    cTimer guardTimer;        // guard scanning timer
    bool m_readyToHunt = false;
    cTimer boredTimer;        // how long are we bored?
    cTimer attackTimer;       // when to shoot?
    cTimer wormTrailTimer;    // when to spawn a trail when moving
    cTimer revealTimer;       // think ticks left that this unit shows through the fog of war (it attacked a human unit)

    s_UnitInfo &getUnitInfo() const;

    /**
     * Return current health normalized (between 0.0 and 1.0)
     * @return
     */
    float getHealthNormalized();

    /**
     * is this unit an airborn unit?
     * @return
     */
    bool isAirbornUnit() const {
        return m_fly.has_value();
    }

    // the unit can fly (given to airborn unit types when created)
    void giveFlyCapability() {
        m_fly.emplace();
    }

    void giveHarvestCapability(int capacity, int harvestAmount) {
        m_harvest.emplace(capacity, harvestAmount);
    }

    /**
     * An air unit that may be attacked according to generic game rules, ie this does not say anything
     * about if the unit *can* attack it. (use canAttackAirUnits function for that)
     * @return
     */
    bool isAttackableAirUnit() {
        return isType(unitTypeID::ORNITHOPTER);
    }

    bool isHarvester() const {
        return m_harvest.has_value();
    }

    // the harvest capability, nullptr when this unit does not harvest
    HarvestCapability *harvest() {
        return m_harvest ? &*m_harvest : nullptr;
    }

    // a harvester that has unloaded its spice and left the refinery: its unload order is done, it heads back
    // to the spice (by a free carry-all, else it drives there by itself). False when there is no spice to go to.
    bool returnToSpiceAfterUnloading();

    bool isType(unitTypeID value) const {
        return iType == value;
    }

    /**
     * @deprecated
     */
    bool isSandworm() const;
    [[nodiscard]] bool isRevealedByAttack() const { return revealTimer.get() > 0; }

    /**
     * Can this unit attack air units?
     * @return
     */
    bool canAttackAirUnits() {
        return getUnitInfo().canAttackAirUnits;
    }

    /**
     * Can this unit's weapon damage structures? (the Deviator cannot)
     * @return
     */
    bool canDamageStructures() const {
        return getUnitInfo().canDamageStructures;
    }

    bool isInfantryUnit() const;
    bool isWheelUnit() const;
    bool isTankUnit() const;
    bool isLauncherUnit() const;

    int getBmpWidth() const;

    int getBmpHeight() const;

    void recreateDimensions();

    void thinkFast_position();

    bool isMovingBetweenCells();

    // set when the guard scan of a sandworm is due: its brain decides what to eat
    bool isReadyToHunt() const {
        return m_readyToHunt;
    }
    void endHunt() {
        m_readyToHunt = false;
    }

    bool isIdle() const {
        return !m_driving && !m_orders.currentAs<n_Attack>();
    }

    // the unit drives to its goal cell: by a move or enter order, but also by the harvest, pickup and drop orders
    bool isDriving() const {
        return m_driving;
    }

    // the unit takes a step towards what it attacks, because it is out of range
    bool isChasing() const {
        const n_Attack *attackOrder = m_orders.currentAs<n_Attack>();
        return attackOrder && attackOrder->chasing;
    }

    // the unit attacks and chases when what it attacks is out of range (isAttacking() is true as well)
    bool isAttackChase() const {
        const n_Attack *attackOrder = m_orders.currentAs<n_Attack>();
        return attackOrder && attackOrder->chaseWhenOutOfRange && !attackOrder->chasing;
    }

    // on its way to a Repair Facility; once the order is abandoned (ie, the facility is gone) the unit is idle again
    bool isHeadingForRepair() const {
        return m_orders.currentAs<n_Repair>() && !isIdle();
    }

    bool isAttacking() const {
        const n_Attack *attackOrder = m_orders.currentAs<n_Attack>();
        return attackOrder && !attackOrder->chasing;
    }

    void takeDamage(int damage, int unitWhoDealsDamage, int structureWhoDealsDamage);

    void setHp(int hp) {
        iHitPoints = hp;
    }

    bool isDead() {
        return iHitPoints <= 0 && !isHidden();
    }

    bool isDamaged();

    void setMaxHitPoints();

    void setCell(int cll);
    int getCell() {
        return position.iCell;
    }
    int getCellX() {
        return position.iCellX;
    }
    int getCellY() {
        return position.iCellY;
    }
    float getPosX() const { return position.posX; }
    float getPosY() const { return position.posY; }

    cPlayer *getPlayer();

    void assignMission(int aMission);
    void unAssignMission();
    bool isAssignedAnyMission();
    bool isAssignedMission(int aMission);

    int getPlayerId() const;

    /**
     * Returns type of unit (ie QUAD, TANK, etc)
     *
     * @return
     */
    unitTypeID getType() const;

    static std::string eUnitActionIntentString(eUnitActionIntent intent);

    bool isUnableToMove();

    void attackUnit(int targetUnit);
    void attackUnit(int targetUnit, bool chaseWhenOutOfRange);
    void attackStructure(int targetStructure);
    void attackCell(int cell);

    /**
     * Figures out if at cell is a unit, structure or nothing, and invokes the appropiate attackUnit/Structure/Cell function.
     * Assumes unit should move closer (chase) to target
     * @param cell
     */
    void attackAt(int cell);

    /**
     * Can squish infantry units
     * @return
     */
    bool canSquishInfantry();

    /**
     * Returns true if this unit can be squished by other units
     * @return
     */
    bool canBeSquished();

    void carryAll_transferUnitTo(int unitIdToTransfer, int destinationCell);

    // a carry-all: it carries a new unit of this type (set down by an n_Drop)
    void loadNewUnit(unitTypeID unitType);
    // replaces the unit's orders with this one and carries it out
    void giveOrder(const QueuedOrder &order);
    // replaces the unit's orders with these, carried out one after the other
    void giveOrders(std::initializer_list<QueuedOrder> orders);

    // this Carry-All leaves the map once its transfer is done or cancelled (an n_LeaveMap is queued), instead of staying
    [[nodiscard]] bool leavesMapAfterTransfer() const {
        return m_orders.contains<n_LeaveMap>();
    }

    // the name of the order this unit carries out now, n_None when it has none (debug output)
    [[nodiscard]] std::string_view currentOrderName() const {
        const QueuedOrder *order = m_orders.current();
        if (!order) return "n_None";
        return orderName(*order);
    }

    // a ground unit that can reach fewer than 2 cells gets flown out by a new Carry-All
    void thinkNormal_rescueWhenBoxedIn();
    // true when terrain and structures leave this unit fewer than 2 cells to move to
    bool isBoxedIn();
    std::function<bool(int)> canEnterCellPredicate();
    // true when a unit of this type can be set down at cell without being boxed in
    static bool isFreeCellToSetDown(cMap *map, const MapGeometry &geometry, int cell, unitTypeID unitType, bool infantry, int structureToEnterId = -1);
    // a random cell of the closest free cells around fromCell where a unit of this type can be set down
    // without being boxed in again; -1 when there is none
    static int findFreeCellToSetDown(cMap *map, const MapGeometry &geometry, int fromCell, unitTypeID unitType, bool infantry, int structureToEnterId = -1);
    // a rescue carry-all is on its way to pick this unit up
    bool isAwaitingRescue();

    // takes the unit off the map, into a structure or a carry-all
    void hideUnit(eUnitPresence presence);
    void unhideUnit();

    void actionGuard();

    bool belongsTo(const cPlayer *pPlayer) const;

    bool isMarkedForRemoval();

    void setBoundParticleId(int particleId);
    void setDamageSmokeHidden(bool hidden);
    void removeDamageSmoke();

    int getHitPoints() {
        return iHitPoints;
    }

    bool isEligibleForRepair();

    void thinkFast();

    bool isAttackingUnit();

    std::string getUnitStatusForMessageBar();
    std::string getHarvesterStatusForMessageBar();

    bool isHidden() const;

    // inside a carry-all (picked up, not yet dropped)
    [[nodiscard]] bool isCarried() const {
        return m_carry.isCarried();
    }

    // the carry-all that is on its way to pick this unit up, or that carries it (-1 = none)
    [[nodiscard]] int carryAllId() const {
        return m_carry.carryAllId();
    }

    bool isAlive() {
        return isValid() && !isDead() && !isHidden();
    }

    void repair(int hp);


    static int findHarvestSpot(int id, cGameObjectContext* objects);
    static int carryallTransfer(int iuID, int iGoal, cGameObjectContext* objects);
    static int freeAroundMove(int iUnit, cGameObjectContext* objects);

private:
    cGameSettings *m_settings = nullptr;
    cInfoContext *m_infos = nullptr;
    cGameObjectContext *m_objects = nullptr;
    AudioContext *m_audioContext = nullptr;
    cScreenShake *m_screenShake = nullptr;
    cEventEmitter *m_eventEmitter = nullptr;
    cMapCamera* m_mapCamera = nullptr;
    cMap* m_map = nullptr;
    cPathFinder *m_pathFinder = nullptr;

    std::optional<FlyCapability> m_fly;
    std::optional<HarvestCapability> m_harvest;

    bool m_driving;
    int m_goalCell = -1; // goal of the path, see goalCell()

    // The orders this unit was given, the front one is carried out now. A carry-all or frigate follows its pickup, drop
    // and leave-map orders (#1825). Whether the unit attacks, and whether it chases, is what its attack order says.
    // A move or enter order stays until the unit is back on guard (backOnGuard()).
    UnitOrderQueue m_orders;

    eUnitPresence m_presence = eUnitPresence::ON_MAP;

    CarryState m_carry;     // awaiting a carry-all, carried by one, or (carry-all) carrying a unit

    bool bRemoveMe; // if true, then this unit wants to be cleared (ie, is no longer valid)

    int mission; // is this unit assigned to a mission?

    int iHitPoints;     // hitpoints of unit

    bool isReinforcement; // is this a 'real' reinforcement or not? (applies to Carry-All only)

    int unitsEaten; // worm related

    bool isSaboteur();
    bool canAttackOnEnterStructure();

    void forgetAboutCurrentPathAndPrepareToCreateNewOne(int timeToWait = 35);

    void takeDamage(int damage);

    bool m_bSelected;     // selected or not?
    bool m_mirrorMuzzleFlash = false; // true when the next muzzle flash is drawn mirrored

    cPosition position;
    void setPosX(float newVal);
    void setPosY(float newVal);

    int boundParticleId; // when a unit is damaged, it can spawn a particle on top of it (ie smoke)



    void stepTowardsNextCell(); // one pixel step onto the next cell, entering a structure on arrival
    eUnitMoveToCellResult moveToNextCellLogic();
    void createPathToGoal();
    bool findAlternativeForUnreachableGoal(); // true when the unit has a new goal (or none), path failures stay as they are
    void giveUpCreatingPath();
    bool isBlockedByUnit(int unitId);
    bool isBlockedByTerrain(int cell);
    eStructureAtNextCell approachStructureAtNextCell(int structureId);
    eStructureAtNextCell approachStructureThatHoldsOneUnit(cAbstractStructure *pStructure);
    void waitOrFindWayAroundBlockedNextCell(int idOfUnitAtNextCell, int idOfStructureAtNextCell);
    void enterStructureAtMyCell();
    void leaveTracks(int cellType, int stepX, int stepY); // when about to leave a cell, step is -1, 0 or 1 on each axis
    int groundMapIdLayer() const; // the map layer a non-airborne unit claims its cells in
    void animateInfantryStep();
    eUnitMoveToCellResult arriveAtNextCell(int slowDown); // the unit is fully on its next cell
    void resumeAttackAfterChaseStep();
    void squishInfantryAtMyCell();
    bool getSquishedByUnitAtMyCell();
    void revealAroundMe(); // clears the shroud around the unit's cell

    cRectangle dimensions;

    int getRange() const;

    int getSight() const;

    void think_turn_to_desired_body_facing();

    void selectTargetForOrnithopter(cPlayer *pPlayer);

    void think_carryAll();

    void thinkActionAgnostic();       // thinking in general

    Facing determineNewFacing(Facing currentFacing, Facing desiredFacing);

    bool setAngleTowardsTargetAndFireBullets(int distance);

    void startChasingTarget();
    // the attack order is taking a step towards its target, or is back in firing position
    void setChasing(bool chasing);

    Facing getFaceAngleToCell(int cell) const;

    void attack(int goalCell, int unitId, int structureId, int attackCell, bool chaseWhenOutOfRange);

    int findNewDropLocation(unitTypeID unitTypeToDrop, int cell) const;

    /**
     * Returns a pointer to a structure the unit wants to enter. If the unit wants to enter an invalid structure,
     * this function will return nullptr.
     * @return
     */
    cAbstractStructure *getStructureUnitWantsToEnter() const;

    cUnit &getUnitToPickupOrDrop() const;
    [[nodiscard]] int unitToPickupOrDropId() const;

    bool findAndOrderCarryAllToBringMeToStructureAtCell(cAbstractStructure *candidate, int destCell, eUnitActionIntent actionIntent);

    void awaitBeingPickedUpToBeTransferedByCarryAllToStructure(cAbstractStructure *candidate, eUnitActionIntent intent);

    void unitWillNoLongerBeInteractingWithStructure() const;

    void think_attack_sandworm();

    void createExplosionParticle();
    void createQuickBoom();
    void createSiegeBoom();
    void createTankBoom();
    void createCircleOfExplosions();
    void createDeadBody(int particleType);

    void createSquishedParticle();

    void forgetAboutUnitToPickUp();

    void tellCarryAllThatWouldPickMeUpToForgetAboutMe();

    bool isAbleToGuard();


    int findNearbyStructureToAttack(int range);

    int findNearbyStructureThatCanDamageUnitsToAttack(int range);

    int findNearbyGroundUnitToAttack(int range);

    int findNearbyAirUnitToAttack(int range);


    int getTurnSpeed();

    void think_ornithopter();
    void think_harvester();

    void startDriving();
    void pauseThinking(int ticks);
    // not driving and no order to drive or attack: the unit guards
    void backOnGuard();
    void carryOutCurrentOrder();
    void completeCurrentOrder();   // the current order is done (or abandoned), carry out the next one
    [[nodiscard]] bool canCarryOut(const QueuedOrder &order) const;
    [[nodiscard]] static bool isMoveOrAttackOrder(const QueuedOrder &order);   // n_MoveTo, an order to drive to a structure or n_Attack
    void carryOutMoveOrAttackOrder(const QueuedOrder &order);
    void carryOutPickupOrder(const n_Pickup &order);
    void carryOutDropOrder(const n_Drop &order);
    void carryOutLeaveMapOrder();
    void carryOutHarvestOrder();
    void carryOutUnloadSpiceOrder(const n_UnloadSpice &order);
    // the move order to a cell, or nothing when the unit does not move now (ie, it is halfway into a structure)
    [[nodiscard]] std::optional<QueuedOrder> moveOrder(int iCll, int iStructureIdToEnter, eUnitActionIntent intent);

    // a carry-all or frigate: carries a new unit or a picked up unit
    [[nodiscard]] bool isCarryingSomething() const;
    // a carry-all or frigate: busy picking up or bringing a unit
    [[nodiscard]] bool isTransferring() const;
    void carryOutMoveOrder(const n_MoveTo &order);
    void carryOutEnterStructureOrder(const StructureTarget &order);
    void carryOutMoveOrder(int goalCell, int structureToEnter);
    void carryOutAttackOrder(const n_Attack &order);

    static int carryallFreeForTransfer(int iPlayer, cGameObjectContext* objects);
};
