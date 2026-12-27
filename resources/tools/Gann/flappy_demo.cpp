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

#include "FlappyTraining.hpp"
#include "printGann.hpp"

#include <SDL3/SDL.h>

#include <algorithm>
#include <charconv>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <cstdio>
#include <ctime>
#include <exception>
#include <fstream>
#include <filesystem>
#include <iomanip>
#include <iostream>
#include <memory>
#include <sstream>
#include <stdexcept>
#include <string>
#include <string_view>

namespace {
void checkRender(bool success, const char* operation)
{
    if (!success) {
        throw std::runtime_error(std::string(operation) + " : " + SDL_GetError());
    }
}

void printStats(const GannPopulationStats& stats)
{
    std::cout << "Génération " << stats.generation + 1
              << " : meilleur=" << stats.best_fitness
              << ", moyenne=" << stats.average_fitness
              << ", minimum=" << stats.worst_fitness << std::endl;
}

std::size_t winnerIndex(const FlappyTraining& training)
{
    const auto birds = training.world().birds();
    const auto winner = std::find_if(birds.begin(), birds.end(), [&training](const Bird& bird) {
        return bird.pipes_passed >= training.target_pipes();
    });
    if (winner == birds.end()) {
        throw std::logic_error("Aucun oiseau n'a atteint l'objectif");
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
        throw std::runtime_error("Impossible de sauvegarder le champion : " + path.string());
    }
    return path;
}

void printProgress(const FlappyTraining& training, const std::string& save_path)
{
    const auto& stats = *training.last_stats();
    printStats(stats);
    if (training.completed()) {
        const auto winner_index = winnerIndex(training);
        const auto& winner = training.world().birds()[winner_index];
        const auto& network = training.population().individual(winner_index).network;
        std::cout << "Objectif atteint : oiseau " << winner_index + 1
                  << ", tuyaux franchis=" << winner.pipes_passed
                  << ", fitness=" << training.population().individual(winner_index).fitness << std::endl;
        printGann(std::cout, network);
        std::cout.flush();
        const auto champion_path = saveChampion(network);
        std::cout << "Champion sauvegardé : " << champion_path.string() << std::endl;
        if (!save_path.empty()) {
            std::ofstream output(save_path);
            if (!output || !network.save(output) || !output.flush()) {
                throw std::runtime_error("Impossible d'écrire une copie du champion : " + save_path);
            }
            std::cout << "Copie du champion sauvegardée : " << save_path << std::endl;
        }
    }
}

void drawBirds(SDL_Renderer* renderer, const World& world)
{
    const Config& cfg = world.config();
    const int radius = static_cast<int>(cfg.bird_radius);
    checkRender(SDL_SetRenderDrawColor(renderer, 255, 215, 0, 255), "SDL_SetRenderDrawColor");
    for (const Bird& bird : world.birds()) {
        if (!bird.alive) continue;
        for (int y = -radius; y <= radius; ++y) {
            const float half_width = static_cast<float>( std::sqrt(static_cast<double>(radius * radius - y * y)));
            const float center_x = static_cast<float>(cfg.bird_x);
            const float line_y = static_cast<float>(bird.y + y);
            checkRender(SDL_RenderLine(renderer, center_x - half_width, line_y, center_x + half_width, line_y), "SDL_RenderLine");
        }
    }
}

void drawPipes(SDL_Renderer* renderer, const World& world)
{
    const Config& cfg = world.config();
    SDL_SetRenderDrawColor(renderer, 76, 195, 135, 255);
    for (const Pipe& pipe : world.pipes()) {
        const float gap_top = static_cast<float>(pipe.gap_y - cfg.pipe_gap / 2);
        const float gap_bottom = static_cast<float>(pipe.gap_y + cfg.pipe_gap / 2);
        const SDL_FRect top{static_cast<float>(pipe.x), 0.0F,
                            static_cast<float>(cfg.pipe_width), gap_top};
        const SDL_FRect bottom{static_cast<float>(pipe.x), gap_bottom,
                               static_cast<float>(cfg.pipe_width),
                               static_cast<float>(cfg.world_height) - gap_bottom};
        SDL_RenderFillRect(renderer, &top);
        SDL_RenderFillRect(renderer, &bottom);
    }
}

void drawWorld(SDL_Renderer* renderer, const World& world)
{
    SDL_SetRenderDrawColor(renderer, 25, 34, 55, 255);
    SDL_RenderClear(renderer);
    drawPipes(renderer, world);
    drawBirds(renderer, world);
}

/*
void drawNetwork(SDL_Renderer* renderer, const Gann& network)
{
    const auto& layers = network.config().layers;
    const auto weights = network.weights();
    const SDL_FRect panel{25.0F, 30.0F, 750.0F, 540.0F};
    checkRender(SDL_SetRenderDrawColor(renderer, 20, 29, 48, 255), "SDL_SetRenderDrawColor");
    checkRender(SDL_RenderFillRect(renderer, &panel), "SDL_RenderFillRect");
    checkRender(SDL_SetRenderDrawColor(renderer, 240, 244, 250, 255), "SDL_SetRenderDrawColor");
    checkRender(SDL_RenderDebugText(renderer, 50.0F, 55.0F, "RESEAU DE L'OISEAU GAGNANT"), "SDL_RenderDebugText");
    checkRender(SDL_RenderDebugText(renderer, 50.0F, 75.0F, "Vert : poids positif | Rouge : poids negatif | b : biais (entree -1)"), "SDL_RenderDebugText");

    if (layers.size() > 12 || *std::max_element(layers.begin(), layers.end()) > 20) {
        checkRender(SDL_RenderDebugText(renderer, 50.0F, 120.0F,
                                        "Reseau trop grand pour le dessin ; voir les details dans le terminal."),
                    "SDL_RenderDebugText");
        return;
    }

    const auto xFor = [&layers](std::size_t layer) {
        return 80.0F + 620.0F * static_cast<float>(layer) / static_cast<float>(layers.size() - 1);
    };
    const auto yFor = [&layers](std::size_t layer, std::size_t neuron) {
        return 135.0F + 340.0F * static_cast<float>(neuron + 1) / static_cast<float>(layers[layer] + 1);
    };

    for (std::size_t layer = 1; layer < layers.size(); ++layer) {
        const auto offset = networkLayerOffset(network.config(), layer);
        for (std::size_t neuron = 0; neuron < layers[layer]; ++neuron) {
            const auto start = offset + neuron * (layers[layer - 1] + 1);
            for (std::size_t input = 0; input < layers[layer - 1]; ++input) {
                const float weight = weights[start + 1 + input];
                const auto brightness = static_cast<Uint8>(80.0F + 175.0F * std::min(std::abs(weight), 1.0F));
                checkRender(SDL_SetRenderDrawColor(renderer, weight < 0.0F ? brightness : 50,
                                                  weight < 0.0F ? 50 : brightness, 90, 255), "SDL_SetRenderDrawColor");
                checkRender(SDL_RenderLine(renderer, xFor(layer - 1), yFor(layer - 1, input),
                                           xFor(layer), yFor(layer, neuron)), "SDL_RenderLine");
            }
        }
    }

    for (std::size_t layer = 0; layer < layers.size(); ++layer) {
        const auto offset = layer > 0 ? networkLayerOffset(network.config(), layer) : 0;
        char label[64];
        std::snprintf(label, sizeof(label), "Couche %zu", layer);
        checkRender(SDL_SetRenderDrawColor(renderer, 240, 244, 250, 255), "SDL_SetRenderDrawColor");
        checkRender(SDL_RenderDebugText(renderer, xFor(layer) - 25.0F, 120.0F, label), "SDL_RenderDebugText");
        for (std::size_t neuron = 0; neuron < layers[layer]; ++neuron) {
            const SDL_FRect node{xFor(layer) - 6.0F, yFor(layer, neuron) - 6.0F, 12.0F, 12.0F};
            checkRender(SDL_SetRenderDrawColor(renderer, 255, 215, 0, 255), "SDL_SetRenderDrawColor");
            checkRender(SDL_RenderFillRect(renderer, &node), "SDL_RenderFillRect");
            if (layer > 0) {
                const float bias = weights[offset + neuron * (layers[layer - 1] + 1)];
                std::snprintf(label, sizeof(label), "b=%.2f", static_cast<double>(bias));
                checkRender(SDL_SetRenderDrawColor(renderer, 240, 244, 250, 255), "SDL_SetRenderDrawColor");
                checkRender(SDL_RenderDebugText(renderer, xFor(layer) + 10.0F, yFor(layer, neuron), label), "SDL_RenderDebugText");
            }
        }
    }
}
*/

int runVisual(FlappyTraining& training, const std::string& save_path)
{
    if (!SDL_Init(SDL_INIT_VIDEO)) {
        std::cerr << "Initialisation SDL impossible : " << SDL_GetError() << '\n';
        return 1;
    }
    struct SDLGuard {
        ~SDLGuard()
        {
            SDL_Quit();
        }
    } sdl_guard;
    SDL_Window* raw_window = nullptr;
    SDL_Renderer* raw_renderer = nullptr;
    if (!SDL_CreateWindowAndRenderer("Gann - Flappy", 800, 600, 0, &raw_window, &raw_renderer)) {
        std::cerr << "Création de la fenêtre impossible : " << SDL_GetError() << '\n';
        return 1;
    }
    const std::unique_ptr<SDL_Window, decltype(&SDL_DestroyWindow)> window(raw_window, SDL_DestroyWindow);
    const std::unique_ptr<SDL_Renderer, decltype(&SDL_DestroyRenderer)> renderer(raw_renderer, SDL_DestroyRenderer);

    bool running = true;
    bool paused = false;
    int speed = 1;
    while (running) {
        SDL_Event event;
        while (SDL_PollEvent(&event)) {
            if (event.type == SDL_EVENT_QUIT) {
                running = false;
            }
            else if (event.type == SDL_EVENT_KEY_DOWN && !event.key.repeat) {
                if (event.key.key == SDLK_ESCAPE) running = false;
                if (event.key.key == SDLK_SPACE) paused = !paused;
                if (event.key.key == SDLK_UP && speed < 64) speed *= 2;
                if (event.key.key == SDLK_DOWN && speed > 1) speed /= 2;
            }
        }
        if (!running) break;
        if (!paused && !training.completed()) {
            for (int i = 0; i < speed; ++i) {
                if (training.step()) printProgress(training, save_path);
                if (training.completed()) break;
            }
        }
        const std::string title = "Gann - Flappy | generation " +
                                  std::to_string(training.population().generation() + 1) + " | vivants " +
                                  std::to_string(training.world().alive_count()) + " | x" + std::to_string(speed) +
                                  (training.completed() ? " | objectif atteint" : (paused ? " | pause" : ""));
        SDL_SetWindowTitle(window.get(), title.c_str());
        drawWorld(renderer.get(), training.world());
        if (training.completed()) {
            running = false;
        }
        SDL_RenderPresent(renderer.get());
        SDL_Delay(16);
    }
    return 0;
}
}

