/**
 * @file BrainFeed.cpp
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


#include "network/BrainFeed.hpp"

#include <utility>

BroadcastBrainFeed::BroadcastBrainFeed(int maxPlayers, Source source)
    : m_streams(static_cast<std::size_t>(maxPlayers)), m_source(std::move(source))
{
}

std::shared_ptr<LogBroadcaster> BroadcastBrainFeed::broadcasterFor(int player)
{
    if (player < 0 || player >= static_cast<int>(m_streams.size())) return nullptr;
    if (!m_source(player)) return nullptr;
    return m_streams[static_cast<std::size_t>(player)].broadcaster;
}

void BroadcastBrainFeed::tick()
{
    for (std::size_t player = 0; player < m_streams.size(); player++) {
        PlayerStream &stream = m_streams[player];
        if (!stream.broadcaster->hasSubscribers()) {
            stream.tick = 0;
            continue;
        }
        auto snapshot = m_source(static_cast<int>(player));
        if (!snapshot) {
            stream.tick = 0;
            continue;
        }
        snapshot->tick = ++stream.tick;
        stream.broadcaster->publish(brainToLine(*snapshot));
    }
}
