#include "FlappyTraining.hpp"

#include <algorithm>
#include <array>
#include <stdexcept>
#include <utility>

namespace {
GannPopulation createPopulation(const GannPopulationConfig& config, std::mt19937_64& rng)
{
    const auto& layers = config.network_config.layers;
    if (layers.size() < 2 || layers.front() != 3 || layers.back() != 1) {
        throw std::invalid_argument("Flappy nécessite un réseau avec 3 entrées et 1 sortie");
    }

    auto population = GannPopulation::create(config, rng);
    if (!population) {
        throw std::invalid_argument("Impossible de créer la population Gann");
    }
    return std::move(*population);
}
}

FlappyTraining::FlappyTraining(const GannPopulationConfig& config, std::uint64_t seed, std::size_t target_pipes)
    : seed_(seed), target_pipes_(target_pipes), rng_(seed),
      population_(createPopulation(config, rng_)),
      world_(population_.size(), seed), actions_(std::make_unique<bool[]>(population_.size()))
{
    if (target_pipes == 0) {
        throw std::invalid_argument("Le nombre de tuyaux cible doit être positif");
    }
}

bool FlappyTraining::step()
{
    if (completed_) return false;

    for (std::size_t i = 0; i < population_.size(); ++i) {
        actions_[i] = false;
        if (!world_.birds()[i].alive) continue;

        const auto sensors = world_.get_sensors(i);
        const std::array<float, 3> inputs = {
            static_cast<float>(sensors[0]), static_cast<float>(sensors[1]),
            static_cast<float>(sensors[2])
        };
        actions_[i] = population_.individual(i).network.run(inputs)[0] > 0.5F;
    }
    world_.step({actions_.get(), population_.size()});

    completed_ = std::any_of(world_.birds().begin(), world_.birds().end(), [this](const Bird& bird) {
        return bird.pipes_passed >= target_pipes_;
    });
    if (!completed_ && !world_.all_dead()) return false;

    for (std::size_t i = 0; i < population_.size(); ++i) {
        population_.set_fitness(i, static_cast<float>(world_.birds()[i].fitness()));
    }
    last_stats_ = population_.statistics();
    if (completed_) return true;

    if (!population_.evolve(rng_)) {
        throw std::runtime_error("Impossible de créer la génération suivante");
    }
    /* Même parcours pour comparer les individus et les générations équitablement. */
    world_.reset(seed_);
    return true;
}