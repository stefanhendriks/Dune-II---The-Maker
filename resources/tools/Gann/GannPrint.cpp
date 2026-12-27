#include "GannPrint.hpp"

#include <cassert>
#include <iomanip>
#include <limits>
#include <ostream>

GannPrint::GannPrint(const Gann& network)
    : GannPrint(network, false)
{
}

GannPrint::GannPrint(const Gann& network, bool as_integer)
    : network_(network), as_integer_(as_integer)
{
}

GannPrint GannPrint::integer(const Gann& network)
{
    return GannPrint(network, true);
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

std::ostream& operator<<(std::ostream& out, const GannPrint& printer)
{
    const auto& config = printer.network_.config();
    const auto weights = printer.network_.weights();
    const auto writeValue = [&out, &printer](float value) {
        if (printer.as_integer_) {
            out << static_cast<int>(value * 10000);
        } else {
            out << value;
        }
    };
    const auto old_precision = out.precision();
    out << std::setprecision(std::numeric_limits<float>::max_digits10);
    out << "Network:";
    for (const auto count : config.layers) {
        out << ' ' << count;
    }
    out << "\nActivations: hidden=" << GannPrint::activationName(config.hidden_activation)
        << ", output=" << GannPrint::activationName(config.output_activation) << '\n';

    for (std::size_t layer = 1; layer < config.layers.size(); ++layer) {
        const auto inputs = config.layers[layer - 1];
        const auto offset = GannPrint::networkLayerOffset(config, layer);
        for (std::size_t neuron = 0; neuron < config.layers[layer]; ++neuron) {
            const auto start = offset + neuron * (inputs + 1);
            out << "Layer " << layer << ", neuron " << neuron << ": bias=";
            writeValue(weights[start]);
            out << "; weights=";
            for (std::size_t input = 0; input < inputs; ++input) {
                if (input > 0) out << ", ";
                writeValue(weights[start + 1 + input]);
            }
            out << '\n';
        }
    }
    out.precision(old_precision);
    return out;
}
