#include "FlappyTraining.hpp"
#include "printGann.hpp"

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <limits>
#include <sstream>
#include <stdexcept>

namespace {
GannPopulationConfig makeConfig(std::size_t population_size)
{
    GannPopulationConfig config;
    config.population_size = population_size;
    config.network_config.layers = {3, 4, 1};
    config.network_config.hidden_activation = Activation::Tanh;
    config.network_config.output_activation = Activation::Sigmoid;
    config.genetics_config.mutation_rate = 0.1F;
    config.genetics_config.mutation_strength = 0.3F;
    config.genetics_config.elite_count = std::max<std::size_t>(2, population_size / 10);
    return config;
}
}

TEST_CASE("Flappy : les oiseaux tombent, sautent et meurent aux limites")
{
    World falling(1, 42);
    const double initial_y = falling.birds()[0].y;
    falling.step_single(false);
    REQUIRE(falling.birds()[0].y > initial_y);
    REQUIRE(falling.birds()[0].ticks_alive == 1);

    World jumping(1, 42);
    jumping.step_single(true);
    REQUIRE(jumping.birds()[0].y < initial_y);
    while (!falling.all_dead()) {
        falling.step_single(false);
    }
    REQUIRE(falling.alive_count() == 0);
    const auto ticks = falling.birds()[0].ticks_alive;
    falling.step_single(false);
    REQUIRE(falling.birds()[0].ticks_alive == ticks);
}

TEST_CASE("Flappy : le parcours est reproductible après réinitialisation")
{
    World world(1, 42);
    const double initial_gap = world.pipes()[0].gap_y;
    const auto initial_sensors = world.get_sensors(0);
    world.step_single(true);
    world.reset(42);
    REQUIRE(world.tick() == 0);
    REQUIRE(world.pipes()[0].gap_y == initial_gap);
    REQUIRE(world.get_sensors(0) == initial_sensors);
    REQUIRE(world.birds()[0].fitness() == 0.0);
}

TEST_CASE("Flappy : collision avec un tuyau et récompense de franchissement")
{
    Config narrow;
    narrow.bird_x = narrow.world_width + 120.0;
    narrow.pipe_gap = 1.0;
    World collision(1, 42, narrow);
    collision.step_single(false);
    REQUIRE(collision.all_dead());

    Config crossing;
    crossing.gravity = 0.0;
    crossing.fixed_dt = 1.0;
    crossing.pipe_speed = 850.0;
    World passed(1, 42, crossing);
    passed.step_single(false);
    REQUIRE(passed.birds()[0].alive);
    REQUIRE(passed.birds()[0].pipes_passed == 1);
    REQUIRE(passed.birds()[0].fitness() == 501.0);
}

TEST_CASE("Flappy : le nombre de tuyaux arrête l'entraînement et conserve le gagnant")
{
    FlappyTraining training(makeConfig(200), 42, 2);
    REQUIRE_FALSE(training.last_stats().has_value());
    REQUIRE_FALSE(training.completed());
    REQUIRE_FALSE(training.step());
    REQUIRE_FALSE(training.step());
    REQUIRE(training.world().birds()[0].fitness() == 2.0);
    REQUIRE_FALSE(training.completed());
    bool passed_one = false;
    for (std::size_t i = 0; i < 100000 && !training.completed(); ++i) {
        training.step();
        if (std::any_of(training.world().birds().begin(), training.world().birds().end(), [](const Bird& bird) {
        return bird.pipes_passed == 1;
    })) {
            passed_one = true;
        }
    }
    REQUIRE(passed_one);
    REQUIRE(training.completed());
    REQUIRE(training.last_stats()->generation == training.population().generation());
    const auto birds = training.world().birds();
    const auto winner = std::find_if(birds.begin(), birds.end(), [](const Bird& bird) {
        return bird.pipes_passed >= 2;
    });
    REQUIRE(winner != birds.end());
    REQUIRE(winner->alive);
    REQUIRE(winner->pipes_passed == 2);
    const auto winner_index = static_cast<std::size_t>(winner - birds.begin());
    REQUIRE(training.population().individual(winner_index).fitness == static_cast<float>(winner->fitness()));
    std::stringstream saved;
    REQUIRE(training.population().individual(winner_index).network.save(saved));
    const auto loaded = Gann::load(saved);
    REQUIRE(loaded.has_value());
    const auto best_weights = training.population().individual(winner_index).network.weights();
    const auto loaded_weights = loaded->weights();
    REQUIRE(std::equal(best_weights.begin(), best_weights.end(), loaded_weights.begin(), loaded_weights.end()));
    const auto ticks = training.world().tick();
    REQUIRE_FALSE(training.step());
    REQUIRE(training.world().tick() == ticks);
}

TEST_CASE("Flappy : une génération évolue seulement après la mort de tous les oiseaux")
{
    FlappyTraining training(makeConfig(1), 42, 100000);
    for (std::size_t i = 0; i < 1000 && training.population().generation() == 0; ++i) {
        training.step();
    }
    REQUIRE_FALSE(training.completed());
    REQUIRE(training.population().generation() == 1);
    REQUIRE(training.last_stats()->generation == 0);
    REQUIRE(training.last_stats()->best_fitness > 0.0F);
    REQUIRE(training.world().tick() == 0);
    REQUIRE(training.world().alive_count() == 1);
}

