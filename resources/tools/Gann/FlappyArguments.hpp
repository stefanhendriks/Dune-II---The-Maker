#pragma once

#include <charconv>
#include <cstddef>
#include <iostream>
#include <string>
#include <string_view>

/*
 * Command-line arguments shared by the Flappy demo and simulation.
 * Prints the reason and returns false when they are invalid.
 */
inline bool parseFlappyArguments(int argc, char** argv, std::size_t& target_pipes, std::string& save_path)
{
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
                std::cerr << "The pipe target must be a positive integer.\n";
                return false;
            }
        }
        else {
            std::cerr << "Usage: " << argv[0] << " [--pipes number] [--save-best file]\n";
            return false;
        }
    }
    return true;
}
