/**
 * @file SandwormAIBlackboard.hpp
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

class cGameObjectContext;
class cPlayer;

namespace brains {

class SandwormAIBlackboard : public AIBlackboard {
public:
    SandwormAIBlackboard(cPlayer *player, cGameObjectContext *objects);

    std::vector<UnitId> mySandworms() const override;

    bool isIdle(UnitId unit) const override;

    bool isWaiting(UnitId unit) const override;

    std::optional<CellId> randomSandwormCell() const override;

    bool isReadyToHunt(UnitId worm) const override;

    std::optional<UnitId> nearestPreyWithin(UnitId worm, int cells) const override;

    int sandwormCount() const override;

    int desiredSandworms() const override;

    std::optional<CellId> randomSandwormSpawnCell() const override;

    int randomNumberBelow(int number) const override;

private:
    cPlayer *m_player;
    cGameObjectContext *m_objects;
};

}