TEST_CASE("Flappy : l'entraînement est reproductible et valide ses paramètres")
{
    REQUIRE_THROWS_AS(FlappyTraining(makeConfig(0), 42), std::invalid_argument);
    REQUIRE_THROWS_AS(FlappyTraining(makeConfig(1), 42, 0), std::invalid_argument);
    REQUIRE(FlappyTraining(makeConfig(1), 42).target_pipes() == 1000);
    FlappyTraining first(makeConfig(12), 123, std::numeric_limits<std::size_t>::max());
    FlappyTraining second(makeConfig(12), 123, std::numeric_limits<std::size_t>::max());
    for (std::size_t i = 0; i < 100000 && first.population().generation() < 3; ++i) {
        REQUIRE(first.step() == second.step());
    }
    REQUIRE(first.population().generation() == 3);
    REQUIRE(first.last_stats()->best_fitness == second.last_stats()->best_fitness);
    REQUIRE(first.last_stats()->average_fitness == second.last_stats()->average_fitness);
    for (std::size_t i = 0; i < first.population().size(); ++i) {
        const auto a = first.population().individual(i).network.weights();
        const auto b = second.population().individual(i).network.weights();
        REQUIRE(std::equal(a.begin(), a.end(), b.begin(), b.end()));
    }
}

TEST_CASE("Flappy : la configuration de la population est fournie par l'appelant")
{
    auto config = makeConfig(5);
    config.network_config.layers = {3, 6, 2, 1};
    config.network_config.hidden_activation = Activation::Relu;
    config.network_config.output_activation = Activation::Tanh;
    config.genetics_config.mutation_rate = 0.4F;
    config.genetics_config.mutation_strength = 0.6F;
    config.genetics_config.mutation_method = MutationMethod::Reset;
    config.genetics_config.crossover_rate = 0.7F;
    config.genetics_config.crossover_method = CrossoverMethod::Blend;
    config.genetics_config.tournament_size = 4;
    config.genetics_config.elite_count = 1;

    FlappyTraining training(config, 42, 2);
    REQUIRE(training.population().size() == 5);
    REQUIRE(training.world().birds().size() == 5);
    const auto& actual = training.population().config();
    REQUIRE(actual.genetics_config.mutation_rate == 0.4F);
    REQUIRE(actual.genetics_config.mutation_strength == 0.6F);
    REQUIRE(actual.genetics_config.mutation_method == MutationMethod::Reset);
    REQUIRE(actual.genetics_config.crossover_rate == 0.7F);
    REQUIRE(actual.genetics_config.crossover_method == CrossoverMethod::Blend);
    REQUIRE(actual.genetics_config.tournament_size == 4);
    REQUIRE(actual.genetics_config.elite_count == 1);
    for (const auto& individual : training.population().individuals()) {
        REQUIRE(individual.network.config().layers == config.network_config.layers);
        REQUIRE(individual.network.config().hidden_activation == Activation::Relu);
        REQUIRE(individual.network.config().output_activation == Activation::Tanh);
    }
    REQUIRE_FALSE(training.step());
    REQUIRE_FALSE(training.step());
    REQUIRE_FALSE(training.completed());
}

TEST_CASE("Flappy : la topologie doit correspondre aux capteurs et à l'action")
{
    auto config = makeConfig(1);
    config.network_config.layers = {};
    REQUIRE_THROWS_AS(FlappyTraining(config, 42), std::invalid_argument);
    config.network_config.layers = {2, 4, 1};
    REQUIRE_THROWS_AS(FlappyTraining(config, 42), std::invalid_argument);
    config.network_config.layers = {3, 4, 2};
    REQUIRE_THROWS_AS(FlappyTraining(config, 42), std::invalid_argument);
    config.network_config.layers = {3, 0, 1};
    REQUIRE_THROWS_AS(FlappyTraining(config, 42), std::invalid_argument);
}

TEST_CASE("Flappy : l'affichage du réseau respecte l'ordre des poids et des biais")
{
    GannConfig config;
    config.layers = {3, 2, 1};
    config.hidden_activation = Activation::Tanh;
    config.output_activation = Activation::Linear;
    auto network = Gann::create(config);
    REQUIRE(network.has_value());
    for (std::size_t i = 0; i < network->weights().size(); ++i) {
        network->weights()[i] = static_cast<float>(i) - 1.0F;
    }
    REQUIRE(networkLayerOffset(config, 1) == 0);
    REQUIRE(networkLayerOffset(config, 2) == 8);

    std::ostringstream output;
    printGann(output, *network);
    const auto text = output.str();
    REQUIRE(text.find("Reseau utilisé : 3 2 1") != std::string::npos);
    REQUIRE(text.find("cachee=Tanh, sortie=Linear") != std::string::npos);
    REQUIRE(text.find("Couche 1, neurone 0 : biais=-1 ; poids=0, 1, 2") != std::string::npos);
    REQUIRE(text.find("Couche 1, neurone 1 : biais=3 ; poids=4, 5, 6") != std::string::npos);
    REQUIRE(text.find("Couche 2, neurone 0 : biais=7 ; poids=8, 9") != std::string::npos);
}