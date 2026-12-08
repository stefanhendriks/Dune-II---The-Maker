/**
 * @file cAbstractStructure.h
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

class cFlag;
#include "include/enums/ListEnums.h"
#include "gameobjects/structures/StructureID.hpp"
#include "gameobjects/units/UnitTypeID.hpp"
#include "observers/cScenarioObserver.h"
#include "gameobjects/structures/cStructureInfo.h"
#include "include/enums/BuildEnums.h"

#include <vector>
#include <string>

class cPlayer;
class Texture;
class cGameObjectContext;
class cInfoContext;
class cMapCamera;
class cEventEmitter;
class cScreenShake;
class AudioContext;
class cGameSettings;
struct sGameServices;
class SDLDrawer;

class cAbstractStructure : public cScenarioObserver {

private:
    int armor;			// armor

    int iHitPoints;     // HitPoints this structure has

    int iCell;          // What cell it is (most upper left part of structure where drawing starts)

    int iRallyPoint;    // rallypoint ...

    bool bAnimate;      // Do its special animation? (unit leaving building, starport dropping something, etc)

    bool dead;		    // set to true when die() is called, and thus this structure can be deleted.

    int posX, posY;     // structures do not move, so these are calculated once and then simply returned.

    int iUnitIDWithinStructure;        // >-1 means ID to unit that 'occupies' the building (ie, a harvester, or a unit to repair)

    int iUnitIDEnteringStructure;      // >-1 means ID to unit that is entering this structure (it is in the process of occupying a cell of the structure)

    int iUnitIDHeadingForStructure;    // >-1 means ID to unit that heads for this structure

protected:
    cGameObjectContext *m_objects = nullptr;
    cInfoContext *m_info = nullptr;
    cMapCamera *m_mapCamera = nullptr;
    cGameSettings *m_settings = nullptr;
    cEventEmitter *m_eventEmitter = nullptr;
    cScreenShake *m_screenShake = nullptr;
    AudioContext *m_audioContext = nullptr;
    SDLDrawer *m_renderer = nullptr;

    bool shouldAnimateWhenUnitHeadsTowardsStructure;
    int id;				// the id within the structure[] array

    int iWidth;			// width in cells (set by factory)
    int iHeight;		// height in cells (set by factory)

    int iFrame;         // Frame for animation (flag and other)

    int iPlayer;        // owner

    int iBuildFase;		// Building animation fases

    // Repairing stuff
    bool bRepair;       // repairing? (using timer + gives animation)

    int frames;         // amount of frames to iterate over in default/flag mode (old behavior, default = 1)

    // flags, if any
    std::vector<std::unique_ptr<cFlag>> flags;

    // draw structure with shadow
    void drawWithShadow();

public:

    // Constructor & Destructor:
    cAbstractStructure(); // default constructor

    virtual ~cAbstractStructure();

    void serviceInit(sGameServices *services);

    float fConcrete;     // how much concrete is *not* beneath this building (percentage)?
    // meaning, when 0% , it is all concrete. But if 10%, it means 10% of the building
    // is not covered.

    int m_smokeParticlesCreated;

    // TIMERS that all structures use
    int TIMER_repair;   // repairing timer
    int TIMER_flag;     // flag animation
    int TIMER_reduceSmoke; // reduce smoke created counter

    int TIMER_decay;   // damaging stuff
    int TIMER_prebuild; // prebuild timer

    // -------------


    // Filled in by derived classes
    virtual void thinkFast()=0;       // think fast (every 5ms)
    virtual void thinkSlow()=0;       // think slow (every second)
    virtual void think_animation()=0; // think animation stuff
    virtual void think_guard();       // think guard stuff

    virtual structureID getType() const = 0;		  // implementation gives type of structure
    void think_prebuild();            // prebuild animation
    void think_repair();              // repair thinking
    void think_decay();              // think about damaging through time
    void think_flag();				  // think method for flag animation

    void drawFlags();                   // draw all flags
    void addFlag(std::unique_ptr<cFlag> flag);

    int getSmokeChance();             // probability to create smoke particle

    void die(int originId = -1, eBuildType originType = eBuildType::UNKNOWN, int killingDamage = 0); // die

    // drawing
    int iDrawX();
    int iDrawY();

    // Functionality
    int getNonOccupiedCellAroundStructure(unitTypeID unitType);

    /**
     * Returns all (valid!) cells that are around a structure. This only checks if the cell is within the
     * playable map boundaries, but does not check if cells are occupied.
     * @return
     */
    std::vector<int> getCellsAroundStructure();
    std::vector<int> getCellsOfStructure();

    // getters

    // convenience get method, which should eventually only be used in rare cases as all properties should be
    // TODO: copied from this struct to this class, so each structure can change the properties without
    // changing the entire game rules.
    s_StructureInfo getStructureInfo() const;
    cPlayer *getPlayer();

    // Really sure you need this? You can use getPlayer() ?
    int getPlayerId() const {
        return iPlayer;
    }

    Texture *getBitmap();
    Texture *getShadowBitmap();

    int pos_x();
    int pos_y();

    bool isDead() {
        return dead;    // if set, then it is eligible for cleanup
    }

    int getArmor() {
        return armor;
    }
    int getWidth() {
        return iWidth;
    }
    int getHeight() {
        return iHeight;
    }
    int getWidthInPixels();
    int getHeightInPixels();
    int getHitPoints() const {
        return iHitPoints;
    }
    int getCell() {
        return iCell;
    }
    int getOwner() {
        return iPlayer;    // return the player id who owns this structure
    }
    int getRallyPoint() {
        return canHaveRallyPoint() ? iRallyPoint : -1;
    }
    int getFrame() {
        return iFrame;
    }

    /**
     * Returns the ID within the structures array
     * @return
     */
    int getStructureId() {
        return id;
    }

    int getMaxHP();
    int getCaptureHP();
    int getSight();
    int getRange();
    int getPercentageNotPaved();
    int getPowerUsage();
    int getBuildingFase() {
        return iBuildFase;
    }

    bool isAnimating() {
        return bAnimate;
    }
    bool isPrimary();
    bool isRepairing() {
        return bRepair;
    }

    bool hasUnitWithin() const {
        return iUnitIDWithinStructure > -1;
    }
    int getUnitIdWithin() const {
        return iUnitIDWithinStructure;
    }
    void setUnitIdWithin(int unitId);

    bool hasUnitHeadingTowards() const {
        return iUnitIDHeadingForStructure > -1;
    }
    int getUnitIdHeadingTowards() const {
        return iUnitIDHeadingForStructure;
    }
    void setUnitIdHeadingTowards(int unitId);

    bool hasUnitEntering() const {
        return iUnitIDEnteringStructure > -1;
    }
    int getUnitIdEntering() const {
        return iUnitIDEnteringStructure;
    }
    void setUnitIdEntering(int unitId);

    bool isValid();
    bool needPowerToWork() const {
        return getStructureInfo().needPowerToWork;
    }
    bool canAttackAirUnits() const {
        return getStructureInfo().canAttackAirUnits;
    }
    bool canAttackGroundUnits() const {
        return getStructureInfo().canAttackGroundUnits;
    }

    void setHeight(int height);
    void setWidth(int width);
    void setHitPoints(int hp);
    void setCell(int cell);
    void setOwner(int player); // set owner (player id) of structure
    void setRallyPoint(int cell); // set rally point of structure
    void setAnimating(bool value); // set animation on / off
    virtual void startAnimating() = 0;
    virtual void draw() = 0;
    void setFrame(int frame);
    void setStructureId(int theId) {
        id = theId;
    }
    void setBuildingFase(int value) {
        iBuildFase = value;
    }
    void setRepairing(bool value);

    void damage(int hp, int originId, eBuildType originType = eBuildType::UNKNOWN);
    void decay(int hp);
    float getHealthNormalized() const;

    bool isDamaged();

    bool belongsTo(int playerId) const;
    bool belongsTo(const cPlayer *other) const;

    int getRandomPosX();
    int getRandomPosY();

    void getsCapturedBy(cPlayer *pPlayer);

    void startRepairing();

    void startEnteringStructure(int unitId);

    void enterStructure(int unitId);

    /**
     * Makes current unitID within structure leave it, restoring it on the map next to a free cell.
     * Making it also move to rally-point if set.
     * @return
     */
    void unitLeavesStructure();

    // the structure is destroyed: the unit inside is placed next to it, the crew can escape as infantry
    void ejectUnitWithin();
    void spawnCrew();

    void unitHeadsTowardsStructure(int unitId);

    int getRandomStructureCell();

    bool isInProcessOfBeingEnteredOrOccupiedByUnit(int unitId);

    void unitStopsHeadingTowardsStructure();

    void unitStopsEnteringStructure();

    void unitIsNoLongerInteractingWithStructure(int unitID);

    void think_flag_new();

    bool canSpawnUnits() const;

    bool canHaveRallyPoint() const;

    eListType getAssociatedListID() const;

    std::string getDefaultStatusMessageBar() const;

    virtual std::string getStatusForMessageBar() const = 0;

};
