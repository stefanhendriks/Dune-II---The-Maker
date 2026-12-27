/*
 * Flappy birds simulation and training using Gann neural networks.
 *
 * Copyright (c) 2026 Mira
 *
 * This software is provided 'as-is', without any express or implied warranty.
 * In no event will the authors be held liable for any damages arising from
 * the use of this software.
 *
 * Permission is granted to anyone to use this software for any purpose,
 * including commercial applications, and to alter it and redistribute it
 * freely, subject to the following restrictions:
 *
 * 1. The origin of this software must not be misrepresented; you must not
 *    claim that you wrote the original software.
 * 2. Altered source versions must be plainly marked as such, and must not be
 *    misrepresented as being the original software.
 * 3. This notice may not be removed or altered from any source distribution.
 */

#pragma once

#include "GannPopulation.hpp"
#include "World.hpp"

#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <random>

/*
 * Runs Gann networks in the Flappy world and evolves them.
 * Each network controls the bird with the same index in the population.
 */
class FlappyTraining {
public:
    /*
     * Creates the population and its world.
     * config goes to GannPopulation; the topology needs 3 inputs (the Flappy
     * sensors) and 1 output (jump or not). seed initializes the population, the
     * genetic generator and the course that every round replays. target_pipes is
     * the number of pipes one bird must pass to stop training for good.
     * Throws std::invalid_argument when the population, topology or target is
     * invalid.
     */
    FlappyTraining(const GannPopulationConfig& config, std::uint64_t seed, std::size_t target_pipes = 1000);

    /*
     * Picks one action per living bird and advances the world one tick.
     * Returns false while the round runs, true when a generation ended (the
     * population evolves and the world resets) or when a bird reached target_pipes
     * (the winning population and world are kept). After that, further calls
     * return false and do nothing. last_stats() describes the evaluated round.
     */
    bool step();

    /* Read-only world of the current or winning round. */
    const World &world() const noexcept {
        return world_;
    }

    /* Read-only current or winning population. */
    const GannPopulation &population() const noexcept {
        return population_;
    }

    /*
     * Statistics of the last evaluated generation, or nullopt while no round has
     * been fully evaluated.
     */
    const std::optional<GannPopulationStats> &last_stats() const noexcept {
        return last_stats_;
    }

    /*
     * Copy of the fittest individual of all evaluated rounds, kept even when
     * evolution drops it. nullopt while no round has been fully evaluated.
     */
    const std::optional<GannIndividual> &best_ever() const noexcept {
        return best_ever_;
    }

    /* True once the pipe target is reached and training stopped. */
    bool completed() const noexcept {
        return completed_;
    }

    /* Pipes one bird must pass within one round. */
    std::size_t target_pipes() const noexcept {
        return target_pipes_;
    }

private:
    /* Seed reused to rebuild the same course every generation. */
    std::uint64_t seed_;
    /* Pipes to pass to win. */
    std::size_t target_pipes_;
    /* Random generator shared by initialization and evolution. */
    std::mt19937_64 rng_;
    /* Networks, fitness scores and genetic settings. */
    GannPopulation population_;
    /* World with one bird per individual. */
    World world_;
    /*
     * Jump actions, indexed like the birds and networks. Not a std::vector<bool>,
     * because that cannot be passed as a span.
     */
    std::unique_ptr<bool[]> actions_;
    /* Last statistics of a fully evaluated generation. */
    std::optional<GannPopulationStats> last_stats_;
    /* Fittest individual so far. */
    std::optional<GannIndividual> best_ever_;
    /* True once a bird reached target_pipes_; blocks further evolution. */
    bool completed_{false};
};