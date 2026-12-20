/**
 * @file cPlayerBrain.h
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

#include "observers/cScenarioObserver.h"
#include "gameobjects/structures/StructureID.hpp"
#include "sAiParameters.h"
#include "gameobjects/players/brains/AIRuleRunner.hpp"

#include <map>
#include <optional>

class cPlayer;
class cUnit;
class cAbstractStructure;
class cGameObjectContext;
class cInfoContext;
class cGameSettings;
class cEventEmitter;
struct sGameServices;

namespace brains {

class Squads;
struct s_buildOrder;

class cPlayerBrain : public cScenarioObserver {

public:
    explicit cPlayerBrain(cPlayer *player);

    virtual ~cPlayerBrain();

    virtual void serviceInit(sGameServices* services);

    /**
     * called, every 100 ms
     */
    virtual void think() = 0;

    /**
     * called, every 5 ms
     */
    virtual void thinkFast() {}

    virtual void addBuildOrder(s_buildOrder order);

    void onNotifyGameEvent(const s_GameEvent &) override {}

    /**
     * What the rules of this brain did in the last think(), for the debug feed. Empty for a brain without rules.
     */
    virtual std::optional<RunnerSnapshot> ruleSnapshot() const { return std::nullopt; }

    // whether a ground unit of the same player attacks within repairRecallSiegeRadius cells of this one
    bool hasFriendlyUnitFightingNear(cUnit *unit) const;

    /**
     * The units in a Repair Facility that can hit the attacker are ejected and attack it. True when one was.
     */
    bool ejectRepairingUnits(cUnit *attacker);

    // ejected to fight and not yet sent back to repair
    bool isEjectedFromRepair(int unitId) const { return m_idleTicksOfUnitsEjectedFromRepair.contains(unitId); }

    const s_AiParameters &getAiParameters() const {
        return m_aiParameters;
    }

protected:
    cPlayer *player;
    cGameObjectContext *m_objects = nullptr;
    cInfoContext *m_info = nullptr;
    cGameSettings *m_settings = nullptr;
    cEventEmitter *m_eventEmitter = nullptr;
    s_AiParameters m_aiParameters;

    // the squads with their units and target, for the debug feed
    std::vector<SquadSnapshot> squadSnapshots(const Squads &squads) const;

    /**
     * Sends a damaged ground vehicle to a Repair Facility once its health drops below the recall threshold
     * (lower when friendly units are fighting near it). Returns true when the unit was sent.
     */
    bool recallForRepairWhenBadlyDamaged(cUnit *unit);

    /**
     * When the attacked structure calls for it (see the repairEject* AI parameters), units in a Repair Facility
     * that can hit the attacker are ejected and attack it.
     */
    void ejectRepairingUnitsToFight(structureID attackedStructureType, cUnit *attacker);

    /**
     * Sends ejected units back to repair once they have been idle long enough after their fight. Call every think().
     */
    void thinkUnitsEjectedFromRepair();

private:
    // unit id of a unit ejected from a Repair Facility -> brain ticks it has been idle since its fight
    std::map<int, int> m_idleTicksOfUnitsEjectedFromRepair;

};
}
