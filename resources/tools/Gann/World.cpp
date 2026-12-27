#include "World.hpp"

#include <algorithm>
#include <cassert>

World::World(std::size_t bird_count, std::uint64_t seed, const Config& cfg)
    : cfg_(cfg), rng_(seed), birds_(bird_count)
{
    reset(seed);
}

void World::reset(std::uint64_t seed)
{
    rng_.seed(seed);
    tick_ = 0;

    for (auto& b : birds_) {
        b.y = cfg_.world_height * 0.5;
        b.vy = 0.0;
        b.alive = true;
        b.pipes_passed = 0;
        b.ticks_alive = 0;
    }
    alive_count_ = birds_.size();

    pipes_.clear();
    const std::size_t pipe_count = static_cast<std::size_t>(cfg_.world_width / cfg_.pipe_spacing) + 2;
    pipes_.reserve(pipe_count);

    double start_x = cfg_.world_width + 120.0;
    for (std::size_t i = 0; i < pipe_count; ++i) {
        pipes_.push_back(Pipe{start_x + static_cast<double>(i) * cfg_.pipe_spacing, random_gap_y(), false});
    }
}

double World::random_gap_y()
{
    const double margin = cfg_.pipe_gap * 0.5 + 60.0;
    std::uniform_real_distribution<double> dist(margin, cfg_.world_height - margin);
    return dist(rng_);
}

const Pipe *World::next_pipe() const noexcept
{
    const Pipe* closest = nullptr;
    for (const auto& p : pipes_) {
        if (p.x + cfg_.pipe_width >= cfg_.bird_x - cfg_.bird_radius && (!closest || p.x < closest->x)) {
            closest = &p;
        }
    }
    return closest;
}

bool World::collides(const Bird& bird, const Pipe& pipe) const noexcept
{
    /* Sol / plafond */
    if (bird.y - cfg_.bird_radius <= 0.0 || bird.y + cfg_.bird_radius >= cfg_.world_height) {
        return true;
    }

    const double gap_top = pipe.gap_y - cfg_.pipe_gap * 0.5;
    const double gap_bottom = pipe.gap_y + cfg_.pipe_gap * 0.5;
    const double dx = std::max({pipe.x - cfg_.bird_x, 0.0, cfg_.bird_x - (pipe.x + cfg_.pipe_width)});
    const double dy_top = std::max(bird.y - gap_top, 0.0);
    const double dy_bottom = std::max(gap_bottom - bird.y, 0.0);
    const double radius_squared = cfg_.bird_radius * cfg_.bird_radius;
    return dx * dx + dy_top * dy_top <= radius_squared || dx * dx + dy_bottom * dy_bottom <= radius_squared;
}

std::array<double, 3> World::get_sensors(std::size_t bird_index) const noexcept
{
    assert(bird_index < birds_.size());
    const Bird& b = birds_[bird_index];
    const Pipe* p = next_pipe();

    const double delta_gap_y = p ? (p->gap_y - b.y) / cfg_.world_height : 0.0;
    const double dist_x = p ? (p->x - cfg_.bird_x) / cfg_.pipe_spacing : 1.0;
    const double norm_vy = b.vy / cfg_.max_fall_speed;

    return {delta_gap_y, dist_x, norm_vy};
}

void World::step_single(bool jump)
{
    const std::array<bool, 1> action = {jump};
    step(action);
}

void World::step(std::span<const bool> jump_actions)
{
    assert(jump_actions.size() == birds_.size());
    if (alive_count_ == 0) return;

    const double dt = cfg_.fixed_dt;

    /* 1. Déplacement des tuyaux */
    double rightmost_x = 0.0;
    for (const auto& p : pipes_) {
        rightmost_x = std::max(rightmost_x, p.x);
    }

    for (auto& p : pipes_) {
        p.x -= cfg_.pipe_speed * dt;
        if (p.x + cfg_.pipe_width < 0.0) {
            p.x = rightmost_x + cfg_.pipe_spacing;
            p.gap_y = random_gap_y();
            p.passed = false;
            rightmost_x = p.x;
        }
    }

    /* 2. Mise à jour des oiseaux */
    std::size_t passed_count = 0;
    for (const Pipe& pipe : pipes_) {
        if (!pipe.passed && pipe.x + cfg_.pipe_width < cfg_.bird_x - cfg_.bird_radius) {
            ++passed_count;
        }
    }

    for (std::size_t i = 0; i < birds_.size(); ++i) {
        Bird& b = birds_[i];
        if (!b.alive) continue;

        if (jump_actions[i]) {
            b.vy = cfg_.jump_velocity;
        }

        b.vy = std::min(b.vy + cfg_.gravity * dt, cfg_.max_fall_speed);
        b.y += b.vy * dt;
        ++b.ticks_alive;

        if (std::any_of(pipes_.begin(), pipes_.end(), [this, &b](const Pipe& pipe) {
            return collides(b, pipe);
        })) {
            b.alive = false;
            --alive_count_;
            continue;
        }

        b.pipes_passed += passed_count;
    }

    for (Pipe& pipe : pipes_) {
        if (!pipe.passed && pipe.x + cfg_.pipe_width < cfg_.bird_x - cfg_.bird_radius) {
            pipe.passed = true;
        }
    }

    ++tick_;
}
