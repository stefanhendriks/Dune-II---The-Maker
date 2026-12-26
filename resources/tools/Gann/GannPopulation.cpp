#include "GannPopulation.hpp"

#include <algorithm>
#include <cassert>
#include <cmath>
#include <limits>
#include <ranges>
#include <utility>
#include <vector>

GannPopulation::GannPopulation(const GannPopulationConfig& config)
    : config_(config),
      genetics_(config.genetics_config)
{
}

std::optional<GannPopulation> GannPopulation::create(
    const GannPopulationConfig& config,
    std::mt19937_64& rng)
{
    if (config.population_size == 0) {
        return std::nullopt;
    }

    GannPopulation population(config);
    population.individuals_.reserve(config.population_size);
    population.fitness_evaluated_.resize(config.population_size, false);

    for (std::size_t i = 0; i < config.population_size; ++i) {
        auto network = Gann::create(config.network_config);
        if (!network) {
            return std::nullopt;
        }

        network->randomize(rng);
        population.individuals_.push_back(GannIndividual{std::move(*network), 0.0F});
    }

    return population;
}

void GannPopulation::set_fitness(std::size_t individual, float fitness)
{
    assert(individual < individuals_.size());
    if (individual >= individuals_.size()) {
        return;
    }

    if (!fitness_evaluated_[individual]) {
        fitness_evaluated_[individual] = true;
        ++evaluated_count_;
    }
    individuals_[individual].fitness = std::isfinite(fitness) ? fitness : 0.0F;
    evaluated_ = evaluated_count_ == individuals_.size();
}

void GannPopulation::set_fitness(std::span<const float> fitness)
{
    if (fitness.size() != individuals_.size()) {
        evaluated_ = false;
        evaluated_count_ = 0;
        std::fill(fitness_evaluated_.begin(), fitness_evaluated_.end(), false);
        return;
    }

    for (std::size_t i = 0; i < fitness.size(); ++i) {
        individuals_[i].fitness = std::isfinite(fitness[i]) ? fitness[i] : 0.0F;
        fitness_evaluated_[i] = true;
    }
    evaluated_count_ = individuals_.size();
    evaluated_ = true;
}

bool GannPopulation::evolve(std::mt19937_64& rng)
{
    if (!evaluated_ || individuals_.empty()) {
        return false;
    }

    std::vector<float> fitness;
    fitness.reserve(individuals_.size());
    for (const GannIndividual& individual : individuals_) {
        fitness.push_back(individual.fitness);
    }

    std::vector<std::size_t> elite_indices = genetics_.select_elites(fitness);
    std::vector<GannIndividual> next_generation;
    next_generation.reserve(individuals_.size());

    for (const std::size_t elite_index : elite_indices) {
        GannIndividual elite = individuals_[elite_index];
        elite.fitness = 0.0F;
        next_generation.push_back(std::move(elite));
    }

    while (next_generation.size() < individuals_.size()) {
        const auto parent_a_index = genetics_.select_tournament(fitness, rng);
        const auto parent_b_index = genetics_.select_tournament(fitness, rng);

        if (!parent_a_index || !parent_b_index) {
            break;
        }

        const Gann& parent_a = individuals_[*parent_a_index].network;
        const Gann& parent_b = individuals_[*parent_b_index].network;
        auto child = genetics_.crossover(parent_a, parent_b, rng);

        if (!child) {
            child = Gann::create(config_.network_config);
            if (!child) {
                break;
            }
            child->randomize(rng);
        }

        genetics_.mutate(*child, rng);
        next_generation.push_back(GannIndividual{std::move(*child), 0.0F});
    }

    if (next_generation.size() != individuals_.size()) {
        return false;
    }

    individuals_ = std::move(next_generation);
    ++generation_;
    fitness_evaluated_.assign(individuals_.size(), false);
    evaluated_count_ = 0;
    evaluated_ = false;
    return true;
}

std::size_t GannPopulation::size() const noexcept
{
    return individuals_.size();
}

std::size_t GannPopulation::generation() const noexcept
{
    return generation_;
}

const GannIndividual &GannPopulation::individual(std::size_t index) const
{
    assert(index < individuals_.size());
    return individuals_[index];
}

GannIndividual &GannPopulation::individual(std::size_t index)
{
    assert(index < individuals_.size());
    return individuals_[index];
}

std::span<const GannIndividual> GannPopulation::individuals() const noexcept
{
    return individuals_;
}

GannPopulationStats GannPopulation::statistics() const
{
    GannPopulationStats stats;
    stats.generation = generation_;

    if (individuals_.empty()) {
        return stats;
    }

    std::optional<std::size_t> best_index;
    float sum = 0.0F;
    float worst = individuals_[0].fitness;

    for (std::size_t i = 0; i < individuals_.size(); ++i) {
        const float fitness = individuals_[i].fitness;
        sum += fitness;

        if (fitness < worst) {
            worst = fitness;
        }

        if (!best_index || fitness > individuals_[*best_index].fitness) {
            best_index = i;
        }
    }

    stats.best_individual = *best_index;
    stats.best_fitness = individuals_[*best_index].fitness;
    stats.worst_fitness = worst;
    stats.average_fitness = sum / static_cast<float>(individuals_.size());
    return stats;
}

const GannIndividual *GannPopulation::best_individual() const noexcept
{
    if (individuals_.empty()) {
        return nullptr;
    }

    const GannIndividual* best = &individuals_[0];
    for (const GannIndividual& individual : individuals_) {
        if (individual.fitness > best->fitness) {
            best = &individual;
        }
    }
    return best;
}

const GannPopulationConfig &GannPopulation::config() const noexcept
{
    return config_;
}
