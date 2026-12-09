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

class cPlayer;

namespace brains {

// what the brain of a player can do
class PlayerAICommander : public AICommander {
public:
    explicit PlayerAICommander(cPlayer *player);

    void trainUnit(unitTypeID type) override;

    void buildStructure(structureID type) override;

private:
    cPlayer *m_player;
};

}
