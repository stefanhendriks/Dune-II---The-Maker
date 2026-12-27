#pragma once

#include <charconv>
#include <cstddef>
#include <iostream>
#include <string>
#include <string_view>

/* Arguments of a batch of simulations; only flappy_sim accepts them. */
struct FlappyBatchArguments {
    std::string file;
    std::size_t generations{100};
    bool has_generations{false};
};

/*
 * Command-line arguments shared by the Flappy demo and simulation.
 * Prints the reason and returns false when they are invalid.
 */
inline bool parseFlappyArguments(int argc, char** argv, std::size_t& target_pipes, std::string& save_path,
                                 FlappyBatchArguments* batch = nullptr)
{
    for (int i = 1; i < argc; ++i) {
        const std::string_view argument(argv[i]);
        if (argument == "--save-best" && i + 1 < argc && argv[i + 1][0] != '\0') {
            save_path = argv[++i];
        }
        else if (batch && argument == "--batch" && i + 1 < argc && argv[i + 1][0] != '\0') {
            batch->file = argv[++i];
        }
        else if (batch && argument == "--generations" && i + 1 < argc) {
            const std::string_view value(argv[++i]);
            const auto result = std::from_chars(value.data(), value.data() + value.size(), batch->generations);
            if (result.ec != std::errc{} || result.ptr != value.data() + value.size() ||
                    batch->generations == 0) {
                std::cerr << "The generation limit must be a positive integer.\n";
                return false;
            }
            batch->has_generations = true;
        }
        else if (argument == "--pipes" && i + 1 < argc) {
            const std::string_view value(argv[++i]);
            const auto result = std::from_chars(value.data(), value.data() + value.size(), target_pipes);
            if (result.ec != std::errc{} || result.ptr != value.data() + value.size() ||
                    target_pipes == 0) {
                std::cerr << "The pipe target must be a positive integer.\n";
                return false;
            }
        }
        else {
            std::cerr << "Usage: " << argv[0] << " [--pipes number] [--save-best file]\n";
            if (batch) {
                std::cerr << "       " << argv[0] << " --batch file [--generations number] [--pipes number]\n";
            }
            return false;
        }
    }
    if (batch && batch->file.empty() && batch->has_generations) {
        std::cerr << "--generations needs --batch.\n";
        return false;
    }
    if (batch && !batch->file.empty() && !save_path.empty()) {
        std::cerr << "--save-best cannot be used with --batch; the result file holds every network.\n";
        return false;
    }
    return true;
}
