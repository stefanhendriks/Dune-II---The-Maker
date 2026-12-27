/*
 * Gann Genetics - Genetic operators for Gann networks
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

#pragma once

#include "Gann.hpp"

#include <cstddef>
#include <iosfwd>

/*
 * Prints the layers, activations, biases and connections of a network: out << GannPrint(network).
 * The network must outlive the printer.
 */
class GannPrint {
public:
    explicit GannPrint(const Gann& network);

    /* For export, not for training: weights and biases times 10000, truncated to integers. */
    static GannPrint integer(const Gann& network);

    friend std::ostream& operator<<(std::ostream& out, const GannPrint& printer);

    /* Index of the first weight of a layer after the input layer. */
    static std::size_t networkLayerOffset(const GannConfig& config, std::size_t layer);

private:
    GannPrint(const Gann& network, bool as_integer);

    static const char *activationName(Activation activation);

    const Gann& network_;
    bool as_integer_;
};
