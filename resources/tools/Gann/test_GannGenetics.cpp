#include "GannGenetics.hpp"

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <array>
#include <limits>
#include <random>
#include <vector>

TEST_CASE("GannGenetics normalise sa configuration", "[GannGenetics][Configuration]")
{
    GannGeneticsConfig config;
    config.mutation_rate = -1.0F;
    config.crossover_rate = 2.0F;
    config.mutation_strength = -3.0F;
    config.tournament_size = 0;

    const GannGenetics genetics(config);

    REQUIRE(genetics.config().mutation_rate == 0.0F);
    REQUIRE(genetics.config().crossover_rate == 1.0F);
    REQUIRE(genetics.config().mutation_strength == 0.0F);
    REQUIRE(genetics.config().tournament_size == 1);
}

TEST_CASE("GannGenetics normalise les valeurs non finies", "[GannGenetics][Configuration]")
{
    GannGeneticsConfig config;
    config.mutation_rate = std::numeric_limits<float>::quiet_NaN();
    config.crossover_rate = std::numeric_limits<float>::infinity();
    config.mutation_strength = std::numeric_limits<float>::quiet_NaN();

    const GannGenetics genetics(config);

    REQUIRE(genetics.config().mutation_rate == 0.0F);
    REQUIRE(genetics.config().crossover_rate == 0.0F);
    REQUIRE(genetics.config().mutation_strength == 0.0F);
}

TEST_CASE("GannGenetics mutation reset est limitée et n'utilise pas les poids externes", "[GannGenetics][Mutation][Reset]")
{
    GannGeneticsConfig config;
    config.mutation_rate = 1.0F;
    config.mutation_strength = 1.0F;
    config.mutation_method = MutationMethod::Reset;
    const GannGenetics genetics(config);

    auto network = Gann::create({{2, 2, 1}});
    REQUIRE(network);
    std::ranges::fill(network->weights(), 0.25F);

    std::mt19937_64 rng(4242);
    genetics.mutate(*network, rng);

    REQUIRE(std::ranges::all_of(network->weights(), [](float weight) {
        return weight >= -0.5F && weight <= 0.5F;
    }));
}

TEST_CASE("GannGenetics mutation gaussienne ne modifie pas tout avec un taux nul", "[GannGenetics][Mutation][Gaussian]")
{
    GannGeneticsConfig config;
    config.mutation_rate = 0.0F;
    config.mutation_strength = 10.0F;
    config.mutation_method = MutationMethod::Gaussian;
    const GannGenetics genetics(config);

    auto network = Gann::create({{2, 3, 1}});
    REQUIRE(network);
    std::ranges::fill(network->weights(), 0.25F);
    const std::vector<float> before(network->weights().begin(), network->weights().end());

    std::mt19937_64 rng(7);
    genetics.mutate(*network, rng);

    REQUIRE(std::ranges::equal(network->weights(), before));
}

TEST_CASE("GannGenetics croisement uniforme produit des poids parents", "[GannGenetics][Crossover][Uniform]")
{
    GannGeneticsConfig config;
    config.crossover_rate = 1.0F;
    config.crossover_method = CrossoverMethod::Uniform;
    const GannGenetics genetics(config);

    auto parent_a = Gann::create({{2, 2, 1}});
    auto parent_b = Gann::create({{2, 2, 1}});
    REQUIRE(parent_a);
    REQUIRE(parent_b);

    std::ranges::fill(parent_a->weights(), -0.25F);
    std::ranges::fill(parent_b->weights(), 0.25F);

    std::mt19937_64 rng(1234);
    auto child = genetics.crossover(*parent_a, *parent_b, rng);
    REQUIRE(child);

    REQUIRE(child->config().layers == std::vector<std::size_t> {2, 2, 1});
    REQUIRE(std::ranges::all_of(child->weights(), [](float weight) {
        return weight == -0.25F || weight == 0.25F;
    }));
}

