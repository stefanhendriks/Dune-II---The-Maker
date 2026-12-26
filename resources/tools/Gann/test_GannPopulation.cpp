#include "GannPopulation.hpp"

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <array>
#include <limits>
#include <random>
#include <vector>

namespace {

GannPopulationConfig create_config(std::size_t population_size = 6)
{
    GannPopulationConfig config;
    config.population_size = population_size;
    config.network_config.layers = {2, 2, 1};
    config.genetics_config.mutation_rate = 0.0F;
    config.genetics_config.crossover_rate = 1.0F;
    config.genetics_config.crossover_method = CrossoverMethod::Uniform;
    config.genetics_config.tournament_size = 2;
    config.genetics_config.elite_count = 2;
    return config;
}

} // namespace

TEST_CASE("GannPopulation crée une population aléatoire cohérente", "[GannPopulation][Creation]")
{
    std::mt19937_64 rng(42);
    const auto population = GannPopulation::create(create_config(5), rng);

    REQUIRE(population);
    REQUIRE(population->size() == 5);
    REQUIRE(population->generation() == 0);
    REQUIRE(population->individuals().size() == 5);

    for (const GannIndividual& individual : population->individuals()) {
        REQUIRE(individual.network.config().layers == std::vector<std::size_t> {2, 2, 1});
        REQUIRE(individual.fitness == 0.0F);
    }
}

TEST_CASE("GannPopulation refuse une population vide ou une topologie invalide", "[GannPopulation][Creation][Invalid]")
{
    std::mt19937_64 rng(1);

    GannPopulationConfig empty;
    empty.population_size = 0;
    REQUIRE_FALSE(GannPopulation::create(empty, rng));

    GannPopulationConfig invalid = create_config(4);
    invalid.network_config.layers = {2};
    REQUIRE_FALSE(GannPopulation::create(invalid, rng));
}

TEST_CASE("GannPopulation exige toutes les fitness individuelles avant évolution", "[GannPopulation][Evaluation]")
{
    std::mt19937_64 rng(100);
    auto population = GannPopulation::create(create_config(4), rng);
    REQUIRE(population);

    population->set_fitness(0, 10.0F);
    population->set_fitness(1, 20.0F);
    population->set_fitness(2, 30.0F);
    REQUIRE_FALSE(population->evolve(rng));

    population->set_fitness(3, 40.0F);
    REQUIRE(population->evolve(rng));
    REQUIRE(population->generation() == 1);
}

TEST_CASE("GannPopulation accepte les fitness individuelles en rafale", "[GannPopulation][Evaluation]")
{
    std::mt19937_64 rng(101);
    auto population = GannPopulation::create(create_config(4), rng);
    REQUIRE(population);

    const std::array<float, 4> fitness{4.0F, 1.0F, 3.0F, 2.0F};
    population->set_fitness(fitness);

    REQUIRE(population->individual(0).fitness == 4.0F);
    REQUIRE(population->individual(1).fitness == 1.0F);
    REQUIRE(population->individual(2).fitness == 3.0F);
    REQUIRE(population->individual(3).fitness == 2.0F);
    REQUIRE(population->evolve(rng));
}

TEST_CASE("GannPopulation invalide les données après une taille de fitness incorrecte", "[GannPopulation][Evaluation][Invalid]")
{
    std::mt19937_64 rng(102);
    auto population = GannPopulation::create(create_config(4), rng);
    REQUIRE(population);

    const std::array<float, 3> wrong_size{1.0F, 2.0F, 3.0F};
    population->set_fitness(wrong_size);
    REQUIRE_FALSE(population->evolve(rng));
}

TEST_CASE("GannPopulation remplace les valeurs non finies par zéro", "[GannPopulation][Evaluation][Invalid]")
{
    std::mt19937_64 rng(103);
    auto population = GannPopulation::create(create_config(3), rng);
    REQUIRE(population);

    const std::array<float, 3> fitness{
        std::numeric_limits<float>::quiet_NaN(),
        2.0F,
        std::numeric_limits<float>::infinity()
    };
    population->set_fitness(fitness);

    REQUIRE(population->individual(0).fitness == 0.0F);
    REQUIRE(population->individual(1).fitness == 2.0F);
    REQUIRE(population->individual(2).fitness == 0.0F);
}

