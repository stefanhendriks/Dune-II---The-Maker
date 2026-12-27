#include "Gann.hpp"

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <limits>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

TEST_CASE("Gann valide les dimensions des couches", "[Gann][Configuration]")
{
    REQUIRE_FALSE(Gann::create({{}}));
    REQUIRE_FALSE(Gann::create({{3}}));
    REQUIRE_FALSE(Gann::create({{3, 0, 1}}));
    REQUIRE_FALSE(Gann::create({{3, Gann::kMaxDimension + 1}}));

    const auto net = Gann::create({{2, 3, 4, 1}});
    REQUIRE(net);
    REQUIRE(net->total_neurons() == 10);
    REQUIRE(net->total_weights() == 30);
}

TEST_CASE("Gann propage et conserve les sorties de couches inégales", "[Gann][Propagation]")
{
    auto net = Gann::create({{2, 3, 2, 1}, Activation::Linear, Activation::Linear});
    REQUIRE(net);
    std::ranges::fill(net->weights(), 1.0F);
    const std::array<float, 2> inputs{2.0F, 3.0F};
    REQUIRE(net->run(inputs)[0] == Catch::Approx(21.0F));
    REQUIRE(net->last_outputs()[0] == Catch::Approx(21.0F));

    std::vector<float> workspace;
    REQUIRE(std::as_const(*net).run(inputs, workspace)[0] == Catch::Approx(21.0F));
}

TEST_CASE("Gann calcule les gradients pour chaque topologie", "[Gann][Apprentissage]")
{
    for (const auto& layers : std::vector<std::vector<std::size_t>> {{2, 1}, {2, 3, 1}, {2, 3, 2, 1}, {2, 1, 4, 2}}) {
        auto net = Gann::create({layers, Activation::Tanh, Activation::Tanh});
        REQUIRE(net);
        for (std::size_t i = 0; i < net->total_weights(); ++i) {
            net->weights()[i] = static_cast<float>(i % 7) * 0.05F - 0.15F;
        }
        const std::array<float, 2> inputs{0.3F, -0.7F};
        const std::vector<float> desired(layers.back(), 0.4F);
        const auto original = std::vector<float>(net->weights().begin(), net->weights().end());
        const auto loss = [&] {
            float result = 0.0F;
            const auto outputs = net->run(inputs);
            for (std::size_t i = 0; i < outputs.size(); ++i)
            {
                const float error = desired[i] - outputs[i];
                result += error * error / 2.0F;
            }
            return result;
        };
        constexpr float epsilon = 1e-4F;
        std::vector<float> gradients(original.size());
        for (std::size_t i = 0; i < original.size(); ++i) {
            net->weights()[i] = original[i] + epsilon;
            const float plus = loss();
            net->weights()[i] = original[i] - epsilon;
            const float minus = loss();
            gradients[i] = (plus - minus) / (2.0F * epsilon);
            net->weights()[i] = original[i];
        }
        constexpr float rate = 0.1F;
        net->train(inputs, desired, rate);
        for (std::size_t i = 0; i < original.size(); ++i) {
            REQUIRE(net->weights()[i] == Catch::Approx(original[i] - rate * gradients[i]).margin(1e-3F));
        }
    }
}

TEST_CASE("Gann sauvegarde les couches dans le format Gann2", "[Gann][Configuration][Serialization]")
{
    auto net = Gann::create({{2, 3, 2, 1}});
    REQUIRE(net);
    std::ranges::fill(net->weights(), 0.25F);
    std::stringstream stream;
    REQUIRE(net->save(stream));
    const auto loaded = Gann::load(stream);
    REQUIRE(loaded);
    REQUIRE(loaded->config().layers == net->config().layers);
    REQUIRE(std::ranges::equal(loaded->weights(), net->weights()));
}

TEST_CASE("Gann rechargé donne les mêmes sorties pour les mêmes entrées", "[Gann][Serialization]")
{
    auto net = Gann::create({{3, 4, 1}, Activation::Tanh, Activation::Sigmoid});
    REQUIRE(net);
    std::mt19937_64 rng(7);
    net->randomize(rng);

    std::stringstream stream;
    REQUIRE(net->save(stream));
    REQUIRE(stream.str().starts_with("Gann2 3 3 4 1\ntanh, sigmoid\n"));
    auto loaded = Gann::load(stream);
    REQUIRE(loaded);
    REQUIRE(loaded->config().hidden_activation == Activation::Tanh);
    REQUIRE(loaded->config().output_activation == Activation::Sigmoid);

    const std::array<float, 3> inputs{0.3F, -0.7F, 0.9F};
    REQUIRE(loaded->run(inputs)[0] == net->run(inputs)[0]);
}

TEST_CASE("Gann refuse l'ancien format sur une seule ligne", "[Gann][Serialization]")
{
    std::istringstream stream("Gann2 2 1 1 0.5 0.25\n");
    std::string error;
    REQUIRE_FALSE(Gann::load(stream, &error));
    REQUIRE_FALSE(error.empty());
}

