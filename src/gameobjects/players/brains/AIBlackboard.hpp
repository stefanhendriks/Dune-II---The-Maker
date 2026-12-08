/**
 * @file AIBlackboard.hpp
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

#include <optional>
#include <vector>

namespace brains {

enum class UnitId : int {};
enum class CellId : int {};

// What an AI brain can see of the game. Read only.
// As it is, it sees nothing; a brain overrides what its rules need.
class AIBlackboard {
public:
    virtual ~AIBlackboard() = default;

    virtual std::vector<UnitId> mySandworms() const { return {}; }

    virtual bool isIdle(UnitId /*unit*/) const { return false; }

    virtual bool isWaiting(UnitId /*unit*/) const { return false; }

    // empty when no cell was found. Draws from the game RNG.
    virtual std::optional<CellId> randomSandwormCell() const { return std::nullopt; }

    // the worm is idle and due to look for food (it is not for a while after eating)
    virtual bool isReadyToHunt(UnitId /*worm*/) const { return false; }

    // nearest unit the worm can eat, at most this many cells away
    virtual std::optional<UnitId> nearestPreyWithin(UnitId /*worm*/, int /*cells*/) const { return std::nullopt; }

    virtual int sandwormCount() const { return 0; }

    // as the scenario or skirmish setup asks for
    virtual int desiredSandworms() const { return 0; }

    // empty when no cell was found. Draws from the game RNG.
    virtual std::optional<CellId> randomSandwormSpawnCell() const { return std::nullopt; }

    // credits the player can spend
    virtual int money() const { return 0; }

    // power produced minus power used, negative when short
    virtual int powerBalance() const { return 0; }

    // spice cells at most this many cells away from a refinery of the player
    virtual int spiceCellsNearRefineries(int /*cells*/) const { return 0; }

    // harvesters that stand still and are not harvesting
    virtual int idleHarvesterCount() const { return 0; }

    // how full the spice storage of the player is, 0 to 100
    virtual int spiceCapacityRatio() const { return 0; }

    // from 0 up to, not including, the given number. Draws from the game RNG.
    virtual int randomNumberBelow(int /*number*/) const { return 0; }
};

}