int main(int argc, char** argv)
{
    std::size_t target_pipes = 500;
    std::string save_path;
    for (int i = 1; i < argc; ++i) {
        const std::string_view argument(argv[i]);
        if (argument == "--save-best" && i + 1 < argc && argv[i + 1][0] != '\0') {
            save_path = argv[++i];
        }
        else if (argument == "--pipes" && i + 1 < argc) {
            const std::string_view value(argv[++i]);
            const auto result = std::from_chars(value.data(), value.data() + value.size(), target_pipes);
            if (result.ec != std::errc{} || result.ptr != value.data() + value.size() ||
                    target_pipes == 0) {
                std::cerr << "Le nombre de tuyaux cible doit être un entier positif.\n";
                return 1;
            }
        }
        else {
            std::cerr << "Usage : " << argv[0] << " [--pipes nombre] [--save-best fichier]\n";
            return 1;
        }
    }

    try {
        GannPopulationConfig config;
        config.population_size = 200;
        config.network_config.layers = {3, 4, 1};
        config.network_config.hidden_activation = Activation::Tanh;
        config.network_config.output_activation = Activation::Sigmoid;
        config.genetics_config.mutation_rate = 0.1F;
        config.genetics_config.mutation_strength = 0.3F;
        config.genetics_config.mutation_method = MutationMethod::Gaussian;
        config.genetics_config.crossover_rate = 0.8F;
        config.genetics_config.crossover_method = CrossoverMethod::Uniform;
        config.genetics_config.tournament_size = 3;
        config.genetics_config.elite_count = std::max<std::size_t>(2, config.population_size / 2);

        FlappyTraining training(config, 42, target_pipes);
        return runVisual(training, save_path);
    }
    catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
    return 0;
}