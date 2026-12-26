#include "Gann.hpp"

#include <algorithm>
#include <array>
#include <cassert>
#include <cmath>
#include <iomanip>
#include <istream>
#include <limits>
#include <ostream>
#include <random>
#include <string>

namespace {

constexpr std::size_t kLookupSize = 4096;
constexpr float kSigmoidDomMin = -15.0F;
constexpr float kSigmoidDomMax = 15.0F;
constexpr float kSigmoidInterval =
    static_cast<float>(kLookupSize) / (kSigmoidDomMax - kSigmoidDomMin);

const std::array<float, kLookupSize> &sigmoid_table() noexcept
{
    static const auto table = [] {
        std::array<float, kLookupSize> t{};
        constexpr float step = (kSigmoidDomMax - kSigmoidDomMin) / static_cast<float>(kLookupSize);
        for (std::size_t i = 0; i < kLookupSize; ++i)
        {
            const float x = kSigmoidDomMin + step * static_cast<float>(i);
            t[i] = (x < -45.0F) ? 0.0F : ((x > 45.0F) ? 1.0F : 1.0F / (1.0F + std::exp(-x)));
        }
        return t;
    }();
    return table;
}

float sigmoid(float x) noexcept
{
    if (x < -45.0F) return 0.0F;
    if (x > 45.0F) return 1.0F;
    return 1.0F / (1.0F + std::exp(-x));
}

float sigmoid_cached(float x) noexcept
{
    assert(!std::isnan(x));
    const auto& table = sigmoid_table();

    if (x < kSigmoidDomMin) return table.front();
    if (x >= kSigmoidDomMax) return table.back();

    const auto idx = static_cast<std::size_t>((x - kSigmoidDomMin) * kSigmoidInterval + 0.5F);
    return table[std::min(idx, kLookupSize - 1)];
}

float activate(Activation act, float x) noexcept
{
    switch (act) {
        case Activation::Sigmoid:
            return sigmoid(x);
        case Activation::SigmoidCached:
            return sigmoid_cached(x);
        case Activation::Linear:
            return x;
        case Activation::Threshold:
            return x > 0.0F ? 1.0F : 0.0F;
        case Activation::Tanh:
            return std::tanh(x);
        case Activation::Relu:
            return x > 0.0F ? x : 0.0F;
    }
    return sigmoid_cached(x);
}

float derivative(Activation act, float y) noexcept
{
    switch (act) {
        case Activation::Tanh:
            return 1.0F - y * y;
        case Activation::Relu:
            return y > 0.0F ? 1.0F : 0.0F;
        case Activation::Linear:
            return 1.0F;
        case Activation::Sigmoid:
        case Activation::SigmoidCached:
        case Activation::Threshold:
            return y * (1.0F - y);
    }
    return y * (1.0F - y);
}

} // namespace

const GannConfig &Gann::config() const noexcept
{
    return config_;
}

std::size_t Gann::total_weights() const noexcept
{
    return weights_.size();
}

std::size_t Gann::total_neurons() const noexcept
{
    return outputs_.size();
}

std::span<float> Gann::weights() noexcept
{
    return weights_;
}

std::span<const float> Gann::weights() const noexcept
{
    return weights_;
}

std::span<const float> Gann::last_outputs() const noexcept
{
    return std::span<const float>(outputs_).last(config_.layers.back());
}

void Gann::set_hidden_activation(Activation act) noexcept
{
    config_.hidden_activation = act;
}

void Gann::set_output_activation(Activation act) noexcept
{
    config_.output_activation = act;
}

Gann::Gann(const GannConfig& config,
           std::size_t total_weights,
           std::size_t total_neurons)
    : config_(config),
      weights_(total_weights, 0.0F),
      outputs_(total_neurons, 0.0F),
      deltas_(total_neurons - config.layers.front(), 0.0F)
{
    randomize();
}

std::optional<Gann> Gann::create(const GannConfig& config)
{
    if (config.layers.size() < 2 || config.layers.size() > kMaxDimension) return std::nullopt;

    std::size_t total_weights = 0;
    std::size_t total_neurons = 0;
    const auto max = std::numeric_limits<std::size_t>::max();
    for (std::size_t i = 0; i < config.layers.size(); ++i) {
        const auto count = config.layers[i];
        if (count == 0 || count > kMaxDimension || count > max - total_neurons) return std::nullopt;
        total_neurons += count;
        if (i > 0) {
            const auto stride = config.layers[i - 1] + 1;
            if (count > (max - total_weights) / stride) return std::nullopt;
            total_weights += stride * count;
        }
    }

    return Gann(config, total_weights, total_neurons);
}

std::optional<Gann> Gann::load(std::istream& in)
{
    GannConfig cfg{};
    std::string header;
    if (!(in >> header) || header != "Gann2") return std::nullopt;

    std::size_t count = 0;
    if (!(in >> count) || count < 2 || count > kMaxDimension) return std::nullopt;
    cfg.layers.resize(count);
    for (auto& layer : cfg.layers) {
        if (!(in >> layer)) return std::nullopt;
    }

    auto net = create(cfg);
    if (!net) return std::nullopt;

    for (float &w : net->weights_) {
        if (!(in >> w)) return std::nullopt;
    }
    return net;
}

