/* Tests a saved network in new Flappy worlds, without changing it. */

#include "Gann.hpp"
#include "World.hpp"

#include <array>
#include <charconv>
#include <cstddef>
#include <cstdint>
#include <exception>
#include <fstream>
#include <iostream>
#include <random>
#include <string>
#include <string_view>
#include <vector>

namespace {
/* The default pipe target of flappy_sim and flappy_demo. */
constexpr std::size_t kTargetPipes = 500;

bool passesWorld(const Gann& network, std::uint64_t seed)
{
    World world(1, seed);
    std::vector<float> workspace;
    while (!world.all_dead()) {
        const auto sensors = world.get_sensors(0);
        const std::array<float, 3> inputs = {
            static_cast<float>(sensors[0]), static_cast<float>(sensors[1]),
            static_cast<float>(sensors[2])
        };
        world.step_single(network.run(inputs, workspace)[0] > 0.5F);
        if (world.birds()[0].pipes_passed >= kTargetPipes) return true;
    }
    return false;
}
}

int main(int argc, char** argv)
{
    if (argc != 3) {
        std::cerr << "Usage: " << argv[0] << " network-file number-of-worlds\n";
        return 1;
    }

    std::size_t worlds = 0;
    const std::string_view value(argv[2]);
    const auto result = std::from_chars(value.data(), value.data() + value.size(), worlds);
    if (result.ec != std::errc{} || result.ptr != value.data() + value.size() || worlds == 0) {
        std::cerr << "The number of worlds must be a positive integer.\n";
        return 1;
    }

    try {
        std::ifstream input(argv[1]);
        if (!input) {
            std::cerr << "Cannot open the network file: " << argv[1] << '\n';
            return 1;
        }
        std::string error;
        const auto network = Gann::load(input, &error);
        if (!network) {
            std::cerr << "Cannot load the network: " << error << '\n';
            return 1;
        }
        const auto& layers = network->config().layers;
        if (layers.front() != 3 || layers.back() != 1) {
            std::cerr << "Flappy needs a network with 3 inputs and 1 output\n";
            return 1;
        }

        std::random_device device;
        std::mt19937_64 seeds(device());
        std::size_t passed = 0;
        for (std::size_t i = 0; i < worlds; ++i) {
            if (passesWorld(*network, seeds())) ++passed;
        }
        std::cout << passed << " / " << worlds << std::endl;
    }
    catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
    return 0;
}
