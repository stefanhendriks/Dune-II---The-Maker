/*
 * Flappy birds simulation and training using Gann neural networks.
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

#include <array>
#include <cstddef>
#include <cstdint>
#include <random>
#include <span>
#include <vector>

/* Physics and sizes of the Flappy world, in pixels and seconds. */
struct Config {
    /* World width in pixels. */
    double world_width{800.0};
    /* World height in pixels. */
    double world_height{600.0};

    /* Fixed horizontal position of the birds in pixels. */
    double bird_x{160.0};
    /* Collision and drawing radius of a bird in pixels. */
    double bird_radius{16.0};

    /* Gravity in pixels per second squared. */
    double gravity{1200.0};
    /* Vertical speed set by a jump, negative is up, in pixels per second. */
    double jump_velocity{-380.0};
    /* Largest falling speed in pixels per second. */
    double max_fall_speed{600.0};

    /* Horizontal speed of the pipes in pixels per second. */
    double pipe_speed{220.0};
    /* Width of a pipe in pixels. */
    double pipe_width{70.0};
    /* Height of the opening between the pipes in pixels. */
    double pipe_gap{160.0};
    /* Horizontal distance between pipes in pixels. */
    double pipe_spacing{320.0};

    /* Length of one simulation step in seconds; the default is 60 Hz. */
    double fixed_dt{1.0 / 60.0};
};

/* A moving pipe with an opening centred on gap_y. */
struct Pipe {
    /* Left edge of the pipe in pixels. */
    double x{0.0};
    /* Vertical centre of the opening in pixels. */
    double gap_y{0.0};
    /* Set once the birds of this world have passed the pipe. */
    bool passed{false};
};

/* Physical state, progress and score of one bird. */
struct Bird {
    /* Vertical position of the bird centre in pixels, growing downwards. */
    double y{0.0};
    /* Vertical speed in pixels per second, positive is down. */
    double vy{0.0};
    /* False once the bird has collided. */
    bool alive{true};
    /* Pipes passed in the current round. */
    std::size_t pipes_passed{0};
    /* Simulation steps survived in the current round. */
    std::size_t ticks_alive{0};

    /* Fitness: one point per step survived and 500 per pipe passed. */
    double fitness() const noexcept {
        return static_cast<double>(ticks_alive) + static_cast<double>(pipes_passed) * 500.0;
    }
};

/* Physics simulation of a group of birds, independent of rendering. */
class World {
public:
    /*
     * Creates a world with bird_count birds and places the pipes.
     * The same seed and settings give the same course on the same standard library.
     *
     * cfg must describe a valid world: positive sizes and time step, positive
     * pipe_spacing and pipe_gap, and world_height >= pipe_gap + 120.
     */
    explicit World(std::size_t bird_count, std::uint64_t seed = 42, const Config& cfg = {});

    /* Resets birds, pipes and step counter to the course of seed. */
    void reset(std::uint64_t seed);

    /*
     * Applies one action per bird and advances one fixed step.
     * jump_actions[i] == true makes living bird i jump. The size of jump_actions
     * must equal the number of birds; Debug builds assert this.
     */
    void step(std::span<const bool> jump_actions);

    /* Advances a world with a single bird by one step. */
    void step_single(bool jump);

    /*
     * Returns the normalized network inputs for one bird.
     * index must be below the number of birds (asserted in Debug).
     * Values: vertical offset to the centre of the next opening divided by the
     * world height, distance to the next pipe divided by the pipe spacing, and
     * vertical speed divided by the largest falling speed.
     * Without a next pipe the first two values are 0 and 1.
     */
    std::array<double, 3> get_sensors(std::size_t bird_index) const noexcept;

    /* True when no bird can continue the round. */
    bool all_dead() const noexcept {
        return alive_count_ == 0;
    }

    /* Number of birds still alive. */
    std::size_t alive_count() const noexcept {
        return alive_count_;
    }

    /* Physics settings of this world. */
    const Config &config() const noexcept {
        return cfg_;
    }

    /* Read-only view on the birds, in index order. */
    std::span<const Bird> birds() const noexcept {
        return birds_;
    }

    /* Read-only view on the pipes, in their current order. */
    std::span<const Pipe> pipes() const noexcept {
        return pipes_;
    }

    /* Simulation steps since the last reset. */
    std::size_t tick() const noexcept {
        return tick_;
    }

private:
    /* Draws an opening position, keeping the vertical margins. */
    double random_gap_y();
    /* Nearest pipe that has not fully passed the birds. */
    const Pipe *next_pipe() const noexcept;
    /* Whether a bird overlaps a pipe or an edge of the world. */
    bool collides(const Bird& bird, const Pipe& pipe) const noexcept;

    /* World settings, kept by value. */
    Config cfg_;
    /* Generator for the random pipe openings. */
    std::mt19937_64 rng_;
    /* Simulated birds; their indices match the actions given to step(). */
    std::vector<Bird> birds_;
    /* Pipes of the world, recycled when they leave on the left. */
    std::vector<Pipe> pipes_;
    /* Number of living birds, updated on collisions and resets. */
    std::size_t alive_count_{0};
    /* Steps elapsed in the current round. */
    std::size_t tick_{0};
};
