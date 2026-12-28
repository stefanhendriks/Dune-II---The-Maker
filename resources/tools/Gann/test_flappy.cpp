#include "FlappyCsv.hpp"
#include "FlappyTraining.hpp"
#include "GannPrint.hpp"

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <array>
#include <filesystem>
#include <fstream>
#include <iterator>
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

TEST_CASE("Flappy: birds fall, jump and die at the edges")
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

TEST_CASE("Flappy: the course is the same after a reset")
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

TEST_CASE("Flappy: pipe collision and reward for passing")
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

TEST_CASE("Flappy: the pipe target stops training and keeps the winner")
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

TEST_CASE("Flappy: a generation evolves only after every bird died")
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

TEST_CASE("Flappy: training is reproducible and validates its settings")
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

TEST_CASE("Flappy: the caller provides the population settings")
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

TEST_CASE("Flappy: the topology must match the sensors and the action")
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

TEST_CASE("Flappy: the printed network keeps the order of weights and biases")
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
    REQUIRE(GannPrint::networkLayerOffset(config, 1) == 0);
    REQUIRE(GannPrint::networkLayerOffset(config, 2) == 8);

    std::ostringstream output;
    output << GannPrint(*network);
    const auto text = output.str();
    REQUIRE(text.find("Network: 3 2 1") != std::string::npos);
    REQUIRE(text.find("hidden=Tanh, output=Linear") != std::string::npos);
    REQUIRE(text.find("Layer 1, neuron 0: bias=-1; weights=0, 1, 2") != std::string::npos);
    REQUIRE(text.find("Layer 1, neuron 1: bias=3; weights=4, 5, 6") != std::string::npos);
    REQUIRE(text.find("Layer 2, neuron 0: bias=7; weights=8, 9") != std::string::npos);
}

TEST_CASE("Flappy: the integer print scales by 10000 and truncates toward zero")
{
    GannConfig config;
    config.layers = {2, 2, 1};
    config.hidden_activation = Activation::Tanh;
    config.output_activation = Activation::Linear;
    auto network = Gann::create(config);
    REQUIRE(network.has_value());
    const std::array<float, 9> values{0.12345678F, -0.12345678F, 0.00019F,
                                      -0.00019F,   -0.00005F,    1.5F,
                                      -2.0F,       0.99999F,     -0.99999F};
    REQUIRE(network->weights().size() == values.size());
    std::ranges::copy(values, network->weights().begin());

    std::ostringstream output;
    output << GannPrint::integer(*network);
    REQUIRE(output.str() == "Network: 2 2 1\n"
                            "Activations: hidden=Tanh, output=Linear\n"
                            "Layer 1, neuron 0: bias=1234; weights=-1234, 1\n"
                            "Layer 1, neuron 1: bias=-1; weights=0, 15000\n"
                            "Layer 2, neuron 0: bias=-20000; weights=9999, -9999\n");
}

TEST_CASE("Flappy: the CSV files hold one row per simulation")
{
    GannConfig config;
    config.layers = {1, 1};
    config.hidden_activation = Activation::Tanh;
    config.output_activation = Activation::Linear;
    auto network = Gann::create(config);
    REQUIRE(network.has_value());
    network->weights()[0] = 0.5F;
    network->weights()[1] = -1.25F;

    std::array<FlappyCsvRow, 2> rows;
    rows[0].line = 1;
    rows[0].seed = 42;
    rows[0].best_fitness = 12.5F;
    rows[0].won_generation = 7;
    rows[0].network = network;
    rows[1].line = 2;
    rows[1].seed = 43;

    std::ostringstream simulations;
    writeSimulationsCsv(simulations, rows);
    CHECK(simulations.str() ==
          "line,seed,mutation_rate,mutation_strength,mutation_method,crossover_rate,"
          "crossover_method,tournament_size,elite_count,best_fitness,won_generation\n"
          "1,42,0.05,0.1,gaussian,0.8,uniform,3,10,12.5,7\n"
          "2,43,0.05,0.1,gaussian,0.8,uniform,3,10,,\n");

    std::ostringstream networks;
    writeNetworksCsv(networks, rows);
    CHECK(networks.str() == "line,topology,hidden_activation,output_activation\n"
                            "1,1-1,tanh,linear,5.00000000e-01,-1.25000000e+00\n"
                            "2\n");
}

