#pragma once

#include "FlappyParameters.hpp"
#include "Gann.hpp"
#include "GannGenetics.hpp"

#include <algorithm>
#include <charconv>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <format>
#include <fstream>
#include <istream>
#include <optional>
#include <ostream>
#include <span>
#include <sstream>
#include <string>
#include <system_error>
#include <vector>

/* The CSV data of one batch simulation. A failed one has no result and no network. */
struct FlappyCsvRow {
    std::size_t line{0};
    std::uint64_t seed{0};
    GannGeneticsConfig genetics;
    std::optional<float> best_fitness;
    std::optional<std::size_t> won_generation;
    std::optional<Gann> network;
};

inline void writeSimulationsCsv(std::ostream& out, std::span<const FlappyCsvRow> rows)
{
    out << "line,seed,mutation_rate,mutation_strength,mutation_method,crossover_rate,"
           "crossover_method,tournament_size,elite_count,best_fitness,won_generation\n";
    for (const auto& row : rows) {
        const auto& genetics = row.genetics;
        out << std::format("{},{},{},{},{},{},{},{},{},", row.line, row.seed,
                           genetics.mutation_rate, genetics.mutation_strength,
                           genetics.mutation_method == MutationMethod::Reset ? "reset" : "gaussian",
                           genetics.crossover_rate,
                           genetics.crossover_method == CrossoverMethod::Blend ? "blend" : "uniform",
                           genetics.tournament_size, genetics.elite_count);
        if (row.best_fitness) out << std::format("{}", *row.best_fitness);
        out << ',';
        if (row.won_generation) out << *row.won_generation;
        out << '\n';
    }
}

/* The layer sizes as one cell, input first, such as 3-4-1. */
inline std::string csvTopology(std::span<const std::size_t> layers)
{
    std::string topology;
    for (const auto count : layers) {
        if (!topology.empty()) topology += '-';
        topology += std::to_string(count);
    }
    return topology;
}

/*
 * Appends one row per world of a flappy_validate run to a CSV file, after a
 * header when the file is new or empty. world_seeds and passed are in world order
 * and have the same size. Returns false when the file cannot be written.
 */
inline bool appendValidationCsv(const std::filesystem::path& path, std::span<const std::size_t> layers,
                                std::span<const std::uint64_t> world_seeds, std::span<const std::uint8_t> passed)
{
    std::error_code error;
    const bool is_new = !std::filesystem::exists(path, error) || std::filesystem::file_size(path, error) == 0;
    std::ofstream out(path, std::ios::app);
    if (is_new) out << "topology,world_seed,passed\n";
    const std::string topology = csvTopology(layers);
    for (std::size_t i = 0; i < world_seeds.size(); ++i) {
        out << std::format("{},{},{}\n", topology, world_seeds[i], passed[i] != 0 ? 1 : 0);
    }
    return static_cast<bool>(out.flush());
}

/* The column order is described in FORMAT.md. */
inline void writeNetworksCsv(std::ostream& out, std::span<const FlappyCsvRow> rows)
{
    out << "line,topology,hidden_activation,output_activation\n";
    for (const auto& row : rows) {
        out << row.line;
        if (row.network) {
            out << ',' << csvTopology(row.network->config().layers);
            /* The activation names are those of the second line of the Gann2 format. */
            std::stringstream saved;
            row.network->save(saved);
            std::string header;
            std::string hidden;
            std::string output;
            std::getline(saved, header);
            std::getline(saved, hidden, ',');
            saved >> output;
            out << ',' << hidden << ',' << output;
            for (const float weight : row.network->weights()) {
                out << std::format(",{:.8e}", weight);
            }
        }
        out << '\n';
    }
}

/* One data row of a batch CSV file. */
struct FlappyCsvSimulation {
    /* The genetics parameters as name=value words, in the column order of the file. */
    std::string parameters;
    GannGeneticsConfig genetics;
    std::uint64_t seed{0};
};

/*
 * Reads a batch CSV file: a header with the names of all genetics parameters and
 * seed, then one simulation per row; a line starting with # is skipped, also before the header. See FORMAT.md. Returns std::nullopt and sets error,
 * which starts with the line number, when the header or a row is invalid.
 */
inline std::optional<std::vector<FlappyCsvSimulation>> readSimulationsCsv(std::istream& in, std::string& error)
{
    const auto split = [](const std::string& line) {
        std::vector<std::string> cells;
        std::size_t start = 0;
        for (auto comma = line.find(','); comma != std::string::npos; comma = line.find(',', start)) {
            cells.push_back(line.substr(start, comma - start));
            start = comma + 1;
        }
        cells.push_back(line.substr(start));
        return cells;
    };

    std::vector<std::string> names;
    std::vector<FlappyCsvSimulation> simulations;
    std::string line;
    std::size_t number = 0;
    const auto fail = [&](const std::string& reason) {
        error = "line " + std::to_string(number) + ": " + reason;
        return std::nullopt;
    };

    while (std::getline(in, line)) {
        ++number;
        if (number == 1 && line.starts_with("\xEF\xBB\xBF")) line.erase(0, 3);
        if (line.starts_with('#')) continue;
        if (!line.empty() && line.back() == '\r') line.pop_back();
        if (line.empty()) return fail("empty line");
        const auto cells = split(line);

        if (names.empty()) {
            for (const auto& name : cells) {
                if (name != "seed"
                        && std::ranges::find(kGeneticsParameterNames, name) == kGeneticsParameterNames.end()) {
                    return fail("unknown parameter: " + name);
                }
                if (std::ranges::find(names, name) != names.end()) {
                    return fail("repeated parameter: " + name);
                }
                names.push_back(name);
            }
            for (const std::string name : kGeneticsParameterNames) {
                if (std::ranges::find(names, name) == names.end()) {
                    return fail("missing parameter: " + name);
                }
            }
            if (std::ranges::find(names, "seed") == names.end()) {
                return fail("missing parameter: seed");
            }
            continue;
        }

        if (cells.size() < names.size()) return fail("missing parameter: " + names[cells.size()]);
        if (cells.size() > names.size()) return fail("too many values");
        std::string parameters;
        GannGeneticsConfig genetics;
        std::uint64_t seed = 0;
        for (std::size_t i = 0; i < names.size(); ++i) {
            const std::string word = names[i] + "=" + cells[i];
            if (names[i] == "seed") {
                const char* end = cells[i].data() + cells[i].size();
                const auto result = std::from_chars(cells[i].data(), end, seed);
                if (result.ec != std::errc{} || result.ptr != end) return fail("invalid value: " + word);
                continue;
            }
            /* Number parsing would skip leading spaces. */
            if (cells[i].find_first_of(" \t\r\v\f") != std::string::npos
                    || !setGeneticsParameter(genetics, names[i], cells[i])) {
                return fail("invalid value: " + word);
            }
            if (!parameters.empty()) parameters += ' ';
            parameters += word;
        }
        simulations.push_back({parameters, genetics, seed});
    }
    if (names.empty()) {
        number = std::max<std::size_t>(number, 1);
        return fail("missing header");
    }
    return simulations;
}
