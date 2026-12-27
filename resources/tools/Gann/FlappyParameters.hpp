#pragma once

#include "GannGenetics.hpp"

#include <charconv>
#include <cmath>
#include <cstddef>
#include <optional>
#include <set>
#include <sstream>
#include <string>

/*
 * Parses one line of a flappy_sim batch file: every genetics parameter once, as
 * name=value, separated by spaces. There are no defaults. Returns std::nullopt
 * and sets error when a parameter is missing, unknown, repeated or invalid.
 */
inline std::optional<GannGeneticsConfig> parseGeneticsLine(const std::string& line, std::string& error)
{
    const auto parseCount = [](const std::string& text, std::size_t& count) {
        const auto result = std::from_chars(text.data(), text.data() + text.size(), count);
        return result.ec == std::errc{} && result.ptr == text.data() + text.size();
    };
    const auto parseNumber = [](const std::string& text, float& number) {
        std::istringstream stream(text);
        return (stream >> number) && stream.eof() && std::isfinite(number) && number >= 0.0F;
    };

    GannGeneticsConfig config;
    std::set<std::string> seen;
    std::istringstream words(line);
    std::string word;
    while (words >> word) {
        const auto separator = word.find('=');
        const std::string name = word.substr(0, separator);
        const std::string value = separator == std::string::npos ? "" : word.substr(separator + 1);
        bool valid = false;

        if (name == "mutation_rate") {
            valid = parseNumber(value, config.mutation_rate) && config.mutation_rate <= 1.0F;
        }
        else if (name == "mutation_strength") {
            valid = parseNumber(value, config.mutation_strength);
        }
        else if (name == "mutation_method") {
            valid = value == "gaussian" || value == "reset";
            config.mutation_method = value == "reset" ? MutationMethod::Reset : MutationMethod::Gaussian;
        }
        else if (name == "crossover_rate") {
            valid = parseNumber(value, config.crossover_rate) && config.crossover_rate <= 1.0F;
        }
        else if (name == "crossover_method") {
            valid = value == "uniform" || value == "blend";
            config.crossover_method = value == "blend" ? CrossoverMethod::Blend : CrossoverMethod::Uniform;
        }
        else if (name == "tournament_size") {
            valid = parseCount(value, config.tournament_size) && config.tournament_size > 0;
        }
        else if (name == "elite_count") {
            valid = parseCount(value, config.elite_count);
        }
        else {
            error = "unknown parameter: " + name;
            return std::nullopt;
        }

        if (!valid) {
            error = "invalid value: " + word;
            return std::nullopt;
        }
        if (!seen.insert(name).second) {
            error = "repeated parameter: " + name;
            return std::nullopt;
        }
    }

    for (const char* name : {"mutation_rate", "mutation_strength", "mutation_method", "crossover_rate",
                             "crossover_method", "tournament_size", "elite_count"
                            }) {
        if (!seen.contains(name)) {
            error = std::string("missing parameter: ") + name;
            return std::nullopt;
        }
    }
    return config;
}
