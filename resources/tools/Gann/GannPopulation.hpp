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
#include "GannGenetics.hpp"

#include <cstddef>
#include <optional>
#include <random>
#include <span>
#include <vector>

/* Settings of an evolving Gann population. */
struct GannPopulationConfig {
    /*
     * Number of individuals created at the start.
     * Zero makes GannPopulation::create() fail.
     */
    std::size_t population_size{100};

    /* Topology and activations of every network in the population. */
    GannConfig network_config;

    /* Mutation, crossover, tournament and elitism settings. */
    GannGeneticsConfig genetics_config;
};

/* One member of a population. */
struct GannIndividual {
    /* The neural network of this individual. */
    Gann network;

    /* Fitness given after evaluation. Higher is better. */
    float fitness{0.0F};
};

/* Numbers that describe the current population. */
struct GannPopulationStats {
    /* Current generation number. */
    std::size_t generation{0};

    /* Highest fitness of all individuals. */
    float best_fitness{0.0F};

    /* Average fitness of the population. */
    float average_fitness{0.0F};

    /* Lowest fitness of all individuals. */
    float worst_fitness{0.0F};

    /* Index of the individual with the best fitness. */
    std::size_t best_individual{0};
};

/*
 * An evolving population of Gann networks.
 *
 * One full cycle: create, set every fitness, evolve(), then set the fitness of
 * the next generation.
 */
class GannPopulation {
public:

    /*
     * Creates a full population of networks initialized by randomize(rng).
     * Returns std::nullopt when population_size is 0 or the topology is invalid.
     */
    static std::optional<GannPopulation> create(const GannPopulationConfig& config, std::mt19937_64& rng);

    /* Sets the fitness of one individual. index must exist. */
    void set_fitness(std::size_t individual, float fitness);

    /*
     * Sets every fitness, in the order of the individuals. The span must hold
     * exactly population_size values. A wrong size discards all current
     * evaluation data.
     */
    void set_fitness(std::span<const float> fitness);

    /*
     * Builds the next generation once every individual is evaluated.
     * Keeps the elites, then fills the population through selection, crossover
     * and mutation. Returns false when evaluation is incomplete or the next
     * generation cannot be built.
     */
    bool evolve(std::mt19937_64& rng);

    /* Number of individuals in the population. */
    std::size_t size() const noexcept;

    /* Current generation number, starting at 0. */
    std::size_t generation() const noexcept;

    /* Read-only access to the individual at index. index must be below size(). */
    const GannIndividual &individual(std::size_t index) const;

    /* Writable access to the individual at index. index must be below size(). */
    GannIndividual &individual(std::size_t index);

    /* Read-only view on all individuals. */
    std::span<const GannIndividual> individuals() const noexcept;

    /*
     * Computes fitness statistics of the current generation, straight from the
     * values of the individuals.
     */
    GannPopulationStats statistics() const;

    /* Individual with the best current fitness, or nullptr when empty. */
    const GannIndividual *best_individual() const noexcept;

    /* Settings used by the population. */
    const GannPopulationConfig &config() const noexcept;

private:
    explicit GannPopulation(const GannPopulationConfig& config);

    GannPopulationConfig config_;

    GannGenetics genetics_;

    std::vector<GannIndividual> individuals_;
    std::vector<bool> fitness_evaluated_;

    std::size_t generation_{0};

    bool evaluated_{false};
    std::size_t evaluated_count_{0};
};