bool Gann::save(std::ostream& out) const
{
    out << "Gann2 " << config_.layers.size();
    for (const auto count : config_.layers) {
        out << ' ' << count;
    }

    const auto prev_flags = out.flags();
    const auto prev_prec = out.precision();
    out << std::scientific << std::setprecision(std::numeric_limits<float>::max_digits10);

    for (const float w : weights_) {
        out << ' ' << w;
    }

    out.flags(prev_flags);
    out.precision(prev_prec);
    return static_cast<bool>(out);
}

void Gann::randomize()
{
    std::random_device rd;
    std::mt19937_64 rng(rd());
    randomize(rng);
}

void Gann::randomize(std::mt19937_64& rng)
{
    std::uniform_real_distribution<float> dist(-0.5F, 0.5F);
    for (float &w : weights_) {
        w = dist(rng);
    }
}

void Gann::forward_into(std::span<const float> inputs,
                        std::span<float> outputs) const noexcept
{
    assert(inputs.size() == config_.layers.front());
    assert(outputs.size() == outputs_.size());

    std::copy(inputs.begin(), inputs.end(), outputs.begin());

    std::size_t w_idx = 0;
    std::size_t o_idx = config_.layers.front();
    std::size_t i_idx = 0;

    for (std::size_t layer = 1; layer < config_.layers.size(); ++layer) {
        const auto activation = layer + 1 == config_.layers.size()
                                ? config_.output_activation : config_.hidden_activation;
        for (std::size_t j = 0; j < config_.layers[layer]; ++j) {
            float sum = weights_[w_idx++] * -1.0F;
            for (std::size_t k = 0; k < config_.layers[layer - 1]; ++k) {
                sum += weights_[w_idx++] * outputs[i_idx + k];
            }
            outputs[o_idx++] = activate(activation, sum);
        }
        i_idx += config_.layers[layer - 1];
    }

    assert(w_idx == weights_.size());
    assert(o_idx == outputs.size());
}

std::span<const float> Gann::run(std::span<const float> inputs)
{
    assert(inputs.size() == config_.layers.front());

    forward_into(inputs, outputs_);
    return std::span<const float>(outputs_).last(config_.layers.back());
}

std::span<const float> Gann::run(std::span<const float> inputs,
                                 std::vector<float> &workspace) const
{
    assert(inputs.size() == config_.layers.front());

    workspace.resize(outputs_.size());
    forward_into(inputs, workspace);
    return std::span<const float>(workspace).last(config_.layers.back());
}

void Gann::train(std::span<const float> inputs,
                 std::span<const float> desired_outputs,
                 float learning_rate)
{
    assert(inputs.size() == config_.layers.front());
    assert(desired_outputs.size() == config_.layers.back());
    assert(std::isfinite(learning_rate));
    assert(learning_rate >= 0.0F);

    if (learning_rate == 0.0F) {
        return;
    }

    forward_into(inputs, outputs_);

    const std::size_t input_count = config_.layers.front();
    const std::size_t out_offset = outputs_.size() - config_.layers.back();
    const std::size_t out_delta_offset = out_offset - input_count;

    for (std::size_t j = 0; j < config_.layers.back(); ++j) {
        const float out = outputs_[out_offset + j];
        const float err = desired_outputs[j] - out;
        deltas_[out_delta_offset + j] = (config_.output_activation == Activation::Linear)
                                        ? err
                                        : err * derivative(config_.output_activation, out);
    }

    std::size_t next_output_base = out_offset;
    std::size_t next_weight_base = weights_.size() -
                                   (config_.layers[config_.layers.size() - 2] + 1) * config_.layers.back();
    for (std::size_t layer = config_.layers.size() - 1; layer-- > 1;) {
        const std::size_t output_base = next_output_base - config_.layers[layer];
        for (std::size_t j = 0; j < config_.layers[layer]; ++j) {
            float delta = 0.0F;
            for (std::size_t k = 0; k < config_.layers[layer + 1]; ++k) {
                const std::size_t w_idx = next_weight_base + k * (config_.layers[layer] + 1) + j + 1;
                delta += deltas_[next_output_base - input_count + k] * weights_[w_idx];
            }
            deltas_[output_base - input_count + j] =
                derivative(config_.hidden_activation, outputs_[output_base + j]) * delta;
        }
        next_output_base = output_base;
        next_weight_base -= (config_.layers[layer - 1] + 1) * config_.layers[layer];
    }

    std::size_t w_idx = 0;
    std::size_t input_base = 0;
    std::size_t output_base = input_count;
    for (std::size_t layer = 1; layer < config_.layers.size(); ++layer) {
        for (std::size_t j = 0; j < config_.layers[layer]; ++j) {
            const float d = deltas_[output_base - input_count + j] * learning_rate;
            weights_[w_idx++] += d * -1.0F;
            for (std::size_t k = 0; k < config_.layers[layer - 1]; ++k) {
                weights_[w_idx++] += d * outputs_[input_base + k];
            }
        }
        input_base = output_base;
        output_base += config_.layers[layer];
    }
    assert(w_idx == weights_.size());
}
