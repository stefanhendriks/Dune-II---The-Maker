#pragma once

#include "Gann.hpp"
#include "GannGenetics.hpp"

#include <cstddef>
#include <cstdint>
#include <format>
#include <optional>
#include <ostream>
#include <span>
#include <sstream>
#include <string>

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

/* The column order is described in FORMAT.md. */
inline void writeNetworksCsv(std::ostream& out, std::span<const FlappyCsvRow> rows)
{
    out << "line,topology,hidden_activation,output_activation\n";
    for (const auto& row : rows) {
        out << row.line;
        if (row.network) {
            const char* separator = ",";
            for (const auto count : row.network->config().layers) {
                out << separator << count;
                separator = "-";
            }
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
