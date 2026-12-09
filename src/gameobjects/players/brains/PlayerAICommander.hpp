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

#include "AICommander.hpp"
#include "BasePlan.hpp"

class cGameObjectContext;
class cPlayer;

namespace brains {

// what the brain of a player can do
class PlayerAICommander : public AICommander {
public:
    PlayerAICommander(cPlayer *player, cGameObjectContext *objects, const BasePlan &basePlan);

    void trainUnit(unitTypeID type) override;

    void buildStructure(structureID type) override;

    // on the cell of the destroyed structure of its type that was lost first
    void placeStructure() override;

private:
    cPlayer *m_player;
    cGameObjectContext *m_objects;
    const BasePlan &m_basePlan;
};

}
