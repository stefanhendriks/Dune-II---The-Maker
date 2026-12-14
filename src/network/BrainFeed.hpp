/**
 * @file BrainFeed.hpp
 *
 * Dune 2 - The Maker
 *
 * @author Stefan Hendriks & the D2TM Team
 * @www http://www.dune2themaker.com
 * @copyright Copyright (c) 2002 - 2026 Stefan Hendriks and contributors
 * @license This software is released under the MIT License. See LICENSE.md.
 *
 * Note: Dune 2 is a trademark of Westwood Studios/Electronic Arts.
 *
 * This is a non-commercial educational project.
 */


#pragma once

#include "network/BrainSnapshot.hpp"
#include "network/LogStream.hpp"

#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <vector>

// What the game loop sees of the brain debug stream: it calls tick() every 100 ms (thinkNormal), whether or not
// anybody listens. NullBrainFeed does nothing, so the game never has to check for "no network".
class BrainFeed {
public:
    virtual ~BrainFeed() = default;

    // Game thread only.
    virtual void tick() = 0;
};

class NullBrainFeed : public BrainFeed {
public:
    void tick() override {}
};

// Gives the line of a player's brain to every client that subscribed to that player. Each player has its own
// broadcaster. Nothing is collected for a player while nobody is subscribed to it. The source runs on the game thread.
class BroadcastBrainFeed : public BrainFeed {
public:
    // nullopt: this player has no brain with rules (now)
    using Source = std::function<std::optional<BrainSnapshot>(int player)>;

    // how many lines a slow client may fall behind before the oldest are dropped: 2 seconds
    static constexpr std::size_t MAX_QUEUED_LINES = 20;

    BroadcastBrainFeed(int maxPlayers, Source source);

    // The broadcaster to subscribe to for this player, or null when there is no such player or its brain has no rules.
    // Game thread only.
    std::shared_ptr<LogBroadcaster> broadcasterFor(int player);

    void tick() override;

private:
    struct PlayerStream {
        std::shared_ptr<LogBroadcaster> broadcaster = std::make_shared<LogBroadcaster>();
        std::uint64_t tick = 0; // numbers the lines, restarting when nobody is subscribed
    };

    std::vector<PlayerStream> m_streams;
    Source m_source;
};
