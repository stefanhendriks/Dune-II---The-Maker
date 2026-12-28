/*
 * Headless Flappy simulation and training using Gann neural networks.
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

#include "FlappyArguments.hpp"
#include "FlappyCsv.hpp"
#include "FlappyParameters.hpp"
#include "FlappyTraining.hpp"
#include "GannPrint.hpp"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstddef>
#include <ctime>
#include <exception>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <mutex>
#include <sstream>
#include <stdexcept>
#include <string>
#include <thread>
#include <vector>

namespace {
void printStats(const GannPopulationStats& stats)
{
    std::cout << "Generation " << stats.generation + 1
              << ": best=" << stats.best_fitness
              << ", average=" << stats.average_fitness
              << ", worst=" << stats.worst_fitness << std::endl;
}

std::size_t winnerIndex(const FlappyTraining& training)
{
    const auto birds = training.world().birds();
    const auto winner = std::find_if(birds.begin(), birds.end(), [&training](const Bird& bird) {
        return bird.pipes_passed >= training.target_pipes();
    });
    if (winner == birds.end()) {
        throw std::logic_error("No bird reached the target");
    }
    return static_cast<std::size_t>(winner - birds.begin());
}

std::filesystem::path saveChampion(const Gann& network)
{
    const auto now = std::chrono::system_clock::now();
    const auto time = std::chrono::system_clock::to_time_t(now);
    std::tm local_time{};
    #ifdef _WIN32
    localtime_s(&local_time, &time);
    #else
    localtime_r(&time, &local_time);
    #endif
    const auto milliseconds = std::chrono::duration_cast<std::chrono::milliseconds>(
                                  now.time_since_epoch()).count() % 1000;
    std::ostringstream timestamp;
    timestamp << std::put_time(&local_time, "%Y-%m-%d_%H-%M-%S")
              << '-' << std::setfill('0') << std::setw(3) << milliseconds;

    const std::filesystem::path directory("saved_networks");
    std::filesystem::create_directories(directory);
    auto path = directory / ("run_" + timestamp.str() + ".gann");
    for (std::size_t suffix = 1; std::filesystem::exists(path); ++suffix) {
        path = directory / ("run_" + timestamp.str() + "_" + std::to_string(suffix) + ".gann");
    }

    std::ofstream output(path);
    if (!output || !network.save(output) || !output.flush()) {
        throw std::runtime_error("Cannot save the champion: " + path.string());
    }
    return path;
}

void printFinalProgress(const FlappyTraining& training, const std::string& save_path)
{
    const auto& stats = *training.last_stats();
    printStats(stats);
    const auto winner_index = winnerIndex(training);
    const auto& winner = training.world().birds()[winner_index];
    const auto& individual = training.population().individual(winner_index);
    std::cout << "Target reached: bird " << winner_index + 1
              << ", pipes passed=" << winner.pipes_passed
              << ", fitness=" << individual.fitness << std::endl;
    std::cout << GannPrint(individual.network);
    std::cout.flush();
    const auto champion_path = saveChampion(individual.network);
    std::cout << "Champion saved: " << champion_path.string() << std::endl;
    if (!save_path.empty()) {
        std::ofstream output(save_path);
        if (!output || !individual.network.save(output) || !output.flush()) {
            throw std::runtime_error("Cannot write a copy of the champion: " + save_path);
        }
        std::cout << "Champion copy saved: " << save_path << std::endl;
    }
}

GannPopulationConfig populationConfig()
{
    GannPopulationConfig config;
    config.population_size = 200;
    config.network_config.layers = {3, 4, 1};
    config.network_config.hidden_activation = Activation::Tanh;
    config.network_config.output_activation = Activation::Sigmoid;
    return config;
}

struct Simulation {
    std::size_t line;
    std::string parameters;
    GannGeneticsConfig genetics;
};

struct Result {
    FlappyCsvRow csv;
    /* The block of this simulation in the result file. */
    std::string text;
    bool failed;
};

std::vector<Simulation> readSimulations(const std::string& path)
{
    std::ifstream input(path);
    if (!input) {
        throw std::runtime_error("Cannot open the batch file: " + path);
    }

    std::vector<Simulation> simulations;
    std::string line;
    while (std::getline(input, line)) {
        const std::size_t number = simulations.size() + 1;
        if (!line.empty() && line.back() == '\r') line.pop_back();
        std::string error;
        const auto genetics = parseGeneticsLine(line, error);
        if (!genetics) {
            throw std::runtime_error(path + " line " + std::to_string(number) + ": " + error);
        }
        simulations.push_back({number, line, *genetics});
    }
    if (simulations.empty()) {
        throw std::runtime_error("No simulations in the batch file: " + path);
    }
    return simulations;
}

