/*
 * Gann - Genetic Artificial Neural Network
 *
 * A modern C++ implementation of a feedforward neural network.
 *
 * Gann is a modified C++ implementation.
 * Based on and adapted from the design and implementation
 * of Genann by Lewis Van Winkle (codeplea).
 *
 * Original project:
 * https://github.com/codeplea/genann
 *
 * Gann extends the original implementation with modern C++
 * features, flexible network topologies and external workspaces.
 *
 * This is an independent modified implementation, not the
 * original Genann library.
 *
 * Copyright (c) 2026 Mira
 *
 */

#pragma once

#include <cstddef>
#include <iosfwd>
#include <optional>
#include <random>
#include <span>
#include <string>
#include <vector>

/* Activation function applied to the weighted sum of a layer. */
enum class Activation {
    /* 1 / (1 + exp(-x)). */
    Sigmoid,
    /* Fast sigmoid read from a lookup table. */
    SigmoidCached,
    /* Returns x unchanged. */
    Linear,
    /* Returns 1 when x is strictly positive, else 0. */
    Threshold,
    /* Hyperbolic tangent. */
    Tanh,
    /* Returns x when positive, else 0. */
    Relu
};

/* Full configuration of a Gann network. */
struct GannConfig {
    /*
     * Number of neurons per layer, from input to output.
     * Example: {3, 5, 2, 1} has 3 inputs, hidden layers of 5 and 2 neurons
     * and 1 output.
     */
    std::vector<std::size_t> layers;

    /* Activation of the hidden layers. */
    Activation hidden_activation{Activation::SigmoidCached};

    /* Activation of the output layer. */
    Activation output_activation{Activation::SigmoidCached};
};

/*
 * Genetic Artificial Neural Network.
 *
 * A small feedforward network with backpropagation and layers of any size.
 * Every connection has a weight, and every neuron has its own bias weight.
 */
class Gann {
public:
    /* Largest allowed size of a layer. */
    static constexpr std::size_t kMaxDimension = (1ULL << 20);

    /*
     * Validates the configuration, computes the sizes and creates a network.
     * Returns std::nullopt when the topology or its sizes are invalid.
     */
    static std::optional<Gann> create(const GannConfig& config);

    /*
     * Loads a network in the Gann2 format from a stream.
     * Returns std::nullopt when the header, topology, activations or weights are
     * invalid; error, when given, then receives the reason. See FORMAT.md.
     */
    static std::optional<Gann> load(std::istream& in, std::string* error = nullptr);

    /* Saves the layers, the activations and all weights in the Gann2 format. */
    bool save(std::ostream& out) const;

    /*
     * Sets all weights to uniform random values in [-0.5, 0.5].
     * Uses a generator that is seeded automatically.
     */
    void randomize();

    /* Sets all weights to values from rng, uniform in [-0.5, 0.5]. */
    void randomize(std::mt19937_64& rng);

    /*
     * Forward pass over inputs.
     * inputs must have exactly the size of the input layer and hold finite values,
     * and the weights must be finite too. This is the hot path: size, NaN and
     * infinity are not checked at run time.
     */
    std::span<const float> run(std::span<const float> inputs);

    /*
     * Forward pass with an external buffer (workspace).
     * This overload is const: it changes neither the weights nor the state.
     * inputs must have the size of the input layer and hold finite values.
     * Nothing is validated in the hot path. workspace is resized when needed.
     */
    std::span<const float> run(std::span<const float> inputs, std::vector<float> &workspace) const;

    /*
     * One backpropagation step on one example.
     * inputs and desired_outputs must match the sizes of their layers. All values
     * must be finite; learning_rate must be finite and zero or positive.
     * Debug builds assert these preconditions.
     */
    void train(std::span<const float> inputs, std::span<const float> desired_outputs, float learning_rate);

    /* Returns the configuration of the network. */
    const GannConfig &config() const noexcept;

    /* Returns the number of weights, bias weights included. */
    std::size_t total_weights() const noexcept;

    /* Returns the number of neurons over all layers. */
    std::size_t total_neurons() const noexcept;

    /* Writable view on all weights. */
    std::span<float> weights() noexcept;

    /* Read-only view on all weights. */
    std::span<const float> weights() const noexcept;

    /*
     * Read-only view on the outputs of the last layer, as produced by the last
     * call to run() or train().
     */
    std::span<const float> last_outputs() const noexcept;

    /* Changes the activation of the hidden layers. */
    void set_hidden_activation(Activation act) noexcept;

    /* Changes the activation of the output layer. */
    void set_output_activation(Activation act) noexcept;

private:
    /* Internal constructor: use create() so the configuration is validated. */
    explicit Gann(const GannConfig& config, std::size_t total_weights, std::size_t total_neurons);

    /* Fills a buffer with the computed values of all layers. */
    void forward_into(std::span<const float> inputs, std::span<float> outputs) const noexcept;

    /* Topology and activation functions. */
    GannConfig config_;

    /* Weights of all connections and biases, in one contiguous array. */
    std::vector<float> weights_;

    /* Last computed values of all layers. */
    std::vector<float> outputs_;

    /* Local errors used during backpropagation. */
    std::vector<float> deltas_;
};