TEST_CASE("Gann run calcule une couche linéaire avec des poids fixes", "[Gann][Propagation][run]")
{
    auto net = Gann::create({{2, 1}, Activation::Linear, Activation::Linear});
    REQUIRE(net);

    net->weights()[0] = 0.5F;
    net->weights()[1] = -1.0F;
    net->weights()[2] = 0.25F;

    const std::array<float, 2> inputs{2.0F, -4.0F};
    const auto weights_before = std::vector<float>(net->weights().begin(), net->weights().end());
    REQUIRE(net->run(inputs)[0] == Catch::Approx(-3.5F));

    REQUIRE(std::ranges::equal(net->weights(), weights_before));
    REQUIRE(net->last_outputs()[0] == Catch::Approx(-3.5F));
}

TEST_CASE("Gann run respecte les activations Tanh, ReLU et Threshold", "[Gann][Propagation][run]")
{
    SECTION("Tanh") {
        auto net = Gann::create({{1, 1}, Activation::Linear, Activation::Tanh});
        REQUIRE(net);
        net->weights()[0] = 0.0F;
        net->weights()[1] = 1.0F;
        REQUIRE(net->run(std::array<float, 1> {0.5F})[0] == Catch::Approx(0.462117F).epsilon(1e-5F));
    }

    SECTION("ReLU") {
        auto net = Gann::create({{1, 1}, Activation::Linear, Activation::Relu});
        REQUIRE(net);
        net->weights()[0] = -0.5F;
        net->weights()[1] = 1.0F;
        REQUIRE(net->run(std::array<float, 1> {1.0F})[0] == Catch::Approx(1.5F));
        REQUIRE(net->run(std::array<float, 1> {-1.0F})[0] == Catch::Approx(0.0F));
    }

    SECTION("Threshold") {
        auto net = Gann::create({{1, 1}, Activation::Linear, Activation::Threshold});
        REQUIRE(net);
        net->weights()[0] = 0.5F;
        net->weights()[1] = 1.0F;
        REQUIRE(net->run(std::array<float, 1> {1.0F})[0] == Catch::Approx(1.0F));
        REQUIRE(net->run(std::array<float, 1> {-1.0F})[0] == Catch::Approx(0.0F));
    }
}

TEST_CASE("Gann run const utilise un buffer externe sans modifier les poids", "[Gann][Propagation][run][workspace]")
{
    auto net = Gann::create({{2, 3, 2, 1}, Activation::Linear, Activation::Linear});
    REQUIRE(net);
    std::ranges::fill(net->weights(), 1.0F);

    const std::array<float, 2> inputs{2.0F, 3.0F};
    std::vector<float> workspace;
    const auto weights_before = std::vector<float>(net->weights().begin(), net->weights().end());

    const auto outputs = std::as_const(*net).run(inputs, workspace);
    REQUIRE(outputs.size() == 1);
    REQUIRE(outputs[0] == Catch::Approx(21.0F));
    REQUIRE(workspace.size() == net->total_neurons());
    REQUIRE(std::ranges::equal(net->weights(), weights_before));
}

TEST_CASE("Gann train modifie exactement les poids d'une couche linéaire", "[Gann][Apprentissage][train]")
{
    auto net = Gann::create({{1, 1}, Activation::Linear, Activation::Linear});
    REQUIRE(net);
    net->weights()[0] = 0.5F;
    net->weights()[1] = 0.25F;

    const std::array<float, 1> inputs{2.0F};
    const std::array<float, 1> desired{1.0F};
    const float initial_error = desired[0] - net->run(inputs)[0];

    net->train(inputs, desired, 0.1F);

    REQUIRE(net->weights()[0] == Catch::Approx(0.4F));
    REQUIRE(net->weights()[1] == Catch::Approx(0.45F));
    const float trained_error = desired[0] - net->run(inputs)[0];
    REQUIRE(std::abs(trained_error) < std::abs(initial_error));
}

TEST_CASE("Gann train réduit l'erreur sur un réseau à couches cachées", "[Gann][Apprentissage][train]")
{
    auto net = Gann::create({{1, 2, 1}, Activation::Linear, Activation::Linear});
    REQUIRE(net);
    std::ranges::fill(net->weights(), 0.25F);

    const std::array<float, 1> inputs{0.75F};
    const std::array<float, 1> desired{1.0F};
    const float initial_error = std::abs(desired[0] - net->run(inputs)[0]);

    net->train(inputs, desired, 0.2F);

    const float trained_error = std::abs(desired[0] - net->run(inputs)[0]);
    REQUIRE(trained_error < initial_error);
}

TEST_CASE("Gann run supporte les valeurs flottantes extrêmes finies", "[Gann][Propagation][run][extreme]")
{
    auto net = Gann::create({{1, 1}, Activation::Linear, Activation::Threshold});
    REQUIRE(net);
    net->weights()[0] = 0.0F;
    net->weights()[1] = 1.0F;

    constexpr float maximum = std::numeric_limits<float>::max();
    REQUIRE(net->run(std::array<float, 1> {maximum})[0] == Catch::Approx(1.0F));
    REQUIRE(net->run(std::array<float, 1> {-maximum})[0] == Catch::Approx(0.0F));
}