TEST_CASE("Flappy: a batch CSV file is read by its header")
{
    const std::string header = "elite_count,tournament_size,crossover_method,crossover_rate,"
                               "mutation_method,mutation_strength,seed,mutation_rate";
    const std::string row = "12,4,blend,0.7,reset,0.5,99,0.2";
    std::string error;
    const auto read = [&error](const std::string& text) {
        std::istringstream input(text);
        return readSimulationsCsv(input, error);
    };

    const auto simulations = read("\xEF\xBB\xBF" + header + "\r\n" + row + "\r\n");
    REQUIRE(simulations);
    REQUIRE(simulations->size() == 1);
    const auto& genetics = simulations->front().genetics;
    CHECK(genetics.elite_count == 12);
    CHECK(genetics.tournament_size == 4);
    CHECK(genetics.crossover_method == CrossoverMethod::Blend);
    CHECK(genetics.mutation_method == MutationMethod::Reset);
    CHECK(genetics.mutation_rate == 0.2F);
    CHECK(simulations->front().seed == 99);

    const auto titled = read("\xEF\xBB\xBF# my title\r\n#\r\n" + header + "\r\n" + row + "\r\n");
    REQUIRE(titled);
    CHECK(titled->size() == 1);
    CHECK_FALSE(read("# my title\n" + header + ",speed\n"));
    CHECK(error == "line 2: unknown parameter: speed");
    CHECK_FALSE(read("# my title\n"));
    CHECK(error == "line 1: missing header");

    const auto active = read(header + "\n#" + row + "\n" + row + "\n# not a row\n");
    REQUIRE(active);
    CHECK(active->size() == 1);
    CHECK_FALSE(read(header + "\n#" + row + "\n12,4,blend\n"));
    CHECK(error == "line 3: missing parameter: crossover_rate");

    CHECK_FALSE(read(header.substr(0, header.rfind(',')) + "\n"));
    CHECK(error == "line 1: missing parameter: mutation_rate");
    CHECK_FALSE(read(header + ",speed\n"));
    CHECK(error == "line 1: unknown parameter: speed");
    CHECK_FALSE(read(header + ",elite_count\n"));
    CHECK(error == "line 1: repeated parameter: elite_count");
    CHECK_FALSE(read(header + "\n" + row + "\n12,4,blend,0.7,reset,0.5,99,2\n"));
    CHECK(error == "line 3: invalid value: mutation_rate=2");
    CHECK_FALSE(read(header + "\n12,0,blend,0.7,reset,0.5,99,0.2\n"));
    CHECK(error == "line 2: invalid value: tournament_size=0");
    CHECK_FALSE(read(header + "\n12,4,blend,0.7,reset, 0.5,99,0.2\n"));
    CHECK(error == "line 2: invalid value: mutation_strength= 0.5");
    CHECK_FALSE(read(header + "\n12,4,blend,0.7,reset,0.5,-1,0.2\n"));
    CHECK(error == "line 2: invalid value: seed=-1");
    CHECK_FALSE(read("elite_count,tournament_size,crossover_method,crossover_rate,"
                     "mutation_method,mutation_strength,mutation_rate\n"));
    CHECK(error == "line 1: missing parameter: seed");
    CHECK_FALSE(read(header + "\n" + row + ",1\n"));
    CHECK(error == "line 2: too many values");
    CHECK_FALSE(read(header + "\n12,4,blend\n"));
    CHECK(error == "line 2: missing parameter: crossover_rate");
    CHECK_FALSE(read(header + "\n\n" + row + "\n"));
    CHECK(error == "line 2: empty line");
}

TEST_CASE("Flappy: validation worlds are appended under one header")
{
    const auto path = std::filesystem::temp_directory_path() / "flappy_test.validation.csv";
    std::filesystem::remove(path);
    const std::array<std::size_t, 3> layers{3, 4, 1};
    const std::array<std::uint64_t, 2> seeds{18000000000000000000ULL, 7};
    const std::array<std::uint8_t, 2> passed{1, 0};
    REQUIRE(appendValidationCsv(path, layers, seeds, passed));
    REQUIRE(appendValidationCsv(path, layers, std::span(seeds).last(1), std::span(passed).last(1)));

    std::string content;
    {
        std::ifstream input(path);
        content.assign(std::istreambuf_iterator<char>(input), {});
    }
    std::filesystem::remove(path);
    CHECK(content == "topology,world_seed,passed\n"
                     "3-4-1,18000000000000000000,1\n"
                     "3-4-1,7,0\n"
                     "3-4-1,7,0\n");
}