TEST_CASE("GannPopulation calcule les statistiques courantes", "[GannPopulation][Statistics]")
{
    std::mt19937_64 rng(104);
    auto population = GannPopulation::create(create_config(4), rng);
    REQUIRE(population);

    const std::array<float, 4> fitness{2.0F, 8.0F, 5.0F, 3.0F};
    population->set_fitness(fitness);

    const GannPopulationStats stats = population->statistics();
    REQUIRE(stats.generation == 0);
    REQUIRE(stats.best_fitness == 8.0F);
    REQUIRE(stats.worst_fitness == 2.0F);
    REQUIRE(stats.average_fitness == Catch::Approx(4.5F));
    REQUIRE(stats.best_individual == 1);

    const GannIndividual* best = population->best_individual();
    REQUIRE(best);
    REQUIRE(best->fitness == 8.0F);
    REQUIRE(best == &population->individual(1));
}

TEST_CASE("GannPopulation conserve le nombre d'individus après évolution", "[GannPopulation][Evolution]")
{
    std::mt19937_64 rng(105);
    auto population = GannPopulation::create(create_config(8), rng);
    REQUIRE(population);

    const std::array<float, 8> fitness{1.0F, 8.0F, 3.0F, 7.0F, 2.0F, 6.0F, 4.0F, 5.0F};
    population->set_fitness(fitness);

    REQUIRE(population->evolve(rng));
    REQUIRE(population->size() == 8);
    REQUIRE(population->generation() == 1);

    const GannPopulationStats stats = population->statistics();
    REQUIRE(stats.generation == 1);
    REQUIRE(stats.best_fitness == 0.0F);
    REQUIRE(stats.average_fitness == 0.0F);
    REQUIRE(stats.worst_fitness == 0.0F);
}

TEST_CASE("GannPopulation élitisme conserve les meilleurs individus", "[GannPopulation][Evolution][Elitism]")
{
    std::mt19937_64 rng(106);
    GannPopulationConfig config = create_config(5);
    config.genetics_config.elite_count = 2;
    config.genetics_config.crossover_rate = 0.0F;

    auto population = GannPopulation::create(config, rng);
    REQUIRE(population);

    const std::array<float, 5> fitness{1.0F, 5.0F, 3.0F, 4.0F, 2.0F};
    population->set_fitness(fitness);

    const GannIndividual elite_a = population->individual(1);
    const GannIndividual elite_b = population->individual(3);

    REQUIRE(population->evolve(rng));

    REQUIRE(population->individual(0).fitness == 0.0F);
    REQUIRE(std::ranges::equal(
                population->individual(0).network.weights(), elite_a.network.weights()));
}

TEST_CASE("GannPopulation remet les fitness à zéro après évolution", "[GannPopulation][Evolution][Evaluation]")
{
    std::mt19937_64 rng(107);
    auto population = GannPopulation::create(create_config(4), rng);
    REQUIRE(population);

    population->set_fitness(std::array<float, 4> {1.0F, 2.0F, 3.0F, 4.0F});
    REQUIRE(population->evolve(rng));

    for (const GannIndividual& individual : population->individuals()) {
        REQUIRE(individual.fitness == 0.0F);
    }

    REQUIRE_FALSE(population->evolve(rng));
}

TEST_CASE("GannPopulation configuration accessible est identique", "[GannPopulation][Configuration]")
{
    std::mt19937_64 rng(108);
    GannPopulationConfig config = create_config(3);
    auto population = GannPopulation::create(config, rng);

    REQUIRE(population);
    REQUIRE(population->config().population_size == 3);
    REQUIRE(population->config().network_config.layers == config.network_config.layers);
    REQUIRE(population->config().genetics_config.elite_count == 2);
}
