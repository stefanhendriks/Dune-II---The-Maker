/**
 * @file Squads.hpp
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
#include "Squad.hpp"

#include <algorithm>
#include <map>
#include <optional>
#include <vector>

namespace brains {

// The groups of units a rules brain commands, like the units of a mission.
// A unit is in one squad at most. A squad has a target cell once it has been given one.
class Squads {
public:
    void add(SquadId squad, UnitId unit) {
        m_squads[squad].units.push_back(unit);
    }

    // the unit died, or left the player
    void remove(UnitId unit) {
        for (auto &[squad, data] : m_squads) {
            std::erase(data.units, unit);
        }
    }

    // the units leave the squad, and so does its target. They are returned.
    std::vector<UnitId> release(SquadId squad) {
        std::vector<UnitId> units = members(squad);
        m_squads.erase(squad);
        return units;
    }

    std::vector<UnitId> members(SquadId squad) const {
        const auto found = m_squads.find(squad);
        return found == m_squads.end() ? std::vector<UnitId>{} : found->second.units;
    }

    // the squads that have or had units or a target, in order of their number
    std::vector<SquadId> ids() const {
        std::vector<SquadId> found;
        for (const auto &[squad, data] : m_squads) {
            found.push_back(squad);
        }
        return found;
    }

    int size(SquadId squad) const {
        return static_cast<int>(members(squad).size());
    }

    void setTarget(SquadId squad, SquadDestination destination) {
        m_squads[squad].target = destination;
    }

    // the target is gone (an enemy that was destroyed): the squad has none until it is given a new one
    void clearTarget(SquadId squad) {
        m_squads[squad].target.reset();
    }

    // the squads that were sent to attack this enemy
    std::vector<SquadId> squadsTargeting(SquadDestination destination) const {
        std::vector<SquadId> found;
        for (const auto &[squad, data] : m_squads) {
            if (data.target == destination) found.push_back(squad);
        }
        return found;
    }

    std::optional<SquadDestination> target(SquadId squad) const {
        const auto found = m_squads.find(squad);
        return found == m_squads.end() ? std::nullopt : found->second.target;
    }

private:
    struct Squad {
        std::vector<UnitId> units;
        std::optional<SquadDestination> target;
    };
    std::map<SquadId, Squad> m_squads;
};

}
