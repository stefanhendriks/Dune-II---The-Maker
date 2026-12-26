#include "GannGenetics.hpp"

#include <algorithm>
#include <cmath>
#include <limits>
#include <utility>
#include <vector>

namespace {

float clamp_probability(float value) noexcept
{
    if (!std::isfinite(value)) {
        return 0.0F;
    }
    return std::clamp(value, 0.0F, 1.0F);
}

bool crossover_config_matches(const Gann &parent_a, const Gann &parent_b) noexcept
{
    const GannConfig &config_a = parent_a.config();
    const GannConfig &config_b = parent_b.config();

    return config_a.layers == config_b.layers &&
           config_a.hidden_activation == config_b.hidden_activation &&
           config_a.output_activation == config_b.output_activation;
}

} // namespace

GannGenetics::GannGenetics(const GannGeneticsConfig& config)
    : config_(config)
{
    config_.mutation_rate = clamp_probability(config_.mutation_rate);
    config_.crossover_rate = clamp_probability(config_.crossover_rate);

    if (!std::isfinite(config_.mutation_strength) || config_.mutation_strength < 0.0F) {
        config_.mutation_strength = 0.0F;
    }

    config_.tournament_size = std::max<std::size_t>(config_.tournament_size, 1);
}

void GannGenetics::mutate(Gann& network, std::mt19937_64& rng) const
{
    if (config_.mutation_rate == 0.0F || config_.mutation_strength == 0.0F) {
        return;
    }

    std::uniform_real_distribution<float> probability(0.0F, 1.0F);

    if (config_.mutation_method == MutationMethod::Gaussian) {
        std::normal_distribution<float> gaussian(0.0F, config_.mutation_strength);
        for (float &weight : network.weights()) {
            if (probability(rng) < config_.mutation_rate) {
                weight += gaussian(rng);
            }
        }
        return;
    }

    std::uniform_real_distribution<float> reset_value(-0.5F, 0.5F);
    for (float &weight : network.weights()) {
        if (probability(rng) < config_.mutation_rate) {
            weight = reset_value(rng);
        }
    }
}

std::optional<Gann> GannGenetics::crossover(const Gann& parent_a,
                                            const Gann& parent_b,
                                            std::mt19937_64& rng) const
{
    if (!crossover_config_matches(parent_a, parent_b)) {
        return std::nullopt;
    }

    const auto weights_a = parent_a.weights();
    const auto weights_b = parent_b.weights();
    if (weights_a.size() != weights_b.size()) {
        return std::nullopt;
    }

    auto child = Gann::create(parent_a.config());
    if (!child) {
        return std::nullopt;
    }

    std::uniform_real_distribution<float> probability(0.0F, 1.0F);
    auto child_weights = child->weights();

    if (config_.crossover_method == CrossoverMethod::Uniform) {
        for (std::size_t i = 0; i < child_weights.size(); ++i) {
            if (probability(rng) < config_.crossover_rate) {
                child_weights[i] = probability(rng) < 0.5F ? weights_a[i] : weights_b[i];
            } else {
                child_weights[i] = weights_a[i];
            }
        }
    } else {
        std::uniform_real_distribution<float> blend(0.0F, 1.0F);
        for (std::size_t i = 0; i < child_weights.size(); ++i) {
            if (probability(rng) < config_.crossover_rate) {
                const float ratio = blend(rng);
                child_weights[i] = weights_a[i] + (weights_b[i] - weights_a[i]) * ratio;
            } else {
                child_weights[i] = weights_a[i];
            }
        }
    }

    return child;
}

std::optional<std::size_t> GannGenetics::select_tournament(std::span<const float> fitness,
                                                           std::mt19937_64& rng) const
{
    if (fitness.empty()) {
        return std::nullopt;
    }

    std::uniform_int_distribution<std::size_t> participant(0, fitness.size() - 1);
    std::optional<std::size_t> winner;

    for (std::size_t i = 0; i < config_.tournament_size; ++i) {
        const std::size_t candidate = participant(rng);
        if (!std::isfinite(fitness[candidate])) {
            continue;
        }

        if (!winner || fitness[candidate] > fitness[*winner]) {
            winner = candidate;
        }
    }

    return winner;
}

std::vector<std::size_t> GannGenetics::select_elites(std::span<const float> fitness) const
{
    std::vector<std::size_t> candidates;
    candidates.reserve(fitness.size());

    for (std::size_t i = 0; i < fitness.size(); ++i) {
        if (std::isfinite(fitness[i])) {
            candidates.push_back(i);
        }
    }

    std::ranges::sort(candidates, [&fitness](std::size_t a, std::size_t b) {
        return fitness[a] > fitness[b];
    });

    const std::size_t elite_count = std::min(config_.elite_count, candidates.size());
    candidates.resize(elite_count);
    return candidates;
}

const GannGeneticsConfig &GannGenetics::config() const noexcept
{
    return config_;
}
