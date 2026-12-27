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

/* Prints a network to a stream. Both must outlive the printer. */
class GannPrint {
public:
    GannPrint(std::ostream& out, const Gann& network);

    /* Prints the layers, activations, biases and connections of the network. */
    void print() const;

    /* For export, not for training: like print(), with weights and biases times 10000, truncated to integers. */
    void printInteger() const;

    /* Index of the first weight of a layer after the input layer. */
    static std::size_t networkLayerOffset(const GannConfig& config, std::size_t layer);

private:
    static const char *activationName(Activation activation);

    std::ostream& out_;
    const Gann& network_;
};
