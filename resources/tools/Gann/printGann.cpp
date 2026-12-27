#include "printGann.hpp"

#include <cassert>
#include <iomanip>
#include <limits>
#include <ostream>

namespace {
const char *activationName(Activation activation)
{
    switch (activation) {
        case Activation::Sigmoid:
            return "Sigmoid";
        case Activation::SigmoidCached:
            return "SigmoidCached";
        case Activation::Linear:
            return "Linear";
        case Activation::Threshold:
            return "Threshold";
        case Activation::Tanh:
            return "Tanh";
        case Activation::Relu:
            return "Relu";
    }
    return "Inconnue";
}
}

std::size_t networkLayerOffset(const GannConfig& config, std::size_t layer)
{
    assert(layer > 0 && layer < config.layers.size());
    std::size_t offset = 0;
    for (std::size_t i = 1; i < layer; ++i) {
        offset += (config.layers[i - 1] + 1) * config.layers[i];
    }
    return offset;
}

void printGann(std::ostream& out, const Gann& network)
{
    const auto& config = network.config();
    const auto weights = network.weights();
    const auto old_precision = out.precision();
    out << std::setprecision(std::numeric_limits<float>::max_digits10);
    out << "Reseau utilisé :";
    for (const auto count : config.layers) {
        out << ' ' << count;
    }
    out << "\nActivations : cachee=" << activationName(config.hidden_activation)
        << ", sortie=" << activationName(config.output_activation) << '\n';

    for (std::size_t layer = 1; layer < config.layers.size(); ++layer) {
        const auto inputs = config.layers[layer - 1];
        const auto offset = networkLayerOffset(config, layer);
        for (std::size_t neuron = 0; neuron < config.layers[layer]; ++neuron) {
            const auto start = offset + neuron * (inputs + 1);
            out << "Couche " << layer << ", neurone " << neuron
                << " : biais=" << weights[start] << " ; poids=";
            for (std::size_t input = 0; input < inputs; ++input) {
                if (input > 0) out << ", ";
                out << weights[start + 1 + input];
            }
            out << '\n';
        }
    }
    out.precision(old_precision);
}
