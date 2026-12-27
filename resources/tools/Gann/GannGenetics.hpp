/*
 * Gann Genetics - Genetic operators for Gann networks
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

#include "Gann.hpp"

#include <cstddef>
#include <optional>
#include <random>
#include <span>
#include <vector>

/* How a weight selected for mutation is changed. */
enum class MutationMethod {
    /* Adds a normally distributed change around 0. */
    Gaussian,
    /* Replaces the weight with a new random value in [-0.5, 0.5]. */
    Reset
};

/* How the weights of two parents are combined. */
enum class CrossoverMethod {
    /* Takes each weight from one of the two parents. */
    Uniform,
    /* Interpolates each weight between the values of the two parents. */
    Blend
};

/* Mutation, crossover, selection and elitism settings. */
struct GannGeneticsConfig {
    /*
     * Chance that a weight mutates. The constructor clamps it to [0, 1].
     * NaN or infinity becomes 0.
     */
    float mutation_rate{0.05F};

    /*
     * Standard deviation of a Gaussian mutation. Must be finite and not negative.
     * A negative or invalid value becomes 0.
     */
    float mutation_strength{0.10F};

    /* Operation applied to mutated weights. */
    MutationMethod mutation_method{MutationMethod::Gaussian};

    /*
     * Chance that a weight of the child is crossed over.
     * The constructor clamps it to [0, 1].
     */
    float crossover_rate{0.80F};

    /* Operation used to build the weights of the child. */
    CrossoverMethod crossover_method{CrossoverMethod::Uniform};

    /* Number of tournament participants. Zero becomes 1. */
    std::size_t tournament_size{3};

    /*
     * Largest number of individuals kept by elitism.
     * Limited to what is available at selection time.
     */
    std::size_t elite_count{10};
};

/* Genetic operations on Gann networks. */
class GannGenetics {
public:
    /*
     * Normalizes the settings: chances are limited to [0, 1], the mutation
     * strength is validated and tournament_size is at least 1.
     */
    explicit GannGenetics(const GannGeneticsConfig& config);

    /*
     * Mutates the network in place.
     * Every weight is considered on its own. Gaussian adds a normal change, Reset
     * replaces the weight with a uniform value in [-0.5, 0.5]. The caller
     * provides rng.
     */
    void mutate(Gann& network, std::mt19937_64& rng) const;

    /*
     * Crosses two compatible parents.
     * Both must have the same layers and activations. Returns a new child with the
     * topology of parent_a, or std::nullopt when the topologies or weight counts
     * differ or the child cannot be created.
     */
    std::optional<Gann> crossover(const Gann& parent_a, const Gann& parent_b, std::mt19937_64& rng) const;

    /*
     * Picks a tournament winner, maximizing fitness.
     * fitness[i] belongs to individual i. NaN and infinite values are ignored.
     * Returns std::nullopt when the span is empty or when no finite value was
     * drawn.
     */
    std::optional<std::size_t> select_tournament(std::span<const float> fitness, std::mt19937_64& rng) const;

    /*
     * Returns the indices of the best individuals, highest fitness first.
     * NaN and infinite values are left out. Returns at most elite_count indices
     * and never more than there are finite values.
     */
    std::vector<std::size_t> select_elites(std::span<const float> fitness) const;

    /* Returns the normalized settings used by this object. */
    const GannGeneticsConfig &config() const noexcept;

private:
    GannGeneticsConfig config_;
};