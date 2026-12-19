/**
 * @file AICommander.hpp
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

#include "AIBlackboard.hpp"
#include "AIRule.hpp"
#include "CreditReservation.hpp"
#include "gameobjects/UpgradeTypeID.hpp"

namespace brains {

// What an AI brain can do in the game.
// As it is, it does nothing; a brain overrides what its rules need.
class AICommander {
public:
    virtual ~AICommander() = default;

    virtual void moveTo(UnitId /*unit*/, CellId /*cell*/) {}

    // removes the unit without explosion or squish
    virtual void die(UnitId /*unit*/) {}

    virtual void attack(UnitId /*unit*/, UnitId /*target*/) {}

    // the worm has looked for food; it is ready again after its next wait
    virtual void endHunt(UnitId /*worm*/) {}

    virtual void createSandworm(CellId /*cell*/) {}

    // The three actions below return whether they did something: a rule whose action did nothing does not
    // take its channel and is due again next tick.

    // puts the unit in the building queue of its factory. Nothing happens when it can not be built.
    virtual bool trainUnit(unitTypeID /*type*/) { return false; }

    // puts the structure in the building queue of the construction yard. Nothing happens when it can not be built.
    virtual bool buildStructure(structureID /*type*/) { return false; }

    // The four actions about a squad also return whether they did something.

    // an idle unit of this type, that is in no squad, joins the squad
    virtual bool assignUnit(SquadId /*squad*/, unitTypeID /*type*/) { return false; }

    // the units of the squad are free again, the squad forgets its target
    virtual bool releaseSquad(SquadId /*squad*/) { return false; }

    virtual bool selectSquadTarget(SquadId /*squad*/, SquadTarget /*target*/) { return false; }

    // the idle units of the squad go to its target
    virtual bool moveSquad(SquadId /*squad*/) { return false; }

    // places the structure that waits to be placed, on the cell of the destroyed structure it replaces. When that cell
    // is no good (terrain, a structure, a unit that is not the player's or can not move) another cell is chosen; when
    // only units of the player stand on it, the idle ones move away and it is tried again next time.
    // Nothing happens when there is none, or no cell for it.
    virtual bool placeStructure() { return false; }

    // as placeStructure(), but for a structure that replaces none: only when the structure that waits is of this type,
    // on a free cell next to a structure of the player (units of the player on it move away first, see placeStructure())
    virtual bool placeNewStructure(structureID /*type*/) { return false; }

    // gives up the structure that waits to be placed: it is removed from the building list and its credits come back.
    // Nothing happens when none waits.
    virtual bool cancelStructure() { return false; }

    // orders the unit from the starport and pays for it, as a human order does. Nothing happens when the starport
    // does not accept orders, does not offer the unit, or the player can not pay its price.
    virtual bool orderFromStarport(unitTypeID /*type*/) { return false; }

    // starts the upgrade, as a human does from the upgrade list of the structure. Nothing happens when it is not on
    // offer (prerequisites missing, already applied), the structure is busy or already upgrading, or the player can
    // not pay for it.
    virtual bool startUpgrade(upgradeTypeID /*type*/) { return false; }

    // fires the special that waits for a target, as a human does from the palace list. Nothing happens when this
    // special does not wait for a target, there is no such enemy to see, or the cell is not on the playable map.
    virtual bool launchSpecial(SpecialType /*special*/, const SpecialDestination & /*destination*/) { return false; }

    // one unit of the engine's choice explores: it goes to a random cell that is still dark, and on to the next
    // one once that cell is explored or the unit has stopped. Nothing happens while it is on its way, when there is
    // no unit to scout with, or no dark cell left. The unit is of the given type, or else of the kind the house
    // scouts with; every type has its own scout.
    virtual bool scout(std::optional<unitTypeID> /*type*/) { return false; }

    // The three actions below return whether they did something.

    // starts repairing the structures of the player that are below this percent of their hit points
    virtual bool repairStructures(int /*belowPercent*/) { return false; }

    // sends the damaged units below this percent of their hit points to a repair facility, and takes them out of their
    // squad. Only those of the given squad when there is one. A unit with a friendly unit fighting near it has to be
    // below belowPercentNearFight instead, when that is given.
    virtual bool recallDamagedUnits(int /*belowPercent*/, std::optional<SquadId> /*squad*/,
                                    std::optional<int> /*belowPercentNearFight*/) { return false; }

    // sends up to count idle units that can fight, nearest first, to attack-move to the cell. They are the units of
    // the squad when there is one, else all units of the player, also those of a squad or mission that wait.
    virtual bool sendToThreat(CellId /*cell*/, int /*count*/, std::optional<SquadId> /*squad*/) { return false; }

    // the units in a repair facility that can hit the enemy on the cell leave it and attack that enemy; they go back
    // to be repaired after the fight
    virtual bool ejectRepairingUnits(CellId /*cell*/) { return false; }

    // how fast the repair facilities repair the units of the player: 100 is normal. The last call wins.
    virtual void setRepairRate(int /*percent*/) {}

    // reads a rule file for load_rules(). Says why in the log, and returns nothing, when it can not be used.
    virtual std::optional<AIRuleSet> loadRules(const std::string & /*filename*/) { return std::nullopt; }

    // keeps credits aside: the other spending actions leave them alone. The last call wins, 0 ends it.
    virtual void reserveMoney(int /*amount*/) {}

    // the cost of the item, which alone may spend it; ends when its production starts or it is ordered
    virtual void reserveMoney(const BuildItem & /*item*/) {}
};

}
