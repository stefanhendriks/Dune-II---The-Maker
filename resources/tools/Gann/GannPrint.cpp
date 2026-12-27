#include "GannPrint.hpp"

#include <cassert>
#include <iomanip>
#include <limits>
#include <ostream>

GannPrint::GannPrint(std::ostream& out, const Gann& network)
    : out_(out), network_(network)
{
}

const char *GannPrint::activationName(Activation activation)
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
    return "Unknown";
}

std::size_t GannPrint::networkLayerOffset(const GannConfig& config, std::size_t layer)
{
    assert(layer > 0 && layer < config.layers.size());
    std::size_t offset = 0;
    for (std::size_t i = 1; i < layer; ++i) {
        offset += (config.layers[i - 1] + 1) * config.layers[i];
    }
    return offset;
}

void GannPrint::print() const
{
    const auto& config = network_.config();
    const auto weights = network_.weights();
    const auto old_precision = out_.precision();
    out_ << std::setprecision(std::numeric_limits<float>::max_digits10);
    out_ << "Network:";
    for (const auto count : config.layers) {
        out_ << ' ' << count;
    }
    out_ << "\nActivations: hidden=" << activationName(config.hidden_activation)
         << ", output=" << activationName(config.output_activation) << '\n';

    for (std::size_t layer = 1; layer < config.layers.size(); ++layer) {
        const auto inputs = config.layers[layer - 1];
        const auto offset = networkLayerOffset(config, layer);
        for (std::size_t neuron = 0; neuron < config.layers[layer]; ++neuron) {
            const auto start = offset + neuron * (inputs + 1);
            out_ << "Layer " << layer << ", neuron " << neuron
                 << ": bias=" << weights[start] << "; weights=";
            for (std::size_t input = 0; input < inputs; ++input) {
                if (input > 0) out_ << ", ";
                out_ << weights[start + 1 + input];
            }
            out_ << '\n';
        }
    }
    out_.precision(old_precision);
}

void GannPrint::printInteger() const
{
    const auto& config = network_.config();
    const auto weights = network_.weights();
    out_ << "Network:";
    for (const auto count : config.layers) {
        out_ << ' ' << count;
    }
    out_ << "\nActivations: hidden=" << activationName(config.hidden_activation)
         << ", output=" << activationName(config.output_activation) << '\n';

    for (std::size_t layer = 1; layer < config.layers.size(); ++layer) {
        const auto inputs = config.layers[layer - 1];
        const auto offset = networkLayerOffset(config, layer);
        for (std::size_t neuron = 0; neuron < config.layers[layer]; ++neuron) {
            const auto start = offset + neuron * (inputs + 1);
            out_ << "Layer " << layer << ", neuron " << neuron
                 << ": bias=" << static_cast<int>(weights[start] * 10000) << "; weights=";
            for (std::size_t input = 0; input < inputs; ++input) {
                if (input > 0) out_ << ", ";
                out_ << static_cast<int>(weights[start + 1 + input] * 10000);
            }
            out_ << '\n';
        }
    }
}
