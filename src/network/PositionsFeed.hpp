/**
 * @file PositionsFeed.hpp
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

#include "network/LogStream.hpp"
#include "network/PositionsMessage.hpp"

#include <cstdint>
#include <functional>
#include <memory>
#include <optional>

// What the game loop sees of the positions stream: it calls tick() every 100 ms (thinkNormal), whether or not
// anybody listens. NullPositionsFeed does nothing, so the game never has to check for "no network".
class PositionsFeed {
public:
    virtual ~PositionsFeed() = default;

    // Game thread only.
    virtual void tick() = 0;
};

class NullPositionsFeed : public PositionsFeed {
public:
    void tick() override {}
};

// Asks the source for a snapshot (nullopt: nothing to send now), numbers it (the tick: 1, 2, 3, ... restarting when
// the source has nothing or nobody is subscribed) and gives it as one line to every SUBSCRIBE client.
// Nothing is collected while nobody is subscribed. The source can be the running game, or a recorded game later.
class BroadcastPositionsFeed : public PositionsFeed {
public:
    using Source = std::function<std::optional<PositionsSnapshot>()>;

    // how many lines a slow client may fall behind before the oldest are dropped: 2 seconds
    static constexpr std::size_t MAX_QUEUED_LINES = 20;

    BroadcastPositionsFeed(std::shared_ptr<LogBroadcaster> broadcaster, Source source);

    void tick() override;

private:
    std::shared_ptr<LogBroadcaster> m_broadcaster;
    Source m_source;
    std::uint64_t m_tick = 0;
};