TEST_CASE("GannGenetics croisement blend reste entre les deux parents", "[GannGenetics][Crossover][Blend]")
{
    GannGeneticsConfig config;
    config.crossover_rate = 1.0F;
    config.crossover_method = CrossoverMethod::Blend;
    const GannGenetics genetics(config);

    auto parent_a = Gann::create({{2, 1}});
    auto parent_b = Gann::create({{2, 1}});
    REQUIRE(parent_a);
    REQUIRE(parent_b);

    std::ranges::fill(parent_a->weights(), -1.0F);
    std::ranges::fill(parent_b->weights(), 1.0F);

    std::mt19937_64 rng(99);
    auto child = genetics.crossover(*parent_a, *parent_b, rng);
    REQUIRE(child);

    REQUIRE(std::ranges::all_of(child->weights(), [](float weight) {
        return weight >= -1.0F && weight <= 1.0F;
    }));
}

TEST_CASE("GannGenetics refuse les croisements incompatibles", "[GannGenetics][Crossover][Invalid]")
{
    const GannGenetics genetics(GannGeneticsConfig{});

    auto parent_a = Gann::create({{2, 2, 1}});
    auto parent_b = Gann::create({{2, 3, 1}});
    REQUIRE(parent_a);
    REQUIRE(parent_b);

    std::mt19937_64 rng(1);
    REQUIRE_FALSE(genetics.crossover(*parent_a, *parent_b, rng));
}

TEST_CASE("GannGenetics sélectionne le meilleur individu du tournoi", "[GannGenetics][Selection][Tournament]")
{
    GannGeneticsConfig config;
    config.tournament_size = 1;
    const GannGenetics genetics(config);

    const std::array<float, 4> fitness{1.0F, 4.0F, 2.0F, 3.0F};

    std::optional<std::size_t> selected;
    for (std::uint64_t seed = 0; seed < 100; ++seed) {
        std::mt19937_64 rng(seed);
        selected = genetics.select_tournament(fitness, rng);
        REQUIRE(selected);
        REQUIRE(*selected < fitness.size());
        REQUIRE(fitness[*selected] == Catch::Approx(fitness[*selected]));
    }
}

TEST_CASE("GannGenetics tournoi ignore les valeurs non finies", "[GannGenetics][Selection][Tournament][Invalid]")
{
    GannGeneticsConfig config;
    config.tournament_size = 20;
    const GannGenetics genetics(config);

    const std::array<float, 3> fitness{
        std::numeric_limits<float>::quiet_NaN(),
        5.0F,
        std::numeric_limits<float>::infinity()
    };

    std::mt19937_64 rng(8);
    const auto selected = genetics.select_tournament(fitness, rng);
    REQUIRE(selected);
    REQUIRE(*selected == 1);
}

TEST_CASE("GannGenetics tournoi retourne nullopt sur aucune fitness finie", "[GannGenetics][Selection][Tournament][Invalid]")
{
    const GannGenetics genetics(GannGeneticsConfig{});
    const std::array<float, 2> fitness{
        std::numeric_limits<float>::quiet_NaN(),
        std::numeric_limits<float>::infinity()
    };

    std::mt19937_64 rng(10);
    REQUIRE_FALSE(genetics.select_tournament(fitness, rng));
    REQUIRE_FALSE(genetics.select_tournament({}, rng));
}

TEST_CASE("GannGenetics trie les élites et ignore les fitness invalides", "[GannGenetics][Elitism]")
{
    GannGeneticsConfig config;
    config.elite_count = 3;
    const GannGenetics genetics(config);

    const std::array<float, 6> fitness{
        1.0F,
        9.0F,
        std::numeric_limits<float>::quiet_NaN(),
        7.0F,
        3.0F,
        std::numeric_limits<float>::infinity()
    };

    REQUIRE(genetics.select_elites(fitness) == std::vector<std::size_t> {1, 3, 4});
    REQUIRE(genetics.select_elites({}).empty());
}
