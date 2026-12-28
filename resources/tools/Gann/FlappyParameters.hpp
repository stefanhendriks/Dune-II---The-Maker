#pragma once

#include "GannGenetics.hpp"

#include <array>
#include <charconv>
#include <cmath>
#include <cstddef>
#include <sstream>
#include <string>

inline constexpr std::array<const char*, 7> kGeneticsParameterNames{
    "mutation_rate", "mutation_strength", "mutation_method", "crossover_rate",
    "crossover_method", "tournament_size", "elite_count"
};

/*
 * Sets one genetics parameter from its text. name must be one of
 * kGeneticsParameterNames. Returns false when the value is invalid.
 */
inline bool setGeneticsParameter(GannGeneticsConfig& config, const std::string& name, const std::string& value)
{
    const auto parseCount = [](const std::string& text, std::size_t& count) {
        const auto result = std::from_chars(text.data(), text.data() + text.size(), count);
        return result.ec == std::errc{} && result.ptr == text.data() + text.size();
    };
    const auto parseNumber = [](const std::string& text, float& number) {
        std::istringstream stream(text);
        return (stream >> number) && stream.eof() && std::isfinite(number) && number >= 0.0F;
    };

    if (name == "mutation_rate") {
        return parseNumber(value, config.mutation_rate) && config.mutation_rate <= 1.0F;
    }
    if (name == "mutation_strength") {
        return parseNumber(value, config.mutation_strength);
    }
    if (name == "mutation_method") {
        config.mutation_method = value == "reset" ? MutationMethod::Reset : MutationMethod::Gaussian;
        return value == "gaussian" || value == "reset";
    }
    if (name == "crossover_rate") {
        return parseNumber(value, config.crossover_rate) && config.crossover_rate <= 1.0F;
    }
    if (name == "crossover_method") {
        config.crossover_method = value == "blend" ? CrossoverMethod::Blend : CrossoverMethod::Uniform;
        return value == "uniform" || value == "blend";
    }
    if (name == "tournament_size") {
        return parseCount(value, config.tournament_size) && config.tournament_size > 0;
    }
    return name == "elite_count" && parseCount(value, config.elite_count);
}
