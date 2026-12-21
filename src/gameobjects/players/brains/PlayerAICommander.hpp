/**
 * @file PlayerAICommander.hpp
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

#include <map>

#include "AICommander.hpp"
#include "BasePlan.hpp"
#include "Squads.hpp"

class cGameObjectContext;
class cPlayer;
class cUnit;

namespace brains {

struct s_AiMissionParameters;
class cPlayerBrain;

// what the brain of a player can do
class PlayerAICommander : public AICommander {
public:
    PlayerAICommander(cPlayer *player, cGameObjectContext *objects, BasePlan &basePlan, Squads &squads,
                      CreditReservation &reservation,
                      const s_AiMissionParameters &missionParameters, cPlayerBrain &brain);

    bool trainUnit(unitTypeID type) override;

    bool buildStructure(structureID type) override;

    // on the cell of the destroyed structure of its type that was lost first; see AICommander::placeStructure()
    bool placeStructure() override;

    bool placeNewStructure(structureID type) override;

    bool cancelStructure() override;

    // as a mission claims a unit: idle, able to move, in no mission
    bool assignUnit(SquadId squad, unitTypeID type) override;

    bool releaseSquad(SquadId squad) override;

    bool selectSquadTarget(SquadId squad, SquadTarget target) override;

    bool moveSquad(SquadId squad) override;

    bool orderFromStarport(unitTypeID type) override;

    bool startUpgrade(upgradeTypeID type) override;

    bool launchSpecial(SpecialType special, const SpecialDestination &destination) override;

    bool scout(std::optional<unitTypeID> type) override;

    bool repairStructures(int belowPercent) override;

    bool recallDamagedUnits(int belowPercent, std::optional<SquadId> squad,
                            std::optional<int> belowPercentNearFight) override;

    bool sendToThreat(CellId cell, int count, std::optional<SquadId> squad) override;

    void setRepairRate(int percent) override;

    // the file is read from the rules directory, as the other rule files. A file with squad templates is refused:
    // their numbers would clash with those of the running rules.
    std::optional<AIRuleSet> loadRules(const std::string &filename) override;

    bool ejectRepairingUnits(CellId cell) override;

    void reserveMoney(int amount) override;

    void reserveMoney(const BuildItem &item) override;

private:
    static constexpr int MOVE_ASIDE_DISTANCE = 3; // as moveAsideDistance of the skirmish brain

    // the mission id that marks the scout as taken; above the numbers of squads and squad templates
    static constexpr int SCOUT_MISSION = 100000;

    cUnit *findScout(unitTypeID type);
    std::optional<int> randomDarkCell() const;
    std::vector<int> unitsOf(std::optional<SquadId> squad) const;
    cUnit *enemyOn(int cell) const;
    bool placeAt(int cell, structureID type);
    void moveOwnIdleUnitsAside(int cell, structureID type);
    bool selectEnemyTarget(SquadId squad, bool seenOnly);
    std::optional<StructureId> findEnemyStructure(bool seenOnly) const;
    std::optional<UnitId> findEnemyUnit(bool seenOnly) const;
    std::optional<int> targetCell(const SpecialDestination &destination) const;

    cPlayer *m_player;
    cGameObjectContext *m_objects;
    BasePlan &m_basePlan;
    int m_newStructureCell = -1; // the cell place_new_structure() works on, see placeNewStructure()
    structureID m_newStructureType = structureID::CONSTYARD;
    std::map<unitTypeID, int> m_scoutTargets; // the dark cell the scout of a type was sent to last
    Squads &m_squads;
    CreditReservation &m_reservation;
    const s_AiMissionParameters &m_missionParameters;
    cPlayerBrain &m_brain; // knows which units fight near each other and which were ejected from repair
};

}