/* Uses no shared state, so simulations can run on any thread. */
Result runSimulation(const Simulation& simulation, std::size_t target_pipes, std::size_t generations)
{
    /* Line 1 gets the seed of the single simulation. */
    const std::uint64_t seed = 42 + simulation.line - 1;
    std::ostringstream text;
    text << "=== simulation " << simulation.line << " ===\n"
         << "line: " << simulation.line << '\n'
         << "parameters: " << simulation.parameters << '\n'
         << "seed: " << seed << '\n';
    FlappyCsvRow csv;
    csv.line = simulation.line;
    csv.seed = seed;
    csv.genetics = simulation.genetics;
    try {
        auto config = populationConfig();
        config.genetics_config = simulation.genetics;
        FlappyTraining training(config, seed, target_pipes);
        std::size_t generation = 0;
        while (!training.completed() && generation < generations) {
            if (training.step()) ++generation;
        }

        const auto& best = *training.best_ever();
        text << "best_fitness: " << best.fitness << '\n'
             << "won_generation: " << (training.completed() ? std::to_string(generation) : "none") << '\n'
             << "--- network begin ---\n";
        if (!best.network.save(text)) {
            throw std::runtime_error("Cannot write the network");
        }
        text << "--- network end ---\n";
        csv.best_fitness = best.fitness;
        if (training.completed()) csv.won_generation = generation;
        csv.network = best.network;
        return {std::move(csv), text.str(), false};
    }
    catch (const std::exception& error) {
        text << "error: " << error.what() << '\n';
        return {std::move(csv), text.str(), true};
    }
}

/* Returns the process exit code. */
int runBatch(const FlappyBatchArguments& batch, std::size_t target_pipes)
{
    const auto simulations = readSimulations(batch.file);
    const std::string result_path = batch.file + ".results.txt";
    /* Opened before the simulations, so a bad path fails at once. */
    std::ofstream output(result_path);
    if (!output) {
        throw std::runtime_error("Cannot write the result file: " + result_path);
    }
    const std::string simulations_path = batch.file + ".simulations.csv";
    std::ofstream simulations_csv(simulations_path);
    if (!simulations_csv) {
        throw std::runtime_error("Cannot write the CSV file: " + simulations_path);
    }
    const std::string networks_path = batch.file + ".networks.csv";
    std::ofstream networks_csv(networks_path);
    if (!networks_csv) {
        throw std::runtime_error("Cannot write the CSV file: " + networks_path);
    }

    std::vector<Result> results;
    std::mutex results_mutex;
    std::atomic<std::size_t> next{0};
    const auto worker = [&] {
        for (std::size_t i = next++; i < simulations.size(); i = next++) {
            auto result = runSimulation(simulations[i], target_pipes, batch.generations);
            const std::lock_guard lock(results_mutex);
            results.push_back(std::move(result));
            std::cout << "Finished line " << simulations[i].line << " (" << results.size()
                      << " of " << simulations.size() << ")" << std::endl;
        }
    };

    const std::size_t cores = std::max(1U, std::thread::hardware_concurrency());
    {
        std::vector<std::jthread> pool;
        for (std::size_t i = 0; i < std::min(cores, simulations.size()); ++i) {
            pool.emplace_back(worker);
        }
    }
    std::ranges::sort(results, {}, [](const Result& result) { return result.csv.line; });

    output << "# flappy_sim batch: simulations=" << results.size() << " pipes=" << target_pipes
           << " generation_limit=" << batch.generations << '\n';
    bool failed = false;
    for (const auto& result : results) {
        output << '\n' << result.text;
        failed = failed || result.failed;
    }
    if (!output.flush()) {
        throw std::runtime_error("Cannot write the result file: " + result_path);
    }
    std::cout << "Results saved: " << result_path << std::endl;

    std::vector<FlappyCsvRow> rows;
    for (auto& result : results) {
        rows.push_back(std::move(result.csv));
    }
    writeSimulationsCsv(simulations_csv, rows);
    if (!simulations_csv.flush()) {
        throw std::runtime_error("Cannot write the CSV file: " + simulations_path);
    }
    writeNetworksCsv(networks_csv, rows);
    if (!networks_csv.flush()) {
        throw std::runtime_error("Cannot write the CSV file: " + networks_path);
    }
    std::cout << "CSV saved: " << simulations_path << ", " << networks_path << std::endl;
    return failed ? 1 : 0;
}
}

int main(int argc, char** argv)
{
    std::size_t target_pipes = 500;
    std::string save_path;
    FlappyBatchArguments batch;
    if (!parseFlappyArguments(argc, argv, target_pipes, save_path, &batch)) return 1;

    try {
        if (!batch.file.empty()) return runBatch(batch, target_pipes);

        auto config = populationConfig();
        config.genetics_config.mutation_rate = 0.1F;
        config.genetics_config.mutation_strength = 0.3F;
        config.genetics_config.mutation_method = MutationMethod::Gaussian;
        config.genetics_config.crossover_rate = 0.8F;
        config.genetics_config.crossover_method = CrossoverMethod::Uniform;
        config.genetics_config.tournament_size = 3;
        config.genetics_config.elite_count = std::max<std::size_t>(2, config.population_size / 2);

        FlappyTraining training(config, 42, target_pipes);
        while (!training.completed()) {
            training.step();
        }
        printFinalProgress(training, save_path);
    }
    catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
    return 0;
}
